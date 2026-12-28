#include "imageprintdialog.h"

#include <alcor/dialogwidgets.h>

#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPrinterInfo>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace {
QString dimensions(const QSizeF& mm) {
    const auto number = [](qreal value) { return QLocale().toString(value, 'f', qRound(value * 10) % 10 ? 1 : 0); };
    return ImagePrintWidget::tr("%1 × %2 mm").arg(number(mm.width()), number(mm.height()));
}
}  // namespace

class ImagePrintWidget::Preview final : public QWidget {
   public:
    explicit Preview(ImagePrintWidget* print) : QWidget(print), m_print(print), m_image(print->m_job->m_image) {
        setObjectName("printPreview");
        setAttribute(Qt::WA_OpaquePaintEvent);
        setMinimumSize(96, 64);
        // Keep the original pixels for printing. Only the screen copy is downsampled.
        if(std::max(m_image.width(), m_image.height()) > 1800) {
            auto reduced = m_image.scaled(1800, 1800, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            if(!reduced.isNull()) m_image = std::move(reduced);
        }
    }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(128, 128, 128));
        const auto paper = m_print->m_paperRect;
        const auto bounds = QRectF(rect()).adjusted(14, 14, -14, -14);
        if(paper.isEmpty() || bounds.isEmpty()) return;

        // Work in paper millimetres, including any asymmetric hardware margins.
        const auto scale = std::min(bounds.width() / paper.width(), bounds.height() / paper.height());
        painter.translate(bounds.center());
        painter.scale(scale, scale);
        painter.translate(-paper.center());
        painter.fillRect(paper, Qt::white);
        const auto& job = m_print->m_job;
        if(job && !job->m_printSize.isEmpty()) job->drawPhoto(painter, job->m_printableRect, m_image);
    }

   private:
    const ImagePrintWidget* m_print;
    QImage m_image;
};

Alcor::DialogOptions ImagePrintWidget::dialogOptions(const QString& path) {
    return {tr("Print Image") + QStringLiteral("  —  ") + QFileInfo(path).fileName(), tr("Print"), {920, 600}, true};
}

ImagePrintWidget::ImagePrintWidget(const QImage& image, const QString& path, const Alcor::Dialog& dialog)
    : QWidget(dialog.parent),
      m_path(path),
      m_job(std::make_unique<ImagePrintJob>(image)),
      m_window(dialog.window),
      m_submit(dialog.acceptButton) {
    setupControls();
    connect(m_submit, &QPushButton::clicked, this, &ImagePrintWidget::submit);
    connect(m_destinations, &QComboBox::currentIndexChanged, this, &ImagePrintWidget::selectPrinter);
    connect(m_paper, &QComboBox::currentIndexChanged, this, &ImagePrintWidget::updatePaper);
    connect(m_orientation, &QComboBox::currentIndexChanged, this, &ImagePrintWidget::updatePaper);
    connect(m_photo, &QComboBox::currentIndexChanged, this, &ImagePrintWidget::updatePreview);
    connect(m_fill, &QRadioButton::toggled, this, &ImagePrintWidget::updatePreview);
    for(auto spin : {m_width, m_height}) connect(spin, &QDoubleSpinBox::valueChanged, this, &ImagePrintWidget::updatePreview);
    selectPrinter();
    m_destinations->setFocus();
}

