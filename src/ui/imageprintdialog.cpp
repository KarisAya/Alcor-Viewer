#include "imageprintdialog.h"

#include "controls.h"

#include <QComboBox>
#include <QDialogButtonBox>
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
#include <QScreen>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace {
QString dimensions(const QSizeF &mm)
{
    const auto number = [](qreal value) {
        return QLocale().toString(value, 'f', qRound(value * 10) % 10 ? 1 : 0);
    };
    return ImagePrintDialog::tr("%1 × %2 mm").arg(number(mm.width()), number(mm.height()));
}

QComboBox *choice(QWidget *parent)
{
    auto box = new QComboBox(parent);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    QObject::connect(box, &QComboBox::currentTextChanged, box, &QWidget::setToolTip);
    return box;
}
} // namespace

ImagePrintDialog::ImagePrintDialog(const QImage &image, const QString &path, QWidget *parent)
    : QDialog(parent), m_image(image), m_path(path)
{
    setWindowTitle(tr("Print Image") + QStringLiteral("  —  ") + QFileInfo(path).fileName());
    setWindowIcon(Controls::icon(Controls::Symbol::Print));
    setWindowModality(Qt::WindowModal);
    resize(QSize(900, 560).boundedTo(screen()->availableGeometry().size() * 0.9));
    setupControls();

    // Only the preview uses a reduced copy. Printing always draws the original pixels.
    QImage preview;
    if (std::max(image.width(), image.height()) > 1800)
        preview = image.scaled(1800, 1800, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    connect(&m_preview, &QPrintPreviewWidget::paintRequested, this, [this, preview](QPrinter *printer) {
        QPainter painter(printer);
        if (painter.isActive())
            drawPhoto(painter, preview.isNull() ? m_image : preview);
    });
    connect(m_destinations, &QComboBox::currentIndexChanged, this, &ImagePrintDialog::selectPrinter);
    connect(m_paper, &QComboBox::currentIndexChanged, this, &ImagePrintDialog::updatePaper);
    connect(m_orientation, &QComboBox::currentIndexChanged, this, &ImagePrintDialog::updatePaper);
    connect(m_photo, &QComboBox::currentIndexChanged, this, &ImagePrintDialog::updatePreview);
    connect(m_fill, &QRadioButton::toggled, this, &ImagePrintDialog::updatePreview);
    for (auto spin : {m_width, m_height})
        connect(spin, &QDoubleSpinBox::valueChanged, this, &ImagePrintDialog::updatePreview);
    selectPrinter();
    m_destinations->setFocus();
}

void ImagePrintDialog::setupControls()
{
    setObjectName("imagePrintDialog");
    setStyleSheet(QStringLiteral(R"(
        #imagePrintDialog, #printOptions, #printScroll { background: #2c2c2c; }
        #printScroll { border: none; }
        #printOptions QLabel, #printOptions QRadioButton { color: #ededed; }
        #previewTitle { color: #bde2ff; font-weight: 600; }
        #printDimensions { color: #c8c8c8; }
        #printMessage { color: #ffad91; padding: 16px; background: #202020; }
        #printOptions QComboBox, #printOptions QSpinBox, #printOptions QDoubleSpinBox {
            min-height: 30px; padding: 0 5px;
        }
        #printButtons QPushButton { min-height: 32px; padding: 0 16px; color: #f2f2f2;
                                    background: #393939; border: 1px solid #555; border-radius: 6px; }
        #printButtons QPushButton:hover { background: #484848; }
        #printButtons QPushButton:focus { border-color: #bde2ff; }
        #printButtons #printSubmit { color: #101820; background: #83caff; }
        #printButtons #printSubmit:hover { background: #9fd6ff; }
        #printButtons #printSubmit:disabled { color: #aaa; background: #454545; }
    )"));

    auto root = new QHBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(24);
    auto left = new QVBoxLayout;
    auto right = new QVBoxLayout;
    root->addLayout(left, 1);
    root->addLayout(right, 1);

    auto scroll = new QScrollArea(this);
    scroll->setObjectName("printScroll");
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMinimumSize(290, 200);
    left->addWidget(scroll, 1);
    auto options = new QWidget;
    options->setObjectName("printOptions");
    auto grid = new QGridLayout(options);
    grid->setContentsMargins(0, 0, 4, 0);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(7);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    auto field = [grid, options](const QString &name, QWidget *editor, int row, int column = 0, int span = 2) {
        auto label = new QLabel(name, options);
        label->setBuddy(editor);
        grid->addWidget(label, row, column, 1, span);
        grid->addWidget(editor, row + 1, column, 1, span);
    };
    m_destinations = choice(options);
    m_destinations->setObjectName("printPrinter");
    const auto names = QPrinterInfo::availablePrinterNames();
    for (const auto &name : names)
        m_destinations->addItem(name, name);
    m_destinations->addItem(tr("Save as PDF"));
    m_destinations->setCurrentIndex(std::max(0, m_destinations->findData(QPrinterInfo::defaultPrinterName())));
    field(tr("Printer"), m_destinations, 0);

    m_paper = choice(options);
    m_paper->setObjectName("printPaper");
    field(tr("Paper size"), m_paper, 2);
    m_orientation = choice(options);
    m_orientation->setObjectName("printOrientation");
    m_orientation->addItem(tr("Portrait"), QPageLayout::Portrait);
    m_orientation->addItem(tr("Landscape"), QPageLayout::Landscape);
    const bool landscape = m_image.width() > m_image.height();
    m_orientation->setCurrentIndex(landscape ? 1 : 0);
    field(tr("Orientation"), m_orientation, 4, 0, 1);
    m_copies = new QSpinBox(options);
    m_copies->setRange(1, 99);
    field(tr("Copies"), m_copies, 4, 1, 1);

    m_photo = choice(options);
    m_photo->setObjectName("printPhotoSize");
    m_photo->addItem(tr("Full printable area"));
    auto preset = [this, landscape](const QString &name, QSizeF size) {
        if (landscape)
            size.transpose();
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
    auto dimension = [this](const QString &name, double value) {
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

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    buttons->setObjectName("printButtons");
    m_submit = buttons->addButton(tr("Print"), QDialogButtonBox::AcceptRole);
    m_submit->setObjectName("printSubmit");
    m_submit->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &ImagePrintDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    left->addWidget(buttons);

    auto title = new QLabel(tr("Print preview"), this);
    title->setObjectName("previewTitle");
    right->addWidget(title);
    m_preview.setObjectName("printPreview");
    m_preview.setAccessibleName(title->text());
    m_preview.setMinimumSize(200, 180);
    m_preview.setZoomMode(QPrintPreviewWidget::FitInView);
    right->addWidget(&m_preview, 1);
    m_message = new QLabel(this);
    m_message->setObjectName("printMessage");
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setWordWrap(true);
    right->addWidget(m_message, 1);
    m_dimensions = new QLabel(this);
    m_dimensions->setObjectName("printDimensions");
    m_dimensions->setAlignment(Qt::AlignCenter);
    m_dimensions->setWordWrap(true);
    right->addWidget(m_dimensions);
}

void ImagePrintDialog::selectPrinter()
{
    const QSignalBlocker blocker(m_paper);
    const auto previous = m_paper->currentData().value<QPageSize>();
    m_paper->clear();
    const auto name = m_destinations->currentData().toString();
    const bool pdf = name.isEmpty();
    m_submit->setText(pdf ? tr("Save PDF…") : tr("Print"));
    m_copies->setEnabled(!pdf);

    QList<QPageSize> sizes;
    QPageSize preferred;
    if (pdf) {
        m_printer.setOutputFormat(QPrinter::PdfFormat);
        sizes = {QPageSize::A4, QPageSize::A3, QPageSize::A5, QPageSize::A6, QPageSize::Letter, QPageSize::Legal,
                 QPageSize(QSizeF(3.5, 5), QPageSize::Inch), QPageSize(QSizeF(100, 150), QPageSize::Millimeter),
                 QPageSize(QSizeF(4, 6), QPageSize::Inch), QPageSize(QSizeF(5, 7), QPageSize::Inch),
                 QPageSize::Imperial8x10};
        preferred = QPageSize::A4;
    } else {
        const auto info = QPrinterInfo::printerInfo(name);
        if (!info.isNull()) {
            m_printer.setOutputFormat(QPrinter::NativeFormat);
            m_printer.setPrinterName(name);
            if (m_printer.outputFormat() == QPrinter::NativeFormat && m_printer.printerName() == name) {
                sizes = info.supportedPageSizes();
                preferred = info.defaultPageSize();
                if (!preferred.isValid())
                    preferred = m_printer.pageLayout().pageSize();
                if (sizes.isEmpty() && preferred.isValid())
                    sizes.append(preferred);
            }
        }
    }
    int selected = -1;
    int fallback = -1;
    for (const auto &size : std::as_const(sizes)) {
        if (!size.isValid())
            continue;
        if (size == previous || (selected < 0 && size.isEquivalentTo(previous)))
            selected = m_paper->count();
        if (size == preferred || (fallback < 0 && size.isEquivalentTo(preferred)))
            fallback = m_paper->count();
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

void ImagePrintDialog::updatePaper()
{
    m_printableSize = {};
    const auto size = m_paper->currentData().value<QPageSize>();
    const auto orientation = QPageLayout::Orientation(m_orientation->currentData().toInt());
    if (size.isValid() && m_printer.isValid()) {
        // Drivers calculate hardware margins for the current orientation when setting the paper.
        m_printer.setFullPage(m_printer.outputFormat() == QPrinter::PdfFormat);
        m_printer.setPageOrientation(orientation);
        m_printer.setPageSize(size);
        const auto layout = m_printer.pageLayout();
        if (layout.pageSize().isEquivalentTo(size) && layout.orientation() == orientation) {
            if (!m_printer.fullPage() && layout.margins() != layout.minimumMargins())
                m_printer.setPageMargins(layout.minimumMargins(), layout.units());
            m_printableSize = m_printer.pageLayout().paintRect(QPageLayout::Millimeter).size();
        }
    }
    updatePreview();
}

void ImagePrintDialog::updatePreview()
{
    const bool custom = m_photo->currentIndex() == m_photo->count() - 1;
    m_customSize->setVisible(custom);
    if (!m_paper->count())
        return showError(tr("This printer is unavailable. Choose another printer."));
    if (m_printableSize.isEmpty())
        return showError(tr("This paper size or orientation is unavailable."));

    QSizeF photo = m_printableSize;
    if (custom)
        photo = QSizeF(m_width->value(), m_height->value());
    else if (m_photo->currentIndex() > 0)
        photo = m_photo->currentData().toSizeF();
    // Allow for rounding when converting driver units to tenths of a millimeter.
    if (photo.width() > m_printableSize.width() + 0.05 || photo.height() > m_printableSize.height() + 0.05)
        return showError(tr("The photo exceeds the printable area (%1). Choose a smaller photo or larger paper.")
                             .arg(dimensions(m_printableSize)));

    photo = photo.boundedTo(m_printableSize);
    m_printSize = m_fill->isChecked() ? photo : QSizeF(m_image.size()).scaled(photo, Qt::KeepAspectRatio);
    m_preview.updatePreview();
    if (!m_preview.pageCount())
        return showError(tr("Could not generate a print preview."));
    m_dimensions->setText(tr("Printed size") + QStringLiteral("  ") + dimensions(m_printSize));
    m_message->hide();
    m_preview.show();
    m_submit->setEnabled(true);
}

void ImagePrintDialog::showError(const QString &message)
{
    m_submit->setEnabled(false);
    m_preview.hide();
    m_dimensions->clear();
    m_message->setText(message);
    m_message->show();
}

void ImagePrintDialog::drawPhoto(QPainter &painter, const QImage &image) const
{
    // The printer's origin already includes the hardware margins. Work in printable coordinates.
    const QRectF page = painter.viewport();
    QRectF target(0, 0, page.width() * m_printSize.width() / m_printableSize.width(),
                  page.height() * m_printSize.height() / m_printableSize.height());
    target.moveCenter(page.center());
    const QSizeF original = m_image.size();
    const auto crop = m_fill->isChecked() ? m_printSize.scaled(original, Qt::KeepAspectRatio) : original;
    QRectF source(0, 0, image.width() * crop.width() / original.width(), image.height() * crop.height() / original.height());
    source.moveCenter(QRectF(image.rect()).center());
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(target, image, source);
}

void ImagePrintDialog::accept()
{
    if (!m_submit->isEnabled())
        return;
    if (m_printer.outputFormat() == QPrinter::PdfFormat) {
        const QFileInfo original(m_path);
        QFileDialog save(this, tr("Save as PDF"), original.absolutePath(), tr("PDF files (*.pdf)"));
        save.setAcceptMode(QFileDialog::AcceptSave);
        save.setDefaultSuffix("pdf");
        save.selectFile(original.completeBaseName() + ".pdf");
        if (save.exec() != QDialog::Accepted || !isVisible())
            return;
        const auto path = save.selectedFiles().value(0);
        if (path.isEmpty())
            return;
        m_printer.setOutputFileName(path);
    }
    QDialog::accept();
}

QString ImagePrintDialog::outputFileName() const
{
    return m_printer.outputFileName();
}

QString ImagePrintDialog::print()
{
    const auto name = m_destinations->currentData().toString();
    if (result() != QDialog::Accepted || !m_printer.isValid() || !m_submit->isEnabled())
        return tr("Could not start printing.");
    if (name.isEmpty() && (m_printer.outputFormat() != QPrinter::PdfFormat || outputFileName().isEmpty()))
        return tr("Could not start printing.");
    if (!name.isEmpty() && (m_printer.outputFormat() != QPrinter::NativeFormat || m_printer.printerName() != name ||
                            QPrinterInfo::printerInfo(name).isNull()))
        return tr("This printer is unavailable. Choose another printer.");
    m_printer.setDocName(QFileInfo(m_path).fileName());
    const auto copies = name.isEmpty() ? 1 : m_copies->value();
    const bool driverCopies = m_printer.supportsMultipleCopies();
    m_printer.setCopyCount(driverCopies ? copies : 1);
    QPainter painter;
    if (!painter.begin(&m_printer))
        return tr("Could not start printing.");
    const int pages = driverCopies ? 1 : copies;
    for (int page = 0; page < pages; ++page) {
        if (page && !m_printer.newPage()) {
            m_printer.abort();
            return tr("Could not finish printing.");
        }
        drawPhoto(painter, m_image);
    }
    if (!painter.end() || m_printer.printerState() == QPrinter::Error)
        return tr("Could not finish printing.");
    return {};
}
