#include <alcor/plugin.h>

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTranslator>
#ifdef Q_OS_WIN
#include <QtCore/qt_windows.h>
#endif

#include <cmath>
#include <limits>
#include <memory>

namespace {
using Values = Alcor::SettingsValues;
using Setting = Alcor::Setting;

struct Format {
    QString extension;
    QString muxer;
    bool fastStart = false;
};

const QList<Format> formats = {{"mp4", "mp4", true}, {"mkv", "matroska"}, {"mov", "mov", true}, {"webm", "webm"}, {"avi", "avi"}};
const QStringList videoEncoders = {"copy", "libopenh264", "libaom-av1", "mpeg4"};
const QStringList audioEncoders = {"copy", "aac", "libmp3lame", "libopus", "flac", "pcm_s16le"};

const Format* findFormat(const QString& extension) {
    for(const auto& format : formats) {
        if(format.extension == extension) return &format;
    }
    return nullptr;
}

QString field(const Values& values, const char* key) {
    return values.value(QString::fromLatin1(key)).toString().trimmed();
}

Setting group(QString label) {
    Setting setting;
    setting.type = Setting::Type::Group;
    setting.label = std::move(label);
    return setting;
}

Setting stringField(QString key, QString label, QString placeholder = {}, QString initial = {}) {
    Setting setting;
    setting.key = std::move(key);
    setting.label = std::move(label);
    setting.placeholder = std::move(placeholder);
    setting.defaultValue = std::move(initial);
    return setting;
}

Setting booleanField(QString key, QString label) {
    Setting setting;
    setting.type = Setting::Type::Boolean;
    setting.key = std::move(key);
    setting.label = std::move(label);
    setting.defaultValue = false;
    return setting;
}

Setting choiceField(QString key, QString label, const QStringList& options) {
    Setting setting;
    setting.type = Setting::Type::Choice;
    setting.key = std::move(key);
    setting.label = std::move(label);
    setting.defaultValue = options.constFirst();
    for(const auto& option : options) setting.options.append({option, option});
    return setting;
}

std::optional<qint64> parseTime(const QString& time) {
    static const QRegularExpression pattern(R"(^([0-9]{1,6}):([0-5][0-9]):([0-5][0-9])(?:\.([0-9]{1,3}))?$)");
    const auto match = pattern.match(time);
    if(!match.hasMatch()) return std::nullopt;
    return match.captured(1).toLongLong() * 3600000 + match.captured(2).toInt() * 60000 + match.captured(3).toInt() * 1000 +
           match.captured(4).leftJustified(3, '0').toInt();
}

QString timeText(qint64 ms) {
    auto time = QStringLiteral("%1:%2:%3")
                    .arg(ms / 3600000, 2, 10, QLatin1Char('0'))
                    .arg(ms / 60000 % 60, 2, 10, QLatin1Char('0'))
                    .arg(ms / 1000 % 60, 2, 10, QLatin1Char('0'));
    if(ms % 1000) time += QStringLiteral(".%1").arg(ms % 1000, 3, 10, QLatin1Char('0'));
    return time;
}

QString fileTime(qint64 ms) {
    return timeText(ms).replace(':', '_').replace('.', '_');
}

std::optional<int> parseRate(QString value) {
    if(value.isEmpty()) return 0;
    double multiplier = 1;
    switch(value.back().toUpper().unicode()) {
        case 'K':
            multiplier = 1000;
            break;
        case 'M':
            multiplier = 1000000;
            break;
        case 'G':
            multiplier = 1000000000;
            break;
    }
    if(multiplier != 1) value.chop(1);
    bool ok = false;
    const auto rate = std::round(value.toDouble(&ok) * multiplier);
    if(!ok || !std::isfinite(rate) || rate < 1 || rate > std::numeric_limits<int>::max()) return std::nullopt;
    return static_cast<int>(rate);
}

bool validFrameRate(const QString& value) {
    if(value.isEmpty()) return true;
    static const QRegularExpression pattern(R"(^([0-9]+(?:\.[0-9]+)?)(?:/([0-9]+))?$)");
    const auto match = pattern.match(value);
    if(!match.hasMatch()) return false;
    const auto rate = match.captured(1).toDouble() / (match.hasCaptured(2) ? match.captured(2).toDouble() : 1);
    return std::isfinite(rate) && rate > 0 && rate <= 1000;
}

QString audioExtension(const QString& codec) {
    static const QHash<QString, QString> extensions = {
        {"mp3", "mp3"},       {"mp2", "mp2"},       {"aac", "aac"},       {"ac3", "ac3"},    {"eac3", "eac3"},
        {"flac", "flac"},     {"opus", "opus"},     {"vorbis", "ogg"},    {"alac", "m4a"},   {"dts", "dts"},
        {"pcm_s16le", "wav"}, {"pcm_s24le", "wav"}, {"pcm_s32le", "wav"}, {"pcm_u8", "wav"}, {"pcm_f32le", "wav"},
        {"pcm_f64le", "wav"}, {"pcm_alaw", "wav"},  {"pcm_mulaw", "wav"}};
    return extensions.value(codec, QStringLiteral("mka"));
}

struct ToolResult {
    bool ok = false;
    QString data;
    QString error;
};
using ToolCompletion = std::function<void(ToolResult)>;
}  // namespace