void ImagePrintWidget::setupControls() {
    setObjectName("imagePrintWidget");
    auto root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(20);
    auto scroll = new QScrollArea(this);
    scroll->setObjectName("printScroll");
    scroll->setWidgetResizable(true);
    scroll->setMinimumWidth(200);
    root->addWidget(scroll, 1);
    auto right = new QVBoxLayout;
    right->setSpacing(8);
    root->addLayout(right, 1);

    auto options = new QWidget;
    options->setObjectName("printOptions");
    auto grid = new QGridLayout(options);
    grid->setContentsMargins(0, 0, 4, 0);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(7);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    auto field = [grid, options](const QString& name, QWidget* editor, int row, int column = 0, int span = 2) {
        auto label = new QLabel(name, options);
        label->setBuddy(editor);
        grid->addWidget(label, row, column, 1, span);
        grid->addWidget(editor, row + 1, column, 1, span);
    };
    m_destinations = new Alcor::DialogChoice(options);
    m_destinations->setObjectName("printPrinter");
    const auto names = QPrinterInfo::availablePrinterNames();
    for(const auto& name : names) m_destinations->addItem(name, name);
    m_destinations->addItem(tr("Save as PDF"));
    m_destinations->setCurrentIndex(std::max(0, m_destinations->findData(QPrinterInfo::defaultPrinterName())));
    field(tr("Printer"), m_destinations, 0);

    m_paper = new Alcor::DialogChoice(options);
    m_paper->setObjectName("printPaper");
    field(tr("Paper size"), m_paper, 2);
    m_orientation = new Alcor::DialogChoice(options);
    m_orientation->setObjectName("printOrientation");
    m_orientation->addItem(tr("Portrait"), QPageLayout::Portrait);
    m_orientation->addItem(tr("Landscape"), QPageLayout::Landscape);
    const bool landscape = m_job->m_image.width() > m_job->m_image.height();
    m_orientation->setCurrentIndex(landscape ? 1 : 0);
    field(tr("Orientation"), m_orientation, 4, 0, 1);
    m_copies = new QSpinBox(options);
    m_copies->setRange(1, 99);
    field(tr("Copies"), m_copies, 4, 1, 1);

    m_photo = new Alcor::DialogChoice(options);
    m_photo->setObjectName("printPhotoSize");
    m_photo->addItem(tr("Full printable area"));
    auto preset = [this, landscape](const QString& name, QSizeF size) {
        if(landscape) size.transpose();
        m_photo->addItem(name + QStringLiteral("  ·  ") + dimensions(size), size);
    };
    preset(tr("Small ID photo"), {25, 35});
    preset(tr("Large ID photo"), {35, 49});
    preset(tr("3.5 × 5 in"), {88.9, 127});
    preset(tr("10 × 15 cm"), {100, 150});
    preset(tr("4 × 6 in"), {101.6, 152.4});
    preset(tr("5 × 7 in"), {127, 177.8});
    preset(tr("8 × 10 in"), {203.2, 254});
    m_photo->addItem(tr("Custom size"));
    field(tr("Photo size"), m_photo, 6);
    m_customSize = new QWidget(options);
    auto custom = new QHBoxLayout(m_customSize);
    custom->setContentsMargins(0, 0, 0, 0);
    auto dimension = [this](const QString& name, double value) {
        auto spin = new QDoubleSpinBox(m_customSize);
        spin->setAccessibleName(name);
        spin->setToolTip(name);
        spin->setDecimals(1);
        spin->setRange(1, 9999);
        spin->setValue(value);
        spin->setSuffix(QStringLiteral(" ") + tr("mm"));
        return spin;
    };
    m_width = dimension(tr("Photo width"), landscape ? 150 : 100);
    m_height = dimension(tr("Photo height"), landscape ? 100 : 150);
    m_width->setObjectName("printPhotoWidth");
    m_height->setObjectName("printPhotoHeight");
    custom->addWidget(m_width, 1);
    custom->addWidget(new QLabel(QStringLiteral("×"), m_customSize));
    custom->addWidget(m_height, 1);
    grid->addWidget(m_customSize, 8, 0, 1, 2);

    auto fit = new QRadioButton(tr("Fit entire image"), options);
    fit->setObjectName("printFit");
    fit->setChecked(true);
    m_fill = new QRadioButton(tr("Crop to fill"), options);
    m_fill->setObjectName("printFill");
    grid->addWidget(new QLabel(tr("Scaling"), options), 9, 0, 1, 2);
    grid->addWidget(fit, 10, 0, 1, 2);
    grid->addWidget(m_fill, 11, 0, 1, 2);
    grid->setRowStretch(12, 1);
    scroll->setWidget(options);
    options->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);

    auto title = new QLabel(tr("Print preview"), this);
    title->setObjectName("dialogGroup");
    right->addWidget(title);
    m_preview = new Preview(this);
    m_preview->setAccessibleName(title->text());
    right->addWidget(m_preview, 1);
    m_message = new QLabel(this);
    m_message->setObjectName("dialogError");
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setWordWrap(true);
    right->addWidget(m_message);
    m_dimensions = new QLabel(this);
    m_dimensions->setObjectName("dialogDescription");
    m_dimensions->setAlignment(Qt::AlignCenter);
    m_dimensions->setWordWrap(true);
    right->addWidget(m_dimensions);
}

