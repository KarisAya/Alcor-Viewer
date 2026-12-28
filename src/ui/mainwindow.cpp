#include "mainwindow.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDropEvent>
#include <QFileDialog>
#include <QHoverEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QToolButton>
#include <QWindow>
#include <utility>

#include "canvas/canvas.h"
#include "controls.h"
#include "pluginsettings.h"
#include "ui_mainwindow.h"
#include "videocontrols.h"
#include "viewbar.h"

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

MainWindow::MainWindow(const QString& uiLanguage, QWidget* parent)
    : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>()), m_plugins(uiLanguage) {
#ifdef Q_OS_WIN
    // A single client-drawn title bar keeps Windows from painting a second
    // caption on activation. Set the flag before the native window is created.
    setWindowFlag(Qt::FramelessWindowHint);
#endif
    ui->setupUi(this);
    m_welcomeHint = ui->hint->text();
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
    m_controls = new VideoControls(m_session.video(), m_canvas);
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
        if(!path.isEmpty()) load(path);
    });
    connect(m_canvas, &Canvas::viewChanged, this, &MainWindow::updateView);
    connect(m_canvas, &Canvas::contextRequested, this, &MainWindow::contextMenu);
    connect(&m_session, &MediaSession::changed, this, &MainWindow::showSource);
    connect(&m_session, &MediaSession::ready, this, &MainWindow::ready);
    connect(&m_session, &MediaSession::failed, this, &MainWindow::fail);
    connect(&m_session, &MediaSession::message, this, &MainWindow::notify);
    connect(&m_session, &MediaSession::previewChanged, this, &MainWindow::refresh);
    connect(&m_session, &MediaSession::savingChanged, this, &MainWindow::refresh);
    connect(&m_session, &MediaSession::imageFrame, m_canvas, &Canvas::setImage);
    connect(&m_session, &MediaSession::videoFrame, m_canvas, &Canvas::setVideo);
    connect(&m_session, &MediaSession::playingChanged, this, [this] {
        m_plugins.update(Alcor::Event::Playback, media());
        refresh();
    });
    refresh();
    ui->choose->setFocus();
}

MainWindow::~MainWindow() {
    m_plugins.shutdown();
    // The canvas uses the plugin manager, whose lifetime ends before the QObject children.
    delete m_controls;
    delete m_canvas;
}

