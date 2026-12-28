#pragma once

#include <QDialog>
#include <QImage>
#include <QPrintPreviewWidget>
#include <QPrinter>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPainter;
class QPushButton;
class QRadioButton;
class QSpinBox;

class ImagePrintDialog final : public QDialog {
    Q_OBJECT
public:
    ImagePrintDialog(const QImage &image, const QString &path, QWidget *parent);
    QString outputFileName() const;
    QString print();

private:
    void setupControls();
    void selectPrinter();
    void updatePaper();
    void updatePreview();
    void showError(const QString &message);
    void drawPhoto(QPainter &painter, const QImage &image) const;
    void accept() override;

    const QImage m_image;
    const QString m_path;
    QPrinter m_printer{QPrinter::HighResolution};
    QPrintPreviewWidget m_preview{&m_printer, this};
    QComboBox *m_destinations = nullptr;
    QComboBox *m_paper = nullptr;
    QComboBox *m_orientation = nullptr;
    QComboBox *m_photo = nullptr;
    QSpinBox *m_copies = nullptr;
    QWidget *m_customSize = nullptr;
    QDoubleSpinBox *m_width = nullptr;
    QDoubleSpinBox *m_height = nullptr;
    QRadioButton *m_fill = nullptr;
    QPushButton *m_submit = nullptr;
    QLabel *m_message = nullptr;
    QLabel *m_dimensions = nullptr;
    QSizeF m_printableSize;
    QSizeF m_printSize;
};
