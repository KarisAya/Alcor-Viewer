#include "viewbar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QSignalBlocker>
#include <QToolButton>
#include <cmath>

#include "canvas/canvas.h"
#include "ui/controls.h"

using Controls::Symbol;

namespace {
// Equal distances on the slider represent equal scale factors.
int zoomStep(qreal ratio) {
    return qRound(100 * std::log2(ratio));
}
}  // namespace

ViewBar::ViewBar(
    Canvas* canvas, QAction* fit, QAction* original, QAction* zoomOut, QAction* zoomIn, QAction* fullscreen, QWidget* parent)
    : QFrame(parent), m_canvas(canvas), m_fit(fit), m_original(original) {
    setObjectName("footer");
    setFixedHeight(40);
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(12, 0, 6, 0);
    row->setSpacing(6);
    auto label = [this, row](const char* id) {
        auto text = new QLabel(this);
        text->setObjectName(id);
        text->setTextFormat(Qt::PlainText);
        row->addWidget(text);
        return text;
    };
    auto divider = [this, row] {
        auto line = new QFrame(this);
        line->setProperty("divider", true);
        line->setFixedSize(1, 14);
        row->addWidget(line);
        return line;
    };
    auto button = [this, row](const char* id, QAction* action = nullptr) {
        auto control = new QToolButton(this);
        control->setObjectName(id);
        control->setFixedSize(32, 30);
        control->setIconSize({18, 18});
        control->setFocusPolicy(Qt::TabFocus);
        if(action) control->setDefaultAction(action);
        row->addWidget(control);
        return control;
    };
    m_mediaIcon = label("typeIcon");
    m_extra << m_mediaIcon;
    m_format = label("format");
    divider();
    auto pixels = label("sizeIcon");
    pixels->setPixmap(Controls::icon(Symbol::Dimensions).pixmap({16, 16}, devicePixelRatioF()));
    m_extra << pixels;
    m_dimensions = label("details");
    divider();
    auto disk = label("fileIcon");
    disk->setPixmap(Controls::icon(Symbol::Save).pixmap({15, 15}, devicePixelRatioF()));
    m_extra << disk;
    m_bytes = label("fileSize");
    m_preview = label("preview");
    m_preview->setMinimumWidth(0);
    m_preview->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    row->addStretch(1);
    m_index = label("index");
    row->addStretch(1);
    m_toggle = button("toggleFit");
    connect(m_toggle, &QToolButton::clicked, this, [this] {
        (m_canvas->view().mode() == Viewport::Mode::Fit ? m_original : m_fit)->trigger();
    });
    m_percent = button("zoomPercent");
    m_percent->setAccessibleName(tr("Zoom level"));
    m_percent->setToolTip(tr("Choose a zoom level"));
    m_percent->setFixedSize(86, 26);
    m_percent->setPopupMode(QToolButton::InstantPopup);
    m_percent->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_percent->setLayoutDirection(Qt::RightToLeft);
    m_percent->setIcon(Controls::icon(Symbol::Down));
    m_percent->setIconSize({13, 13});
    auto menu = new QMenu(m_percent);
    Controls::styleMenu(menu);
    m_percent->setMenu(menu);
    for(int percent : {10, 25, 50, 75, 100, 125, 150, 200, 400, 800}) {
        menu->addAction(QString::number(percent) + '%', this, [this, percent] {
            if(percent == 100)
                m_original->trigger();
            else
                m_canvas->zoom(percent / (100. * m_canvas->view().ratio()));
        });
    }
    m_zoomOut = button("zoomOut", zoomOut);
    m_zoom = new Controls::Slider(this);
    m_zoom->setObjectName("zoom");
    m_zoom->setAccessibleName(tr("Zoom level"));
    m_zoom->setFixedWidth(146);
    m_zoom->setSingleStep(10);
    m_zoom->setPageStep(50);
    row->addWidget(m_zoom);
    connect(m_zoom, &QSlider::valueChanged, this, [this](int value) {
        m_canvas->zoom(std::exp2(value / 100.) / m_canvas->view().ratio());
    });
    m_zoomIn = button("zoomIn", zoomIn);
    divider();
    button("fullscreen", fullscreen);
    hide();
}

void ViewBar::setFile(const QString& format, QSize size, qint64 bytes, Alcor::MediaMode mode) {
    const auto symbol = mode == Alcor::MediaMode::Animation ? Symbol::Animation
                        : mode == Alcor::MediaMode::Video   ? Symbol::Video
                                                            : Symbol::Image;
    m_mediaIcon->setPixmap(Controls::icon(symbol).pixmap({17, 17}, devicePixelRatioF()));
    m_format->setText(mode == Alcor::MediaMode::Animation ? tr("%1 animation").arg(format) : format);
    m_dimensions->setText(tr("%1 × %2").arg(size.width()).arg(size.height()));
    m_bytes->setText(bytes < 1024
                         ? QString::number(bytes) + " B"
                         : QLocale::c().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat).replace("kB", "KB"));
    m_bytes->setToolTip(bytes == 1 ? tr("1 byte") : tr("%1 bytes").arg(QLocale().toString(bytes)));
    fitContents();
}

void ViewBar::setPosition(int position, int count) {
    const auto text = count > 1 ? tr("%1 / %2").arg(position + 1).arg(count) : QString();
    if(text != m_index->text()) {
        m_index->setText(text);
        fitContents();
    }
}

void ViewBar::setPreview(const QString& text) {
    if(text == m_preview->text()) return;
    m_preview->setText(text);
    m_dimensions->setToolTip(text);
    fitContents();
}

void ViewBar::updateZoom() {
    const auto& view = m_canvas->view();
    auto action = view.mode() == Viewport::Mode::Fit ? m_original : m_fit;
    if(m_toggle->accessibleName() != action->text()) {
        m_toggle->setIcon(action->icon());
        m_toggle->setAccessibleName(action->text());
        m_toggle->setToolTip(action->toolTip());
    }
    const auto percent = view.ratio() * 100;
    m_percent->setText(percent < 0.1 ? tr("<0.1%") : QString::number(percent, 'f', percent < 10 ? 1 : 0) + '%');
    const QSignalBlocker block(m_zoom);
    const int step = zoomStep(view.ratio());
    m_zoom->setRange(std::min(zoomStep(.01), step), std::max(zoomStep(64), step));
    m_zoom->setValue(step);
}

void ViewBar::resizeEvent(QResizeEvent* event) {
    QFrame::resizeEvent(event);
    fitContents();
}

void ViewBar::fitContents() {
    for(auto item : std::as_const(m_extra)) item->setVisible(width() >= 660);
    m_index->setVisible(!m_index->text().isEmpty() && width() >= 760);
    m_preview->setVisible(!m_preview->text().isEmpty() && width() >= 760);
    m_zoom->setFixedWidth(width() >= 760 ? 146 : 76);
    m_zoom->setVisible(width() >= 600);
    m_zoomIn->setVisible(width() >= 520);
    m_zoomOut->setVisible(width() >= 520);

    // Account for translated labels, font metrics and long dimensions at each breakpoint.
    // The preview status remains available on the dimensions tooltip.
    auto crowded = [this] { return layout()->minimumSize().width() > width(); };
    if(crowded()) m_preview->hide();
    if(crowded()) m_zoom->setFixedWidth(76);
    if(crowded()) m_index->hide();
    if(crowded()) {
        for(auto item : std::as_const(m_extra)) item->hide();
    }
    if(crowded()) m_zoom->hide();
    if(crowded()) {
        m_zoomIn->hide();
        m_zoomOut->hide();
    }
    layout()->activate();
}