void MainWindow::setupActions() {
    auto add = [this](const QString& id, const QString& title, QKeySequence key, auto slot, std::optional<Symbol> symbol = {}) {
        auto action = new QAction(title, this);
        action->setObjectName(id);
        if(symbol) action->setIcon(Controls::icon(*symbol));
        action->setShortcut(key);
        action->setToolTip(Controls::toolTip(title, key));
        connect(action, &QAction::triggered, this, slot);
        addAction(action);
        return action;
    };
    add("file.open", tr("Open File"), QKeySequence::Open, &MainWindow::chooseFile);
    m_previous = add("media.previous", tr("Previous"), Qt::Key_Left, [this] { navigate(-1); }, Symbol::Previous);
    m_next = add("media.next", tr("Next"), Qt::Key_Right, [this] { navigate(1); }, Symbol::Next);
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
    m_fit = add("view.fit", tr("Fit to Window"), QKeySequence("Ctrl+0"), [this] { m_canvas->fit(); }, Symbol::Fit);
    m_original =
        add("view.original", tr("Actual Size"), QKeySequence("Ctrl+1"), [this] { m_canvas->original(); }, Symbol::Original);
    m_zoomIn = add("view.zoomIn", tr("Zoom In"), QKeySequence::ZoomIn, [this] { m_canvas->zoom(1.2); }, Symbol::ZoomIn);
    m_zoomOut = add("view.zoomOut", tr("Zoom Out"), QKeySequence::ZoomOut, [this] { m_canvas->zoom(1 / 1.2); }, Symbol::ZoomOut);
    m_fullscreen = add("view.fullscreen", tr("Full Screen"), Qt::Key_F11, &MainWindow::toggleFullscreen, Symbol::Fullscreen);
    add("view.escape", tr("Exit Full Screen"), Qt::Key_Escape, [this] {
        if(!m_plugins.standardAction(Alcor::StandardAction::Escape) && isFullScreen()) toggleFullscreen();
    });
    add("view.selectAll", tr("Select All"), QKeySequence::SelectAll,
        [this] { m_plugins.standardAction(Alcor::StandardAction::SelectAll); });
    m_play = add("media.toggle", tr("Play or Pause"), Qt::Key_Space, [this] { m_session.togglePlayback(); });
    m_animationPlay = add("animation.toggle", tr("Pause Animation"), {}, [this] { m_session.togglePlayback(); }, Symbol::Pause);
    auto command = [this, add](const QString& id, const QString& title, Symbol symbol, auto run, QKeySequence key = {}) {
        auto action = add(
            id, title, key,
            [this, run] {
                if(checkFile(m_menuSerial ? m_menuSerial : media().serial)) run();
            },
            symbol);
        m_fileActions.append(action);
        return action;
    };
    m_copy = command("file.copy", tr("Copy"), Symbol::Copy, [this] { copyFile(); }, QKeySequence::Copy);
    m_copy->installEventFilter(this);
    m_trash = command("file.trash", tr("Delete"), Symbol::Trash, [this] { trash(); }, QKeySequence::Delete);
    m_saveAs = command("file.saveAs", tr("Save As…"), Symbol::Save, [this] { saveAs(); }, QKeySequence::SaveAs);
    command("file.printFile", tr("Print"), Symbol::Print, [this] { printFile(); }, QKeySequence::Print);

    command(
        "file.copyPath", tr("Copy as Path"), Symbol::Path,
        [this] {
            QApplication::clipboard()->setText(QDir::toNativeSeparators(media().filePath));
            notify(tr("File path copied"));
        },
        QKeySequence("Ctrl+Shift+C"));
    command("file.reveal", tr("Show in Folder"), Symbol::Folder, [this] {
        if(!Files::reveal(media().filePath)) notify(tr("Could not open the folder containing this file."));
    });
    ui->tools->addActions({m_copy, m_trash, m_saveAs, m_animationPlay});
}

