#include <alcor/plugin.h>
#include <QCoreApplication>
#include <QVariant>

// A separate, still-only extension models an OCR plugin that subscribes to Ready.
class StillProbe final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "stillprobe.json")
    Q_INTERFACES(Alcor::Plugin)
public:
    void activate(Alcor::Host &) override {}
    void deactivate() override {}
    void execute(const QString &, bool) override { record("started"); }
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
