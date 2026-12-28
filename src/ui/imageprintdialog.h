#pragma once

#include "imageprintjob.h"

#include <alcor/dialog.h>

#include <QFileInfo>
#include <QWidget>
#include <functional>
#include <memory>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QRadioButton;
class QSpinBox;

class ImagePrintWidget final : public QWidget {
    Q_OBJECT
   public:
    using PrintHandler = std::function<void(ImagePrintJob&)>;
    // The handler runs on the next event loop turn, with the job alive for the duration of the call.
    static void open(Alcor::DialogHost& host, QObject* context, QImage image, const QString& path, PrintHandler onPrint);

   private:
    class Preview;
    ImagePrintWidget(const QImage& image, const QFileInfo& source, const Alcor::Dialog& dialog);
    QWidget* createOptions(bool landscape);
    QWidget* createCustomSize(bool landscape);
    void selectPrinter();
    void updatePaper();
    void updatePreview();
    void submit();

    const QFileInfo m_source;
    std::unique_ptr<ImagePrintJob> m_job;
    QDialog* m_window;
    QPushButton* m_submit;
    QComboBox* m_destinations = nullptr;
    QComboBox* m_paper = nullptr;
    QComboBox* m_orientation = nullptr;
    QSpinBox* m_copies = nullptr;
    QComboBox* m_photo = nullptr;
    QWidget* m_customSize = nullptr;
    QDoubleSpinBox* m_width = nullptr;
    QDoubleSpinBox* m_height = nullptr;
    QRadioButton* m_fill = nullptr;
    Preview* m_preview = nullptr;
    QLabel* m_message = nullptr;
    QLabel* m_dimensions = nullptr;
};
