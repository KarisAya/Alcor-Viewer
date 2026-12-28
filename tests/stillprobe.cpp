#include <alcor/plugin.h>
#include <QCoreApplication>
#include <QVariant>

// A separate, still-only extension models an OCR plugin that subscribes to Ready.
class StillProbe final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "stillprobe.json")
    Q_INTERFACES(Alcor::Plugin)
public:
    void activate(Alcor::Host &, Alcor::PluginRegistry &registry) override
    {
        registry.modes = {Alcor::MediaMode::StillImage};
        registry.addToToolbar(registry.command("start", "Static only", [this] { record("started"); }));
    }
    void deactivate() override {}
    void onEvent(Alcor::Event event, const Alcor::Media &media) override
    {
        if (event == Alcor::Event::Changed)
            record("cleared");
        else if (!media.isStillImage())
            record("unexpected event");
        else if (event == Alcor::Event::Ready)
            record("ready");
    }
private:
    void record(const char *value) { QCoreApplication::instance()->setProperty("stillProbe", QString::fromLatin1(value)); }
};

#include "stillprobe.moc"
