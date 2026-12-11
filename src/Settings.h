#pragma once
#include <windows.h>
#include <string>

struct Settings {
    int smoothing = 35;
    int jitter = 15;
    int responsiveness = 85;
    bool adaptive = true;
    UINT hotkeyModifiers = MOD_CONTROL;
    UINT hotkeyVirtualKey = VK_F8;
    bool runAtStartup = false;
    static Settings Defaults();
    bool Load(const std::wstring& path);
    bool Save(const std::wstring& path) const;
};

std::wstring AppDataPath();
bool SetStartup(bool enabled);
