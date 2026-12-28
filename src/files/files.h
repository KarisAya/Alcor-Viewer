#pragma once

#include <QString>
#include <functional>

struct FileStamp {
    QString path;
    QString canonical;
    qint64 bytes = -1;
    qint64 modified = 0;
    quint64 device = 0;
    quint64 fileId = 0;
    static FileStamp read(const QString& path);
    bool valid() const {
        return bytes >= 0;
    }
    bool current() const {
        return valid() && *this == read(path);
    }
    bool operator==(const FileStamp&) const = default;
};

namespace Files {
bool sameFile(const FileStamp& source, const FileStamp& target);
QString saveCopy(const FileStamp& source, const FileStamp& target, const std::function<bool()>& stillCurrent);
QString trash(const FileStamp& file);
bool reveal(const QString& path);
}  // namespace Files
