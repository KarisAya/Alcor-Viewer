#include "imageprintdialog.h"

#include <alcor/dialogwidgets.h>

#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPointer>
#include <QPrinterInfo>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTimer>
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
    Preview(const QImage& image, QWidget* parent) : QWidget(parent), m_image(image) {
        setObjectName("printPreview");
        setAttribute(Qt::WA_OpaquePaintEvent);
        setMinimumSize(96, 64);
        // Keep the original pixels for printing. Only the screen copy is downsampled.
        if(std::max(m_image.width(), m_image.height()) > 1800) {
            auto reduced = m_image.scaled(1800, 1800, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            if(!reduced.isNull()) m_image = std::move(reduced);
        }
    }

    void setPage(const ImagePrintLayout& page) {
        m_page = page;
        update();
    }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(128, 128, 128));
        const auto& paper = m_page.paper;
        const auto bounds = QRectF(rect()).adjusted(14, 14, -14, -14);
        if(paper.isEmpty() || bounds.isEmpty()) return;

        // Work in paper millimetres, including any asymmetric hardware margins.
        const auto scale = std::min(bounds.width() / paper.width(), bounds.height() / paper.height());
        painter.translate(bounds.center());
        painter.scale(scale, scale);
        painter.translate(-paper.center());
        painter.fillRect(paper, Qt::white);
        m_page.drawPhoto(painter, m_page.printable, m_image);
    }

   private:
    QImage m_image;
    ImagePrintLayout m_page;
};

void ImagePrintWidget::open(Alcor::DialogHost& host, QObject* context, QImage image, const QString& path,
                            PrintHandler onPrint) {
    if(!context || !onPrint || image.isNull()) return;
    const QPointer<QObject> receiver(context);
    const QFileInfo source(path);
    const auto title = tr("Print Image") + QStringLiteral("  —  ") + source.fileName();
    host.openDialog({title, tr("Print"), {920, 600}, true}, [&](const Alcor::Dialog& dialog) {
        auto widget = new ImagePrintWidget(image, source, dialog);
        auto accepted = [widget, receiver, onPrint = std::move(onPrint)]() mutable {
            if(!receiver) return;
            // Native drivers can process events while prompting for a file. Transfer the job
            // before leaving accepted(), and keep the auto-deleting dialog out of the callback.
            QTimer::singleShot(0, receiver.data(), [job = std::move(widget->m_job), onPrint = std::move(onPrint)] {
                onPrint(*job);
            });
        };
        connect(dialog.window, &QDialog::accepted, widget, std::move(accepted), Qt::SingleShotConnection);
        return widget;
    });
}

