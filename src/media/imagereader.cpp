#include "imagereader.h"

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
    if (!file.valid())
        return failure(QStringLiteral("文件已移走或发生变化。"));
    QFile input(file.path);
    if (!input.open(QIODevice::ReadOnly))
        return failure(input.errorString());
    if (auto reader = FrameReader::open(input, budget)) {
        const auto first = reader->next();
        if (!first.error.isEmpty() || first.pixels.isNull())
            return failure(first.error.isEmpty() ? QStringLiteral("图片解码失败。") : first.error);
        if (!file.current())
            return failure(QStringLiteral("读取时文件已变化，请重新打开。"));
        if (!first.animated())
            reader.reset();
        return {first, std::move(reader)};
    }
    QImageReader reader(&input);
    reader.setAutoTransform(true);
    if (!reader.canRead())
        return failure(QStringLiteral("文件已损坏或缺少对应的图片解码器。%1").arg(reader.errorString()));
    const QSize raw = reader.size();
    if (raw.isEmpty())
        return failure(QStringLiteral("无法获取图片尺寸。"));
    const bool rotate = reader.transformation().testFlag(QImageIOHandler::TransformationRotate90);
    const QSize original = rotate ? raw.transposed() : raw;
    const auto format = reader.imageFormat();
    const int depth = format == QImage::Format_Invalid ? 32 : QImage::toPixelFormat(format).bitsPerPixel();
    const auto maxPixels = budget / std::max(4, (depth + 7) / 8);
    const qint64 area = qint64(raw.width()) * raw.height();
    const bool scalable = reader.supportsOption(QImageIOHandler::ScaledSize);
    const bool limited = area > maxPixels;
    const auto tooLarge = QStringLiteral("图片超出单次解码上限，无法读取完整像素。可使用“另存为”复制原文件。");
    if (limited && (target.isEmpty() || !scalable || maxPixels < 1))
        return failure(tooLarge);
    QSize wanted = original;
    if (scalable && !target.isEmpty() && (limited || area > 4 * 1024 * 1024)) {
        wanted = fittedSize(original, target);
        if (qint64(wanted.width()) * wanted.height() > maxPixels) {
            const double factor = std::sqrt(double(maxPixels) / area);
            wanted = QSize(std::max(1, int(original.width() * factor)), std::max(1, int(original.height() * factor)));
        }
        if (qint64(wanted.width()) * wanted.height() > maxPixels)
            return failure(tooLarge);
        if (wanted != original)
            reader.setScaledSize(rotate ? wanted.transposed() : wanted);
    }
    QImage pixels = reader.read();
    if (pixels.isNull())
        return failure(reader.errorString());
    if (pixels.sizeInBytes() > budget || (target.isEmpty() && pixels.size() != original))
        return failure(tooLarge);
    if (!file.current())
        return failure(QStringLiteral("读取时文件已变化，请重新打开。"));
    pixels.setDevicePixelRatio(1);
    LoadedImage loaded;
    loaded.image.pixels = std::move(pixels);
    loaded.image.original = original;
    loaded.image.limited = limited;
    return loaded;
}
