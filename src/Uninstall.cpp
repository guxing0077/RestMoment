#include "Uninstall.h"
#include "AppPaths.h"
#include <windows.h>
#include <tlhelp32.h>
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

  /** 结束除当前进程外的所有 RestMoment.exe，避免卸载后托盘进程仍在 */
  void TerminateOtherInstances() {
    DWORD self = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe{ sizeof(pe) };
    if (Process32FirstW(snap, &pe)) {
      do {
        if (_wcsicmp(pe.szExeFile, L"RestMoment.exe") != 0) continue;
        if (pe.th32ProcessID == self) continue;
        HANDLE proc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
        if (!proc) continue;
        TerminateProcess(proc, 0);
        WaitForSingleObject(proc, 3000);
        CloseHandle(proc);
      } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
  }
}

namespace UninstallService {
  void Run(bool deleteLocalConfig) {
    // 先停掉正在运行的主进程，再清理文件/注册表
    TerminateOtherInstances();

    AutoStartService::SetEnabled(false);
    TryDelete(AppPaths::StartMenuShortcut());
    TryDelete(AppPaths::DesktopShortcut());
    if (deleteLocalConfig) AppPaths::DeleteAllUserData();

    auto unins = AppPaths::InstallRoot() + L"\\unins000.exe";
    if (!fs::exists(unins)) RemoveUninstallRegistry();
    AppPaths::ScheduleDeleteInstallRoot();
  }
}
