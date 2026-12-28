#include "directoryindex.h"
#include "mediafiles.h"

#include <QDir>
#include <QDirListing>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <algorithm>
#include <utility>

namespace {
struct Scan {
    QStringList paths;
    QString error;
};

bool samePath(const QString &a, const QString &b)
{
#ifdef Q_OS_WIN
    return a.compare(b, Qt::CaseInsensitive) == 0;
#else
    return a == b;
#endif
}
}

DirectoryIndex::DirectoryIndex(QObject *parent) : QObject(parent)
{
    m_pool.setMaxThreadCount(2);
}

DirectoryIndex::~DirectoryIndex()
{
    if (m_cancel)
        *m_cancel = true;
}

void DirectoryIndex::scan(const QString &path)
{
    if (m_cancel)
        *m_cancel = true;
    const auto cancel = std::make_shared<std::atomic_bool>(false);
    m_cancel = cancel;
    m_pending = true;
    m_paths.clear();
    m_position = -1;
    m_lastStep = m_streak = 0;
    m_error.clear();
    m_removed.clear();
    emit changed();
    auto watcher = new QFutureWatcher<Scan>(this);
    connect(watcher, &QFutureWatcher<Scan>::finished, this, [this, watcher, path, cancel] {
        watcher->deleteLater();
        if (*cancel)
            return;
        m_pending = false;
        auto result = watcher->result();
        m_error = result.error;
        m_paths = std::move(result.paths);
        if (!m_removed.isEmpty()) {
            selectNeighbour(std::exchange(m_removed, {}));
            return;
        }
        if (m_error.isEmpty()) {
            auto it = std::find_if(m_paths.cbegin(), m_paths.cend(), [&](const QString &p) { return samePath(p, path); });
            m_position = int(it - m_paths.cbegin());
        }
        emit changed();
    });
    watcher->setFuture(QtConcurrent::run(&m_pool, [path, cancel]() -> Scan {
        const QDir dir = QFileInfo(path).absoluteDir();
        if (!dir.exists() || !dir.isReadable())
            return {{}, tr("Could not browse this folder. Check your access permissions.")};
        Scan result;
        bool found = false;
        using Flag = QDirListing::IteratorFlag;
        for (const auto &entry : QDirListing(dir.path(), Flag::FilesOnly | Flag::IncludeHidden | Flag::ResolveSymlinks)) {
            if (*cancel)
                return {};
            const auto p = entry.filePath();
            if (samePath(p, path))
                found = true;
            else if (MediaFiles::candidate(p) == MediaFiles::Candidate::Unsupported)
                continue;
            result.paths.append(p);
        }
        // Keep a position for a file that vanished while being opened.
        if (!found)
            result.paths.append(path);
        std::sort(result.paths.begin(), result.paths.end(), MediaFiles::less);
        return result;
    }));
}

bool DirectoryIndex::canStep(int delta) const
{
    return !m_pending && m_position >= 0 && m_position + delta >= 0 && m_position + delta < m_paths.size();
}

QString DirectoryIndex::step(int delta)
{
    if (!canStep(delta))
        return {};
    m_position += delta;
    m_streak = m_lastStep == delta ? m_streak + 1 : 1;
    m_lastStep = delta;
    return m_paths.at(m_position);
}

QStringList DirectoryIndex::neighbours() const
{
    const int dir = m_lastStep ? m_lastStep : 1;
    QStringList result;
    for (int delta : {dir, m_streak >= 2 ? 2 * dir : -dir}) {
        if (canStep(delta) && MediaFiles::candidate(m_paths.at(m_position + delta)) == MediaFiles::Candidate::Picture)
            result.append(m_paths.at(m_position + delta));
    }
    return result;
}

void DirectoryIndex::removed(const QString &path)
{
    if (m_pending)
        m_removed = path;
    else
        selectNeighbour(path);
}

void DirectoryIndex::selectNeighbour(const QString &path)
{
    m_paths.removeIf([&](const QString &p) { return samePath(p, path); });
    const auto it = std::lower_bound(m_paths.cbegin(), m_paths.cend(), path, MediaFiles::less);
    m_position = std::min(int(it - m_paths.cbegin()), int(m_paths.size()) - 1);
    emit changed();
    emit afterRemoval(m_paths.value(m_position));
}
