#include "AppPaths.h"
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {
  std::wstring KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &p)) || !p) return {};
    std::wstring s = p;
    CoTaskMemFree(p);
    return s;
  }

  void CopyFileIfMissing(const fs::path& src, const fs::path& dest) {
    try {
      if (!fs::exists(src) || fs::exists(dest)) return;
      fs::create_directories(dest.parent_path());
      fs::copy_file(src, dest, fs::copy_options::skip_existing);
    } catch (...) {}
  }
}

namespace AppPaths {

std::wstring LocalAppData() {
  return KnownFolder(FOLDERID_LocalAppData);
}

std::wstring Root() {
  return LocalAppData() + L"\\RestMoment";
}

std::wstring InstallRoot() {
  return LocalAppData() + L"\\Programs\\RestMoment";
}

std::wstring InstalledExe() {
  return InstallRoot() + L"\\RestMoment.exe";
}

std::wstring SettingsFile() {
  return Root() + L"\\settings.json";
}

std::wstring AssetsDir() {
  return Root() + L"\\Assets";
}

std::wstring WallpapersDir() {
  return AssetsDir() + L"\\Wallpapers";
}

std::wstring AppIconFile() {
  return AssetsDir() + L"\\app.ico";
}

std::wstring StartMenuShortcut() {
  return KnownFolder(FOLDERID_Programs) + L"\\RestMoment.lnk";
}

std::wstring DesktopShortcut() {
  return KnownFolder(FOLDERID_Desktop) + L"\\RestMoment.lnk";
}

std::wstring ExeDir() {
  wchar_t buf[MAX_PATH]{};
  GetModuleFileNameW(nullptr, buf, MAX_PATH);
  fs::path p(buf);
  return p.parent_path().wstring();
}

std::wstring BundledAssetsDir() {
  return ExeDir() + L"\\Assets";
}

void EnsureInitialized() {
  fs::create_directories(Root());
  fs::create_directories(WallpapersDir());

  auto bundled = BundledAssetsDir();
  if (fs::exists(bundled)) {
    CopyFileIfMissing(fs::path(bundled) / L"app.ico", AppIconFile());
    CopyFileIfMissing(fs::path(bundled) / L"app-icon.png", fs::path(AssetsDir()) / L"app-icon.png");
    auto wp = fs::path(bundled) / L"Wallpapers";
    if (fs::exists(wp)) {
      for (auto& e : fs::directory_iterator(wp)) {
        if (!e.is_regular_file()) continue;
        CopyFileIfMissing(e.path(), fs::path(WallpapersDir()) / e.path().filename());
      }
    }
  }

  // 迁移旧 Roaming 配置
  try {
    auto roaming = KnownFolder(FOLDERID_RoamingAppData) + L"\\RestMoment\\settings.json";
    if (!fs::exists(SettingsFile()) && fs::exists(roaming)) {
      fs::copy_file(roaming, SettingsFile(), fs::copy_options::skip_existing);
      fs::remove_all(fs::path(roaming).parent_path());
    }
  } catch (...) {}
}

void DeleteAllUserData() {
  try { if (fs::exists(Root())) fs::remove_all(Root()); } catch (...) {}
  try {
    auto legacy = KnownFolder(FOLDERID_RoamingAppData) + L"\\RestMoment";
    if (fs::exists(legacy)) fs::remove_all(legacy);
  } catch (...) {}
}

bool IsRunningFromInstall() {
  try {
    auto cur = fs::weakly_canonical(ExeDir()).wstring();
    auto inst = fs::weakly_canonical(InstallRoot()).wstring();
    return _wcsicmp(cur.c_str(), inst.c_str()) == 0;
  } catch (...) { return false; }
}

void ScheduleDeleteInstallRoot() {
  if (!fs::exists(InstallRoot())) return;
  auto dir = InstallRoot();
  while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
  auto unins = dir + L"\\unins000.exe";

  std::wstring cmd;
  if (fs::exists(unins)) {
    cmd = L"ping 127.0.0.1 -n 3 > nul & \"" + unins + L"\" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART";
  } else {
    cmd = L"ping 127.0.0.1 -n 3 > nul & rmdir /s /q \"" + dir +
          L"\" & reg delete \"HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RestMoment\" /f > nul 2>&1 & "
          L"reg delete \"HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{A8F3C2E1-9B4D-4F6A-8E2C-1D0B7A5C3F91}_is1\" /f > nul 2>&1";
  }

  std::wstring args = L"/c " + cmd;
  STARTUPINFOW si{ sizeof(si) };
  PROCESS_INFORMATION pi{};
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;
  std::wstring cmdline = L"cmd.exe " + args;
  if (CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }
}

} // namespace AppPaths
