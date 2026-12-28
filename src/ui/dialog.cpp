#include "dialog.h"

#include "controls.h"

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QToolButton>
#include <QVBoxLayout>
#include <utility>

namespace {
class DialogTitle final : public QLabel {
public:
    using QLabel::QLabel;

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        setText(fontMetrics().elidedText(window()->windowTitle(), Qt::ElideRight, contentsRect().width()));
    }
};

class Overlay final : public QDialog {
public:
    Overlay(QWidget *owner, const Alcor::DialogOptions &options)
        : QDialog(owner, Qt::Dialog | Qt::FramelessWindowHint), m_size(options.size)
    {
        setWindowModality(Qt::WindowModal);
        setAttribute(Qt::WA_DeleteOnClose);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_NoSystemBackground);
        setWindowTitle(options.title);
        setObjectName("dialogOverlay");
        setStyleSheet(QStringLiteral(R"(
            #dialogOverlay { background: transparent; color: #f2f2f2; }
            #dialogPanel, QScrollArea { background: #2c2c2c; }
            #dialogPanel { border: 1px solid #4b4b4b; border-radius: 12px; }
            #dialogTitle { color: #f5f5f5; font-size: 17px; font-weight: 600; }
            #dialogGroup { color: #bde2ff; font-size: 13px; font-weight: 600; }
            QLabel { color: #ededed; font-size: 13px; }
            #dialogDescription { color: #b8b8b8; font-size: 12px; }
            #dialogError { color: #ffad91; font-size: 12px; }
            #dialogClose { border: none; border-radius: 5px; background: transparent; }
            #dialogClose:hover, #dialogClose:focus { background: #484848; }
            QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
                color: #f3f3f3; background: #202020; border: 1px solid #505050;
                border-radius: 5px; min-height: 30px; padding: 0 8px;
                selection-color: #fff; selection-background-color: #47769a;
            }
            QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
                border-color: #77bdf2;
            }
            QComboBox[dialogChoice="true"] { padding-right: 30px; }
            QComboBox[dialogChoice="true"]::drop-down { subcontrol-origin: padding; border: none; width: 30px; }
            QComboBox[dialogChoice="true"]::down-arrow { image: none; width: 0; height: 0; }
            QComboBox[dialogChoice="true"] QAbstractItemView {
                color: #f3f3f3; background: #2c2c2c; border: 1px solid #505050;
                selection-color: #f5f5f5; selection-background-color: #364e62;
                outline: none;
            }
            QComboBox[dialogChoice="true"] QAbstractItemView::item { padding: 6px 8px; }
            QComboBox[dialogChoice="true"] QAbstractItemView::item:hover { background: #414141; }
            QComboBox[dialogChoice="true"] QAbstractItemView::item:selected { background: #364e62; }
            QCheckBox, QRadioButton { color: #ededed; spacing: 8px; }
            QRadioButton::indicator { width: 14px; height: 14px; border: 1px solid #888;
                                      border-radius: 8px; background: #202020; }
            QRadioButton::indicator:checked { width: 8px; height: 8px; border: 4px solid #83caff;
                                              background: #202020; }
            QRadioButton::indicator:focus, QCheckBox::indicator:focus { border-color: #bde2ff; }
            QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled { color: #929292; }
            QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid #777;
                                   border-radius: 4px; background: #202020; }
            QCheckBox::indicator:checked { border-color: #77bdf2; background: #77bdf2; }
            QScrollArea { border: none; }
            QScrollArea > QWidget#qt_scrollarea_viewport { background: transparent; }
            QScrollBar:vertical { background: #2c2c2c; border: none; width: 14px; margin: 0; }
            QScrollBar::handle:vertical {
                background: #626262; border-radius: 4px; min-height: 24px; margin: 0 3px;
            }
            QScrollBar::handle:vertical:hover { background: #858585; }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
                height: 0; border: none; background: transparent;
            }
            QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
                background: transparent;
            }
            QToolButton#dialogBrowse, QToolButton#dialogColor {
                color: #f2f2f2; background: #393939; border: 1px solid #555;
                border-radius: 5px; min-height: 30px; padding: 0 9px;
            }
            QToolButton#dialogBrowse:hover, QToolButton#dialogColor:hover { background: #484848; }
            QPushButton {
                color: #f2f2f2; background: #393939; border: 1px solid #555;
                border-radius: 6px; min-height: 34px; padding: 0 14px;
            }
            QPushButton:hover { background: #484848; }
            QPushButton:focus { border-color: #77bdf2; }
            QPushButton#dialogAccept { color: #101820; background: #83caff; border-color: #83caff; }
            QPushButton#dialogAccept:hover { background: #9fd6ff; }
            QPushButton#dialogAccept:disabled { color: #aaa; background: #454545; border-color: #505050; }
        )"));

        auto root = new QVBoxLayout(this);
        root->setSizeConstraint(QLayout::SetNoConstraint);
        root->setContentsMargins(0, 0, 0, 0);
        m_panel->setObjectName("dialogPanel");
        root->addWidget(m_panel, 0, Qt::AlignCenter);
        m_layout->setContentsMargins(20, 16, 20, 18);
        m_layout->setSpacing(14);

        auto heading = new QHBoxLayout;
        auto title = new DialogTitle(options.title, m_panel);
        title->setTextFormat(Qt::PlainText);
        title->setObjectName("dialogTitle");
        title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        title->setToolTip(options.title);
        heading->addWidget(title, 1);
        auto close = new QToolButton(m_panel);
        close->setObjectName("dialogClose");
        close->setIcon(Controls::icon(Controls::Symbol::Close));
        close->setIconSize({16, 16});
        close->setFixedSize(30, 30);
        close->setToolTip(QCoreApplication::translate("Dialog", "Close"));
        close->setAccessibleName(close->toolTip());
        connect(close, &QToolButton::clicked, this, &QDialog::reject);
        heading->addWidget(close);
        m_layout->addLayout(heading);

        if (!options.acceptText.isEmpty()) {
            m_footer = new QHBoxLayout;
            m_footer->addStretch(1);
            auto cancel = new QPushButton(QCoreApplication::translate("Dialog", "Cancel"), m_panel);
            connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
            m_footer->addWidget(cancel);
            m_accept = new QPushButton(options.acceptText, m_panel);
            m_accept->setObjectName("dialogAccept");
            m_accept->setDefault(true);
            m_footer->addWidget(m_accept);
            m_layout->addLayout(m_footer);
        }
    }

    Alcor::Dialog parts() { return {this, m_panel, m_accept, m_footer}; }

    void setContent(QWidget *content)
    {
        m_layout->insertWidget(1, content, 1);
        ensurePolished();
        if (m_size.isEmpty())
            m_size = m_panel->sizeHint().expandedTo({360, 180});
        parentWidget()->installEventFilter(this);
        fitOwner();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(0, 0, 0, 158));
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == parentWidget() && (event->type() == QEvent::Resize || event->type() == QEvent::Move))
            fitOwner();
        return QDialog::eventFilter(object, event);
    }

private:
    void fitOwner()
    {
        auto owner = parentWidget();
        const auto available = owner->size() - QSize(36, 36);
        m_panel->setFixedSize(m_size.boundedTo(available.expandedTo({1, 1})));
        setGeometry(QRect(owner->mapToGlobal(QPoint(0, 0)), owner->size()));
    }

    QSize m_size;
    QFrame *m_panel = new QFrame(this);
    QVBoxLayout *m_layout = new QVBoxLayout(m_panel);
    QPushButton *m_accept = nullptr;
    QHBoxLayout *m_footer = nullptr;
};
} // namespace

QDialog *createDialog(QWidget *owner, const Alcor::DialogOptions &options, const Alcor::DialogFactory &create)
{
    if (!owner || !create)
        return nullptr;
    QPointer<Overlay> window = new Overlay(owner, options);
    auto content = create(window->parts());
    if (!window || !content) {
        delete window.data();
        return nullptr;
    }
    window->setContent(content);
    return window.data();
}

DialogService::DialogService(QWidget *owner) : m_owner(owner) {}

DialogService::~DialogService()
{
    setOwner(nullptr);
}

QDialog *DialogService::openDialog(const Alcor::DialogOptions &options, const Alcor::DialogFactory &create)
{
    if (m_closing || !m_owner)
        return nullptr;
    // A content factory can process events, e.g. while querying a device.
    const auto activation = m_activation;
    const auto mediaRevision = m_mediaRevision;
    QPointer<QDialog> window = createDialog(m_owner, options, create);
    if (!window || activation != m_activation || (options.mediaBound && mediaRevision != m_mediaRevision)) {
        delete window.data();
        return nullptr;
    }
    m_windows.removeIf([](const Entry &entry) { return !entry.window; });
    m_windows.append({window, options.mediaBound});
    window->open();
    return window.data();
}

void DialogService::setOwner(QWidget *owner)
{
    ++m_activation;
    const QScopedValueRollback closing(m_closing, true);
    // A closed widget may still be waiting for DeferredDelete. Destroy all plugin widgets
    // while the plugin's code and activation state are still available.
    const auto windows = std::exchange(m_windows, {});
    for (const auto &entry : windows)
        delete entry.window.data();
    m_owner = owner;
}

void DialogService::closeMediaDialogs()
{
    ++m_mediaRevision;
    const QScopedValueRollback closing(m_closing, true);
    const auto windows = m_windows;
    for (const auto &entry : windows) {
        if (entry.mediaBound && entry.window && entry.window->isVisible())
            entry.window->reject();
    }
}
