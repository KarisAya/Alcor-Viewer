#include "mainwindow.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDropEvent>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHoverEvent>
#include <QMediaPlayer>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QStandardPaths>
#include <QToolButton>
#include <QWindow>

#include "canvas/canvas.h"
#include "controls.h"
#include "media/playback.h"
#include "ui_mainwindow.h"
#include "viewbar.h"

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

using Controls::Symbol;

namespace {
QPixmap viewerMark(qreal dpr) {
    QPixmap mark(qRound(84 * dpr), qRound(84 * dpr));
    mark.setDevicePixelRatio(dpr);
    mark.fill(Qt::transparent);
    QPainter painter(&mark);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    QLinearGradient sky(10, 5, 74, 78);
    sky.setColorAt(0, QColor(26, 47, 88));
    sky.setColorAt(1, QColor(20, 117, 131));
    painter.setBrush(sky);
    painter.drawRoundedRect(QRectF(2, 2, 80, 80), 19, 19);
    painter.setBrush(QColor(134, 230, 216));
    painter.drawPolygon(QPolygonF{{12, 64}, {36, 24}, {46, 41}, {52, 32}, {72, 64}});
    painter.setBrush(QColor(253, 236, 164));
    painter.drawEllipse(QPointF(57, 21), 5, 5);
    painter.setBrush(QColor(30, 87, 118));
    painter.drawPolygon(QPolygonF{{28, 64}, {37, 48}, {46, 64}});
    return mark;
}

QString droppedFile(const QMimeData* data) {
    const auto urls = data->urls();
    if(urls.size() == 1 && urls.first().isLocalFile() && !QFileInfo(urls.first().toLocalFile()).isDir())
        return urls.first().toLocalFile();
    return {};
}
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()) {
#ifdef Q_OS_WIN
    // A single client-drawn title bar keeps Windows from painting a second
    // caption on activation. Set the flag before the native window is created.
    setWindowFlag(Qt::FramelessWindowHint);
#endif
    ui->setupUi(this);
    setAcceptDrops(true);
    const auto mark = viewerMark(devicePixelRatioF());
    ui->mark->setPixmap(mark);
    setWindowIcon(QIcon(mark));
    auto font = ui->heading->font();
    font.setPointSizeF(std::max(16.0, font.pointSizeF() * 1.75));
    font.setWeight(QFont::DemiBold);
    ui->heading->setFont(font);
    setStyleSheet(Controls::viewerStyle());
#ifdef Q_OS_WIN
    setupWindowButtons();
#endif
    connect(ui->choose, &QPushButton::clicked, this, &MainWindow::chooseFile);
    m_caption = new QLabel(ui->header);
    m_caption->setObjectName("caption");
    m_caption->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_caption->setTextFormat(Qt::PlainText);
    m_caption->setAlignment(Qt::AlignCenter);
    m_notice = new QLabel(ui->pages);
    m_notice->setObjectName("notice");
    m_notice->setTextFormat(Qt::PlainText);
    m_notice->setWordWrap(true);
    m_notice->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_notice->hide();
    m_noticeTimer.setSingleShot(true);
    connect(&m_noticeTimer, &QTimer::timeout, m_notice, &QWidget::hide);
    m_canvas = new Canvas(m_plugins, ui->pages);
    ui->pages->addWidget(m_canvas);
    m_playback = new Playback(m_canvas);
    setupActions();
    setupPlugins();
    m_footer = new ViewBar(m_canvas, m_fit, m_original, m_zoomOut, m_zoomIn, m_fullscreen, ui->centralwidget);
    ui->centralwidget->setAttribute(Qt::WA_Hover);
    ui->centralwidget->installEventFilter(this);
    ui->header->installEventFilter(this);
    ui->pages->installEventFilter(this);
    ui->tools->installEventFilter(this);
    ui->extensions->installEventFilter(this);
    connect(&m_directory, &DirectoryIndex::changed, this, [this] {
        refresh();
        if(!m_directory.error().isEmpty()) notify(m_directory.error());
        prefetch();
    });
    connect(&m_directory, &DirectoryIndex::afterRemoval, this, [this](const QString& path) {
        if(!path.isEmpty())
            load(path);
        else
            reset();
    });
    m_detailDelay.setSingleShot(true);
    m_detailDelay.setInterval(140);
    connect(&m_detailDelay, &QTimer::timeout, this, &MainWindow::refine);
    connect(m_canvas, &Canvas::viewChanged, this, &MainWindow::updateView);
    connect(m_canvas, &Canvas::contextRequested, this, &MainWindow::contextMenu);
    connect(&m_animation, &Animation::failed, this, &MainWindow::fail);
    connect(&m_animation, &Animation::frameReady, this, [this](const QImage& frame) {
        m_canvas->setImage(frame, frame.size());
    });
    connect(&m_animation, &Animation::playingChanged, this, [this](bool playing) {
        m_media.playing = playing;
        m_plugins.update(Alcor::Event::Playback, m_media);
        refresh();
    });
    connect(m_playback, &Playback::failed, this, &MainWindow::fail);
    connect(m_playback, &Playback::playingChanged, this, [this](bool playing) {
        m_media.playing = playing;
        m_plugins.update(Alcor::Event::Playback, m_media);
        refresh();
    });
    connect(m_playback, &Playback::frameReady, this, [this](const QVideoFrame& frame, QSize size) {
        m_canvas->setVideo(frame, size);
        if(!m_media.ready || size != m_media.pixelSize) ready(size);
    });
    refresh();
    ui->choose->setFocus();
}

