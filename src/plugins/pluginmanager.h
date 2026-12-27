#pragma once

#include "manifest.h"
#include <alcor/plugin.h>
#include <QAction>
#include <QHash>
#include <QPointer>
#include <functional>
#include <memory>
#include <vector>

class QMenu;
class QWidget;

class PluginManager final : public QObject {
    Q_OBJECT
public:
    using ImageReply = std::function<void(const QImage &, const QString &)>;
    using ImageProvider = std::function<void(ImageReply)>;
    explicit PluginManager(QString uiLanguage = QStringLiteral("en"), QObject *parent = nullptr);
    ~PluginManager() override;
    void setFormParent(QWidget *parent);
    void discover(const QStringList &directories, bool remember = true);
    void setImageProvider(ImageProvider provider) { m_provider = std::move(provider); }
    QList<QAction *> switches() const;
    bool configurable(const QAction *toggle) const;
    void configure(QAction *toggle, QWidget *parent);
    QList<QAction *> commands(Plugins::Location location) const;
    QList<QAction *> contextCommands(QMenu &parent) const;
    QList<QAction *> contextMenu(std::optional<QPointF> point, QMenu &parent);
    bool standardAction(Alcor::StandardAction action);
    QStringList problems() const { return m_errors; }
    void update(Alcor::Event event, const Alcor::Media &media);
    void paint(QPainter &painter);
    std::optional<Qt::CursorShape> cursor(QPointF point) const;
    bool press(QPointF point);
    bool doubleClick(QPointF point);
    Qt::CursorShape dragCursor() const;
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
    bool load(Extension &extension);
    void enable(Extension &extension, bool enabled, bool persist);
    void run(Extension &extension, qsizetype index);
    quint64 openForm(Extension &extension, const Alcor::FormRequest &request,
                     Alcor::FormValidator validate, Alcor::FormCompletion complete);
    void finishForm(Extension &extension, quint64 id, std::optional<Alcor::SettingsValues> values);
    void cancelForm(Extension &extension, quint64 id, bool notifyPlugin = true);
    void cancelForms(Extension &extension, bool mediaBoundOnly);
    void refresh();
    const QString m_uiLanguage;
    Alcor::Media m_media;
    std::vector<std::unique_ptr<Extension>> m_extensions;
    Extension *m_capture = nullptr;
    QStringList m_errors;
    ImageProvider m_provider;
    QPointer<QWidget> m_formParent;
    quint64 m_nextFormId = 0;
    bool m_remember = false;
};
