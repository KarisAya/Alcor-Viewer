#include "videocontrols.h"
#include "media/videoplayer.h"
#include "ui/controls.h"

#include <QAudioOutput>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaPlayer>
#include <QSlider>
#include <QWheelEvent>
#include <QToolButton>
#include <algorithm>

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

VideoControls::VideoControls(VideoPlayer &video, QWidget *parent) : QFrame(parent), m_video(video)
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
    m_play = button(this, "playPause", Symbol::Play, tr("Play"));
    m_back = button(this, "rewind", Symbol::Back10, tr("Skip back 10 seconds"));
    m_ahead = button(this, "forward", Symbol::Ahead30, tr("Skip forward 30 seconds"));
    m_progress = new Controls::Slider(this);
    m_progress->setObjectName("seek");
    m_progress->setAccessibleName(tr("Playback position"));
    m_progress->setRange(0, steps);
    m_progress->setSingleStep(500);
    m_progress->setPageStep(5000);
    m_time = new QLabel(this);
    m_time->setObjectName("time");
    m_duration = new QLabel(this);
    m_duration->setObjectName("duration");
    m_mute = button(this, "mute", Symbol::Volume, tr("Mute"));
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
    m_volumeIcon = button(m_volumePanel, "volumeMute", Symbol::Volume, tr("Mute"));
    m_volume = new Controls::Slider(m_volumePanel);
    m_volume->setObjectName("volume");
    m_volume->setAccessibleName(tr("Volume"));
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
    connect(&m_idle, &QTimer::timeout, this, &VideoControls::dismiss);
    connect(&m_closeVolume, &QTimer::timeout, m_volumePanel, &QWidget::hide);
    connect(m_back, &QToolButton::clicked, this, [this] { jump(-10000); });
    connect(m_ahead, &QToolButton::clicked, this, [this] { jump(30000); });
    connect(m_volumeIcon, &QToolButton::clicked, m_mute, &QToolButton::click);
    parent->installEventFilter(this);
    m_mute->installEventFilter(this);
    m_volumePanel->installEventFilter(this);
    connect(m_play, &QToolButton::clicked, &m_video, &VideoPlayer::toggle);
    connect(&m_video, &VideoPlayer::playerChanged, this, &VideoControls::bind);
    connect(&m_video, &VideoPlayer::playingChanged, this, &VideoControls::syncControls);
    connect(m_volume, &QSlider::valueChanged, this, &VideoControls::updateVolume);
    connect(m_mute, &QToolButton::clicked, this, [this] {
        m_volume->setValue(m_volume->value() ? 0 : m_lastVolume);
    });
    connect(m_progress, &QSlider::sliderPressed, &m_video, &VideoPlayer::beginScrub);
    connect(m_progress, &QSlider::sliderMoved, this, [this](int value) {
        if (m_player && m_video.scrubbing())
            updateTime(m_player->duration() * value / steps);
    });
    connect(m_progress, &QSlider::sliderReleased, this, [this] {
        if (!m_video.scrubbing() || !m_player)
            return;
        seek(m_progress->sliderPosition());
        m_video.endScrub();
    });
    connect(m_progress, &QSlider::actionTriggered, this, [this] {
        if (!m_video.scrubbing() && m_player)
            seek(m_progress->sliderPosition());
    });
    for (auto slider : {m_volume, m_progress}) {
        connect(slider, &QSlider::sliderReleased, this, [this] {
            pointerMoved(m_pointer);
        });
    }
    hide();
}

VideoControls::~VideoControls()
{
    delete m_volumePanel;
}

void VideoControls::positionControls()
{
    const auto area = parentWidget()->size();
    const int width = std::min(820, area.width() - 32);
    const int gap = window()->isFullScreen() ? 60 : 18;
    setGeometry((area.width() - width) / 2, area.height() - height() - gap, width, height());
    layout()->activate();
    const int center = x() + m_mute->geometry().center().x();
    m_volumePanel->move(std::max(8, center - m_volumePanel->width() / 2), y() - m_volumePanel->height() - 3);
}