MainWindow::~MainWindow() {
    m_images.reset();
    m_playback->stop();
    m_plugins.shutdown();
    // The canvas uses the plugin manager, whose lifetime ends before the QObject children.
    delete m_playback;
    delete m_canvas;
}

void MainWindow::setupActions() {
    auto add = [this](const QString& id, const QString& title, QKeySequence key, auto slot, std::optional<Symbol> symbol = {}) {
        auto action = new QAction(title, this);
        action->setObjectName(id);
        if(symbol) action->setIcon(Controls::icon(*symbol));
        action->setShortcut(key);
        action->setToolTip(key.isEmpty() ? title : title + "  " + key.toString(QKeySequence::NativeText));
        connect(action, &QAction::triggered, this, slot);
        addAction(action);
        return action;
    };
    add("file.open", tr("打开文件"), QKeySequence::Open, &MainWindow::chooseFile);
    m_previous = add("media.previous", tr("上一个"), Qt::Key_Left, [this] { navigate(-1); }, Symbol::Previous);
    m_next = add("media.next", tr("下一个"), Qt::Key_Right, [this] { navigate(1); }, Symbol::Next);
    auto arrow = [this](const char* name, QAction* action) {
        auto button = new QToolButton(ui->pages);
        button->setObjectName(name);
        button->setDefaultAction(action);
        button->setFixedSize(40, 60);
        button->setIconSize({24, 24});
        button->setFocusPolicy(Qt::NoFocus);
        button->hide();
        return button;
    };
    m_back = arrow("previous", m_previous);
    m_forward = arrow("next", m_next);
    m_fit = add("view.fit", tr("适应窗口"), QKeySequence("Ctrl+0"), [this] { m_canvas->fit(); }, Symbol::Fit);
    m_original = add("view.original", tr("原始大小"), QKeySequence("Ctrl+1"), [this] { m_canvas->original(); }, Symbol::Original);
    m_zoomIn = add("view.zoomIn", tr("放大"), QKeySequence::ZoomIn, [this] { m_canvas->zoom(1.2); }, Symbol::ZoomIn);
    m_zoomOut = add("view.zoomOut", tr("缩小"), QKeySequence::ZoomOut, [this] { m_canvas->zoom(1 / 1.2); }, Symbol::ZoomOut);
    m_fullscreen = add("view.fullscreen", tr("全屏"), Qt::Key_F11, &MainWindow::toggleFullscreen, Symbol::Fullscreen);
    add("view.escape", tr("退出全屏"), Qt::Key_Escape, [this] {
        if(isFullScreen()) toggleFullscreen();
    });
    m_play = add("video.toggle", tr("播放或暂停"), Qt::Key_Space, [this] { m_playback->toggle(); });
    m_animationPlay = add("animation.toggle", tr("暂停动图"), Qt::Key_Space, [this] { m_animation.toggle(); }, Symbol::Pause);
    auto command = [this, add](const QString& id, const QString& title, Symbol symbol, QKeySequence key = {}) {
        auto action = add(id, title, key, [this, id] { fileCommand(id, m_menuSerial ? m_menuSerial : m_media.serial); }, symbol);
        m_fileActions.append(action);
        return action;
    };
    auto copy = command("file.copy", tr("复制"), Symbol::Copy, QKeySequence::Copy);
    auto trash = command("file.trash", tr("删除"), Symbol::Trash, QKeySequence::Delete);
    command("file.copyPath", tr("复制为路径"), Symbol::Path, QKeySequence("Ctrl+Shift+C"));
    auto save = command("file.saveAs", tr("另存为…"), Symbol::Save, QKeySequence::SaveAs);
    command("file.reveal", tr("打开文件所在位置"), Symbol::Folder);
    ui->tools->addActions({copy, trash, save, m_animationPlay});
}

