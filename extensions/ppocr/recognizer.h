#pragma once

#include <QMutex>
#include <QThread>
#include <QWaitCondition>

#include "textlayout.h"

namespace Ocr {

struct Options {
    QString detector;
    QString recognizer;
    int maxSide = 768;
    double threshold = 0.80;
    bool operator==(const Options&) const = default;
};

struct Request {
    quint64 tag;
    QImage image;
    QSize coordinateSize;
    QString directory;
    Options options;
};

// One inference in flight, at most one pending page. All native objects
// (including the library) are created, used and destroyed on this thread.
class Recognizer final : public QThread {
    Q_OBJECT
   public:
    ~Recognizer() override;
    void submit(Request request);
    void cancel(bool releaseModels);
    void shutdown();

   signals:
    void recognized(quint64 tag, Ocr::TextLayout layout, QString error);

   private:
    void run() override;
    QMutex m_mutex;
    QWaitCondition m_wake;
    std::optional<Request> m_pending;
    bool m_reset = false;
    bool m_stopping = false;
};

}  // namespace Ocr
