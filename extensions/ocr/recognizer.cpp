#include "recognizer.h"

#include <ppocr_ncnn.h>
#include <QDir>
#include <QLineF>
#include <QLibrary>
#include <algorithm>
#include <limits>
#include <memory>
#include <utility>

namespace Ocr {
namespace {

class Engine {
public:
    explicit Engine(const QString &directory)
        : m_root(directory), m_library(m_root.filePath("libs/" ALCOR_OCR_LIBRARY))
    {
        if (!m_library.load() ||
            !resolve(m_createDet, "ocr_create_detector") || !resolve(m_createRec, "ocr_create_recognizer") ||
            !resolve(m_destroy, "destroy_model") || !resolve(m_predict, "ocr_predict") ||
            !resolve(m_free, "free_ocr_results") || !resolve(m_error, "ocr_last_error") ||
            !resolve(m_crop, "crop_rects") || !resolve(m_freeImages, "free_images") ||
            !resolve(m_read, "rec_predict") || !resolve(m_freeTokens, "free_tokens"))
            m_loadError = m_library.errorString();
    }

    QString recognize(const Request &request, TextLayout &layout)
    {
        if (!m_loadError.isEmpty())
            return m_loadError;
        const auto &options = request.options;
        if (!m_detector || options.detector != m_options.detector || options.maxSide != m_options.maxSide ||
            options.threshold != m_options.threshold) {
            const auto path = m_root.filePath("models/" + options.detector).toUtf8();
            m_detector = Model(m_createDet(path.constData(), options.maxSide, float(options.threshold)), m_destroy);
            if (!m_detector)
                return QString::fromUtf8(m_error());
            m_options.detector = options.detector;
            m_options.maxSide = options.maxSide;
            m_options.threshold = options.threshold;
        }
        if (!m_recognizer || options.recognizer != m_options.recognizer) {
            const auto path = m_root.filePath("models/" + options.recognizer).toUtf8();
            m_recognizer = Model(m_createRec(path.constData()), m_destroy);
            if (!m_recognizer)
                return QString::fromUtf8(m_error());
            m_options.recognizer = options.recognizer;
        }

        QImage bgr;
        if (request.image.hasAlphaChannel()) {
            bgr = QImage(request.image.size(), QImage::Format_RGB32);
            if (!bgr.isNull()) {
                bgr.fill(Qt::white);
                QPainter painter(&bgr);
                painter.drawImage(bgr.rect(), request.image);
            }
            bgr = std::move(bgr).convertToFormat(QImage::Format_BGR888);
        } else {
            bgr = request.image.convertToFormat(QImage::Format_BGR888);
        }
        if (bgr.isNull() || bgr.sizeInBytes() > std::numeric_limits<int32_t>::max())
            return QStringLiteral("Invalid or oversized BGR image");
        const OcrImage page{bgr.constBits(), bgr.width(), bgr.height(), int32_t(bgr.bytesPerLine())};
        const std::unique_ptr<const OcrResultList, decltype(m_free)> results(
            m_predict(m_detector.get(), m_recognizer.get(), &page), m_free);
        if (!results)
            return QString::fromUtf8(m_error());
        QList<TextLine> lines;
        for (uint32_t i = 0; i < results->count; ++i) {
            const auto &row = results->items[i];
            if (auto line = readLine(page, row))
            {
                const auto sx = qreal(request.coordinateSize.width()) / bgr.width();
                const auto sy = qreal(request.coordinateSize.height()) / bgr.height();
                const auto scale = QTransform::fromScale(sx, sy);
                line->toImage *= scale;
                line->toLocal = line->toImage.inverted();
                line->bounds = line->toImage.map(QPolygonF(QRectF(0, 0, 1, 1))).boundingRect();
                lines.append(std::move(*line));
            }
        }
        layout = TextLayout(std::move(lines));
        return {};
    }

private:
    std::optional<TextLine> readLine(const OcrImage &page, const OcrResult &row) const
    {
        QPolygonF corners;
        for (const auto &p : row.corners.points)
            corners.append({p.x + .5, p.y + .5});

        auto points = row.corners;
        auto tokens = row.tokens;
        using Tokens = std::unique_ptr<const TokenList, decltype(m_freeTokens)>;
        Tokens rotated(nullptr, m_freeTokens);
        // Near vertical, the detector may label the short side as the top.
        // Try both reading directions. The chosen crop's point order also
        // defines the direction of increasing token offsets on the canvas.
        if (QLineF(corners[0], corners[3]).length() > 1.6 * QLineF(corners[0], corners[1]).length()) {
            RectCorners alternatives[2];
            for (int i = 0; i < 4; ++i) {
                alternatives[0].points[i] = points.points[(i + 1) % 4];
                alternatives[1].points[i] = points.points[(i + 3) % 4];
            }
            const std::unique_ptr<const OcrImageList, decltype(m_freeImages)> crops(
                m_crop(alternatives, 2, &page), m_freeImages);
            const auto confidence = [](const TokenList &list) {
                double sum = 0;
                for (uint32_t i = 0; i < list.count; ++i)
                    sum += list.items[i].score;
                return sum / (list.count + 0.5);
            };
            for (uint32_t i = 0; crops && i < crops->count; ++i) {
                Tokens candidate(m_read(m_recognizer.get(), &crops->items[i]), m_freeTokens);
                if (candidate && confidence(*candidate) > confidence(tokens)) {
                    rotated = std::move(candidate);
                    tokens = *rotated;
                    points = alternatives[i];
                }
            }
            for (int i = 0; i < 4; ++i)
                corners[i] = {points.points[i].x + .5, points.points[i].y + .5};
        }
        QList<Label> labels;
        for (uint32_t j = 0; j < tokens.count; ++j) {
            const auto &token = tokens.items[j];
            labels.append({QString::fromUtf8(token.character), token.offset});
        }
        return TextLine::fromLabels(corners, labels);
    }

