#include <alcor/plugin.h>
#include <QFile>

class ImageSize final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

public:
    void activate(Alcor::Host &host) override { m_host = &host; }
    void deactivate() override { m_host = nullptr; }

    void execute(const QString &, bool) override
    {
        const auto size = m_host->media().pixelSize;
        QFile file(m_host->resourcePath("formats/" + m_host->uiLanguage() + ".txt"));
        if (!file.exists())
            file.setFileName(m_host->resourcePath("size.txt"));
        if (!file.open(QIODevice::ReadOnly)) {
            m_host->notify(file.errorString());
            return;
        }
        const auto format = QString::fromUtf8(file.readAll()).trimmed();
        m_host->notify(format.arg(size.width()).arg(size.height()));
    }

private:
    Alcor::Host *m_host = nullptr;
};

#include "imagesize.moc"
