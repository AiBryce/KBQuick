#include "HotkeyManager.h"
#include <windows.h>
#include <QApplication>
#include <QDebug>
#include <algorithm>

HotkeyManager::HotkeyManager(QObject *parent)
    : QObject(parent)
{
    if (qApp)
    {
        qApp->installNativeEventFilter(this);
    }
}

HotkeyManager::~HotkeyManager()
{
    if (qApp)
    {
        qApp->removeNativeEventFilter(this);
    }

    for (const auto &hk : hotkeys_)
    {
        ::UnregisterHotKey(nullptr, hk.id);
    }
}

bool HotkeyManager::RegisterHotkey(int id, Qt::Key key, Qt::KeyboardModifiers modifiers)
{

    UINT vk = static_cast<UINT>(key);
    UINT fs_modifiers = 0;

    if (modifiers & Qt::AltModifier)
        fs_modifiers |= MOD_ALT;
    if (modifiers & Qt::ControlModifier)
        fs_modifiers |= MOD_CONTROL;
    if (modifiers & Qt::ShiftModifier)
        fs_modifiers |= MOD_SHIFT;
    if (modifiers & Qt::MetaModifier)
        fs_modifiers |= MOD_WIN;

    if (::RegisterHotKey(nullptr, id, fs_modifiers, vk))
    {
        hotkeys_.push_back({id, key, modifiers});
        return true;
    }
    return false;
}

bool HotkeyManager::UnregisterHotkey(int id)
{
    if (::UnregisterHotKey(nullptr, id))
    {

        auto it = std::remove_if(hotkeys_.begin(), hotkeys_.end(),
                                 [id](const auto &hk)
                                 { return hk.id == id; });
        hotkeys_.erase(it, hotkeys_.end());
        return true;
    }
    return false;
}

bool HotkeyManager::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(eventType);
    Q_UNUSED(result);

    MSG *msg = static_cast<MSG *>(message);

    if (msg->message == WM_HOTKEY)
    {

        int hotkey_id = static_cast<int>(msg->wParam);
        emit HotkeyPressed(hotkey_id);
        return true;
    }
    return false;
}
