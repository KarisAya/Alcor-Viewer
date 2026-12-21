#include "videoplayer.h"

#include <QAudioOutput>
#include <QImage>
#include <QMediaPlayer>
#include <QVideoSink>
#include <utility>

void VideoPlayer::open(const QString &path)
{
    stop();
    auto player = new QMediaPlayer(this);
    m_player = player;
    auto sink = new QVideoSink(player);
    player->setAudioOutput(new QAudioOutput(player));
    player->setVideoSink(sink);
    // Check the source for queued notifications that outlive a media switch.
    connect(sink, &QVideoSink::videoFrameChanged, this, [this, player, sink](const QVideoFrame &frame) {
        if (player == m_player && frame.isValid()) {
            m_frame = frame;
            auto size = sink->videoSize();
            emit frameReady(frame, size.isEmpty() ? frame.size() : size);
        }
    });
    connect(player, &QMediaPlayer::errorOccurred, this, [this, player](QMediaPlayer::Error, const QString &reason) {
        if (player == m_player)
            emit failed(reason.isEmpty() ? tr("No video decoder is available.")
                                         : tr("Could not play the video. %1").arg(reason));
    });
    connect(player, &QMediaPlayer::mediaStatusChanged, this, [this, player](QMediaPlayer::MediaStatus status) {
        if (player != m_player)
            return;
        if ((status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia) && !player->hasVideo()) {
            emit failed(tr("This file has no playable video track."));
            return;
        }
        if (status == QMediaPlayer::InvalidMedia) {
            const auto reason = player->errorString();
            emit failed(reason.isEmpty() ? tr("Could not open the video. Check the file and the decoder.")
                                         : tr("Could not open the video. %1").arg(reason));
            return;
        }
    });
    connect(player, &QMediaPlayer::playingChanged, this, [this, player](bool playing) {
        if (player == m_player && !m_scrubbing)
            emit playingChanged(playing);
    });
    emit playerChanged(player);
    if (player != m_player)
        return;
    player->setSource(QUrl::fromLocalFile(path));
    if (player == m_player)
        player->play();
}

void VideoPlayer::stop()
{
    m_scrubbing = m_resume = false;
    m_frame = {};
    if (auto player = std::exchange(m_player, nullptr)) {
        player->disconnect(this);
        player->videoSink()->disconnect(this);
        emit playerChanged(nullptr);
        player->stop();
        player->setSource({});
        player->setVideoSink(nullptr);
        player->setAudioOutput(nullptr);
        player->deleteLater();
    }
}

QImage VideoPlayer::currentImage() const
{
    return m_frame.isValid() ? m_frame.toImage() : QImage{};
}

void VideoPlayer::beginScrub()
{
    if (!m_player || m_scrubbing)
        return;
    m_resume = playing();
    m_scrubbing = true;
    if (m_resume)
        m_player->pause();
}

void VideoPlayer::endScrub()
{
    if (!m_player || !m_scrubbing)
        return;
    m_scrubbing = false;
    if (m_resume)
        m_player->play();
}

bool VideoPlayer::playing() const
{
    return m_player && (m_scrubbing ? m_resume : m_player->isPlaying());
}

void VideoPlayer::toggle()
{
    if (!m_player || m_scrubbing)
        return;
    if (playing()) {
        m_player->pause();
    } else {
        if (m_player->mediaStatus() == QMediaPlayer::EndOfMedia)
            m_player->setPosition(0);
        m_player->play();
    }
}