    template<typename Function> bool resolve(Function &target, const char *name)
    {
        target = reinterpret_cast<Function>(m_library.resolve(name));
        return target != nullptr;
    }

    QDir m_root;
    QLibrary m_library;
    QString m_loadError;
    decltype(&ocr_create_detector) m_createDet = nullptr;
    decltype(&ocr_create_recognizer) m_createRec = nullptr;
    decltype(&destroy_model) m_destroy = nullptr;
    decltype(&ocr_predict) m_predict = nullptr;
    decltype(&free_ocr_results) m_free = nullptr;
    decltype(&crop_rects) m_crop = nullptr;
    decltype(&free_images) m_freeImages = nullptr;
    decltype(&rec_predict) m_read = nullptr;
    decltype(&free_tokens) m_freeTokens = nullptr;
    decltype(&ocr_last_error) m_error = nullptr;
    using Model = std::unique_ptr<OcrModel, decltype(&destroy_model)>;
    Model m_detector{nullptr, nullptr};
    Model m_recognizer{nullptr, nullptr};
    Options m_options;
};

} // namespace

Recognizer::~Recognizer()
{
    shutdown();
}

void Recognizer::submit(Request request)
{
    QMutexLocker lock(&m_mutex);
    if (m_stopping)
        return;
    m_pending = std::move(request);
    if (!isRunning())
        start(QThread::LowPriority);
    m_wake.wakeOne();
}

void Recognizer::cancel(bool releaseModels)
{
    QMutexLocker lock(&m_mutex);
    m_pending.reset();
    m_reset |= releaseModels;
    m_wake.wakeOne();
}

void Recognizer::shutdown()
{
    {
        QMutexLocker lock(&m_mutex);
        m_stopping = true;
        m_pending.reset();
        m_wake.wakeOne();
    }
    wait();
}

void Recognizer::run()
{
    std::unique_ptr<Engine> engine;
    for (;;) {
        QMutexLocker lock(&m_mutex);
        while (!m_stopping && !m_reset && !m_pending)
            m_wake.wait(&m_mutex);
        if (m_stopping)
            return;
        const bool reset = std::exchange(m_reset, false);
        auto job = std::exchange(m_pending, std::nullopt);
        lock.unlock();
        if (reset)
            engine.reset();
        if (!job)
            continue;
        TextLayout layout;
        QString error;
        try {
            if (!engine)
                engine = std::make_unique<Engine>(job->directory);
            error = engine->recognize(*job, layout);
        } catch (const std::exception &e) {
            error = QString::fromUtf8(e.what());
        }
        if (!error.isEmpty())
            engine.reset();
        emit recognized(job->tag, std::move(layout), error);
    }
}

} // namespace Ocr
