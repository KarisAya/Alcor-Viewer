#include <alcor/plugin.h>
#include <QClipboard>
#include <QGuiApplication>

class Screenshot final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

public:
    void activate(Alcor::Host &host) override { m_host = &host; }
    void deactivate() override { m_host = nullptr; }
    void execute(const QString &, bool) override { m_host->requestImage(); }

    void imageReady(quint64, const QImage &image, const QString &error) override
    {
        if (image.isNull() || !error.isEmpty()) {
            m_host->notify(tr("截图失败。%1").arg(error));
            return;
        }
        QGuiApplication::clipboard()->setImage(image);
        m_host->notify(tr("截图已复制到剪贴板"));
    }

private:
    Alcor::Host *m_host = nullptr;
};

#include "screenshot.moc"
