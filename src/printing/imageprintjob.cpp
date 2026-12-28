#include "imageprintjob.h"

#include <QPainter>
#include <QPrinterInfo>

void ImagePrintLayout::drawPhoto(QPainter& painter, const QRectF& area, const QImage& image) const {
    if(photoSize.isEmpty() || printable.isEmpty() || image.isNull()) return;
    // The screen uses paper coordinates. The printer viewport already excludes hardware margins.
    QRectF target(0,
                  0,
                  area.width() * photoSize.width() / printable.width(),
                  area.height() * photoSize.height() / printable.height());
    target.moveCenter(area.center());
    QRectF source(0, 0, image.width() * sourceFraction.width(), image.height() * sourceFraction.height());
    source.moveCenter(QRectF(image.rect()).center());
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(target, image, source);
}

ImagePrintJob::ImagePrintJob(const QImage& image, const QString& documentName) : m_image(image), m_documentName(documentName) {}

ImagePrintJob::PaperSizes ImagePrintJob::selectPrinter(const QString& name) {
    m_printerName = name;
    m_layout = {};
    if(isPdfExport()) {
        m_printer.setOutputFormat(QPrinter::PdfFormat);
        return {{QPageSize::A4,
                 QPageSize::A3,
                 QPageSize::A5,
                 QPageSize::A6,
                 QPageSize::Letter,
                 QPageSize::Legal,
                 QPageSize(QSizeF(3.5, 5), QPageSize::Inch),
                 QPageSize(QSizeF(100, 150), QPageSize::Millimeter),
                 QPageSize(QSizeF(4, 6), QPageSize::Inch),
                 QPageSize(QSizeF(5, 7), QPageSize::Inch),
                 QPageSize::Imperial8x10},
                QPageSize::A4};
    }

    const auto info = QPrinterInfo::printerInfo(name);
    if(info.isNull()) return {};
    m_printer.setOutputFormat(QPrinter::NativeFormat);
    m_printer.setPrinterName(name);
    if(m_printer.outputFormat() != QPrinter::NativeFormat || m_printer.printerName() != name) return {};

    PaperSizes paper{info.supportedPageSizes(), info.defaultPageSize()};
    if(!paper.preferred.isValid()) paper.preferred = m_printer.pageLayout().pageSize();
    if(paper.sizes.isEmpty() && paper.preferred.isValid()) paper.sizes.append(paper.preferred);
    return paper;
}

void ImagePrintJob::setPage(const QPageSize& size, QPageLayout::Orientation orientation) {
    m_layout = {};
    if(!size.isValid() || !m_printer.isValid()) return;
    // Drivers calculate hardware margins for the current orientation when setting the paper.
    m_printer.setFullPage(isPdfExport());
    m_printer.setPageOrientation(orientation);
    m_printer.setPageSize(size);
    auto page = m_printer.pageLayout();
    if(!page.pageSize().isEquivalentTo(size) || page.orientation() != orientation) return;
    if(!m_printer.fullPage() && page.margins() != page.minimumMargins()) {
        m_printer.setPageMargins(page.minimumMargins(), page.units());
        page = m_printer.pageLayout();
    }
    m_layout.paper = page.fullRect(QPageLayout::Millimeter);
    m_layout.printable = page.paintRect(QPageLayout::Millimeter);
}

const ImagePrintLayout& ImagePrintJob::layoutPhoto(QSizeF size, bool cropToFill) {
    m_layout.photoSize = {};
    m_layout.sourceFraction = {};
    const auto available = m_layout.printable.size();
    if(m_image.isNull() || m_layout.paper.isEmpty() || available.isEmpty()) return m_layout;
    if(size.isEmpty()) size = available;
    // Allow for rounding when converting driver units to tenths of a millimetre.
    if(size.width() > available.width() + 0.05 || size.height() > available.height() + 0.05) return m_layout;

    size = size.boundedTo(available);
    const QSizeF original = m_image.size();
    m_layout.photoSize = cropToFill ? size : original.scaled(size, Qt::KeepAspectRatio);
    const auto crop = cropToFill ? size.scaled(original, Qt::KeepAspectRatio) : original;
    m_layout.sourceFraction = {crop.width() / original.width(), crop.height() / original.height()};
    return m_layout;
}

QString ImagePrintJob::print() {
    const auto startError = tr("Could not start printing.");
    if(m_image.isNull() || !m_printer.isValid() || m_layout.photoSize.isEmpty()) return startError;
    if(isPdfExport()) {
        if(m_printer.outputFormat() != QPrinter::PdfFormat || outputFileName().isEmpty()) return startError;
    } else if(m_printer.outputFormat() != QPrinter::NativeFormat || m_printer.printerName() != m_printerName ||
              QPrinterInfo::printerInfo(m_printerName).isNull()) {
        return tr("This printer is unavailable. Choose another printer.");
    }
    m_printer.setDocName(m_documentName);
    const bool driverCopies = m_printer.supportsMultipleCopies();
    m_printer.setCopyCount(driverCopies ? m_copyCount : 1);
    QPainter painter;
    if(!painter.begin(&m_printer)) return startError;
    const int pages = driverCopies ? 1 : m_copyCount;
    for(int page = 0; page < pages; ++page) {
        if(page && !m_printer.newPage()) {
            m_printer.abort();
            return tr("Could not finish printing.");
        }
        m_layout.drawPhoto(painter, painter.viewport(), m_image);
    }
    if(!painter.end() || m_printer.printerState() == QPrinter::Error) return tr("Could not finish printing.");
    return {};
}
