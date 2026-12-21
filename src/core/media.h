#pragma once

#include <alcor/plugin.h>
#include <QObject>
#include <QStringList>
#include <QThreadPool>
#include <memory>
#include <atomic>

namespace MediaFiles {
// Directory scan only. Single and multi-frame images share file extensions.
Alcor::Kind kind(const QString &path);
QString dialogFilter();
bool less(const QString &a, const QString &b);
}

// The list is always a single directory. Navigating its contents does not trigger
// a new scan. A separate scan generation protects explicit opens, including reloads.
class DirectoryIndex final : public QObject {
    Q_OBJECT
public:
    explicit DirectoryIndex(QObject *parent = nullptr);
    ~DirectoryIndex() override;
    void scan(const QString &path);
    QString step(int delta);
    void removed(const QString &path);
    QStringList neighbours() const;
    bool canStep(int delta) const;
    int position() const { return m_position; }
    int count() const { return m_paths.size(); }
    bool busy() const { return m_pending; }
    QString error() const { return m_error; }

signals:
    void changed();
    void afterRemoval(const QString &path);

private:
    void selectNeighbour(const QString &path);
    QStringList m_paths;
    QString m_error;
    QString m_removed;
    int m_position = -1;
    int m_lastStep = 0;
    int m_streak = 0;
    bool m_pending = false;
    QThreadPool m_pool;
    std::shared_ptr<std::atomic_bool> m_cancel;
};
