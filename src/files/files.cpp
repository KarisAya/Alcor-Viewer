#include "files.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QUrl>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <shlobj.h>
#else
#include <sys/stat.h>
#endif

FileStamp FileStamp::read(const QString& path) {
    const QFileInfo info(path);
    FileStamp stamp;
    stamp.path = info.absoluteFilePath();
    if(!info.isFile()) return stamp;
    stamp.canonical = info.canonicalFilePath();
    stamp.bytes = info.size();
    stamp.modified = info.lastModified(QTimeZone::UTC).toMSecsSinceEpoch();
#ifdef Q_OS_WIN
    const auto native = QDir::toNativeSeparators(stamp.path);
    HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(native.utf16()),
                           FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_DELETE | FILE_SHARE_WRITE,
                           nullptr,
                           OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if(h != INVALID_HANDLE_VALUE) {
        BY_HANDLE_FILE_INFORMATION file{};
        if(GetFileInformationByHandle(h, &file)) {
            stamp.device = file.dwVolumeSerialNumber;
            stamp.fileId = (quint64(file.nFileIndexHigh) << 32) | file.nFileIndexLow;
            stamp.modified = (qint64(file.ftLastWriteTime.dwHighDateTime) << 32) | file.ftLastWriteTime.dwLowDateTime;
        }
        CloseHandle(h);
    }
#else
    struct stat file{};
    if(::stat(QFile::encodeName(stamp.path).constData(), &file) == 0) {
        stamp.device = file.st_dev;
        stamp.fileId = file.st_ino;
#ifdef Q_OS_DARWIN
        stamp.modified = qint64(file.st_mtimespec.tv_sec) * 1000000000 + file.st_mtimespec.tv_nsec;
#elif defined(Q_OS_LINUX)
        stamp.modified = qint64(file.st_mtim.tv_sec) * 1000000000 + file.st_mtim.tv_nsec;
#endif
    }
#endif
    return stamp;
}

bool Files::sameFile(const FileStamp& source, const FileStamp& target) {
    return source.path == target.path || (source.valid() && target.valid() &&
                                          ((!source.canonical.isEmpty() && source.canonical == target.canonical) ||
                                           (source.fileId && source.fileId == target.fileId && source.device == target.device)));
}

QString Files::saveCopy(const FileStamp& source, const FileStamp& target, const std::function<bool()>& stillCurrent) {
    if(sameFile(source, target))
        return QCoreApplication::translate("Files", "The source and destination are the same file. Choose a different location.");
    if(!source.current() || !stillCurrent())
        return QCoreApplication::translate("Files", "The original file changed. The operation was canceled.");
    QFile input(source.path);
    if(!input.open(QIODevice::ReadOnly))
        return QCoreApplication::translate("Files", "Could not open the source file. %1").arg(input.errorString());
    QSaveFile output(target.path);
    output.setDirectWriteFallback(false);
    if(!output.open(QIODevice::WriteOnly))
        return QCoreApplication::translate("Files", "Could not create the copy. %1").arg(output.errorString());
    QByteArray buffer(1024 * 1024, Qt::Uninitialized);
    while(true) {
        if(!stillCurrent()) return QCoreApplication::translate("Files", "Saving the copy was canceled.");
        const qint64 read = input.read(buffer.data(), buffer.size());
        if(read < 0) return QCoreApplication::translate("Files", "Could not read the source file. %1").arg(input.errorString());
        if(!read) break;
        if(output.write(buffer.constData(), read) != read)
            return QCoreApplication::translate("Files", "Could not write the copy. %1").arg(output.errorString());
    }
    if(input.pos() != source.bytes || !source.current() || target != FileStamp::read(target.path) || !stillCurrent())
        return QCoreApplication::translate("Files", "A file changed. The destination was left untouched.");
    if(!output.commit()) return QCoreApplication::translate("Files", "Could not save the copy. %1").arg(output.errorString());
    return {};
}

QString Files::trash(const FileStamp& file) {
    if(!file.current()) return QCoreApplication::translate("Files", "The original file changed. The operation was canceled.");
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if(!QFile::supportsMoveToTrash())
        return QCoreApplication::translate("Files", "This system does not support moving files to the trash. The file was kept.");
#endif
    QFile source(file.path);
    if(!source.moveToTrash())
        return QCoreApplication::translate("Files", "Could not move the file to the trash. %1").arg(source.errorString());
    return {};
}

bool Files::reveal(const QString& path) {
#ifdef Q_OS_WIN
    const auto native = QDir::toNativeSeparators(path);
    PIDLIST_ABSOLUTE item = ILCreateFromPathW(reinterpret_cast<LPCWSTR>(native.utf16()));
    if(item) {
        const auto result = SHOpenFolderAndSelectItems(item, 0, nullptr, 0);
        ILFree(item);
        if(SUCCEEDED(result)) return true;
    }
#elif defined(Q_OS_MACOS)
    if(QProcess::startDetached("/usr/bin/open", {"-R", path})) return true;
#elif defined(Q_OS_LINUX)
    if(QProcess::execute("dbus-send",
                         {"--session",
                          "--type=method_call",
                          "--print-reply",
                          "--reply-timeout=1500",
                          "--dest=org.freedesktop.FileManager1",
                          "/org/freedesktop/FileManager1",
                          "org.freedesktop.FileManager1.ShowItems",
                          "array:string:" + QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded),
                          "string:"}) == 0)
        return true;
#endif
    return QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}
