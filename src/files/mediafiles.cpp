#include "mediafiles.h"

#include <QCoreApplication>
#include <QStringList>
#include <QStringView>

namespace {
const QStringList pictures = {
    "jpg",
    "jpeg",
    "jpe",
    "jfif",
    "png",
    "bmp",
    "webp",
    "gif",
    "tif",
    "tiff",
    "avif",
    "avifs",
    "heic",
    "ico",
};
const QStringList movies = {
    "mp4",
    "m4v",
    "webm",
    "mov",
    "mkv",
    "avi",
    "wmv",
    "mpg",
    "mpeg",
    "ts",
    "m2ts",
};
}  // namespace

MediaFiles::Candidate MediaFiles::candidate(const QString& path) {
    const auto dot = path.lastIndexOf('.');
    if(dot < 0) return Candidate::Unsupported;
    const auto suffix = QStringView(path).sliced(dot + 1);
    if(pictures.contains(suffix, Qt::CaseInsensitive)) return Candidate::Picture;
    return movies.contains(suffix, Qt::CaseInsensitive) ? Candidate::Video : Candidate::Unsupported;
}

QString MediaFiles::dialogFilter() {
    const auto label = QCoreApplication::translate("MediaFiles", "Images, animations, and videos");
    return label + " (*." + (pictures + movies).join(" *.") + ");;" + allFilesFilter();
}

QString MediaFiles::allFilesFilter() {
    return QCoreApplication::translate("MediaFiles", "All files") + " (*)";
}

bool MediaFiles::less(const QString& a, const QString& b) {
    // Compare digit runs by significant length, then lexically. This also handles
    // camera counters that exceed quint64 and works in the C locale.
    QStringView l(a), r(b);
    l = l.sliced(l.lastIndexOf('/') + 1);
    r = r.sliced(r.lastIndexOf('/') + 1);
    while(!l.isEmpty() && !r.isEmpty()) {
        if(l.front().isDigit() != r.front().isDigit()) {
            const auto left = l.front().isDigit() ? QChar('0') : l.front().toCaseFolded();
            const auto right = r.front().isDigit() ? QChar('0') : r.front().toCaseFolded();
            return left < right;
        }
        if(l.front().isDigit()) {
            auto takeNumber = [](QStringView& s) {
                qsizetype n = 0;
                while(n < s.size() && s[n].isDigit()) ++n;
                auto digits = s.left(n);
                s = s.sliced(n);
                while(digits.size() > 1 && digits.front().digitValue() == 0) digits = digits.sliced(1);
                return digits;
            };
            const auto x = takeNumber(l), y = takeNumber(r);
            if(x.size() != y.size()) return x.size() < y.size();
            for(qsizetype i = 0; i < x.size(); ++i) {
                if(x[i].digitValue() != y[i].digitValue()) return x[i].digitValue() < y[i].digitValue();
            }
        } else {
            if(l.front().toCaseFolded() != r.front().toCaseFolded()) return l.front().toCaseFolded() < r.front().toCaseFolded();
            l = l.sliced(1);
            r = r.sliced(1);
        }
    }
    return l.size() == r.size() ? a < b : l.size() < r.size();
}
