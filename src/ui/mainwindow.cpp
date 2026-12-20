#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "canvas/canvas.h"
#include "media/playback.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDropEvent>
#include <QFileDialog>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QStyle>
#include <QStandardPaths>
#include <QToolButton>

namespace {
QPixmap viewerMark(qreal dpr)
{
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

QString droppedFile(const QMimeData *data)
{
    const auto urls = data->urls();
    if (urls.size() == 1 && urls.first().isLocalFile() && !QFileInfo(urls.first().toLocalFile()).isDir())
        return urls.first().toLocalFile();
    return {};
}
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(std::make_unique<Ui::MainWindow>())
{
    ui->setupUi(this);
    setAcceptDrops(true);
    const auto mark = viewerMark(devicePixelRatioF());
    ui->mark->setPixmap(mark);
    setWindowIcon(QIcon(mark));
    auto font = ui->heading->font();
    font.setPointSizeF(std::max(16.0, font.pointSizeF() * 1.75));
    font.setWeight(QFont::DemiBold);
    ui->heading->setFont(font);
    ui->choose->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    connect(ui->choose, &QPushButton::clicked, this, &MainWindow::chooseFile);
    m_canvas = new Canvas(m_plugins, ui->pages);
    ui->pages->addWidget(m_canvas);
    m_playback = new Playback(ui->centralwidget);
    ui->layout->addWidget(m_playback);
    m_count = new QLabel(this);
    m_info = new QLabel(this);
    m_info->setTextFormat(Qt::PlainText);
    m_count->setObjectName("index");
    m_info->setObjectName("details");
    ui->statusbar->addWidget(m_info, 1);
    ui->statusbar->addPermanentWidget(m_count);
    setupActions();
    setupPlugins();
    connect(&m_directory, &DirectoryIndex::changed, this, [this] {
        refresh();
        if (!m_directory.error().isEmpty())
            notify(m_directory.error());
        prefetch();
    });
    connect(&m_directory, &DirectoryIndex::afterRemoval, this, [this](const QString &path) {
        if (!path.isEmpty())
            load(path);
        else
            reset();
    });
    m_detailDelay.setSingleShot(true);
    m_detailDelay.setInterval(140);
    connect(&m_detailDelay, &QTimer::timeout, this, &MainWindow::refine);
    connect(m_canvas, &Canvas::viewChanged, this, &MainWindow::updateView);
    connect(m_canvas, &Canvas::contextRequested, this, &MainWindow::contextMenu);
    connect(m_playback, &Playback::failed, this, &MainWindow::fail);
    connect(m_playback, &Playback::playingChanged, this, [this](bool playing) {
        m_media.playing = playing;
        m_canvas->setPlaying(playing);
        m_plugins.update(Alcor::Event::Playback, m_media);
        refresh();
    });
    connect(m_playback, &Playback::frameReady, this, [this](const QVideoFrame &frame, QSize size) {
        m_canvas->setVideo(frame, size);
        if (!m_media.ready || size != m_media.pixelSize)
            ready(size);
    });
    refresh();
    ui->choose->setFocus();
}

MainWindow::~MainWindow()
{
    m_images.reset();
    m_playback->stop();
    m_plugins.shutdown();
    // The canvas uses the plugin manager, whose lifetime ends before the QObject children.
    delete m_canvas;
}

void MainWindow::setupActions()
{
    auto add = [this](const QString &id, const QString &title, QKeySequence key, auto slot,
                      QStyle::StandardPixmap icon = QStyle::SP_CustomBase) {
        auto action = new QAction(title, this);
        action->setObjectName(id);
        if (icon != QStyle::SP_CustomBase)
            action->setIcon(style()->standardIcon(icon));
        action->setShortcut(key);
        action->setToolTip(title + "  " + key.toString(QKeySequence::NativeText));
        connect(action, &QAction::triggered, this, slot);
        addAction(action);
        return action;
    };
    auto tools = ui->tools;
    tools->addAction(add("file.open", tr("打开"), QKeySequence::Open, &MainWindow::chooseFile, QStyle::SP_DialogOpenButton));
    tools->addSeparator();
    m_previous = add("media.previous", tr("上一个"), Qt::Key_Left, [this] { navigate(-1); }, QStyle::SP_ArrowBack);
    m_next = add("media.next", tr("下一个"), Qt::Key_Right, [this] { navigate(1); }, QStyle::SP_ArrowForward);
    tools->addActions({m_previous, m_next});
    tools->addSeparator();
    m_fit = add("view.fit", tr("适应窗口"), QKeySequence("Ctrl+0"), [this] { m_canvas->fit(); });
    m_original = add("view.original", tr("原始大小"), QKeySequence("Ctrl+1"), [this] { m_canvas->original(); });
    m_fit->setCheckable(true);
    m_original->setCheckable(true);
    tools->addActions({m_fit, m_original});
    add("view.zoomIn", tr("放大"), QKeySequence::ZoomIn, [this] { m_canvas->zoom(1.2); });
    add("view.zoomOut", tr("缩小"), QKeySequence::ZoomOut, [this] { m_canvas->zoom(1 / 1.2); });
    m_fullscreen = add("view.fullscreen", tr("全屏"), Qt::Key_F11, &MainWindow::toggleFullscreen);
    tools->addAction(m_fullscreen);
    add("view.escape", tr("退出全屏"), Qt::Key_Escape, [this] { if (isFullScreen()) toggleFullscreen(); });
    m_play = add("video.toggle", tr("播放或暂停"), Qt::Key_Space, [this] { m_playback->toggle(); });
    auto command = [this, add](const QString &id, const QString &title, QKeySequence key = {}) {
        m_imageActions.append(add(id, title, key, [this, id] {
            imageCommand(id, m_menuSerial ? m_menuSerial : m_media.serial);
        }));
    };
    command("image.copy", tr("复制"), QKeySequence::Copy);
    command("file.trash", tr("删除"), QKeySequence::Delete);
    command("file.copyPath", tr("复制为路径"), QKeySequence("Ctrl+Shift+C"));
    command("file.saveAs", tr("另存为…"), QKeySequence::SaveAs);
    command("file.reveal", tr("打开文件所在位置"));
}

void MainWindow::setupPlugins()
{
    const auto userDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/extensions";
    m_plugins.discover({QCoreApplication::applicationDirPath() + "/extensions", userDir});
    m_plugins.setImageProvider([this](PluginManager::ImageReply reply) { fullImage(std::move(reply)); });
    connect(&m_plugins, &PluginManager::message, this, &MainWindow::notify);
    ui->tools->addSeparator();
    ui->tools->addActions(m_plugins.commands("toolbar.topLeft"));
    auto spacer = new QWidget(ui->tools);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    ui->tools->addWidget(spacer);
    auto menu = new QMenu(tr("插件"), this);
    menu->setToolTipsVisible(true);
    menu->addSection(tr("勾选以启用信任的本地插件"));
    menu->addActions(m_plugins.switches());
    if (m_plugins.switches().isEmpty())
        menu->addAction(tr("未发现可用插件"))->setEnabled(false);
    for (const auto &error : m_plugins.problems())
        menu->addAction(error)->setEnabled(false);
    menu->addSeparator();
    menu->addAction(tr("打开插件目录…"), this, [this, userDir] {
        if (!QDir().mkpath(userDir) || !QDesktopServices::openUrl(QUrl::fromLocalFile(userDir)))
            notify(tr("未能打开插件目录。%1").arg(QDir::toNativeSeparators(userDir)));
    });
    auto button = new QToolButton(ui->tools);
    button->setText(tr("插件"));
    button->setObjectName("extensions");
    button->setMenu(menu);
    button->setPopupMode(QToolButton::InstantPopup);
    ui->tools->addWidget(button);
}

void MainWindow::chooseFile()
{
    const auto path = QFileDialog::getOpenFileName(this, tr("打开图片或视频"),
        m_media.filePath.isEmpty() ? QString() : QFileInfo(m_media.filePath).absolutePath(), MediaFiles::dialogFilter());
    if (!path.isEmpty())
        open(path);
}

void MainWindow::open(const QString &path)
{
    if (path.isEmpty())
        return;
    const auto absolute = QFileInfo(path).absoluteFilePath();
    m_directory.scan(absolute);
    load(absolute);
}

void MainWindow::navigate(int step)
{
    const auto path = m_directory.step(step);
    if (!path.isEmpty())
        load(path);
}

void MainWindow::reset()
{
    m_detailDelay.stop();
    m_images.reset();
    m_playback->stop();
    m_canvas->clear();
    m_decoded = {};
    m_requestedSize = {};
    m_file = {};
    const auto serial = m_media.serial + 1;
    m_media = {};
    m_media.serial = serial;
    ui->statusbar->clearMessage();
    ui->pages->setCurrentWidget(ui->welcome);
    ui->heading->setText("Alcor-Viewer");
    ui->hint->setText(tr("拖入一张图片或一段视频，使用 ← → 浏览同目录文件"));
    ui->choose->show();
    setWindowTitle("Alcor-Viewer");
    refresh();
}

void MainWindow::load(const QString &path)
{
    reset();
    m_media.filePath = path;
    m_media.kind = MediaFiles::kind(path);
    m_plugins.update(Alcor::Event::Changed, m_media);
    const auto name = QFileInfo(path).fileName();
    setWindowTitle(name + QStringLiteral("  —  Alcor-Viewer"));
    ui->heading->setText(tr("正在打开 %1").arg(name));
    ui->hint->clear();
    m_file = FileStamp::read(path);
    if (!m_file.valid()) {
        fail(tr("文件不存在或无法访问。"));
        return;
    }
    if (m_media.kind == Alcor::Kind::Video) {
        m_playback->open(path);
        refresh();
    } else if (m_media.kind == Alcor::Kind::Image) {
        m_images.request(m_file, targetSize(), [this, serial = m_media.serial](const Decoded &image) {
            if (m_media.serial != serial)
                return;
            if (image.pixels.isNull() || !m_file.current()) {
                fail(image.error.isEmpty() ? tr("文件已经变化，请重新打开。") : image.error);
                return;
            }
            m_decoded = image;
            m_canvas->setImage(image.pixels, image.original);
            ready(image.original);
            if (image.limited)
                notify(tr("原图超出解码上限，正在显示预览。可另存原文件。"));
            prefetch();
        });
    } else {
        fail(tr("暂不支持此文件类型。"));
    }
}

void MainWindow::fail(const QString &reason)
{
    m_playback->stop();
    m_canvas->clear();
    m_media.ready = m_media.playing = false;
    m_media.pixelSize = {};
    m_decoded = {};
    m_plugins.update(Alcor::Event::Changed, m_media);
    ui->heading->setText(tr("无法打开 %1").arg(QFileInfo(m_media.filePath).fileName()));
    ui->hint->setText(reason + tr("\n可使用方向键切换文件，或重新选择文件。"));
    ui->pages->setCurrentWidget(ui->welcome);
    refresh();
}

void MainWindow::ready(QSize size)
{
    m_media.pixelSize = size;
    ui->pages->setCurrentWidget(m_canvas);
    m_canvas->setFocus();
    m_media.ready = true;
    m_media.mediaToView = m_canvas->view().transform();
    m_media.viewport = m_canvas->size();
    m_plugins.update(Alcor::Event::Ready, m_media);
    refresh();
}

void MainWindow::refresh()
{
    m_previous->setEnabled(m_directory.canStep(-1));
    m_next->setEnabled(m_directory.canStep(1));
    m_count->setText(m_directory.count() ? QString("%1 / %2  ").arg(m_directory.position() + 1).arg(m_directory.count()) : QString());
    for (auto action : std::as_const(m_imageActions))
        action->setEnabled(m_media.isImage());
    m_play->setEnabled(m_playback->player() != nullptr);
    m_fit->setEnabled(m_media.ready && !m_media.playing);
    m_original->setEnabled(m_fit->isEnabled());
    const auto &view = m_canvas->view();
    m_fit->setChecked(m_media.ready && view.mode() == Viewport::Mode::Fit);
    m_original->setChecked(m_media.ready && view.mode() == Viewport::Mode::Original);
    QString info;
    if (m_media.ready) {
        info = tr("%1 × %2  ·  %3%").arg(m_media.pixelSize.width()).arg(m_media.pixelSize.height())
                   .arg(view.ratio() * 100, 0, 'f', view.ratio() < 0.1 ? 1 : 0);
        if (m_media.isImage() && !m_decoded.full())
            info += m_decoded.limited ? tr("  ·  预览（已达解码上限）") : tr("  ·  预览");
    }
    m_info->setText(info);
}

void MainWindow::updateView()
{
    if (!m_media.ready)
        return;
    m_media.mediaToView = m_canvas->view().transform();
    m_media.viewport = m_canvas->size();
    m_plugins.update(Alcor::Event::View, m_media);
    if (m_media.isImage() && !m_decoded.full())
        m_detailDelay.start();
    refresh();
}

QSize MainWindow::targetSize() const
{
    return (ui->pages->size() * devicePixelRatioF()).expandedTo({256, 256});
}

void MainWindow::refine()
{
    if (!m_media.isImage() || m_decoded.full())
        return;
    const auto desired = m_media.pixelSize * std::min(1.0, m_canvas->view().ratio());
    if (desired.width() <= m_decoded.pixels.width() + 1 && desired.height() <= m_decoded.pixels.height() + 1)
        return;
    if (m_requestedSize.width() >= desired.width() && m_requestedSize.height() >= desired.height())
        return;
    m_requestedSize = desired;
    m_images.request(m_file, desired, [this, serial = m_media.serial](const Decoded &image) {
        if (m_media.serial != serial || !m_media.isImage())
            return;
        if (!image.error.isEmpty()) {
            notify(tr("保留预览。%1").arg(image.error));
            return;
        }
        if ((image.pixels.width() > m_decoded.pixels.width() || image.pixels.height() > m_decoded.pixels.height()) && m_file.current()) {
            m_decoded = image;
            m_canvas->setImage(image.pixels, image.original);
            refresh();
        }
        if (image.limited)
            notify(tr("已达到单次解码上限，继续显示预览。"));
    });
}

void MainWindow::prefetch()
{
    if (m_media.isImage() && !m_directory.busy())
        m_images.prefetch(m_directory.neighbours(), targetSize());
}

void MainWindow::notify(const QString &text)
{
    ui->statusbar->showMessage(text, 6000);
}

void MainWindow::toggleFullscreen()
{
    if (isFullScreen()) {
        m_wasMaximized ? showMaximized() : showNormal();
    } else {
        m_wasMaximized = isMaximized();
        showFullScreen();
    }
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange && m_fullscreen) {
        m_fullscreen->setText(isFullScreen() ? tr("退出全屏") : tr("全屏"));
        m_fullscreen->setToolTip(m_fullscreen->text() + "  F11");
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (!droppedFile(event->mimeData()).isEmpty())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const auto path = droppedFile(event->mimeData());
    if (!path.isEmpty()) {
        event->acceptProposedAction();
        open(path);
    }
}
void MainWindow::contextMenu(QPoint pos)
{
    if (!m_media.ready)
        return;
    QMenu menu(this);
    if (m_media.isImage())
        menu.addActions(m_imageActions);
    const auto extras = m_plugins.commands("viewer.context");
    if (std::any_of(extras.begin(), extras.end(), [](auto action) { return action->isVisible(); })) {
        if (!menu.isEmpty())
            menu.addSeparator();
        menu.addActions(extras);
    }
    if (menu.isEmpty())
        return;
    m_menuSerial = m_media.serial;
    const auto dismiss = connect(&m_directory, &DirectoryIndex::changed, &menu, [this, &menu] {
        if (m_directory.busy() || m_media.serial != m_menuSerial)
            menu.close();
    });
    menu.exec(pos);
    disconnect(dismiss);
    m_menuSerial = 0;
}

bool MainWindow::checkImage(quint64 serial)
{
    if (m_media.serial == serial && m_media.isImage() && m_file.current())
        return true;
    notify(tr("当前图片已切换、移走或被替换，操作已取消。请重新打开。"));
    return false;
}

void MainWindow::fullImage(PluginManager::ImageReply reply)
{
    const auto serial = m_media.serial;
    if (!checkImage(serial))
        return;
    if (m_decoded.full()) {
        const QImage snapshot = m_decoded.pixels;
        reply(snapshot, {});
        return;
    }
    m_images.request(m_file, {}, [this, serial, reply = std::move(reply)](const Decoded &image) {
        if (checkImage(serial))
            reply(image.pixels, image.error);
    });
}

void MainWindow::imageCommand(const QString &id, quint64 serial)
{
    if (!checkImage(serial))
        return;
    const auto source = m_file;
    if (id == "image.copy") {
        fullImage([this, serial](const QImage &image, const QString &error) {
            if (!checkImage(serial))
                return;
            if (image.isNull()) {
                notify(tr("复制失败，剪贴板内容已保留。%1").arg(error));
                return;
            }
            QApplication::clipboard()->setImage(image);
            notify(tr("已复制完整图片"));
        });
    } else if (id == "file.copyPath") {
        QApplication::clipboard()->setText(QDir::toNativeSeparators(source.path));
        notify(tr("已复制文件路径"));
    } else if (id == "file.reveal") {
        if (!Files::reveal(source.path))
            notify(tr("无法打开文件所在目录。"));
    } else if (id == "file.saveAs") {
        const auto path = QFileDialog::getSaveFileName(this, tr("另存为原始文件"), source.path,
            tr("所有文件 (*)"), nullptr, QFileDialog::DontConfirmOverwrite);
        if (path.isEmpty() || !checkImage(serial))
            return;
        const auto target = FileStamp::read(path);
        if (Files::sameFile(source, target)) {
            notify(tr("请选择不同于原文件的保存位置。"));
            return;
        }
        if (target.valid() && QMessageBox::question(this, tr("确认覆盖"),
                tr("替换已有文件“%1”？").arg(QDir::toNativeSeparators(path)),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        if (!checkImage(serial))
            return;
        const auto error = Files::saveCopy(source, target, [this, serial] { return m_media.serial == serial; });
        notify(error.isEmpty() ? tr("已保存副本。%1").arg(QDir::toNativeSeparators(path)) : error);
    } else if (id == "file.trash") {
        if (QMessageBox::question(this, tr("移入回收站"), tr("将“%1”移入回收站？").arg(QFileInfo(source.path).fileName()),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes || !checkImage(serial))
            return;
        const auto error = Files::trash(source);
        if (!error.isEmpty()) {
            notify(error);
            return;
        }
        m_images.forget(source.path);
        reset();
        m_plugins.update(Alcor::Event::Changed, m_media);
        m_directory.removed(source.path);
    }
}
