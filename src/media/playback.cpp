#include "playback.h"
#include "ui/controls.h"

#include <QAudioOutput>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaPlayer>
#include <QSlider>
#include <QWheelEvent>
#include <QToolButton>
#include <QVideoSink>
#include <algorithm>
#include <utility>

using Controls::Symbol;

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
}

Playback::Playback(QWidget *parent) : QFrame(parent)
{
    setObjectName("playback");
    setFixedHeight(50);
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(6, 4, 14, 4);
    row->setSpacing(5);
    auto button = [](QWidget *host, const char *name, Symbol icon, const QString &text) {
        auto control = new QToolButton(host);
        control->setObjectName(name);
        control->setToolTip(text);
        control->setAccessibleName(text);
        control->setIcon(Controls::icon(icon));
        control->setFixedSize(36, 36);
        control->setIconSize({21,21});
        control->setFocusPolicy(Qt::TabFocus);
        return control;
    };
    m_play = button(this, "playPause", Symbol::Play, tr("播放"));
    m_back = button(this, "rewind", Symbol::Back10, tr("后退 10 秒"));
    m_ahead = button(this, "forward", Symbol::Ahead30, tr("前进 30 秒"));
    m_progress = new Controls::Slider(this);
    m_progress->setObjectName("seek");
    m_progress->setAccessibleName(tr("播放进度"));
    m_progress->setRange(0, steps);
    m_progress->setSingleStep(500);
    m_progress->setPageStep(5000);
    m_time = new QLabel(this);
    m_time->setObjectName("time");
    m_duration = new QLabel(this);
    m_duration->setObjectName("duration");
    m_mute = button(this, "mute", Symbol::Volume, tr("静音"));
    row->addWidget(m_play);
    row->addWidget(m_back);
    row->addWidget(m_ahead);
    row->addWidget(m_mute);
    row->addWidget(m_time);
    row->addWidget(m_progress, 1);
    row->addWidget(m_duration);

    // The flyout is a sibling so the transparent space above the bar remains interactive.
    m_volumePanel = new QFrame(parent);
    m_volumePanel->setObjectName("volumePanel");
    m_volumePanel->setFixedSize(260, 46);
    m_volumePanel->hide();
    auto volumeRow = new QHBoxLayout(m_volumePanel);
    volumeRow->setContentsMargins(6, 3, 12, 3);
    volumeRow->setSpacing(5);
    m_volumeIcon = button(m_volumePanel, "volumeMute", Symbol::Volume, tr("静音"));
    m_volume = new Controls::Slider(m_volumePanel);
    m_volume->setObjectName("volume");
    m_volume->setAccessibleName(tr("音量"));
    m_volume->setRange(0, 100);
    m_volume->setValue(m_lastVolume);
    m_level = new QLabel(m_volumePanel);
    m_level->setMinimumWidth(fontMetrics().horizontalAdvance("100%"));
    m_level->setAlignment(Qt::AlignCenter);
    volumeRow->addWidget(m_volumeIcon);
    volumeRow->addWidget(m_volume, 1);
    volumeRow->addWidget(m_level);
    m_idle.setSingleShot(true);
    m_idle.setInterval(2500);
    m_closeVolume.setSingleShot(true);
    m_closeVolume.setInterval(240);
    connect(&m_idle, &QTimer::timeout, this, &Playback::dismiss);
    connect(&m_closeVolume, &QTimer::timeout, m_volumePanel, &QWidget::hide);
    connect(m_back, &QToolButton::clicked, this, [this] { jump(-10000); });
    connect(m_ahead, &QToolButton::clicked, this, [this] { jump(30000); });
    connect(m_volumeIcon, &QToolButton::clicked, m_mute, &QToolButton::click);
    parent->installEventFilter(this);
    m_mute->installEventFilter(this);
    m_volumePanel->installEventFilter(this);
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
    for (auto slider : {m_volume, m_progress}) {
        connect(slider, &QSlider::sliderReleased, this, [this] {
            pointerMoved(m_pointer);
        });
    }
    hide();
}

Playback::~Playback()
{
    stop();
    delete m_volumePanel;
}

