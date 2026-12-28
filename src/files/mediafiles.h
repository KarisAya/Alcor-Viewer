#pragma once

#include <QString>

namespace MediaFiles {
enum class Candidate { Unsupported, Picture, Video };
Candidate candidate(const QString& path);
QString dialogFilter();
QString allFilesFilter();
bool less(const QString& a, const QString& b);
}  // namespace MediaFiles
