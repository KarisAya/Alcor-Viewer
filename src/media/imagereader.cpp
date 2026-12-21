#include "imagereader.h"

#include <QCoreApplication>
#include <QFile>
#include <QImageReader>
#include <QPixelFormat>
#include <cmath>
#include <utility>

QSize fittedSize(QSize source, QSize target)
{
    if (target.isEmpty() || (source.width() <= target.width() && source.height() <= target.height()))
        return source;
    return source.scaled(target, Qt::KeepAspectRatio).expandedTo({1, 1});
}

static LoadedImage failure(const QString &message)
{
    LoadedImage loaded;
    loaded.image.error = message;
    return loaded;
}

LoadedImage readImage(const FileStamp &file, QSize target, qint64 budget)
{
    const auto changed = [] {
        return failure(QCoreApplication::translate("ImageReader", "The file changed while being read. Reopen the file."));
    };
    if (!file.valid())
        return failure(QCoreApplication::translate("ImageReader", "The file has moved or changed."));
    QFile input(file.path);
    if (!input.open(QIODevice::ReadOnly))
        return failure(QCoreApplication::translate("ImageReader", "Could not open the image. %1")
                           .arg(input.errorString()));
    if (auto reader = FrameReader::open(input, budget)) {
        const auto first = reader->next();
        if (!first.error.isEmpty())
            return failure(first.error);
        if (first.pixels.isNull())
            return failure(QCoreApplication::translate("ImageReader", "Could not decode the image."));
        if (!file.current())
            return changed();
        if (!first.animated())
            reader.reset();
        return {first, std::move(reader)};
    }
    QImageReader reader(&input);
    reader.setAutoTransform(true);
    if (!reader.canRead()) {
        const auto message = QCoreApplication::translate(
            "ImageReader", "The file is damaged or the required image decoder is missing. %1");
        return failure(message.arg(reader.errorString()));
    }
    const QSize raw = reader.size();
    if (raw.isEmpty())
        return failure(QCoreApplication::translate("ImageReader", "Could not determine the image dimensions."));
    const bool rotate = reader.transformation().testFlag(QImageIOHandler::TransformationRotate90);
    const QSize original = rotate ? raw.transposed() : raw;
    const auto format = reader.imageFormat();
    const int depth = format == QImage::Format_Invalid ? 32 : QImage::toPixelFormat(format).bitsPerPixel();
    const auto maxPixels = budget / std::max(4, (depth + 7) / 8);
    const qint64 area = qint64(raw.width()) * raw.height();
    const bool scalable = reader.supportsOption(QImageIOHandler::ScaledSize);
    const bool limited = area > maxPixels;
    const auto tooLarge = [] {
        return failure(QCoreApplication::translate(
            "ImageReader", "The full image exceeds the decoding limit. Use Save As to copy the original file."));
    };
    if (limited && (target.isEmpty() || !scalable || maxPixels < 1))
        return tooLarge();
    QSize wanted = original;
    if (scalable && !target.isEmpty() && (limited || area > 4 * 1024 * 1024)) {
        wanted = fittedSize(original, target);
        if (qint64(wanted.width()) * wanted.height() > maxPixels) {
            const double factor = std::sqrt(double(maxPixels) / area);
            wanted = QSize(std::max(1, int(original.width() * factor)), std::max(1, int(original.height() * factor)));
        }
        if (qint64(wanted.width()) * wanted.height() > maxPixels)
            return tooLarge();
        if (wanted != original)
            reader.setScaledSize(rotate ? wanted.transposed() : wanted);
    }
    QImage pixels = reader.read();
    if (pixels.isNull())
        return failure(QCoreApplication::translate("ImageReader", "Could not decode the image. %1")
                           .arg(reader.errorString()));
    if (pixels.sizeInBytes() > budget || (target.isEmpty() && pixels.size() != original))
        return tooLarge();
    if (!file.current())
        return changed();
    pixels.setDevicePixelRatio(1);
    LoadedImage loaded;
    loaded.image.pixels = std::move(pixels);
    loaded.image.original = original;
    loaded.image.limited = limited;
    return loaded;
}
