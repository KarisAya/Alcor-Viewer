#include "playback.h"

#include <QAudioOutput>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaPlayer>
#include <QSlider>
#include <QStyle>
#include <QToolButton>
#include <QVideoSink>
#include <QMouseEvent>
#include <utility>

namespace {
constexpr int steps = 100000;
QString timestamp(qint64 ms)
{
    const auto s = std::max<qint64>(0, ms / 1000);
    auto result = QStringLiteral("%1:%2").arg((s / 60) % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'));
    if (s >= 3600)
        result.prepend(QString::number(s / 3600) + ':');
    return result;
}

class SeekBar final : public QSlider {
public:
    explicit SeekBar(QWidget *parent) : QSlider(Qt::Horizontal, parent) {}
protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton)
            return;
        setSliderDown(true);
        moveTo(event->position().x());
    }
    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (isSliderDown())
            moveTo(event->position().x());
    }
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && isSliderDown()) {
            moveTo(event->position().x());
            setSliderDown(false);
        }
    }
private:
    void moveTo(qreal x)
    {
        const int handle = style()->pixelMetric(QStyle::PM_SliderLength, nullptr, this);
        setSliderPosition(QStyle::sliderValueFromPosition(minimum(), maximum(), qRound(x) - handle / 2,
                                                          std::max(1, width() - handle), isRightToLeft()));
    }
};
}

Playback::Playback(QWidget *parent) : QWidget(parent)
{
    setObjectName("playback");
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(12, 6, 12, 6);
    row->setSpacing(10);
    m_play = new QToolButton(this);
    m_play->setObjectName("playPause");
    m_play->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_progress = new SeekBar(this);
    m_progress->setObjectName("seek");
    m_progress->setAccessibleName(tr("播放进度"));
    m_progress->setRange(0, steps);
    m_progress->setSingleStep(500);
    m_progress->setPageStep(5000);
    m_time = new QLabel(this);
    m_time->setObjectName("time");
    m_mute = new QToolButton(this);
    m_mute->setObjectName("mute");
    m_volume = new QSlider(Qt::Horizontal, this);
    m_volume->setObjectName("volume");
    m_volume->setAccessibleName(tr("音量"));
    m_volume->setRange(0, 100);
    m_volume->setValue(m_lastVolume);
    m_volume->setMaximumWidth(118);
    m_volume->setMinimumWidth(56);
    m_level = new QLabel(this);
    m_level->setMinimumWidth(fontMetrics().horizontalAdvance("100%"));
    row->addWidget(m_play);
    row->addWidget(m_progress, 1);
    row->addWidget(m_time);
    row->addWidget(m_mute);
    row->addWidget(m_volume);
    row->addWidget(m_level);
    connect(m_play, &QToolButton::clicked, this, &Playback::toggle);
    connect(m_volume, &QSlider::valueChanged, this, &Playback::updateVolume);
    connect(m_mute, &QToolButton::clicked, this, [this] {
        m_volume->setValue(m_volume->value() ? 0 : m_lastVolume);
    });
    connect(m_progress, &QSlider::sliderPressed, this, [this] {
        if (!m_player)
            return;
        m_resume = playing();
        m_scrubbing = true;
        if (m_resume)
            m_player->pause();
    });
    connect(m_progress, &QSlider::sliderMoved, this, [this](int value) {
        if (m_player && m_scrubbing)
            updateTime(m_player->duration() * value / steps);
    });
    connect(m_progress, &QSlider::sliderReleased, this, [this] {
        if (!m_scrubbing || !m_player)
            return;
        const int value = m_progress->sliderPosition();
        m_scrubbing = false;
        seek(value);
        if (m_player && m_resume)
            m_player->play();
    });
    connect(m_progress, &QSlider::actionTriggered, this, [this] {
        if (!m_scrubbing && m_player)
            seek(m_progress->sliderPosition());
    });
    hide();
}

Playback::~Playback() { stop(); }

