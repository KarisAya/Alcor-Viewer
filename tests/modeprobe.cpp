#include <alcor/plugin.h>
#include <QCoreApplication>
#include <QVariant>

class ModeProbe final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "modeprobe.json")
    Q_INTERFACES(Alcor::Plugin)
public:
    void activate(Alcor::Host &host, Alcor::PluginRegistry &registry) override
    {
        using Mode = Alcor::MediaMode;
        registry.modes = {Mode::StillImage, Mode::Animation, Mode::Video};
        auto capture = [&host] { host.requestImage(); };
        registry.addToToolbar(registry.command("still", "Still", capture, {}, {Mode::StillImage}));
        registry.addToToolbar(registry.command("motion", "Motion", capture, {}, {Mode::Animation}));
        m_video = registry.command("video", "Video", capture, {}, {Mode::Video});
        registry.addToToolbar(m_video);
        const auto moving = registry.command("moving", "Moving", capture, {}, {Mode::Animation, Mode::Video});
        registry.contextMenu = {moving, registry.command("all", "All", capture),
                                Alcor::MenuItem::submenu("tools", "Tools", {m_video})};
    }
    void deactivate() override {}
    QList<Alcor::MenuItem> overrideContextMenu(std::optional<QPointF> point) const override
    {
        if (point && point->x() < 10)
            return {m_video};
        return {};
    }
    void imageReady(quint64, const QImage &image, const QString &) override
    {
        QCoreApplication::instance()->setProperty("probeFrame", image);
    }
private:
    Alcor::CommandId m_video;
};

#include "modeprobe.moc"