void VideoControls::pointerMoved(QPoint position)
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
    if (geometry().contains(position) || onVolume || m_video.scrubbing() || m_volume->isSliderDown())
        m_idle.stop();
    else
        m_idle.start();
}

void VideoControls::dismiss()
{
    if (m_video.scrubbing() || m_volume->isSliderDown())
        return;
    m_idle.stop();
    m_closeVolume.stop();
    m_volumePanel->hide();
    hide();
}

bool VideoControls::eventFilter(QObject *object, QEvent *event)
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

void VideoControls::wheelEvent(QWheelEvent *event)
{
    // Never let unhandled wheel events on the bar zoom the underlying video.
    event->accept();
}

void VideoControls::jump(qint64 delta)
{
    if (m_player && m_player->isSeekable())
        m_player->setPosition(std::clamp<qint64>(m_player->position() + delta, 0, m_player->duration()));
}

void VideoControls::bind(QMediaPlayer *player)
{
    if (m_player)
        m_player->disconnect(this);
    m_player = player;
    m_pointer = {-1, -1};
    m_progress->setSliderDown(false);
    m_volume->setSliderDown(false);
    dismiss();
    if (!m_player)
        return;
    connect(player, &QMediaPlayer::positionChanged, this, [this, player](qint64 value) {
        if (player == m_player && !m_video.scrubbing())
            updateTime(value);
    });
    connect(player, &QMediaPlayer::durationChanged, this, &VideoControls::syncControls);
    connect(player, &QMediaPlayer::seekableChanged, this, &VideoControls::syncControls);
    connect(player, &QMediaPlayer::hasAudioChanged, this, &VideoControls::syncControls);
    updateVolume();
    syncControls();
    positionControls();
}

void VideoControls::seek(int value)
{
    if (m_player && m_player->isSeekable()) {
        const qint64 position = m_player->duration() * value / steps;
        m_player->setPosition(position);
        updateTime(position);
    }
}

void VideoControls::syncControls()
{
    if (!m_player)
        return;
    m_play->setAccessibleName(m_video.playing() ? tr("Pause") : tr("Play"));
    m_play->setToolTip(Controls::toolTip(m_play->accessibleName(), Qt::Key_Space));
    m_play->setIcon(Controls::icon(m_video.playing() ? Symbol::Pause : Symbol::Play));
    if (!m_player->hasAudio())
        m_volumePanel->hide();
    m_volume->setEnabled(m_player->hasAudio());
    m_mute->setEnabled(m_player->hasAudio());
    m_level->setEnabled(m_player->hasAudio());
    m_progress->setEnabled(m_player->isSeekable() && m_player->duration() > 0);
    m_back->setEnabled(m_progress->isEnabled());
    m_ahead->setEnabled(m_progress->isEnabled());
    if (!m_video.scrubbing())
        updateTime(m_player->position());
}

void VideoControls::updateTime(qint64 position)
{
    if (!m_player)
        return;
    const auto duration = m_player->duration();
    if (!m_video.scrubbing())
        m_progress->setValue(duration > 0 ? int(steps * position / duration) : 0);
    m_time->setText(timestamp(position));
    m_duration->setText(duration > 0 ? timestamp(duration) : "--:--");
}

void VideoControls::updateVolume()
{
    const auto value = m_volume->value();
    if (value > 0)
        m_lastVolume = value;
    if (m_player && m_player->audioOutput()) {
        auto audio = m_player->audioOutput();
        audio->setVolume(value / 100.0f);
        audio->setMuted(!value);
    }
    for (auto icon : {m_mute, m_volumeIcon}) {
        icon->setIcon(Controls::icon(value ? Symbol::Volume : Symbol::Muted));
        icon->setToolTip(value ? tr("Mute") : tr("Unmute"));
        icon->setAccessibleName(icon->toolTip());
    }
    m_level->setText(QString::number(value) + '%');
}
