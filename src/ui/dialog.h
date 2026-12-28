#pragma once

#include <alcor/dialog.h>

#include <QList>
#include <QPointer>

// Ordinary forms use the same shell, registering their callbacks before open().
QDialog* createDialog(QWidget* owner, const Alcor::DialogOptions& options, const Alcor::DialogFactory& create);

// One scope per plugin activation and one for the viewer's built-in commands.
class DialogService final : public Alcor::DialogHost {
public:
    explicit DialogService(QWidget* owner = nullptr);
    ~DialogService() override;
    Q_DISABLE_COPY_MOVE(DialogService)

    QDialog* openDialog(const Alcor::DialogOptions& options, const Alcor::DialogFactory& create) override;
    void setOwner(QWidget* owner);
    void closeMediaDialogs();

private:
    struct Entry {
        QPointer<QDialog> window;
        bool mediaBound;
    };
    QPointer<QWidget> m_owner;
    QList<Entry> m_windows;
    quint64 m_activation = 0;
    quint64 m_mediaRevision = 0;
    bool m_closing = false;
};
