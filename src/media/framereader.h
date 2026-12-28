#pragma once

#include <QImage>
#include <memory>

class QFile;

struct ImageFrame {
    QImage pixels;
    int delayMs = 0;
    int frameCount = 1;
    int repeats = 0;  // Number of additional plays, -1 for infinite.
    QString error;
    QSize original = pixels.size();
    bool limited = false;
    bool animated() const {
        return frameCount > 1;
    }
    bool full() const {
        return !pixels.isNull() && pixels.size() == original;
    }
};

// One decoder per playback. No frame list is kept, even for long animations.
class FrameReader {
public:
    virtual ~FrameReader() = default;
    virtual ImageFrame next() = 0;
    virtual bool rewind() = 0;
    static std::unique_ptr<FrameReader> open(QFile& input, qint64 budget);
};
