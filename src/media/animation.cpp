#include "animation.h"
#include <algorithm>

struct Animation::Worker : QObject {
    std::unique_ptr<FrameReader> reader;
};

Animation::Animation(QObject *parent) : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Animation::advance);
}

Animation::~Animation()
{
    if (m_thread.isRunning()) {
        m_thread.quit();
        m_thread.wait();
    }
}

void Animation::start(const FileStamp &file, const Decoded &first, qint64 budget)
{
    stop();
    if (!m_worker) {
        m_worker = new Worker;
        m_worker->moveToThread(&m_thread);
        connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
        m_thread.start();
    }
    m_file = file;
    m_first = first;
    m_current = first.pixels;
    m_budget = budget;
    m_repeats = first.repeats;
    m_index = 0;
    m_finished = false;
    m_playing = true;
    prepare(first.delayMs);
}

void Animation::stop()
{
    if (m_current.isNull())
        return;
    ++m_generation;
    m_timer.stop();
    m_current = {};
    m_first = {};
    m_next.reset();
    m_playing = false;
    QMetaObject::invokeMethod(m_worker, [worker = m_worker] { worker->reader.reset(); });
}

void Animation::setPlaying(bool playing)
{
    if (m_playing == playing)
        return;
    m_playing = playing;
    emit playingChanged(playing);
}

void Animation::toggle()
{
    if (m_current.isNull())
        return;
    if (m_playing) {
        m_remaining = std::max(0, m_timer.remainingTime());
        m_timer.stop();
        setPlaying(false);
    } else if (m_finished) {
        m_finished = false;
        QMetaObject::invokeMethod(m_worker, [worker = m_worker] { worker->reader.reset(); });
        m_index = 0;
        m_repeats = m_first.repeats;
        m_current = m_first.pixels;
        emit frameReady(m_current);
        setPlaying(true);
        prepare(m_first.delayMs);
    } else {
        m_timer.start(m_remaining);
        setPlaying(true);
    }
}

void Animation::prepare(int delayMs)
{
    m_timer.start(std::max(10, delayMs));
    const bool wrap = m_index + 1 == m_first.frameCount;
    if (wrap && !m_repeats)
        return;
    QMetaObject::invokeMethod(m_worker, [this, worker = m_worker, generation = m_generation, file = m_file,
                                        budget = m_budget, wrap] {
        ImageFrame frame;
        if (!worker->reader) {
            worker->reader = FrameReader::open(file, budget);
            if (worker->reader)
                frame = worker->reader->next(); // The queue already displayed the first frame.
        } else if (wrap && !worker->reader->rewind()) {
            frame.error = QStringLiteral("无法重新播放动图。");
        }
        if (worker->reader && frame.error.isEmpty())
            frame = worker->reader->next();
        if (!file.current())
            frame.error = QStringLiteral("播放时文件发生变化，请重新打开。");
        QMetaObject::invokeMethod(this, [this, generation, frame = std::move(frame)] {
            if (generation != m_generation)
                return;
            m_next = frame;
            if (m_playing && !m_timer.isActive())
                advance();
        });
    });
}

void Animation::advance()
{
    if (!m_playing)
        return;
    if (m_index + 1 == m_first.frameCount && !m_repeats) {
        m_finished = true;
        setPlaying(false);
        return;
    }
    if (!m_next)
        return;
    const auto frame = std::move(*m_next);
    m_next.reset();
    if (!frame.error.isEmpty() || frame.pixels.size() != m_first.original || frame.count != m_first.frameCount) {
        stop();
        emit failed(frame.error.isEmpty() ? tr("动图帧数据无效，请检查文件。") : frame.error);
        return;
    }
    if (++m_index == m_first.frameCount) {
        m_index = 0;
        if (m_repeats > 0)
            --m_repeats;
    }
    m_current = frame.pixels;
    emit frameReady(m_current);
    prepare(frame.delayMs);
}