void MainWindow::setupPlugins() {
    const auto userDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/extensions";
    m_plugins.setFormParent(this);
    m_plugins.setImageProvider([this](PluginManager::ImageReply reply) { m_session.requestImage(std::move(reply)); });
    connect(&m_plugins, &PluginManager::message, this, &MainWindow::notify);
    m_plugins.discover({QCoreApplication::applicationDirPath() + "/extensions", userDir});
    auto updateTools = [this, previous = QList<QAction*>{}]() mutable {
        for(auto command : std::as_const(previous)) ui->tools->removeAction(command);
        previous = m_plugins.toolbarCommands();
        ui->tools->addActions(previous);
        for(auto command : std::as_const(previous)) {
            if(auto button = qobject_cast<QToolButton*>(ui->tools->widgetForAction(command)))
                button->setToolButtonStyle(command->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
        }
    };
    updateTools();
    connect(&m_plugins, &PluginManager::toolbarChanged, this, std::move(updateTools));
    auto menu = new QMenu(tr("Plugins"), this);
    Controls::styleMenu(menu);
    menu->setToolTipsVisible(true);
    const auto switches = m_plugins.switches();
    for(auto toggle : switches) addPluginSwitch(menu, m_plugins, toggle, this);
    if(switches.isEmpty()) menu->addAction(tr("No plugins found"))->setEnabled(false);
    for(const auto& error : m_plugins.problems()) menu->addAction(error)->setEnabled(false);
    menu->addSeparator();
    menu->addAction(tr("Open Plugins Folder…"), this, [this, userDir] {
        if(!QDir().mkpath(userDir) || !QDesktopServices::openUrl(QUrl::fromLocalFile(userDir)))
            notify(tr("Could not open the plugins folder. %1").arg(QDir::toNativeSeparators(userDir)));
    });
    ui->extensions->setIcon(Controls::icon(Symbol::Extensions));
    ui->extensions->setMenu(menu);
}

void MainWindow::chooseFile() {
    const auto path = QFileDialog::getOpenFileName(
        this, tr("Open an Image, Animation, or Video"),
        media().filePath.isEmpty() ? QString() : QFileInfo(media().filePath).absolutePath(), MediaFiles::dialogFilter());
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

void MainWindow::load(const QString& path) {
    m_session.open(path, targetSize());
}

void MainWindow::showSource() {
    m_canvas->clear();
    m_plugins.update(Alcor::Event::Changed, media());
    m_noticeTimer.stop();
    m_notice->hide();
    ui->pages->setCurrentWidget(ui->welcome);
    const bool empty = media().filePath.isEmpty();
    const auto name = empty ? QString() : QFileInfo(media().filePath).fileName();
    ui->heading->setText(empty ? QStringLiteral("Alcor-Viewer") : tr("Opening %1…").arg(name));
    ui->hint->setText(empty ? m_welcomeHint : QString{});
    ui->choose->setVisible(empty);
    setWindowTitle(empty ? QStringLiteral("Alcor-Viewer") : name + QStringLiteral("  —  Alcor-Viewer"));
    refresh();
}

void MainWindow::fail(const QString& reason) {
    ui->choose->show();
    ui->heading->setText(tr("Could not open %1").arg(QFileInfo(media().filePath).fileName()));
    ui->hint->setText(tr("%1\nUse the arrow keys to browse or choose another file.").arg(reason));
    m_back->raise();
    m_forward->raise();
    refresh();
}

void MainWindow::ready() {
    {
        // The first resize belongs to Ready. Only later changes are View events.
        const QSignalBlocker block(m_canvas);
        ui->pages->setCurrentWidget(m_canvas);
    }
    m_back->raise();
    m_forward->raise();
    m_canvas->setFocus();
    syncView();
    m_footer->setFile(QFileInfo(media().filePath).suffix().toUpper(), media().pixelSize, m_session.file().bytes, *media().mode);
    m_plugins.update(Alcor::Event::Ready, media());
    refresh();
    prefetch();
}

void MainWindow::refresh() {
    m_previous->setEnabled(m_directory.canStep(-1));
    m_next->setEnabled(m_directory.canStep(1));
    m_footer->setPosition(m_directory.position(), m_directory.count());
    for(auto action : std::as_const(m_fileActions)) {
        const bool busy = m_session.saving() && (action == m_saveAs || action == m_trash);
        action->setEnabled(media().ready() && !busy);
        action->setVisible(media().ready());
    }
    m_play->setEnabled(media().canPlay());
    m_animationPlay->setVisible(media().isAnimation());
    m_animationPlay->setEnabled(media().isAnimation());
    if(media().isAnimation()) {
        m_animationPlay->setText(media().playing ? tr("Pause Animation") : tr("Play Animation"));
        m_animationPlay->setIcon(Controls::icon(media().playing ? Symbol::Pause : Symbol::Play));
        m_animationPlay->setToolTip(Controls::toolTip(m_animationPlay->text(), m_play->shortcut()));
    }
    for(auto action : {m_fit, m_original, m_zoomIn, m_zoomOut}) action->setEnabled(media().ready());
    m_footer->setPreview(m_session.preview() ? (m_session.limited() ? tr("Preview (decoding limit reached)") : tr("Preview"))
                                             : QString());
    if(media().ready()) m_footer->updateZoom();
    updateCaption();
    updateChrome();
    showNavigation();
}

void MainWindow::syncView() {
    m_session.updateView(m_canvas->view().transform(), m_canvas->size(), m_canvas->view().ratio());
}

void MainWindow::updateView() {
    if(!media().ready()) return;
    syncView();
    m_plugins.update(Alcor::Event::View, media());
    m_footer->updateZoom();
}

QSize MainWindow::targetSize() const {
    return (ui->pages->size() * devicePixelRatioF()).expandedTo({256, 256});
}

void MainWindow::prefetch() {
    if(!m_directory.busy()) m_session.prefetch(m_directory.neighbours(), targetSize());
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
            m_maximize->setToolTip(isMaximized() ? tr("Restore") : tr("Maximize"));
            m_maximize->setAccessibleName(m_maximize->toolTip());
        }
        m_fullscreen->setText(isFullScreen() ? tr("Exit Full Screen") : tr("Full Screen"));
        m_fullscreen->setToolTip(Controls::toolTip(m_fullscreen->text(), m_fullscreen->shortcut()));
        m_fullscreen->setIcon(Controls::icon(isFullScreen() ? Symbol::Restore : Symbol::Fullscreen));
        m_pointer = {-1, -1};
        updateChrome();
    }
}

