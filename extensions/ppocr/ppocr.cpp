#include <alcor/plugin.h>

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QTimer>
#include <QTranslator>
#include <algorithm>

#include "recognizer.h"

namespace {

struct ModelList {
    explicit ModelList(const Alcor::PluginContext& context) {
        const QDir models(context.resourcePath("models"));
        for(const auto& name : models.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            const QDir dir(models.filePath(name));
            if(!QFileInfo(dir, "model.bin").isFile() || !QFileInfo(dir, "model.param").isFile()) continue;
            if(name.endsWith("_det")) detectors.append(name);
            if(name.endsWith("_rec") && QFileInfo(dir, "ppocr_keys.txt").isFile()) recognizers.append(name);
        }
    }

    Ocr::Options defaults() const {
        for(const auto& detector : detectors) {
            const auto paired = detector.chopped(4) + "_rec";
            if(recognizers.contains(paired)) return {detector, paired};
        }
        return {detectors.value(0), recognizers.value(0)};
    }

    Ocr::Options read(const Alcor::PluginContext& context) const {
        auto options = defaults();
        options.detector = context.setting("detector", options.detector).toString();
        options.recognizer = context.setting("recognizer", options.recognizer).toString();
        options.maxSide = std::clamp(context.setting("maxSide", options.maxSide).toInt(), 128, 8192);
        options.threshold = std::clamp(context.setting("threshold", options.threshold).toDouble(), 0., 1.);
        return options;
    }

    bool valid(const Ocr::Options& options) const {
        return detectors.contains(options.detector) && recognizers.contains(options.recognizer);
    }

    QStringList detectors;
    QStringList recognizers;
};

}  // namespace