class FFmpegToolkit final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

   public:
    void activate(Alcor::Host& host) override {
        m_host = &host;
        (void)m_translator.load(":/org.alcorviewer.ff_toolkit/i18n/ff_toolkit_" + host.uiLanguage() + ".qm");
    }

    void deactivate() override {
        m_host = nullptr;
        m_sliceProbeSerial.reset();
        // Keep each job's temporary directory alive until its process has stopped.
        while(!m_jobs.isEmpty()) {
            auto process = m_jobs.constBegin().key();
            const auto job = m_jobs.take(process);
            process->disconnect(this);
            if(process->state() != QProcess::NotRunning) process->kill();
            delete process;
        }
        m_outputs.clear();
    }

    void execute(const QString& id, bool) override {
        if(!m_host) return;
        const auto media = m_host->media();
        if(!media.isVideo()) return;
        if(id == "org.alcorviewer.ff_toolkit.extractAudio")
            extractAudio(media.filePath);
        else if(id == "org.alcorviewer.ff_toolkit.videoSlice")
            prepareSliceForm(media);
        else if(id == "org.alcorviewer.ff_toolkit.convert")
            showConversionForm(media.filePath);
    }

   private:
    struct Job {
        ToolCompletion complete;
        QByteArray errors;
    };

    QString text(const char* source) const {
        const auto translated = m_translator.translate("FFmpegToolkit", source);
        return translated.isEmpty() ? QString::fromUtf8(source) : translated;
    }

    void runTool(const QString& name, const QStringList& arguments, ToolCompletion complete) {
#ifdef Q_OS_WIN
        const auto program = m_host->resourcePath("tools/" + name + ".exe");
#else
        const auto program = m_host->resourcePath("tools/" + name);
#endif
        if(!QFileInfo(program).isExecutable()) {
            complete({false, {}, text(QT_TR_NOOP("The bundled %1 tool is missing or cannot be executed.")).arg(name)});
            return;
        }
        auto process = new QProcess(this);
        process->setProgram(program);
        process->setArguments(arguments);
#ifdef Q_OS_WIN
        // The packaged viewer's MinGW runtime DLLs are beside the viewer executable.
        auto environment = QProcessEnvironment::systemEnvironment();
        const auto appDir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
        environment.insert("PATH", appDir + ';' + environment.value("PATH"));
        process->setProcessEnvironment(environment);
        process->setWorkingDirectory(appDir);
        process->setCreateProcessArgumentsModifier(
            [](QProcess::CreateProcessArguments* args) { args->flags |= CREATE_NO_WINDOW; });
#endif
        m_jobs.insert(process, {std::move(complete), {}});
        connect(process, &QProcess::readyReadStandardError, this, [this, process] {
            auto it = m_jobs.find(process);
            if(it != m_jobs.end()) {
                it->errors += process->readAllStandardError();
                it->errors = it->errors.right(2048);
            }
        });
        connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
                [this, process](int code, QProcess::ExitStatus status) {
                    finishTool(process, code == 0 && status == QProcess::NormalExit,
                               text(QT_TR_NOOP("FFmpeg exited with code %1.")).arg(code));
                });
        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
            if(error == QProcess::FailedToStart) finishTool(process, false, process->errorString());
        });
        process->start(QIODevice::ReadOnly);
    }

    void finishTool(QProcess* process, bool ok, const QString& fallback) {
        auto job = m_jobs.take(process);
        if(!job.complete) return;
        const auto data = QString::fromUtf8(process->readAllStandardOutput()).trimmed();
        job.errors += process->readAllStandardError();
        const auto error = QString::fromUtf8(job.errors.right(1200)).trimmed();
        process->deleteLater();
        job.complete({ok, data, error.isEmpty() && !ok ? fallback : error});
    }

    void exportMedia(const QString& fileName, QStringList arguments) {
        const auto directory = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if(directory.isEmpty() || !QDir().mkpath(directory)) {
            m_host->notify(text(QT_TR_NOOP("The Downloads folder is not available.")));
            return;
        }
        const auto output = QDir(directory).filePath(fileName);
        if(m_outputs.contains(output) || QFileInfo::exists(output)) {
            m_host->notify(text(QT_TR_NOOP("An export with this name already exists or is running. %1")).arg(fileName));
            return;
        }
        auto temporary = std::make_shared<QTemporaryDir>(QDir(directory).filePath(".alcor-ffmpeg-XXXXXX"));
        if(!temporary->isValid()) {
            m_host->notify(text(QT_TR_NOOP("Could not write to the Downloads folder.")));
            return;
        }
        const auto staging = temporary->filePath("output." + QFileInfo(fileName).suffix());
        m_outputs.insert(output);
        arguments = QStringList{"-nostdin", "-hide_banner", "-loglevel", "error", "-n", "-abort_on", "empty_output"} + arguments +
                    QStringList{staging};
        m_host->notify(text(QT_TR_NOOP("Exporting %1…")).arg(fileName));
        runTool("ffmpeg", arguments, [this, output, fileName, temporary](const ToolResult& result) {
            m_outputs.remove(output);
            if(!result.ok) {
                m_host->notify(text(QT_TR_NOOP("FFmpeg could not create the output file. %1")).arg(result.error));
            } else if(!QFile::rename(temporary->filePath("output." + QFileInfo(fileName).suffix()), output)) {
                m_host->notify(
                    text(QT_TR_NOOP("Could not save %1. Check for an existing file or write permissions.")).arg(fileName));
            } else {
                m_host->notify(text(QT_TR_NOOP("Saved to Downloads: %1")).arg(fileName));
            }
        });
    }

    void extractAudio(const QString& input) {
        runTool("ffprobe",
                {"-v", "error", "-select_streams", "a:0", "-show_entries", "stream=codec_name", "-of",
                 "default=noprint_wrappers=1:nokey=1", input},
                [this, input](const ToolResult& result) {
                    if(!result.ok) {
                        m_host->notify(text(QT_TR_NOOP("Could not read the audio track. %1")).arg(result.error));
                        return;
                    }
                    if(result.data.isEmpty()) {
                        m_host->notify(text(QT_TR_NOOP("No audio track was found in this video.")));
                        return;
                    }
                    const auto name = QFileInfo(input).completeBaseName() + "_audio." + audioExtension(result.data);
                    exportMedia(name, {"-i", input, "-map", "0:a:0", "-c:a", "copy"});
                });
    }

    void prepareSliceForm(const Alcor::Media& media) {
        if(m_sliceProbeSerial == media.serial) return;
        m_sliceProbeSerial = media.serial;
        runTool("ffprobe",
                {"-v", "error", "-show_entries", "format=duration", "-of", "default=noprint_wrappers=1:nokey=1", media.filePath},
                [this, input = media.filePath, serial = media.serial](const ToolResult& result) {
                    if(m_sliceProbeSerial == serial) m_sliceProbeSerial.reset();
                    if(m_host->media().serial != serial || !m_host->media().isVideo()) return;
                    const double seconds = result.ok ? result.data.toDouble() : 0;
                    // Input accepts up to six hour digits, which also keeps the probe conversion in range.
                    const auto duration =
                        seconds > 0 && seconds < 3600000000. ? static_cast<qint64>(std::ceil(seconds * 1000.0)) : 0;
                    showSliceForm(input, duration);
                });
    }

    void showSliceForm(const QString& input, qint64 duration) {
        auto range = group(text(QT_TR_NOOP("Clip range")));
        range.description = text(QT_TR_NOOP("Use HH:MM:SS or HH:MM:SS.mmm."));
        Alcor::FormRequest request;
        request.title = text(QT_TR_NOOP("Video Slice"));
        request.mediaBound = true;
        request.fields = {
            range, stringField("start", text(QT_TR_NOOP("Start time")), {}, "00:00:00"),
            stringField("end", text(QT_TR_NOOP("End time")), "00:00:10", duration > 0 ? timeText(duration) : QString{})};
        if(!m_host->openForm(
               request,
               [this, duration](const Values& values) {
                   const auto start = parseTime(field(values, "start"));
                   const auto end = parseTime(field(values, "end"));
                   if(!start || !end) return text(QT_TR_NOOP("Enter both times in HH:MM:SS or HH:MM:SS.mmm format."));
                   if(*end <= *start) return text(QT_TR_NOOP("The end time must be later than the start time."));
                   if(duration > 0 && *end > duration) return text(QT_TR_NOOP("The end time is beyond the video duration."));
                   return QString{};
               },
               [this, input](std::optional<Values> values) {
                   if(!values) return;
                   const auto start = *parseTime(field(*values, "start"));
                   const auto end = *parseTime(field(*values, "end"));
                   const auto name = QFileInfo(input).completeBaseName() + '_' + fileTime(start) + '-' + fileTime(end) + ".mp4";
                   exportMedia(name, {"-ss",         QString::number(start) + "ms",
                                      "-i",          input,
                                      "-t",          QString::number(end - start) + "ms",
                                      "-map",        "0:V:0",
                                      "-map",        "0:a?",
                                      "-c:v",        "libopenh264",
                                      "-b:v",        "8M",
                                      "-vf",         "pad=ceil(iw/2)*2:ceil(ih/2)*2",
                                      "-pix_fmt",    "yuv420p",
                                      "-fps_mode:v", "vfr",
                                      "-c:a",        "aac",
                                      "-b:a",        "192k",
                                      "-movflags",   "+faststart"});
               }))
            m_host->notify(text(QT_TR_NOOP("Could not open the video slice form.")));
    }

    void showConversionForm(const QString& input) {
        QStringList extensions;
        for(const auto& format : formats) extensions.append(format.extension);
        auto quality = stringField("crf", text(QT_TR_NOOP("Constant rate factor")), "0–63");
        Alcor::FormRequest request;
        request.title = text(QT_TR_NOOP("Format Conversion"));
        request.mediaBound = true;
        request.fields = {group(text(QT_TR_NOOP("Basic Parameters"))),
                          choiceField("format", text(QT_TR_NOOP("Output format")), extensions),
                          stringField("resolution", text(QT_TR_NOOP("Target resolution")), "1920x1080"),
                          stringField("frameRate", text(QT_TR_NOOP("Frame rate")), "30"),
                          choiceField("videoEncoder", text(QT_TR_NOOP("Video encoder")), videoEncoders),
                          choiceField("audioEncoder", text(QT_TR_NOOP("Audio encoder")), audioEncoders),
                          group(text(QT_TR_NOOP("Bitrate"))),
                          quality,
                          stringField("averageRate", text(QT_TR_NOOP("Average bitrate")), "4M"),
                          stringField("maximumRate", text(QT_TR_NOOP("Maximum bitrate")), "6M"),
                          stringField("bufferSize", text(QT_TR_NOOP("Buffer size")), "12M"),
                          group(text(QT_TR_NOOP("Other"))),
                          booleanField("fastStart", text(QT_TR_NOOP("FastStart"))),
                          booleanField("stripMetadata", text(QT_TR_NOOP("Strip metadata")))};
        if(!m_host->openForm(
               request, [this](const Values& values) { return validateConversion(values); },
               [this, input](std::optional<Values> values) {
                   if(values) convert(input, *values);
               }))
            m_host->notify(text(QT_TR_NOOP("Could not open the format conversion form.")));
    }

    QString validateConversion(const Values& values) const {
        const auto format = findFormat(field(values, "format"));
        const auto video = field(values, "videoEncoder");
        const auto audio = field(values, "audioEncoder");
        if(!format || !videoEncoders.contains(video) || !audioEncoders.contains(audio))
            return text(QT_TR_NOOP("Choose a supported output format and encoders."));
        const auto resolution = field(values, "resolution");
        static const QRegularExpression dimensions(R"(^([1-9][0-9]{0,4})\s*[xX]\s*([1-9][0-9]{0,4})$)");
        const auto size = dimensions.match(resolution);
        if(!resolution.isEmpty() && !size.hasMatch())
            return text(QT_TR_NOOP("Enter the resolution as width x height, for example 1920x1080."));
        if(size.hasMatch() && video == "libopenh264" && (size.captured(1).toInt() % 2 || size.captured(2).toInt() % 2))
            return text(QT_TR_NOOP("OpenH264 requires an even width and height."));
        const auto frameRate = field(values, "frameRate");
        if(!validFrameRate(frameRate))
            return text(QT_TR_NOOP("Enter a frame rate greater than 0 and at most 1000, such as 30 or 30000/1001."));
        const auto crf = field(values, "crf");
        const auto average = parseRate(field(values, "averageRate"));
        const auto maximum = parseRate(field(values, "maximumRate"));
        const auto buffer = parseRate(field(values, "bufferSize"));
        if(!average || !maximum || !buffer)
            return text(QT_TR_NOOP("Bitrate and buffer values must be positive, with an optional k, M, or G suffix."));
        if(video == "copy" &&
           (!resolution.isEmpty() || !frameRate.isEmpty() || !crf.isEmpty() || *average || *maximum || *buffer))
            return text(QT_TR_NOOP("Select a video encoder when changing video parameters."));
        if(!crf.isEmpty()) {
            bool ok = false;
            const auto quality = crf.toInt(&ok);
            if(!ok || quality < 0 || quality > 63) return text(QT_TR_NOOP("Constant quality must be an integer from 0 to 63."));
            if(video != "libaom-av1") return text(QT_TR_NOOP("Available with the libaom-av1 video encoder."));
        }
        if(video == "libopenh264" && *buffer) return text(QT_TR_NOOP("OpenH264 does not support setting the buffer size."));
        if(video == "mpeg4" && *buffer && !*maximum)
            return text(QT_TR_NOOP("Set a maximum bitrate when specifying a buffer size for MPEG-4."));
        if((video == "libaom-av1" && (*maximum || *buffer) && !*average) || (video == "libopenh264" && *maximum && !*average))
            return text(QT_TR_NOOP("Set an average bitrate to use these rate control parameters."));
        if(*maximum && *average > *maximum)
            return text(QT_TR_NOOP("Set an average bitrate that is no greater than the maximum bitrate."));
        if(values.value("fastStart").toBool() && !format->fastStart)
            return text(QT_TR_NOOP("FastStart is available for MP4 and MOV output."));
        if(format->extension == "webm" && ((video != "copy" && video != "libaom-av1") || (audio != "copy" && audio != "libopus")))
            return text(QT_TR_NOOP("For WebM, choose libaom-av1 video and libopus audio, or copy compatible streams."));
        return {};
    }

    void convert(const QString& input, const Values& values) {
        const auto format = findFormat(field(values, "format"));
        const auto video = field(values, "videoEncoder");
        QStringList arguments{"-i", input, "-map", "0:V", "-map", "0:a?", "-c:v", video, "-c:a", field(values, "audioEncoder")};
        auto size = field(values, "resolution").toLower();
        if(!size.isEmpty()) {
            size.remove(QRegularExpression("\\s"));
            arguments << "-s:v" << size;
        } else if(video == "libopenh264") {
            arguments << "-vf" << "pad=ceil(iw/2)*2:ceil(ih/2)*2";
        }
        if(video == "libaom-av1") arguments << "-cpu-used" << "6";
        const auto frameRate = field(values, "frameRate");
        if(!frameRate.isEmpty()) arguments << "-r:v" << frameRate << "-fps_mode:v" << "cfr";
        const auto crf = field(values, "crf");
        const auto average = *parseRate(field(values, "averageRate"));
        const auto maximum = *parseRate(field(values, "maximumRate"));
        const auto buffer = *parseRate(field(values, "bufferSize"));
        if(!crf.isEmpty()) arguments << "-crf" << crf;
        if(average || !crf.isEmpty()) arguments << "-b:v" << QString::number(average);
        if(average && video == "libopenh264") arguments << "-rc_mode" << "bitrate";
        if(maximum) arguments << "-maxrate:v" << QString::number(maximum);
        if(buffer) arguments << "-bufsize:v" << QString::number(buffer);
        if(values.value("fastStart").toBool()) arguments << "-movflags" << "+faststart";
        if(values.value("stripMetadata").toBool())
            arguments << "-map_metadata" << "-1" << "-map_metadata:s" << "-1" << "-map_chapters" << "-1";
        arguments << "-f" << format->muxer;
        exportMedia(QFileInfo(input).fileName() + '.' + format->extension, std::move(arguments));
    }

    Alcor::Host* m_host = nullptr;
    QTranslator m_translator;
    std::optional<quint64> m_sliceProbeSerial;
    QHash<QProcess*, Job> m_jobs;
    QSet<QString> m_outputs;
};

#include "ff_toolkit.moc"
