#include <alcor/lineicon.h>
#include <alcor/plugin.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QTranslator>

class Videoframe final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

public:
    void activate(Alcor::Host& host, Alcor::PluginRegistry& registry) override {
        m_host = &host;
        const auto catalog = ":/org.alcorviewer.videoframe/i18n/videoframe_" + host.uiLanguage() + ".qm";
        (void)m_translator.load(catalog);
        registry.modes = {Alcor::MediaMode::Video};
        registry.contextMenu = {registry.command(
            "copy", text(QT_TR_NOOP("Copy Current Frame")), [this] { m_host->requestImage(); }, Alcor::lineIcon([](QPainter& p) {
                p.drawPolyline(QPolygonF{
                    {2, 8},
                    {3.5, 6.5},
                    {7, 6.5},
                    {9, 3.5},
                    {15, 3.5},
                    {17, 6.5},
                    {20.5, 6.5},
                    {22, 8},
                    {22, 19},
                    {20.5, 20.5},
                    {3.5, 20.5},
                    {2, 19},
                    {2, 8},
                });
                p.drawEllipse(QPointF(12, 13), 4.2, 4.2);
            }))};
    }
    void deactivate() override {
        m_host = nullptr;
    }

    void imageReady(quint64, const QImage& image, const QString& error) override {
        if(image.isNull() || !error.isEmpty()) {
            m_host->notify(error.isEmpty() ? text(QT_TR_NOOP("Could not copy the current video frame."))
                                           : text(QT_TR_NOOP("Could not copy the current video frame. %1")).arg(error));
            return;
        }
        QGuiApplication::clipboard()->setImage(image);
        m_host->notify(text(QT_TR_NOOP("Video frame copied to the clipboard")));
    }

private:
    // Keep these translations local to the plugin, including during activation and deactivation.
    QString text(const char* source) const {
        const auto translated = m_translator.translate(staticMetaObject.className(), source);
        return translated.isEmpty() ? QString::fromUtf8(source) : translated;
    }

    QTranslator m_translator;
    Alcor::Host* m_host = nullptr;
};

#include "videoframe.moc"
