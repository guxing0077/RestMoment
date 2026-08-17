#pragma once
#include <string>

namespace AppPaths {
  std::wstring LocalAppData();
  std::wstring Root();
  std::wstring InstallRoot();
  std::wstring InstalledExe();
  std::wstring SettingsFile();
  std::wstring AssetsDir();
  std::wstring WallpapersDir();
  std::wstring AppIconFile();
  std::wstring StartMenuShortcut();
  std::wstring DesktopShortcut();
  std::wstring ExeDir();
  std::wstring BundledAssetsDir();

  void EnsureInitialized();
  void DeleteAllUserData();
  void ScheduleDeleteInstallRoot();
  bool IsRunningFromInstall();
}