void Playback::positionControls()
{
    const auto area = parentWidget()->size();
    const int width = std::min(820, area.width() - 32);
    const int gap = window()->isFullScreen() ? 60 : 18;
    setGeometry((area.width() - width) / 2, area.height() - height() - gap, width, height());
    layout()->activate();
    const int center = x() + m_mute->geometry().center().x();
    m_volumePanel->move(std::max(8, center - m_volumePanel->width() / 2), y() - m_volumePanel->height() - 3);
}

void Playback::pointerMoved(QPoint position)
{
    if (!m_player)
        return;
    m_pointer = position;
    if (!parentWidget()->rect().contains(position) || !parentWidget()->isVisible()) {
        dismiss();
        return;
    }
    if (isHidden()) {
        show();
        raise();
        positionControls();
    }
    const bool onSpeaker = m_mute->isEnabled() && m_mute->geometry().contains(position - pos());
    const bool onVolume = m_volumePanel->isVisible() && m_volumePanel->geometry().contains(position);
    if (onSpeaker || onVolume || m_volume->isSliderDown()) {
        m_closeVolume.stop();
        if (m_volumePanel->isHidden()) {
            m_volumePanel->show();
            m_volumePanel->raise();
        }
    } else if (m_volumePanel->isVisible() && !m_closeVolume.isActive()) {
        m_closeVolume.start();
    }
    if (geometry().contains(position) || onVolume || m_scrubbing || m_volume->isSliderDown())
        m_idle.stop();
    else
        m_idle.start();
}

void Playback::dismiss()
{
    if (m_scrubbing || m_volume->isSliderDown())
        return;
    m_idle.stop();
    m_closeVolume.stop();
    m_volumePanel->hide();
    hide();
}

bool Playback::eventFilter(QObject *object, QEvent *event)
{
    if (object == parentWidget()) {
        if (event->type() == QEvent::Resize)
            positionControls();
        else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide)
            pointerMoved({-1, -1});
    } else if (event->type() == QEvent::Wheel && m_mute->isEnabled()) {
        auto wheel = static_cast<QWheelEvent *>(event);
        m_volume->setValue(m_volume->value() + qRound(wheel->angleDelta().y() / 24.));
        wheel->accept();
        return true;
    }
    return QFrame::eventFilter(object, event);
}

void Playback::wheelEvent(QWheelEvent *event)
{
    // Never let unhandled wheel events on the bar zoom the underlying video.
    event->accept();
}

void Playback::jump(qint64 delta)
{
    if (m_player && m_player->isSeekable())
        m_player->setPosition(std::clamp<qint64>(m_player->position() + delta, 0, m_player->duration()));
}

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
    positionControls();
    player->setSource(QUrl::fromLocalFile(path));
    if (player == m_player)
        player->play();
}

void Playback::stop()
{
    m_scrubbing = m_resume = false;
    m_pointer = {-1, -1};
    m_progress->setSliderDown(false);
    m_volume->setSliderDown(false);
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
    dismiss();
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
    m_play->setAccessibleName(playing() ? tr("暂停") : tr("播放"));
    m_play->setToolTip(m_play->accessibleName() + tr("  空格"));
    m_play->setIcon(Controls::icon(playing() ? Symbol::Pause : Symbol::Play));
    if (!m_player->hasAudio())
        m_volumePanel->hide();
    m_volume->setEnabled(m_player->hasAudio());
    m_mute->setEnabled(m_player->hasAudio());
    m_level->setEnabled(m_player->hasAudio());
    m_progress->setEnabled(m_player->isSeekable() && m_player->duration() > 0);
    m_back->setEnabled(m_progress->isEnabled());
    m_ahead->setEnabled(m_progress->isEnabled());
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
    m_time->setText(timestamp(position));
    m_duration->setText(duration > 0 ? timestamp(duration) : "--:--");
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
    for (auto icon : {m_mute, m_volumeIcon}) {
        icon->setIcon(Controls::icon(value ? Symbol::Volume : Symbol::Muted));
        icon->setToolTip(value ? tr("静音") : tr("取消静音"));
        icon->setAccessibleName(icon->toolTip());
    }
    m_level->setText(QString::number(value) + '%');
}
