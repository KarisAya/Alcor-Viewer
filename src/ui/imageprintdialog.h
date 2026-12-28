#pragma once

#include <alcor/dialog.h>

#include <QImage>
#include <QPrinter>
#include <QWidget>
#include <memory>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPainter;
class QRadioButton;
class QSpinBox;

class ImagePrintJob final {
   public:
    explicit ImagePrintJob(const QImage& image) : m_image(image) {}
    QString outputFileName() const {
        return m_printer.outputFileName();
    }
    QString print();

   private:
    friend class ImagePrintWidget;
    void drawPhoto(QPainter& painter, const QRectF& area, const QImage& image) const;

    QPrinter m_printer{QPrinter::HighResolution};
    const QImage m_image;
    QRectF m_printableRect;
    QSizeF m_printSize;
    bool m_cropToFill = false;
    QString m_printerName;
    QString m_documentName;
    int m_copyCount = 1;
};

class ImagePrintWidget final : public QWidget {
    Q_OBJECT
   public:
    ImagePrintWidget(const QImage& image, const QString& path, const Alcor::Dialog& dialog);
    static Alcor::DialogOptions dialogOptions(const QString& path);
    std::unique_ptr<ImagePrintJob> takeJob();

   private:
    class Preview;
    void setupControls();
    void selectPrinter();
    void updatePaper();
    void updatePreview();
    void showError(const QString& message);
    void submit();

    const QString m_path;
    std::unique_ptr<ImagePrintJob> m_job;
    QDialog* m_window;
    QPushButton* m_submit;
    Preview* m_preview = nullptr;
    QComboBox* m_destinations = nullptr;
    QComboBox* m_paper = nullptr;
    QComboBox* m_orientation = nullptr;
    QComboBox* m_photo = nullptr;
    QSpinBox* m_copies = nullptr;
    QWidget* m_customSize = nullptr;
    QDoubleSpinBox* m_width = nullptr;
    QDoubleSpinBox* m_height = nullptr;
    QRadioButton* m_fill = nullptr;
    QLabel* m_message = nullptr;
    QLabel* m_dimensions = nullptr;
    QRectF m_paperRect;
};
