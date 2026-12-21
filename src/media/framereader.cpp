#include "framereader.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QImageReader>
#include <QTransform>
#include <avif/avif.h>
#include <webp/decode.h>
#include <webp/demux.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
bool fits(quint32 w, quint32 h, qint64 budget)
{
    return w && h && budget >= 4 && quint64(w) * h <= quint64(budget / 4);
}

ImageFrame failure(const QString &error)
{
    return {{}, 0, 0, 0, error};
}

ImageFrame tooLarge()
{
    return failure(QCoreApplication::translate("FrameReader", "The full image exceeds the decoding limit."));
}

class InvalidReader final : public FrameReader {
public:
    explicit InvalidReader(QString error) : m_error(std::move(error)) {}
    ImageFrame next() override { return failure(m_error); }
    bool rewind() override { return false; }
private:
    QString m_error;
};

class GifReader final : public FrameReader {
public:
    GifReader(QByteArray bytes, qint64 budget) : m_reader(&m_data, "gif"), m_budget(budget)
    {
        // This read-only buffer follows the decoder from the loading pool to playback.
        m_data.moveToThread(nullptr);
        m_data.setData(bytes);
        m_data.open(QIODevice::ReadOnly);
    }

    ImageFrame next() override
    {
        if (!m_count) {
            if (!m_reader.canRead())
                return failure(QCoreApplication::translate(
                    "FrameReader", "Could not read the GIF. Check the file and the Qt GIF plugin."));
            const auto size = m_reader.size();
            if (size.isEmpty() || !fits(size.width(), size.height(), m_budget))
                return tooLarge();
            m_count = m_reader.imageCount();
            m_repeats = m_reader.loopCount();
        }
        QImage image = m_reader.read();
        if (image.isNull() || m_count < 1)
            return failure(QCoreApplication::translate("FrameReader", "Could not decode the GIF frame. %1")
                               .arg(m_reader.errorString()));
        if (image.sizeInBytes() > m_budget)
            return tooLarge();
        image.setDevicePixelRatio(1);
        return {image, m_reader.nextImageDelay(), m_count, m_repeats, {}};
    }

    bool rewind() override
    {
        if (!m_data.seek(0))
            return false;
        m_reader.setDevice(&m_data);
        return true;
    }
private:
    QBuffer m_data;
    QImageReader m_reader;
    qint64 m_budget;
    int m_count = 0;
    int m_repeats = 0;
};

class WebpReader final : public FrameReader {
public:
    WebpReader(QByteArray bytes, qint64 budget) : m_bytes(std::move(bytes)), m_budget(budget) {}

    ImageFrame next() override
    {
        const auto invalid = [] {
            return failure(QCoreApplication::translate(
                "FrameReader", "Could not decode the WebP image. Check that the file is complete."));
        };
        if (!m_decoder) {
            const WebPData data{reinterpret_cast<const uint8_t *>(m_bytes.constData()), size_t(m_bytes.size())};
            WebPBitstreamFeatures features{};
            if (WebPGetFeatures(data.bytes, data.size, &features) != VP8_STATUS_OK)
                return invalid();
            if (!fits(features.width, features.height, m_budget))
                return tooLarge();
            if (!features.has_animation) {
                QImage pixels(features.width, features.height, QImage::Format_RGBA8888);
                if (pixels.isNull() || !WebPDecodeRGBAInto(data.bytes, data.size, pixels.bits(),
                                                          pixels.sizeInBytes(), int(pixels.bytesPerLine())))
                    return invalid();
                return {pixels, 0, 1, 0, {}};
            }
            m_decoder.reset(WebPAnimDecoderNew(&data, nullptr));
            if (!m_decoder || !WebPAnimDecoderGetInfo(m_decoder.get(), &m_info) || !m_info.frame_count ||
                m_info.frame_count > quint32(std::numeric_limits<int>::max()) ||
                !fits(m_info.canvas_width, m_info.canvas_height, m_budget))
                return invalid();
        }
        uint8_t *rgba = nullptr;
        int timestamp = 0;
        if (!WebPAnimDecoderGetNext(m_decoder.get(), &rgba, &timestamp) || timestamp < m_timestamp)
            return invalid();
        // libwebp reuses the composited canvas when decoding the next frame.
        QImage pixels = QImage(rgba, int(m_info.canvas_width), int(m_info.canvas_height), QImage::Format_RGBA8888).copy();
        const int delay = timestamp - m_timestamp;
        m_timestamp = timestamp;
        return {pixels, delay, int(m_info.frame_count), int(m_info.loop_count) - 1, {}};
    }

    bool rewind() override
    {
        if (!m_decoder)
            return false;
        WebPAnimDecoderReset(m_decoder.get());
        m_timestamp = 0;
        return true;
    }
private:
    QByteArray m_bytes;
    qint64 m_budget;
    std::unique_ptr<WebPAnimDecoder, decltype(&WebPAnimDecoderDelete)> m_decoder{nullptr, WebPAnimDecoderDelete};
    WebPAnimInfo m_info{};
    int m_timestamp = 0;
};