void MainWindow::setupPlugins() {
    const auto userDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/extensions";
    m_plugins.discover({QCoreApplication::applicationDirPath() + "/extensions", userDir});
    m_plugins.setImageProvider([this](PluginManager::ImageReply reply) {
        if(m_media.isAnimation()) {
            const auto image = m_animation.currentImage();
            reply(image, image.isNull() ? tr("无法读取当前动图帧。") : QString{});
        } else if(m_media.isVideo()) {
            const auto image = m_canvas->videoFrameImage();
            reply(image, image.isNull() ? tr("无法读取当前视频帧。") : QString{});
        } else {
            fullImage(std::move(reply));
        }
    });
    connect(&m_plugins, &PluginManager::message, this, &MainWindow::notify);
    const auto commands = m_plugins.commands("toolbar.topLeft");
    ui->tools->addActions(commands);
    for(auto command : commands) {
        if(auto button = qobject_cast<QToolButton*>(ui->tools->widgetForAction(command)))
            button->setToolButtonStyle(command->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
    }
    auto menu = new QMenu(tr("插件"), this);
    Controls::styleMenu(menu);
    menu->setToolTipsVisible(true);
    menu->addSection(tr("勾选以启用信任的本地插件"));
    menu->addActions(m_plugins.switches());
    if(m_plugins.switches().isEmpty()) menu->addAction(tr("未发现可用插件"))->setEnabled(false);
    for(const auto& error : m_plugins.problems()) menu->addAction(error)->setEnabled(false);
    menu->addSeparator();
    menu->addAction(tr("打开插件目录…"), this, [this, userDir] {
        if(!QDir().mkpath(userDir) || !QDesktopServices::openUrl(QUrl::fromLocalFile(userDir)))
            notify(tr("未能打开插件目录。%1").arg(QDir::toNativeSeparators(userDir)));
    });
    ui->extensions->setIcon(Controls::icon(Symbol::Extensions));
    ui->extensions->setMenu(menu);
}

void MainWindow::chooseFile() {
    const auto path = QFileDialog::getOpenFileName(
        this, tr("打开静态图片、动图或视频"), m_media.filePath.isEmpty() ? QString() : QFileInfo(m_media.filePath).absolutePath(),
        MediaFiles::dialogFilter());
    if(!path.isEmpty()) open(path);
}

void MainWindow::open(const QString& path) {
    if(path.isEmpty()) return;
    const auto absolute = QFileInfo(path).absoluteFilePath();
    m_directory.scan(absolute);
    load(absolute);
}

void MainWindow::navigate(int step) {
    const auto path = m_directory.step(step);
    if(!path.isEmpty()) load(path);
}

void MainWindow::reset() {
    m_detailDelay.stop();
    m_images.reset();
    m_animation.stop();
    m_playback->stop();
    m_canvas->clear();
    m_decoded = {};
    m_requestedSize = {};
    m_file = {};
    const auto serial = m_media.serial + 1;
    m_media = {};
    m_media.serial = serial;
    m_noticeTimer.stop();
    m_notice->hide();
    ui->pages->setCurrentWidget(ui->welcome);
    ui->heading->setText("Alcor-Viewer");
    ui->hint->setText(tr("拖入静态图片、动图或视频，使用 ← → 浏览同目录文件"));
    ui->choose->show();
    setWindowTitle("Alcor-Viewer");
    refresh();
}

void MainWindow::load(const QString& path) {
    reset();
    m_media.filePath = path;
    const auto candidate = MediaFiles::kind(path);
    // The background reader decides whether this is a still or a sequence.
    m_media.kind = candidate == Alcor::Kind::Image ? Alcor::Kind::None : candidate;
    m_plugins.update(Alcor::Event::Changed, m_media);
    const auto name = QFileInfo(path).fileName();
    setWindowTitle(name + QStringLiteral("  —  Alcor-Viewer"));
    ui->heading->setText(tr("正在打开 %1").arg(name));
    ui->hint->clear();
    ui->choose->hide();
    updateCaption();
    m_file = FileStamp::read(path);
    if(!m_file.valid()) {
        fail(tr("文件不存在或无法访问。"));
        return;
    }
    if(m_media.kind == Alcor::Kind::Video) {
        m_playback->open(path);
        refresh();
    } else if(candidate == Alcor::Kind::Image) {
        m_images.request(m_file, targetSize(), [this, serial = m_media.serial](const Decoded& image) {
            if(m_media.serial != serial) return;
            if(image.pixels.isNull() || !m_file.current()) {
                fail(image.error.isEmpty() ? tr("文件已经变化，请重新打开。") : image.error);
                return;
            }
            m_media.kind = image.animated() ? Alcor::Kind::Animation : Alcor::Kind::Image;
            if(image.animated()) {
                m_animation.start(m_file, image, m_images.budget());
                m_media.playing = m_animation.playing();
            } else {
                m_decoded = image;
            }
            m_canvas->setImage(image.pixels, image.original);
            ready(image.original);
            if(image.limited) notify(tr("原图超出解码上限，正在显示预览。可另存原文件。"));
            prefetch();
        });
    } else {
        fail(tr("暂不支持此文件类型。"));
    }
}

void MainWindow::fail(const QString& reason) {
    m_animation.stop();
    m_playback->stop();
    m_canvas->clear();
    m_media.ready = m_media.playing = false;
    m_media.pixelSize = {};
    m_decoded = {};
    m_plugins.update(Alcor::Event::Changed, m_media);
    ui->choose->show();
    ui->heading->setText(tr("无法打开 %1").arg(QFileInfo(m_media.filePath).fileName()));
    ui->hint->setText(reason + tr("\n可使用方向键切换文件，或重新选择文件。"));
    ui->pages->setCurrentWidget(ui->welcome);
    m_back->raise();
    m_forward->raise();
    refresh();
}

void MainWindow::ready(QSize size) {
    m_media.pixelSize = size;
    ui->pages->setCurrentWidget(m_canvas);
    m_back->raise();
    m_forward->raise();
    m_canvas->setFocus();
    m_media.ready = true;
    m_media.mediaToView = m_canvas->view().transform();
    m_media.viewport = m_canvas->size();
    m_footer->setFile(QFileInfo(m_media.filePath).suffix().toUpper(), size, m_file.bytes, m_media.kind);
    if(m_media.isImage() && !m_decoded.full()) m_detailDelay.start();
    m_plugins.update(Alcor::Event::Ready, m_media);
    refresh();
}

void MainWindow::refresh() {
    m_previous->setEnabled(m_directory.canStep(-1));
    m_next->setEnabled(m_directory.canStep(1));
    m_footer->setPosition(m_directory.position(), m_directory.count());
    for(auto action : std::as_const(m_fileActions)) {
        action->setEnabled(m_media.ready);
        action->setVisible(m_media.ready);
    }
    m_play->setEnabled(m_playback->player() != nullptr);
    m_animationPlay->setVisible(m_media.isAnimation());
    m_animationPlay->setEnabled(m_media.isAnimation());
    if(m_media.isAnimation()) {
        m_animationPlay->setText(m_media.playing ? tr("暂停动图") : tr("播放动图"));
        m_animationPlay->setIcon(Controls::icon(m_media.playing ? Symbol::Pause : Symbol::Play));
        m_animationPlay->setToolTip(m_animationPlay->text() + tr("  空格"));
    }
    for(auto action : {m_fit, m_original, m_zoomIn, m_zoomOut}) action->setEnabled(m_media.ready);
    m_footer->setPreview(m_media.isImage() && !m_decoded.full() ? (m_decoded.limited ? tr("预览（已达解码上限）") : tr("预览"))
                                                                : QString());
    if(m_media.ready) m_footer->updateZoom();
    updateCaption();
    updateChrome();
    showNavigation();
}

void MainWindow::updateView() {
    if(!m_media.ready) return;
    m_media.mediaToView = m_canvas->view().transform();
    m_media.viewport = m_canvas->size();
    m_plugins.update(Alcor::Event::View, m_media);
    if(m_media.isImage() && !m_decoded.full()) m_detailDelay.start();
    m_footer->updateZoom();
}

QSize MainWindow::targetSize() const {
    return (ui->pages->size() * devicePixelRatioF()).expandedTo({256, 256});
}

void MainWindow::refine() {
    if(!m_media.isImage() || m_decoded.full()) return;
    const auto desired = m_media.pixelSize * std::min(1.0, m_canvas->view().ratio());
    if(desired.width() <= m_decoded.pixels.width() + 1 && desired.height() <= m_decoded.pixels.height() + 1) return;
    if(m_requestedSize.width() >= desired.width() && m_requestedSize.height() >= desired.height()) return;
    m_requestedSize = desired;
    m_images.request(m_file, desired, [this, serial = m_media.serial](const Decoded& image) {
        if(m_media.serial != serial || !m_media.isImage()) return;
        if(!image.error.isEmpty()) {
            notify(tr("保留预览。%1").arg(image.error));
            return;
        }
        if((image.pixels.width() > m_decoded.pixels.width() || image.pixels.height() > m_decoded.pixels.height()) &&
           m_file.current()) {
            m_decoded = image;
            m_canvas->setImage(image.pixels, image.original);
            refresh();
        }
        if(image.limited) notify(tr("已达到单次解码上限，继续显示预览。"));
    });
}

void MainWindow::prefetch() {
    if((m_media.isImage() || m_media.isAnimation()) && !m_directory.busy())
        m_images.prefetch(m_directory.neighbours(), targetSize());
}

void MainWindow::notify(const QString& text) {
    m_notice->setText(text);
    m_notice->show();
    m_notice->raise();
    positionOverlays();
    m_noticeTimer.start(6000);
}

void MainWindow::toggleFullscreen() {
    if(isFullScreen()) {
        m_wasMaximized ? showMaximized() : showNormal();
    } else {
        m_wasMaximized = isMaximized();
        showFullScreen();
    }
}

void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if(event->type() == QEvent::WindowStateChange && m_fullscreen) {
        if(m_maximize) {
            m_maximize->setIcon(Controls::icon(isMaximized() ? Symbol::RestoreWindow : Symbol::Maximize));
            m_maximize->setToolTip(isMaximized() ? tr("还原") : tr("最大化"));
            m_maximize->setAccessibleName(m_maximize->toolTip());
        }
        m_fullscreen->setText(isFullScreen() ? tr("退出全屏") : tr("全屏"));
        m_fullscreen->setToolTip(m_fullscreen->text() + "  F11");
        m_fullscreen->setIcon(Controls::icon(isFullScreen() ? Symbol::Restore : Symbol::Fullscreen));
        m_pointer = {-1, -1};
        updateChrome();
    }
}