void ImagePrintWidget::selectPrinter() {
    if(!m_job) return;
    auto& printer = m_job->m_printer;
    const QSignalBlocker blocker(m_paper);
    const auto previous = m_paper->currentData().value<QPageSize>();
    m_paper->clear();
    const auto name = m_destinations->currentData().toString();
    const bool pdf = name.isEmpty();
    m_submit->setText(pdf ? tr("Save PDF…") : tr("Print"));
    m_copies->setEnabled(!pdf);

    QList<QPageSize> sizes;
    QPageSize preferred;
    if(pdf) {
        printer.setOutputFormat(QPrinter::PdfFormat);
        sizes = {QPageSize::A4,
                 QPageSize::A3,
                 QPageSize::A5,
                 QPageSize::A6,
                 QPageSize::Letter,
                 QPageSize::Legal,
                 QPageSize(QSizeF(3.5, 5), QPageSize::Inch),
                 QPageSize(QSizeF(100, 150), QPageSize::Millimeter),
                 QPageSize(QSizeF(4, 6), QPageSize::Inch),
                 QPageSize(QSizeF(5, 7), QPageSize::Inch),
                 QPageSize::Imperial8x10};
        preferred = QPageSize::A4;
    } else {
        const auto info = QPrinterInfo::printerInfo(name);
        if(!info.isNull()) {
            printer.setOutputFormat(QPrinter::NativeFormat);
            printer.setPrinterName(name);
            if(printer.outputFormat() == QPrinter::NativeFormat && printer.printerName() == name) {
                sizes = info.supportedPageSizes();
                preferred = info.defaultPageSize();
                if(!preferred.isValid()) preferred = printer.pageLayout().pageSize();
                if(sizes.isEmpty() && preferred.isValid()) sizes.append(preferred);
            }
        }
    }
    int selected = -1;
    int fallback = -1;
    for(const auto& size : std::as_const(sizes)) {
        if(!size.isValid()) continue;
        if(size == previous || (selected < 0 && size.isEquivalentTo(previous))) selected = m_paper->count();
        if(size == preferred || (fallback < 0 && size.isEquivalentTo(preferred))) fallback = m_paper->count();
        const auto mm = dimensions(size.size(QPageSize::Millimeter));
        const bool useName = !size.name().isEmpty() && (!pdf || size.id() != QPageSize::Custom);
        const auto label = useName ? size.name() + QStringLiteral("  ·  ") + mm : mm;
        m_paper->addItem(label, QVariant::fromValue(size));
    }
    m_paper->setCurrentIndex(selected >= 0 ? selected : std::max(0, fallback));
    m_paper->setToolTip(m_paper->currentText());
    m_paper->setEnabled(m_paper->count() > 0);
    updatePaper();
}

void ImagePrintWidget::updatePaper() {
    if(!m_job) return;
    auto& printer = m_job->m_printer;
    m_paperRect = {};
    m_job->m_printableRect = {};
    const auto size = m_paper->currentData().value<QPageSize>();
    const auto orientation = QPageLayout::Orientation(m_orientation->currentData().toInt());
    if(size.isValid() && printer.isValid()) {
        // Drivers calculate hardware margins for the current orientation when setting the paper.
        printer.setFullPage(printer.outputFormat() == QPrinter::PdfFormat);
        printer.setPageOrientation(orientation);
        printer.setPageSize(size);
        const auto layout = printer.pageLayout();
        if(layout.pageSize().isEquivalentTo(size) && layout.orientation() == orientation) {
            if(!printer.fullPage() && layout.margins() != layout.minimumMargins())
                printer.setPageMargins(layout.minimumMargins(), layout.units());
            const auto page = printer.pageLayout();
            m_paperRect = page.fullRect(QPageLayout::Millimeter);
            m_job->m_printableRect = page.paintRect(QPageLayout::Millimeter);
        }
    }
    updatePreview();
}

void ImagePrintWidget::updatePreview() {
    if(!m_job) return;
    const bool custom = m_photo->currentIndex() == m_photo->count() - 1;
    m_customSize->setVisible(custom);
    if(!m_paper->count()) return showError(tr("This printer is unavailable. Choose another printer."));
    const auto printableSize = m_job->m_printableRect.size();
    if(m_paperRect.isEmpty() || printableSize.isEmpty()) return showError(tr("This paper size or orientation is unavailable."));

    QSizeF photo = printableSize;
    if(custom)
        photo = QSizeF(m_width->value(), m_height->value());
    else if(m_photo->currentIndex() > 0)
        photo = m_photo->currentData().toSizeF();
    // Allow for rounding when converting driver units to tenths of a millimeter.
    if(photo.width() > printableSize.width() + 0.05 || photo.height() > printableSize.height() + 0.05)
        return showError(tr("The photo exceeds the printable area (%1). Choose a smaller photo or larger paper.")
                             .arg(dimensions(printableSize)));

    photo = photo.boundedTo(printableSize);
    m_job->m_cropToFill = m_fill->isChecked();
    m_job->m_printSize = m_job->m_cropToFill ? photo : QSizeF(m_job->m_image.size()).scaled(photo, Qt::KeepAspectRatio);
    m_preview->update();
    m_dimensions->setText(tr("Printed size") + QStringLiteral("  ") + dimensions(m_job->m_printSize));
    m_message->hide();
    m_dimensions->show();
    m_submit->setEnabled(true);
}

