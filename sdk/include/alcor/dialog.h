#pragma once

#include <QSize>
#include <QString>
#include <functional>

class QDialog;
class QHBoxLayout;
class QPushButton;
class QWidget;

namespace Alcor {

struct DialogOptions {
    QString title;
    QString acceptText;       // Empty omits the standard footer.
    QSize size;               // Preferred panel size. The default follows the content.
    bool mediaBound = false;  // Reject the dialog when the current media changes.
};

// The factory runs synchronously. Return a new widget under parent, or nullptr to cancel.
// The host wires Cancel, Escape and Close. Connect acceptButton to your widget and call
// window->accept() when ready. Both footer pointers are null when acceptText is empty.
struct Dialog {
    QDialog* window;
    QWidget* parent;
    QPushButton* acceptButton;
    QHBoxLayout* footer;
};
using DialogFactory = std::function<QWidget*(const Dialog&)>;

class DialogHost {
public:
    virtual ~DialogHost() = default;
    // Opens a window-modal overlay. The host owns the window and its contents, including
    // during plugin shutdown. Use QPointer to keep a reference beyond the factory call.
    // Returns nullptr if the dialog could not be opened.
    virtual QDialog* openDialog(const DialogOptions& options, const DialogFactory& create) = 0;
};

}  // namespace Alcor
