#pragma once

#include "files/files.h"
#include "framereader.h"

struct LoadedImage {
    ImageFrame image;
    std::unique_ptr<FrameReader> sequence;
};

QSize fittedSize(QSize source, QSize target);
LoadedImage readImage(const FileStamp& file, QSize target, qint64 budget);