class AvifReader final : public FrameReader {
public:
    AvifReader(QByteArray bytes, qint64 budget) : m_bytes(std::move(bytes)), m_budget(budget) {}

    ImageFrame next() override
    {
        const auto invalid = [](avifResult result) {
            return failure(QCoreApplication::translate("FrameReader", "Could not decode the AVIF image. %1")
                               .arg(QString::fromLatin1(avifResultToString(result))));
        };
        if (!m_decoder) {
            m_decoder.reset(avifDecoderCreate());
            if (!m_decoder)
                return tooLarge();
            m_decoder->maxThreads = 2;
            m_decoder->ignoreXMP = AVIF_TRUE;
            auto result = avifDecoderSetIOMemory(m_decoder.get(), reinterpret_cast<const uint8_t *>(m_bytes.constData()),
                                                size_t(m_bytes.size()));
            if (result == AVIF_RESULT_OK)
                result = avifDecoderParse(m_decoder.get());
            if (result != AVIF_RESULT_OK)
                return invalid(result);
            if (!fits(m_decoder->image->width, m_decoder->image->height, m_budget))
                return tooLarge();
            m_decoder->imageSizeLimit = quint32(std::min<qint64>(m_decoder->imageSizeLimit, m_budget / 4));
        }
        const auto result = avifDecoderNextImage(m_decoder.get());
        if (result != AVIF_RESULT_OK)
            return invalid(result);
        const auto image = m_decoder->image;
        if (!fits(image->width, image->height, m_budget))
            return tooLarge();
        QImage pixels(int(image->width), int(image->height), QImage::Format_RGBA8888);
        if (pixels.isNull())
            return tooLarge();
        avifRGBImage rgb{};
        avifRGBImageSetDefaults(&rgb, image);
        rgb.format = AVIF_RGB_FORMAT_RGBA;
        rgb.depth = 8;
        rgb.rowBytes = uint32_t(pixels.bytesPerLine());
        rgb.pixels = pixels.bits();
        const auto converted = avifImageYUVToRGB(image, &rgb);
        if (converted != AVIF_RESULT_OK)
            return invalid(converted);
        if (image->transformFlags & AVIF_TRANSFORM_CLAP) {
            avifCropRect crop{};
            if (!avifCropRectFromCleanApertureBox(&crop, &image->clap, image->width, image->height, nullptr))
                return failure(QCoreApplication::translate("FrameReader", "The AVIF crop area is invalid."));
            pixels = pixels.copy(int(crop.x), int(crop.y), int(crop.width), int(crop.height));
        }
        if (image->transformFlags & AVIF_TRANSFORM_IROT)
            pixels = pixels.transformed(QTransform().rotate(-90 * image->irot.angle));
        if (image->transformFlags & AVIF_TRANSFORM_IMIR)
            pixels = pixels.transformed(QTransform::fromScale(image->imir.axis ? -1 : 1, image->imir.axis ? 1 : -1));
        const double ms = m_decoder->imageTiming.duration * 1000;
        const int delay = std::isfinite(ms) ? qRound(std::clamp(ms, 0., double(std::numeric_limits<int>::max() - 1))) : 0;
        return {pixels, delay, m_decoder->imageCount, std::max(-1, m_decoder->repetitionCount), {}};
    }

    bool rewind() override { return m_decoder && avifDecoderReset(m_decoder.get()) == AVIF_RESULT_OK; }
private:
    QByteArray m_bytes;
    qint64 m_budget;
    std::unique_ptr<avifDecoder, decltype(&avifDecoderDestroy)> m_decoder{nullptr, avifDecoderDestroy};
};
} // namespace

std::unique_ptr<FrameReader> FrameReader::open(QFile &input, qint64 budget)
{
    const auto header = input.peek(4096);
    const auto gif = header.startsWith("GIF89a") || header.startsWith("GIF87a");
    const auto webp = header.startsWith("RIFF") && header.mid(8, 4) == "WEBP";
    const avifROData probe{reinterpret_cast<const uint8_t *>(header.constData()), size_t(header.size())};
    const auto avif = header.mid(4, 4) == "ftyp" && (avifPeekCompatibleFileType(&probe) ||
                       header.mid(8, 4) == "avif" || header.mid(8, 4) == "avis");
    if (!gif && !webp && !avif)
        return {}; // Use Qt's normal still-image path, including its scalable preview support.
    const auto length = input.size();
    if (length <= 0)
        return std::make_unique<InvalidReader>(
            QCoreApplication::translate("FrameReader", "Could not read the image file."));
    if (length > 256LL * 1024 * 1024)
        return std::make_unique<InvalidReader>(
            QCoreApplication::translate("FrameReader", "The image file exceeds the 256 MiB read limit."));
    auto bytes = input.read(length);
    if (bytes.size() != length)
        return std::make_unique<InvalidReader>(
            QCoreApplication::translate("FrameReader", "The file changed while the image was being read."));
    if (gif)
        return std::make_unique<GifReader>(std::move(bytes), budget);
    if (webp)
        return std::make_unique<WebpReader>(std::move(bytes), budget);
    return std::make_unique<AvifReader>(std::move(bytes), budget);
}