void MainWindow::updateCaption() {
    const auto name = media().filePath.isEmpty() ? QStringLiteral("Alcor-Viewer") : QFileInfo(media().filePath).fileName();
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
    const bool inside = ui->pages->rect().contains(pos) && !media().filePath.isEmpty();
    const auto edge = std::clamp(ui->pages->width() / 9, 62, 112);
    m_back->setVisible(inside && pos.x() < edge && m_previous->isEnabled());
    m_forward->setVisible(inside && pos.x() >= ui->pages->width() - edge && m_next->isEnabled());
}

void MainWindow::updateChrome() {
    const bool full = isFullScreen();
    ui->header->setVisible(!full);
    ui->layout->setContentsMargins(0, 0, 0, !full && media().ready() ? m_footer->height() : 0);
    m_footer->setVisible(media().ready() && (!full || m_pointer.y() >= ui->centralwidget->height() - m_footer->height() - 10));
    positionOverlays();
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event) {
    // Only the shortcut is contextual. The toolbar and file menu always copy the file.
    if(obj == m_copy && event->type() == QEvent::Shortcut && m_plugins.standardAction(Alcor::StandardAction::Copy)) return true;
    if(obj == ui->centralwidget) {
        if(event->type() == QEvent::HoverMove || event->type() == QEvent::HoverEnter || event->type() == QEvent::Leave) {
            const QPoint position =
                event->type() == QEvent::Leave ? QPoint(-1, -1) : static_cast<QHoverEvent*>(event)->position().toPoint();
            m_controls->pointerMoved(m_canvas->mapFrom(ui->centralwidget, position));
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

void MainWindow::contextMenu(QPoint pos, std::optional<QPointF> mediaPoint) {
    if(!media().ready()) return;
    QMenu menu(this);
    Controls::styleMenu(&menu);
    menu.addActions(m_plugins.overrideContextMenu(mediaPoint, menu));
    if(menu.isEmpty()) {
        if(media().isAnimation()) menu.addAction(m_animationPlay);
        menu.addActions(m_fileActions);
        const auto extras = m_plugins.contextCommands(menu);
        if(!extras.isEmpty()) {
            if(!menu.isEmpty()) menu.addSeparator();
            menu.addActions(extras);
        }
    }
    if(menu.isEmpty()) return;
    m_menuSerial = media().serial;
    connect(&m_session, &MediaSession::changed, &menu, &QMenu::close);
    menu.exec(pos);
    m_menuSerial = 0;
}

bool MainWindow::checkFile(quint64 serial) {
    if(media().serial == serial && media().ready() && m_session.file().current()) return true;
    notify(
        tr("The current file changed, moved, or was replaced. The operation was canceled. "
           "Reopen the file and try again."));
    return false;
}

void MainWindow::copyFile() {
    const auto url = QUrl::fromLocalFile(media().filePath);
    if(!media().isStillImage()) {
        auto data = new QMimeData;
        data->setUrls({url});
        QApplication::clipboard()->setMimeData(data);
        notify(media().isAnimation() ? tr("Animation file copied") : tr("Video file copied"));
        return;
    }
    m_session.requestImage([this, url](const QImage& image, const QString& error) {
        if(image.isNull()) return notify(tr("Could not copy the image. The clipboard is unchanged. %1").arg(error));
        auto data = new QMimeData;
        data->setUrls({url});
        data->setImageData(image);
        QApplication::clipboard()->setMimeData(data);
        notify(tr("Full image copied"));
    });
}

void MainWindow::saveAs() {
    const auto serial = media().serial;
    const auto source = m_session.file();
    const auto path = QFileDialog::getSaveFileName(this, tr("Save a Copy of the Original"), source.path,
                                                   MediaFiles::allFilesFilter(), nullptr, QFileDialog::DontConfirmOverwrite);
    if(path.isEmpty() || !checkFile(serial)) return;
    const auto target = FileStamp::read(path);
    if(Files::sameFile(source, target)) return notify(tr("Choose a different location from the original file."));
    if(target.valid()) {
        const auto prompt = tr("Replace the existing file “%1”?").arg(QDir::toNativeSeparators(path));
        if(QMessageBox::question(this, tr("Confirm Replacement"), prompt, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) !=
           QMessageBox::Yes)
            return;
        if(!checkFile(serial)) return;
    }
    m_session.saveCopy(target);
    notify(tr("Saving a copy. Switching files will cancel the save."));
}

void MainWindow::printFile() {
    m_session.requestImage([this, serial = media().serial](const QImage& image, const QString& error) {
        if(!checkFile(serial)) return;
        if(image.isNull()) return notify(tr("Could not print the image. %1").arg(error));
        // Keep the print page and its image available while the browser loads them.
        auto files = new QObject(qApp);
        auto create = [files](QFile& file) {
            if(!file.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner))
                return false;
            connect(files, &QObject::destroyed, [path = file.fileName()] { QFile::remove(path); });
            return true;
        };
        const auto base = QDir::temp().filePath(QUuid::createUuid().toString(QUuid::Id128));
        QFile picture(base + ".png");
        QFile page(base + ".html");
        const auto html =
            QStringLiteral(
                "<!doctype html><meta charset=\"utf-8\"><title>%1</title>"
                "<style>@page{size:%2}body{margin:0}img{display:block;width:100%;height:100vh;object-fit:contain}</style>"
                "<img src=\"%3\" onload=\"window.print()\">")
                .arg(QFileInfo(media().filePath).fileName().toHtmlEscaped(),
                     image.width() > image.height() ? "landscape" : "portrait", QFileInfo(picture).fileName())
                .toUtf8();
        if(!create(picture) || !image.save(&picture, "PNG") || !picture.flush() || !create(page) ||
           page.write(html) != html.size() || !page.flush()) {
            files->deleteLater();
            return notify(tr("Could not prepare the image for printing."));
        }
        picture.close();
        page.close();
        if(!QDesktopServices::openUrl(QUrl::fromLocalFile(page.fileName()))) {
            files->deleteLater();
            return notify(tr("Could not open the print page in your browser."));
        }
        QTimer::singleShot(60000, files, &QObject::deleteLater);
    });
}

void MainWindow::trash() {
    const auto serial = media().serial;
    const auto path = media().filePath;
    const auto prompt = tr("Move “%1” to the trash?").arg(QFileInfo(path).fileName());
    if(QMessageBox::question(this, tr("Move to Trash"), prompt, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) !=
       QMessageBox::Yes)
        return;
    if(!checkFile(serial)) return;
    const auto error = m_session.trash(targetSize());
    if(!error.isEmpty()) return notify(error);
    m_directory.removed(path);
}
