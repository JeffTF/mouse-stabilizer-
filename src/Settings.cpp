#include "Settings.h"
#include <shlobj.h>
#include <fstream>
#include <sstream>

Settings Settings::Defaults() { return {}; }

std::wstring AppDataPath() {
    wchar_t folder[MAX_PATH]{};
    SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, folder);
    std::wstring dir = std::wstring(folder) + L"\\MouseStabilizer";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\settings.ini";
}

bool Settings::Load(const std::wstring& path) {
    smoothing = GetPrivateProfileIntW(L"Filter", L"Smoothing", 35, path.c_str());
    jitter = GetPrivateProfileIntW(L"Filter", L"Jitter", 15, path.c_str());
    responsiveness = GetPrivateProfileIntW(L"Filter", L"Responsiveness", 85, path.c_str());
    adaptive = GetPrivateProfileIntW(L"Filter", L"Adaptive", 1, path.c_str()) != 0;
    hotkeyModifiers = GetPrivateProfileIntW(L"Hotkey", L"Modifiers", MOD_CONTROL, path.c_str());
    hotkeyVirtualKey = GetPrivateProfileIntW(L"Hotkey", L"VirtualKey", VK_F8, path.c_str());
    runAtStartup = GetPrivateProfileIntW(L"General", L"Startup", 0, path.c_str()) != 0;
    return true;
}

bool Settings::Save(const std::wstring& path) const {
    auto put = [&](const wchar_t* section, const wchar_t* key, int value) {
        return WritePrivateProfileStringW(section, key, std::to_wstring(value).c_str(), path.c_str()) != FALSE;
    };
    return put(L"Filter", L"Smoothing", smoothing) && put(L"Filter", L"Jitter", jitter) &&
        put(L"Filter", L"Responsiveness", responsiveness) && put(L"Filter", L"Adaptive", adaptive) &&
        put(L"Hotkey", L"Modifiers", hotkeyModifiers) && put(L"Hotkey", L"VirtualKey", hotkeyVirtualKey) &&
        put(L"General", L"Startup", runAtStartup);
}

bool SetStartup(bool enabled) {
    HKEY key{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return false;
    const wchar_t* name = L"MouseStabilizer";
    LONG result;
    if (enabled) {
        wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring value = L"\"" + std::wstring(exe) + L"\" --tray";
        result = RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()), DWORD((value.size()+1)*sizeof(wchar_t)));
    } else result = RegDeleteValueW(key, name);
    RegCloseKey(key);
    return result == ERROR_SUCCESS || (!enabled && result == ERROR_FILE_NOT_FOUND);
}