#ifdef Q_OS_WIN
void MainWindow::setupWindowButtons() {
    ui->headerLayout->setContentsMargins(8, 0, 0, 0);
    auto buttons = new QWidget(ui->header);
    buttons->setObjectName("windowButtons");
    auto row = new QHBoxLayout(buttons);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    ui->headerLayout->addWidget(buttons);
    auto addButton = [this, row, buttons](const char* id, const QString& title, Symbol symbol, auto action) {
        auto button = new QToolButton(buttons);
        button->setObjectName(id);
        button->setFixedSize(46, ui->header->height());
        button->setIconSize({15, 15});
        button->setIcon(Controls::icon(symbol));
        button->setAccessibleName(title);
        button->setToolTip(title);
        button->setFocusPolicy(Qt::NoFocus);
        row->addWidget(button);
        connect(button, &QToolButton::clicked, this, action);
        return button;
    };
    addButton("windowMinimize", tr("最小化"), Symbol::Minimize, &QWidget::showMinimized);
    m_maximize =
        addButton("windowMaximize", tr("最大化"), Symbol::Maximize, [this] { isMaximized() ? showNormal() : showMaximized(); });
    addButton("windowClose", tr("关闭"), Symbol::Close, &QWidget::close);
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
    if(eventType != "windows_generic_MSG" || !isVisible() || isFullScreen())
        return QMainWindow::nativeEvent(eventType, message, result);

    const auto msg = static_cast<const MSG*>(message);
    if(!isMaximized() && (msg->message == WM_NCLBUTTONDOWN || msg->message == WM_SETCURSOR)) {
        // Without WS_THICKFRAME, Windows leaves both cursor and sizing to us.
        // The eight Win32 resize hit codes are consecutive from HTLEFT.
        static const struct {
            Qt::Edges edges;
            LPCTSTR cursor;
        } grips[] = {{Qt::LeftEdge, IDC_SIZEWE},
                     {Qt::RightEdge, IDC_SIZEWE},
                     {Qt::TopEdge, IDC_SIZENS},
                     {Qt::TopEdge | Qt::LeftEdge, IDC_SIZENWSE},
                     {Qt::TopEdge | Qt::RightEdge, IDC_SIZENESW},
                     {Qt::BottomEdge, IDC_SIZENS},
                     {Qt::BottomEdge | Qt::LeftEdge, IDC_SIZENESW},
                     {Qt::BottomEdge | Qt::RightEdge, IDC_SIZENWSE}};
        const auto hit = msg->message == WM_SETCURSOR ? LOWORD(msg->lParam) : msg->wParam;
        if(hit >= HTLEFT && hit <= HTBOTTOMRIGHT) {
            const auto& grip = grips[hit - HTLEFT];
            if(msg->message == WM_SETCURSOR) {
                SetCursor(LoadCursor(nullptr, grip.cursor));
                *result = TRUE;
                return true;
            }
            *result = 0;
            return windowHandle()->startSystemResize(grip.edges);
        }
    }
    if(msg->message == WM_NCHITTEST) {
        // Hit-test in client pixels so negative monitor origins and fractional DPI
        // don't shift the resize strip or turn the caption buttons into drag areas.
        const auto screen = MAKEPOINTS(msg->lParam);
        POINT point{screen.x, screen.y};
        ScreenToClient(msg->hwnd, &point);
        const auto dpr = devicePixelRatioF();
        if(!isMaximized()) {
            RECT area{};
            GetClientRect(msg->hwnd, &area);
            const int grip = qRound(5 * dpr);
            const bool left = point.x < grip, right = point.x >= area.right - grip;
            const bool top = point.y < grip, bottom = point.y >= area.bottom - grip;
            if(left || right || top || bottom) {
                if(left)
                    *result = top ? HTTOPLEFT : bottom ? HTBOTTOMLEFT : HTLEFT;
                else if(right)
                    *result = top ? HTTOPRIGHT : bottom ? HTBOTTOMRIGHT : HTRIGHT;
                else
                    *result = top ? HTTOP : HTBOTTOM;
                return true;
            }
        }
        const auto target = childAt(int(point.x / dpr), int(point.y / dpr));
        if(target == ui->header || target == ui->tools) {
            *result = HTCAPTION;
            return true;
        }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif

void MainWindow::updateCaption() {
    const auto name = m_media.filePath.isEmpty() ? QStringLiteral("Alcor-Viewer") : QFileInfo(m_media.filePath).fileName();
    const int left = ui->tools->geometry().right() + 8;
    const int right = ui->extensions->x() - 8;
    const int width = std::clamp(m_caption->fontMetrics().horizontalAdvance(name) + 4, 0, std::max(0, right - left));
    const int x = std::max(left, std::min(right - width, (ui->header->width() - width) / 2));
    m_caption->setGeometry(x, 0, width, ui->header->height());
    m_caption->setText(m_caption->fontMetrics().elidedText(name, Qt::ElideMiddle, width));
}

void MainWindow::positionOverlays() {
    const auto area = ui->pages->size();
    m_back->move(12, (area.height() - m_back->height()) / 2);
    m_forward->move(area.width() - m_forward->width() - 12, m_back->y());
    m_footer->setGeometry(0, ui->centralwidget->height() - m_footer->height(), ui->centralwidget->width(), m_footer->height());
    if(!m_notice->isHidden()) {
        const auto width = std::min(area.width() - 40, m_notice->fontMetrics().horizontalAdvance(m_notice->text()) + 40);
        m_notice->setFixedSize(width, m_notice->heightForWidth(width));
        m_notice->move((area.width() - m_notice->width()) / 2, 16);
    }
}

void MainWindow::showNavigation() {
    const auto pos = m_pointer - ui->pages->pos();
    const bool inside = ui->pages->rect().contains(pos) && !m_media.filePath.isEmpty();
    const auto edge = std::clamp(ui->pages->width() / 9, 62, 112);
    m_back->setVisible(inside && pos.x() < edge && m_previous->isEnabled());
    m_forward->setVisible(inside && pos.x() >= ui->pages->width() - edge && m_next->isEnabled());
}

void MainWindow::updateChrome() {
    const bool full = isFullScreen();
    ui->header->setVisible(!full);
    ui->layout->setContentsMargins(0, 0, 0, !full && m_media.ready ? m_footer->height() : 0);
    m_footer->setVisible(m_media.ready && (!full || m_pointer.y() >= ui->centralwidget->height() - m_footer->height() - 10));
    positionOverlays();
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event) {
    if(obj == ui->centralwidget) {
        if(event->type() == QEvent::HoverMove || event->type() == QEvent::HoverEnter || event->type() == QEvent::Leave) {
            const QPoint position =
                event->type() == QEvent::Leave ? QPoint(-1, -1) : static_cast<QHoverEvent*>(event)->position().toPoint();
            m_playback->pointerMoved(m_canvas->mapFrom(ui->centralwidget, position));
            if(!m_back->isDown() && !m_forward->isDown()) {
                m_pointer = QApplication::mouseButtons() == Qt::NoButton ? position : QPoint(-1, -1);
                showNavigation();
            }
            if(isFullScreen() && QApplication::mouseButtons() == Qt::NoButton) updateChrome();
        } else if(event->type() == QEvent::Resize) {
            positionOverlays();
        }
    } else if(obj == ui->pages && (event->type() == QEvent::Resize || event->type() == QEvent::Move)) {
        positionOverlays();
        showNavigation();
    } else if(obj == ui->header && event->type() == QEvent::MouseButtonDblClick) {
        if(static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) isMaximized() ? showNormal() : showMaximized();
    } else if(obj == ui->header && event->type() == QEvent::MouseButtonPress) {
        if(static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton && windowHandle()) windowHandle()->startSystemMove();
    } else if(event->type() == QEvent::Resize || event->type() == QEvent::Move) {
        updateCaption();
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if(!droppedFile(event->mimeData()).isEmpty()) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event) {
    const auto path = droppedFile(event->mimeData());
    if(!path.isEmpty()) {
        event->acceptProposedAction();
        open(path);
    }
}
void MainWindow::contextMenu(QPoint pos) {
    if(!m_media.ready) return;
    QMenu menu(this);
    Controls::styleMenu(&menu);
    if(m_media.isAnimation()) menu.addAction(m_animationPlay);
    menu.addActions(m_fileActions);
    auto extras = m_plugins.commands("viewer.context");
    extras.removeIf([](auto action) { return !action->isVisible(); });
    if(!extras.isEmpty()) {
        if(!menu.isEmpty()) menu.addSeparator();
        menu.addActions(extras);
    }
    if(menu.isEmpty()) return;
    m_menuSerial = m_media.serial;
    const auto dismiss = connect(&m_directory, &DirectoryIndex::changed, &menu, [this, &menu] {
        if(m_directory.busy() || m_media.serial != m_menuSerial) menu.close();
    });
    menu.exec(pos);
    disconnect(dismiss);
    m_menuSerial = 0;
}

bool MainWindow::checkFile(quint64 serial) {
    if(m_media.serial == serial && m_media.ready && m_file.current()) return true;
    notify(tr("当前文件已切换、移走或被替换，操作已取消。请重新打开。"));
    return false;
}

void MainWindow::fullImage(PluginManager::ImageReply reply) {
    const auto serial = m_media.serial;
    if(!m_media.isImage() || !checkFile(serial)) return;
    if(m_decoded.full()) {
        const QImage snapshot = m_decoded.pixels;
        reply(snapshot, {});
        return;
    }
    m_images.request(m_file, {}, [this, serial, reply = std::move(reply)](const Decoded& image) {
        if(checkFile(serial)) reply(image.pixels, image.error);
    });
}

void MainWindow::fileCommand(const QString& id, quint64 serial) {
    if(!checkFile(serial)) return;
    if(id == "file.copyPath") {
        QApplication::clipboard()->setText(QDir::toNativeSeparators(m_file.path));
        notify(tr("已复制文件路径"));
        return;
    }
    if(id == "file.reveal") {
        if(!Files::reveal(m_file.path)) notify(tr("无法打开文件所在目录。"));
        return;
    }

    const auto source = m_file;
    if(id == "file.copy") {
        if(m_media.isVideo() || m_media.isAnimation()) {
            auto data = new QMimeData;
            data->setUrls({QUrl::fromLocalFile(source.path)});
            QApplication::clipboard()->setMimeData(data);
            notify(m_media.isAnimation() ? tr("已复制动图文件") : tr("已复制视频文件"));
        } else {
            fullImage([this, url = QUrl::fromLocalFile(source.path)](const QImage& image, const QString& error) {
                if(image.isNull()) return notify(tr("复制失败，剪贴板内容已保留。%1").arg(error));
                auto data = new QMimeData;
                data->setUrls({url});
                data->setImageData(image);
                QApplication::clipboard()->setMimeData(data);
                notify(tr("已复制完整图片"));
            });
        }
        return;
    }

    const auto confirm = [this](const QString& title, const QString& message) {
        return QMessageBox::question(this, title, message, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) ==
               QMessageBox::Yes;
    };
    if(id == "file.saveAs") {
        const auto path = QFileDialog::getSaveFileName(this, tr("另存为原始文件"), source.path, tr("所有文件 (*)"), nullptr,
                                                       QFileDialog::DontConfirmOverwrite);
        if(path.isEmpty() || !checkFile(serial)) return;
        const auto target = FileStamp::read(path);
        if(Files::sameFile(source, target)) return notify(tr("请选择不同于原文件的保存位置。"));

        const auto displayPath = QDir::toNativeSeparators(path);
        if(target.valid() && !confirm(tr("确认覆盖"), tr("替换已有文件“%1”？").arg(displayPath))) return;
        if(!checkFile(serial)) return;
        const auto error = Files::saveCopy(source, target, [this, serial] { return m_media.serial == serial; });
        notify(error.isEmpty() ? tr("已保存副本。%1").arg(displayPath) : error);
        return;
    }

    if(id == "file.trash") {
        const auto name = QFileInfo(source.path).fileName();
        if(!confirm(tr("移入回收站"), tr("将“%1”移入回收站？").arg(name))) return;
        if(!checkFile(serial)) return;

        if(m_media.isAnimation()) m_animation.stop();
        // Release the open video file before Windows tries to move it to the recycle bin.
        if(auto player = m_playback->player()) {
            m_playback->stop();
            player->setSource({});
        }
        const auto error = Files::trash(source);
        if(!error.isEmpty()) {
            if((m_media.isVideo() || m_media.isAnimation()) && m_media.serial == serial) load(source.path);
            notify(error);
            return;
        }
        m_images.forget(source.path);
        reset();
        m_plugins.update(Alcor::Event::Changed, m_media);
        m_directory.removed(source.path);
    }
}
