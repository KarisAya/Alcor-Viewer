#include "animation.h"

#include <QtConcurrentRun>
#include <algorithm>

Animation::Animation(QObject *parent) : QObject(parent)
{
    m_pool.setMaxThreadCount(1);
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Animation::advance);
}

void Animation::start(const FileStamp &file, LoadedImage loaded)
{
    stop();
    Q_ASSERT(loaded.sequence && loaded.image.animated());
    m_file = file;
    m_reader = std::move(loaded.sequence);
    m_current = std::move(loaded.image.pixels);
    m_count = loaded.image.frameCount;
    m_repeats = loaded.image.repeats;
    m_index = 0;
    m_finished = false;
    m_playing = true;
    m_checked.start();
    prepare(loaded.image.delayMs);
}

void Animation::stop()
{
    ++m_generation;
    m_timer.stop();
    m_pool.clear();
    m_reader.reset();
    m_current = {};
    m_next.reset();
    m_playing = false;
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
    if (!m_reader)
        return;
    if (m_playing) {
        m_remaining = std::max(0, m_timer.remainingTime());
        m_timer.stop();
        setPlaying(false);
    } else if (m_finished) {
        m_finished = false;
        m_index = -1;
        prepare(0);
        setPlaying(true);
    } else {
        m_timer.start(m_remaining);
        setPlaying(true);
    }
}

void Animation::prepare(int delayMs)
{
    m_timer.start(m_index < 0 ? 0 : std::max(10, delayMs));
    if (lastFrame())
        return;

    const bool rewind = m_index < 0 || m_index + 1 == m_count;
    const bool check = m_index < 0 || m_checked.hasExpired(250);
    if (check)
        m_checked.restart();
    // At most one decode is outstanding. The worker retains its own reader during a file switch.
    auto decode = [reader = m_reader, file = m_file, rewind, check] {
        ImageFrame frame;
        if (check && !file.current())
            frame.error = tr("The file changed during playback. Reopen the file.");
        else if (rewind && !reader->rewind())
            frame.error = tr("Could not restart the animation.");
        else
            frame = reader->next();
        return frame;
    };
    QtConcurrent::run(&m_pool, std::move(decode)).then(this, [this, generation = m_generation](ImageFrame frame) {
        if (generation != m_generation)
            return;
        m_next = std::move(frame);
        if (m_playing && !m_timer.isActive())
            advance();
    });
}

void Animation::advance()
{
    if (!m_playing)
        return;
    if (lastFrame()) {
        m_finished = true;
        setPlaying(false);
        return;
    }
    if (!m_next)
        return;
    auto frame = std::move(*m_next);
    m_next.reset();
    if (!frame.error.isEmpty() || frame.pixels.size() != m_current.size() || frame.frameCount != m_count) {
        stop();
        emit failed(frame.error.isEmpty() ? tr("The animation contains an invalid frame. Check the file.") : frame.error);
        return;
    }
    if (m_index < 0)
        m_repeats = frame.repeats;
    if (++m_index == m_count) {
        m_index = 0;
        if (m_repeats > 0)
            --m_repeats;
    }
    m_current = std::move(frame.pixels);
    prepare(frame.delayMs);
    emit frameReady(m_current);
}
