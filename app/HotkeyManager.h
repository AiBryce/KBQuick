#pragma once
#include <QObject>
#include <QAbstractNativeEventFilter>

class HotkeyManager : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
public:
    explicit HotkeyManager(QObject *parent = nullptr);

    ~HotkeyManager() override;

    // register a hotkey
    // return true if the hotkey is successfully registered, false otherwise
    bool RegisterHotkey(int id, Qt::Key key, Qt::KeyboardModifiers modifiers);

    // unregister a hotkey
    // return true if the hotkey is successfully unregistered, false otherwise
    bool UnregisterHotkey(int id);

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

signals:

    void HotkeyPressed(int hotkey_id);

private:
    struct HotkeyMapping
    {
        int id;
        Qt::Key key;
        Qt::KeyboardModifiers modifiers;
    };

    std::vector<HotkeyMapping> hotkeys_;
};
