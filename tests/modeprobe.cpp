#include <alcor/plugin.h>
#include <QCoreApplication>
#include <QVariant>

class ModeProbe final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "modeprobe.json")
    Q_INTERFACES(Alcor::Plugin)
public:
    void activate(Alcor::Host &host) override { m_host = &host; }
    void deactivate() override { m_host = nullptr; }
    void execute(const QString &, bool) override { m_host->requestImage(); }
    void imageReady(quint64, const QImage &image, const QString &) override
    {
        QCoreApplication::instance()->setProperty("probeFrame", image);
    }
private:
    Alcor::Host *m_host = nullptr;
};

#include "modeprobe.moc"
