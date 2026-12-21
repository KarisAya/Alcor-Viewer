#pragma once

#include "manifest.h"
#include <alcor/plugin.h>
#include <QAction>
#include <functional>
#include <memory>
#include <vector>

class PluginManager final : public QObject {
    Q_OBJECT
public:
    using ImageReply = std::function<void(const QImage &, const QString &)>;
    using ImageProvider = std::function<void(ImageReply)>;
    explicit PluginManager(QString uiLanguage = QStringLiteral("en"), QObject *parent = nullptr);
    ~PluginManager() override;
    void discover(const QStringList &directories, bool remember = true);
    void setImageProvider(ImageProvider provider) { m_provider = std::move(provider); }
    QList<QAction *> switches() const;
    QList<QAction *> commands(Plugins::Location location) const;
    QStringList problems() const { return m_errors; }
    void update(Alcor::Event event, const Alcor::Media &media);
    void paint(QPainter &painter);
    std::optional<Qt::CursorShape> cursor(QPointF point) const;
    bool press(QPointF point);
    bool captured() const { return m_capture != nullptr; }
    void drag(QPointF point);
    void release(bool cancelled);
    void shutdown();

signals:
    void message(const QString &text);
    void repaintRequested(QRectF rect);
    void captureReleased();

private:
    struct Extension;
    void enable(Extension &extension, bool enabled);
    void run(Extension &extension, qsizetype index);
    void refresh();
    const QString m_uiLanguage;
    Alcor::Media m_media;
    std::vector<std::unique_ptr<Extension>> m_extensions;
    Extension *m_capture = nullptr;
    QStringList m_errors;
    ImageProvider m_provider;
    bool m_remember = false;
};