class OcrPlugin final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

   public:
    OcrPlugin() {
        qRegisterMetaType<Ocr::TextLayout>();
        m_delay.setSingleShot(true);
        m_delay.setInterval(300);
        connect(&m_delay, &QTimer::timeout, this, [this] {
            if(current(m_tag)) m_host->requestImage(m_tag);
        });
        connect(
            &m_worker, &Ocr::Recognizer::recognized, this,
            [this](quint64 tag, Ocr::TextLayout layout, const QString& error) {
                if(!current(tag)) return;
                if(!error.isEmpty()) {
                    m_host->notify(text(QT_TR_NOOP("OCR failed. %1")).arg(error));
                    return;
                }
                m_layout = std::move(layout);
                m_host->invalidate();
            },
            Qt::QueuedConnection);
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, &m_worker, &Ocr::Recognizer::shutdown);
    }

    void activate(Alcor::Host& host) override {
        m_host = &host;
        loadLanguage(host);
        const ModelList models(host);
        m_options = models.read(host);
        m_configured = models.valid(m_options);
    }

    void deactivate() override {
        clear(true);
        m_host = nullptr;
    }

    void onEvent(Alcor::Event event, const Alcor::Media& media) override {
        if(event == Alcor::Event::Changed)
            clear(false);
        else if(event == Alcor::Event::Ready && media.isStillImage())
            schedule(media.serial);
    }

    void imageReady(quint64 tag, const QImage& image, const QString& error) override {
        if(!current(tag)) return;
        if(!error.isEmpty() || image.isNull()) {
            m_host->notify(text(QT_TR_NOOP("OCR failed. %1")).arg(error));
            return;
        }
        m_worker.submit({tag, image, m_host->media().pixelSize, m_host->pluginDirectory(), m_options});
    }

    Alcor::SettingsSchema settings(const Alcor::PluginContext& context) override {
        loadLanguage(context);
        const ModelList models(context);
        Alcor::SettingsSchema schema;
        Alcor::Setting group;
        group.type = Alcor::Setting::Type::Group;
        group.label = text(QT_TR_NOOP("Models"));
        schema.append(group);

        Alcor::Setting detector;
        detector.type = Alcor::Setting::Type::Choice;
        detector.key = "detector";
        detector.label = text(QT_TR_NOOP("Detection model"));
        detector.defaultValue = models.defaults().detector;
        for(const auto& name : models.detectors)
            detector.options.append({name, name});
        schema.append(detector);

        Alcor::Setting recognizer;
        recognizer.type = Alcor::Setting::Type::Choice;
        recognizer.key = "recognizer";
        recognizer.label = text(QT_TR_NOOP("Recognition model"));
        recognizer.defaultValue = models.defaults().recognizer;
        for(const auto& name : models.recognizers)
            recognizer.options.append({name, name});
        schema.append(recognizer);

        Alcor::Setting detection;
        detection.type = Alcor::Setting::Type::Group;
        detection.label = text(QT_TR_NOOP("Detection"));
        schema.append(detection);

        Alcor::Setting maxSide;
        maxSide.type = Alcor::Setting::Type::Integer;
        maxSide.key = "maxSide";
        maxSide.label = text(QT_TR_NOOP("Maximum detection side"));
        maxSide.description = text(QT_TR_NOOP("Larger values can detect smaller text and use more processing time."));
        maxSide.defaultValue = 768;
        maxSide.minimum = 128;
        maxSide.maximum = 8192;
        maxSide.step = 128;
        maxSide.suffix = " px";
        maxSide.slider = true;
        schema.append(maxSide);

        Alcor::Setting threshold;
        threshold.type = Alcor::Setting::Type::Number;
        threshold.key = "threshold";
        threshold.label = text(QT_TR_NOOP("Detection threshold"));
        threshold.description = text(QT_TR_NOOP("Higher values require stronger confidence for detected text."));
        threshold.defaultValue = 0.80;
        threshold.minimum = 0.0;
        threshold.maximum = 1.0;
        threshold.step = 0.05;
        threshold.decimals = 2;
        threshold.slider = true;
        schema.append(threshold);
        return schema;
    }

    QString validateSettings(const Alcor::PluginContext& context, const Alcor::SettingsValues& values) const override {
        const ModelList models(context);
        auto options = models.read(context);
        options.detector = values.value("detector").toString();
        options.recognizer = values.value("recognizer").toString();
        options.maxSide = values.value("maxSide").toInt();
        options.threshold = values.value("threshold").toDouble();
        if(!ModelList(context).valid(options)) return modelError();
        if(options.maxSide < 128 || options.maxSide > 8192 || options.threshold < 0.0 || options.threshold > 1.0)
            return text(QT_TR_NOOP("OCR settings are outside the supported range."));
        return {};
    }

    void settingsChanged(Alcor::PluginContext&, const Alcor::SettingsValues& values) override {
        auto options = m_options;
        options.detector = values.value("detector").toString();
        options.recognizer = values.value("recognizer").toString();
        options.maxSide = values.value("maxSide").toInt();
        options.threshold = values.value("threshold").toDouble();
        if(m_host && (!m_configured || m_options != options)) {
            m_options = options;
            m_configured = true;
            const auto media = m_host->media();
            if(media.isStillImage()) schedule(media.serial);
        }
    }

    void paint(QPainter& painter, const Alcor::Media&) override {
        m_layout.paint(painter);
    }

    std::optional<Qt::CursorShape> cursor(QPointF point) const override {
        if(m_layout.hit(point)) return Qt::IBeamCursor;
        return {};
    }

    Qt::CursorShape dragCursor() const override {
        return Qt::IBeamCursor;
    }

    bool press(QPointF point) override {
        const bool redraw = m_layout.hasSelection();
        m_dragging = m_layout.press(point);
        if(redraw) m_host->invalidate();
        return m_dragging;
    }

    void drag(QPointF point) override {
        if(m_dragging && m_layout.drag(point)) m_host->invalidate();
    }

    void release(bool cancelled) override {
        if(cancelled && m_dragging) {
            m_layout.clearSelection();
            m_host->invalidate();
        }
        m_dragging = false;
    }

    bool doubleClick(QPointF point) override {
        if(!m_layout.selectLine(point)) return false;
        m_host->invalidate();
        return true;
    }

    bool standardAction(Alcor::StandardAction action) override {
        switch(action) {
            case Alcor::StandardAction::Copy:
                return copy(m_layout.selectedText());
            case Alcor::StandardAction::SelectAll:
                if(m_layout.empty()) return false;
                m_layout.selectAll();
                break;
            case Alcor::StandardAction::Escape:
                if(!m_layout.hasSelection() && !m_dragging) return false;
                m_layout.clearSelection();
                break;
        }
        m_dragging = false;
        m_host->invalidate();
        return true;
    }

    QList<Alcor::MenuItem> contextMenu(std::optional<QPointF> point) const override {
        if(!m_layout.hasSelection() || (point && !m_layout.selectedAt(*point))) return {};
        return {{"org.alcorviewer.ppocr.copy", text(QT_TR_NOOP("Copy Selected Text"))},
                {"org.alcorviewer.ppocr.copyAll", text(QT_TR_NOOP("Copy All Text"))}};
    }

    void execute(const QString& id, bool) override {
        if(id == "org.alcorviewer.ppocr.copy")
            copy(m_layout.selectedText());
        else if(id == "org.alcorviewer.ppocr.copyAll")
            copy(m_layout.allText());
    }

   private:
    void loadLanguage(const Alcor::PluginContext& context) {
        (void)m_translator.load(":/org.alcorviewer.ppocr/i18n/ppocr_" + context.uiLanguage() + ".qm");
    }

    QString text(const char* source) const {
        const auto localized = m_translator.translate("OcrPlugin", source);
        return localized.isEmpty() ? QString::fromUtf8(source) : localized;
    }

    QString modelError() const {
        return text(QT_TR_NOOP("OCR models are missing. Check the models folder and select both models in OCR settings."));
    }

    bool copy(const QString& value) {
        if(value.isEmpty()) return false;
        QGuiApplication::clipboard()->setText(value);
        m_host->notify(text(QT_TR_NOOP("Text copied to the clipboard")));
        return true;
    }

    bool current(quint64 tag) const {
        if(!m_host || m_tag != tag) return false;
        const auto media = m_host->media();
        return media.isStillImage() && media.serial == m_serial;
    }

    void clear(bool releaseModels) {
        ++m_tag;
        m_delay.stop();
        m_dragging = false;
        m_layout = {};
        m_worker.cancel(releaseModels);
    }

    void schedule(quint64 serial) {
        clear(false);
        m_serial = serial;
        m_host->invalidate();
        if(m_configured)
            m_delay.start();
        else
            m_host->notify(modelError());
    }

    Alcor::Host* m_host = nullptr;
    QTranslator m_translator;
    QTimer m_delay;
    Ocr::Options m_options;
    Ocr::Recognizer m_worker;
    Ocr::TextLayout m_layout;
    quint64 m_serial = 0;
    quint64 m_tag = 0;
    bool m_configured = false;
    bool m_dragging = false;
};

#include "ppocr.moc"