void ImagePrintWidget::showError(const QString& message) {
    m_submit->setEnabled(false);
    m_job->m_printSize = {};
    m_preview->update();
    m_dimensions->hide();
    m_message->setText(message);
    m_message->show();
}

void ImagePrintWidget::submit() {
    if(!m_job || !m_submit->isEnabled()) return;
    if(m_job->m_printer.outputFormat() != QPrinter::PdfFormat) {
        m_window->accept();
        return;
    }

    const QFileInfo original(m_path);
    auto save = new QFileDialog(this, tr("Save as PDF"), original.absolutePath(), tr("PDF files (*.pdf)"));
    save->setAttribute(Qt::WA_DeleteOnClose);
    save->setAcceptMode(QFileDialog::AcceptSave);
    save->setDefaultSuffix("pdf");
    save->selectFile(original.completeBaseName() + ".pdf");
    connect(m_window, &QDialog::rejected, save, &QDialog::reject);
    connect(save, &QDialog::accepted, this, [this, save] {
        const auto path = save->selectedFiles().value(0);
        if(!m_job || !isVisible() || path.isEmpty()) return;
        m_job->m_printer.setOutputFileName(path);
        m_window->accept();
    });
    save->open();
}

std::unique_ptr<ImagePrintJob> ImagePrintWidget::takeJob() {
    if(!m_job || m_window->result() != QDialog::Accepted || !m_submit->isEnabled()) return {};
    m_job->m_printerName = m_destinations->currentData().toString();
    m_job->m_documentName = QFileInfo(m_path).fileName();
    m_job->m_copyCount = m_job->m_printerName.isEmpty() ? 1 : m_copies->value();
    return std::move(m_job);
}

void ImagePrintJob::drawPhoto(QPainter& painter, const QRectF& area, const QImage& image) const {
    // The screen uses paper coordinates. The printer viewport already excludes hardware margins.
    QRectF target(0, 0, area.width() * m_printSize.width() / m_printableRect.width(),
                  area.height() * m_printSize.height() / m_printableRect.height());
    target.moveCenter(area.center());
    const QSizeF original = m_image.size();
    const auto crop = m_cropToFill ? m_printSize.scaled(original, Qt::KeepAspectRatio) : original;
    QRectF source(0, 0, image.width() * crop.width() / original.width(), image.height() * crop.height() / original.height());
    source.moveCenter(QRectF(image.rect()).center());
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(target, image, source);
}

QString ImagePrintJob::print() {
    if(m_image.isNull() || !m_printer.isValid() || m_printSize.isEmpty() || m_printableRect.isEmpty())
        return ImagePrintWidget::tr("Could not start printing.");
    if(m_printerName.isEmpty()) {
        if(m_printer.outputFormat() != QPrinter::PdfFormat || outputFileName().isEmpty())
            return ImagePrintWidget::tr("Could not start printing.");
    } else if(m_printer.outputFormat() != QPrinter::NativeFormat || m_printer.printerName() != m_printerName ||
              QPrinterInfo::printerInfo(m_printerName).isNull()) {
        return ImagePrintWidget::tr("This printer is unavailable. Choose another printer.");
    }
    m_printer.setDocName(m_documentName);
    const bool driverCopies = m_printer.supportsMultipleCopies();
    m_printer.setCopyCount(driverCopies ? m_copyCount : 1);
    QPainter painter;
    if(!painter.begin(&m_printer)) return ImagePrintWidget::tr("Could not start printing.");
    const int pages = driverCopies ? 1 : m_copyCount;
    for(int page = 0; page < pages; ++page) {
        if(page && !m_printer.newPage()) {
            m_printer.abort();
            return ImagePrintWidget::tr("Could not finish printing.");
        }
        drawPhoto(painter, painter.viewport(), m_image);
    }
    if(!painter.end() || m_printer.printerState() == QPrinter::Error) return ImagePrintWidget::tr("Could not finish printing.");
    return {};
}