ImagePrintWidget::ImagePrintWidget(const QImage& image, const QFileInfo& source, const Alcor::Dialog& dialog)
    : QWidget(dialog.parent),
      m_source(source),
      m_job(std::make_unique<ImagePrintJob>(image, source.fileName())),
      m_window(dialog.window),
      m_submit(dialog.acceptButton) {
    setObjectName("imagePrintWidget");
    auto root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(20);
    auto scroll = new QScrollArea(this);
    scroll->setObjectName("printScroll");
    scroll->setWidgetResizable(true);
    scroll->setMinimumWidth(200);
    scroll->setWidget(createOptions(image.width() > image.height()));
    scroll->widget()->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    root->addWidget(scroll, 1);
    auto right = new QVBoxLayout;
    right->setSpacing(8);
    root->addLayout(right, 1);

    auto title = new QLabel(tr("Print preview"), this);
    title->setObjectName("dialogGroup");
    right->addWidget(title);
    m_preview = new Preview(image, this);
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

QWidget* ImagePrintWidget::createOptions(bool landscape) {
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
    m_orientation->setCurrentIndex(landscape ? 1 : 0);
    field(tr("Orientation"), m_orientation, 4, 0, 1);
    m_copies = new QSpinBox(options);
    m_copies->setRange(1, 99);
    field(tr("Copies"), m_copies, 4, 1, 1);

    m_photo = new Alcor::DialogChoice(options);
    m_photo->setObjectName("printPhotoSize");
    m_photo->addItem(tr("Full printable area"), QSizeF{});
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
    m_customSize = createCustomSize(landscape);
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
    return options;
}

QWidget* ImagePrintWidget::createCustomSize(bool landscape) {
    auto editor = new QWidget;
    auto custom = new QHBoxLayout(editor);
    custom->setContentsMargins(0, 0, 0, 0);
    auto dimension = [editor](const QString& name, double value) {
        auto spin = new QDoubleSpinBox(editor);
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
    custom->addWidget(new QLabel(QStringLiteral("×"), editor));
    custom->addWidget(m_height, 1);
    return editor;
}

void ImagePrintWidget::selectPrinter() {
    if(!m_job) return;
    const auto paper = m_job->selectPrinter(m_destinations->currentData().toString());
    const bool pdf = m_job->isPdfExport();
    m_submit->setText(pdf ? tr("Save PDF…") : tr("Print"));
    m_copies->setEnabled(!pdf);

    const QSignalBlocker blocker(m_paper);
    const auto previous = m_paper->currentData().value<QPageSize>();
    m_paper->clear();
    int selected = -1;
    int fallback = -1;
    for(const auto& size : paper.sizes) {
        if(!size.isValid()) continue;
        if(size == previous || (selected < 0 && size.isEquivalentTo(previous))) selected = m_paper->count();
        if(size == paper.preferred || (fallback < 0 && size.isEquivalentTo(paper.preferred))) fallback = m_paper->count();
        const auto mm = dimensions(size.size(QPageSize::Millimeter));
        const bool useName = !size.name().isEmpty() && (!pdf || size.id() != QPageSize::Custom);
        const auto label = useName ? size.name() + QStringLiteral("  ·  ") + mm : mm;
        m_paper->addItem(label, QVariant::fromValue(size));
    }
    m_paper->setCurrentIndex(selected >= 0 ? selected : std::max(0, fallback));
    m_paper->setEnabled(m_paper->count() > 0);
    updatePaper();
}

void ImagePrintWidget::updatePaper() {
    if(!m_job) return;
    m_paper->setToolTip(m_paper->currentText());
    const auto size = m_paper->currentData().value<QPageSize>();
    const auto orientation = QPageLayout::Orientation(m_orientation->currentData().toInt());
    m_job->setPage(size, orientation);
    updatePreview();
}

void ImagePrintWidget::updatePreview() {
    if(!m_job) return;
    // Presets carry a size (empty for the full printable area). Custom uses the two editors.
    const auto preset = m_photo->currentData();
    m_customSize->setVisible(!preset.isValid());
    const auto size = preset.isValid() ? preset.toSizeF() : QSizeF(m_width->value(), m_height->value());
    const auto& page = m_job->layoutPhoto(size, m_fill->isChecked());
    m_preview->setPage(page);

    QString error;
    if(!m_paper->count())
        error = ImagePrintJob::tr("This printer is unavailable. Choose another printer.");
    else if(page.paper.isEmpty() || page.printable.isEmpty())
        error = tr("This paper size or orientation is unavailable.");
    else if(page.photoSize.isEmpty())
        error = tr("The photo exceeds the printable area (%1). Choose a smaller photo or larger paper.")
                    .arg(dimensions(page.printable.size()));
    else
        m_dimensions->setText(tr("Printed size") + QStringLiteral("  ") + dimensions(page.photoSize));

    m_message->setText(error);
    m_message->setVisible(!error.isEmpty());
    m_dimensions->setVisible(error.isEmpty());
    m_submit->setEnabled(error.isEmpty());
}

void ImagePrintWidget::submit() {
    if(!m_job || !m_submit->isEnabled()) return;
    m_job->setCopyCount(m_copies->value());
    if(!m_job->isPdfExport()) {
        m_window->accept();
        return;
    }

    auto save = new QFileDialog(this, tr("Save as PDF"), m_source.absolutePath(), tr("PDF files (*.pdf)"));
    save->setAttribute(Qt::WA_DeleteOnClose);
    save->setAcceptMode(QFileDialog::AcceptSave);
    save->setDefaultSuffix("pdf");
    save->selectFile(m_source.completeBaseName() + ".pdf");
    connect(m_window, &QDialog::rejected, save, &QDialog::reject);
    connect(save, &QDialog::accepted, this, [this, save] {
        const auto path = save->selectedFiles().value(0);
        if(!m_job || !m_job->isPdfExport() || !isVisible() || path.isEmpty()) return;
        m_job->setOutputFileName(path);
        m_window->accept();
    });
    save->open();
}