void Playback::open(const QString &path)
{
    stop();
    m_player = new QMediaPlayer(this);
    m_audio = new QAudioOutput(m_player);
    m_sink = new QVideoSink(m_player);
    m_player->setAudioOutput(m_audio);
    m_player->setVideoSink(m_sink);
    // Check the source for queued notifications that outlive a media switch.
    auto player = m_player;
    connect(m_sink, &QVideoSink::videoFrameChanged, this, [this, player](const QVideoFrame &frame) {
        if (player == m_player && frame.isValid()) {
            auto size = m_sink->videoSize();
            emit frameReady(frame, size.isEmpty() ? frame.size() : size);
        }
    });
    connect(player, &QMediaPlayer::errorOccurred, this, [this, player](QMediaPlayer::Error, const QString &reason) {
        if (player == m_player)
            emit failed(reason.isEmpty() ? tr("没有可用的视频解码器。") : reason);
    });
    connect(player, &QMediaPlayer::mediaStatusChanged, this, [this, player](QMediaPlayer::MediaStatus status) {
        if (player != m_player)
            return;
        if ((status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia) && !player->hasVideo()) {
            emit failed(tr("此文件没有可播放的视频轨道。"));
            return;
        }
        if (status == QMediaPlayer::InvalidMedia) {
            emit failed(player->errorString().isEmpty() ? tr("无法打开视频，请检查文件与解码器。") : player->errorString());
            return;
        }
        syncControls();
    });
    connect(player, &QMediaPlayer::positionChanged, this, [this, player](qint64 value) {
        if (player == m_player && !m_scrubbing)
            updateTime(value);
    });
    connect(player, &QMediaPlayer::playingChanged, this, [this, player](bool playing) {
        if (player == m_player && !m_scrubbing) {
            syncControls();
            emit playingChanged(playing);
        }
    });
    connect(player, &QMediaPlayer::durationChanged, this, &Playback::syncControls);
    connect(player, &QMediaPlayer::seekableChanged, this, &Playback::syncControls);
    connect(player, &QMediaPlayer::hasAudioChanged, this, &Playback::syncControls);
    updateVolume();
    syncControls();
    show();
    player->setSource(QUrl::fromLocalFile(path));
    if (player == m_player)
        player->play();
}

void Playback::stop()
{
    m_scrubbing = m_resume = false;
    m_progress->setSliderDown(false);
    if (auto player = std::exchange(m_player, nullptr)) {
        player->disconnect(this);
        m_sink->disconnect(this);
        m_audio->setMuted(true);
        player->stop();
        player->setVideoSink(nullptr);
        player->setAudioOutput(nullptr);
        m_audio = nullptr;
        m_sink = nullptr;
        player->deleteLater();
    }
    hide();
}

bool Playback::playing() const
{
    return m_player && (m_scrubbing ? m_resume : m_player->isPlaying());
}

void Playback::toggle()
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

void Playback::seek(int value)
{
    if (m_player && m_player->isSeekable()) {
        const qint64 position = m_player->duration() * value / steps;
        m_player->setPosition(position);
        updateTime(position);
    }
}

void Playback::syncControls()
{
    if (!m_player)
        return;
    m_play->setText(playing() ? tr("暂停") : tr("播放"));
    m_play->setIcon(style()->standardIcon(playing() ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    m_volume->setEnabled(m_player->hasAudio());
    m_mute->setEnabled(m_player->hasAudio());
    m_level->setEnabled(m_player->hasAudio());
    m_progress->setEnabled(m_player->isSeekable() && m_player->duration() > 0);
    if (!m_scrubbing)
        updateTime(m_player->position());
}

void Playback::updateTime(qint64 position)
{
    if (!m_player)
        return;
    const auto duration = m_player->duration();
    if (!m_scrubbing)
        m_progress->setValue(duration > 0 ? int(steps * position / duration) : 0);
    m_time->setText(timestamp(position) + " / " + (duration > 0 ? timestamp(duration) : "--:--"));
}

void Playback::updateVolume()
{
    const auto value = m_volume->value();
    if (value > 0)
        m_lastVolume = value;
    if (m_audio) {
        m_audio->setVolume(value / 100.0f);
        m_audio->setMuted(!value);
    }
    m_mute->setIcon(style()->standardIcon(value ? QStyle::SP_MediaVolume : QStyle::SP_MediaVolumeMuted));
    m_mute->setToolTip(value ? tr("静音") : tr("取消静音"));
    m_mute->setAccessibleName(m_mute->toolTip());
    m_level->setText(QString::number(value) + '%');
}
