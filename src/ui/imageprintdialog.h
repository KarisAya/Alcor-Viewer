#pragma once

#include <alcor/dialog.h>
#include <QImage>
#include <QPrinter>
#include <QWidget>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPainter;
class QRadioButton;
class QSpinBox;

class ImagePrintWidget final : public QWidget {
    Q_OBJECT
public:
    static Alcor::DialogOptions dialogOptions(const QString &path);
    ImagePrintWidget(const QImage &image, const QString &path, const Alcor::Dialog &dialog);
    QString outputFileName() const { return m_printer.outputFileName(); }
    QString print();

private:
    class Preview;
    void setupControls();
    void selectPrinter();
    void updatePaper();
    void updatePreview();
    void showError(const QString &message);
    void drawPhoto(QPainter &painter, const QRectF &area, const QImage &image) const;
    void submit();

    const QImage m_image;
    const QString m_path;
    QDialog *m_window;
    QPushButton *m_submit;
    QPrinter m_printer{QPrinter::HighResolution};
    Preview *m_preview = nullptr;
    QComboBox *m_destinations = nullptr;
    QComboBox *m_paper = nullptr;
    QComboBox *m_orientation = nullptr;
    QComboBox *m_photo = nullptr;
    QSpinBox *m_copies = nullptr;
    QWidget *m_customSize = nullptr;
    QDoubleSpinBox *m_width = nullptr;
    QDoubleSpinBox *m_height = nullptr;
    QRadioButton *m_fill = nullptr;
    QLabel *m_message = nullptr;
    QLabel *m_dimensions = nullptr;
    QRectF m_paperRect;
    QRectF m_printableRect;
    QSizeF m_printSize;
};
