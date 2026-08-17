#include "Uninstall.h"
#include "AppPaths.h"
#include <windows.h>
#include <filesystem>

namespace fs = std::filesystem;

namespace AutoStartService {
  static const wchar_t* KeyPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
  static const wchar_t* AppName = L"RestMoment";

  bool IsEnabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, KeyPath, 0, KEY_READ, &key) != ERROR_SUCCESS) return false;
    wchar_t buf[MAX_PATH]{};
    DWORD type = 0, size = sizeof(buf);
    LONG r = RegQueryValueExW(key, AppName, nullptr, &type, (LPBYTE)buf, &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && buf[0] != 0;
  }

  void SetEnabled(bool enabled) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, KeyPath, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    if (enabled) {
      wchar_t exe[MAX_PATH]{};
      GetModuleFileNameW(nullptr, exe, MAX_PATH);
      std::wstring val = L"\"" + std::wstring(exe) + L"\" --minimized";
      RegSetValueExW(key, AppName, 0, REG_SZ, (const BYTE*)val.c_str(), (DWORD)((val.size() + 1) * sizeof(wchar_t)));
    } else {
      RegDeleteValueW(key, AppName);
    }
    RegCloseKey(key);
  }
}

namespace {
  void TryDelete(const std::wstring& path) {
    try { if (fs::exists(path)) fs::remove(path); } catch (...) {}
  }

  void RemoveUninstallRegistry() {
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RestMoment");
    RegDeleteTreeW(HKEY_CURRENT_USER,
      L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{A8F3C2E1-9B4D-4F6A-8E2C-1D0B7A5C3F91}_is1");
  }
}

namespace UninstallService {
  void Run(bool deleteLocalConfig) {
    AutoStartService::SetEnabled(false);
    TryDelete(AppPaths::StartMenuShortcut());
    TryDelete(AppPaths::DesktopShortcut());
    if (deleteLocalConfig) AppPaths::DeleteAllUserData();

    auto unins = AppPaths::InstallRoot() + L"\\unins000.exe";
    if (!fs::exists(unins)) RemoveUninstallRegistry();
    AppPaths::ScheduleDeleteInstallRoot();
  }
}
