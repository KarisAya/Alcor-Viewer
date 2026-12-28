#pragma once

#include <QCoreApplication>
#include <QImage>
#include <QPageLayout>
#include <QPrinter>

class QPainter;

// Paper coordinates are in millimetres. The crop is relative to the full image
// so that the preview can use a smaller copy without changing the composition.
struct ImagePrintLayout {
    QRectF paper;
    QRectF printable;
    QSizeF photoSize;
    QSizeF sourceFraction;

    void drawPhoto(QPainter& painter, const QRectF& area, const QImage& image) const;
};

class ImagePrintJob final {
    Q_DECLARE_TR_FUNCTIONS(ImagePrintJob)
   public:
    struct PaperSizes {
        QList<QPageSize> sizes;
        QPageSize preferred;
    };

    ImagePrintJob(const QImage& image, const QString& documentName);
    PaperSizes selectPrinter(const QString& name);
    void setPage(const QPageSize& size, QPageLayout::Orientation orientation);
    const ImagePrintLayout& layoutPhoto(QSizeF size, bool cropToFill);

    // Only the built-in PDF destination has no name. System PDF printers stay native.
    bool isPdfExport() const {
        return m_printerName.isEmpty();
    }
    void setOutputFileName(const QString& path) {
        m_printer.setOutputFileName(path);
    }
    QString outputFileName() const {
        return m_printer.outputFileName();
    }
    void setCopyCount(int count) {
        m_copyCount = isPdfExport() ? 1 : count;
    }
    QString print();

   private:
    const QImage m_image;
    const QString m_documentName;
    QPrinter m_printer{QPrinter::HighResolution};
    QString m_printerName;
    int m_copyCount = 1;
    ImagePrintLayout m_layout;
};
