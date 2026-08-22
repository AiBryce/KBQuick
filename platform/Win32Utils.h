#pragma once
#include <windows.h>
#include <string>

namespace Win32Utils
{

    inline uint32_t GetClipboardSequence()
    {
        return ::GetClipboardSequenceNumber();
    }

    inline HWND GetForegroundHwnd()
    {
        return ::GetForegroundWindow();
    }

    inline bool SetForegroundHwnd(HWND hwnd)
    {
        if (!hwnd)
            return false;
        return ::SetForegroundWindow(hwnd) != FALSE;
    }

    inline bool IsWindows11OrGreater()
    {

        HMODULE hMod = GetModuleHandleW(L"ntdll.dll");
        if (!hMod)
            return false;

        using RtlGetVersionPtr = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);
        auto RtlGetVersion = reinterpret_cast<RtlGetVersionPtr>(
            GetProcAddress(hMod, "RtlGetVersion"));

        if (!RtlGetVersion)
            return false;

        RTL_OSVERSIONINFOW osvi = {};
        osvi.dwOSVersionInfoSize = sizeof(osvi);
        if (RtlGetVersion(&osvi) == 0)
        {

            return osvi.dwMajorVersion >= 10 && osvi.dwBuildNumber >= 22000;
        }
        return false;
    }

}
