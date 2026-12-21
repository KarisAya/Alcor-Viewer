#pragma once

#include "platform/files.h"
#include <QImage>
#include <memory>

struct ImageFrame {
    QImage pixels;
    int delayMs = 0;
    int count = 1;
    int repeats = 0; // Number of additional plays, -1 for infinite.
    QString error;
};

// One decoder per playback. No frame list is kept, even for long animations.
class FrameReader {
public:
    virtual ~FrameReader() = default;
    virtual ImageFrame next() = 0;
    virtual bool rewind() = 0;
    static std::unique_ptr<FrameReader> open(const FileStamp &file, qint64 budget);
};
