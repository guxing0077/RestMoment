#pragma once
#include "AppSettings.h"
#include "RestEngine.h"
#include "TrayService.h"
#include "KeyboardBlocker.h"
#include <vector>
#include <windows.h>

class ReminderService {
public:
  ReminderService(TrayService& tray, HWND owner);

  void ShowPreNotify(const AppSettings& settings);
  void StartRest(const AppSettings& settings, RestEngine& engine);
  void EndRest();
  void RefreshForceWindows();

private:
  void ShowForceWindows(const AppSettings& settings, RestEngine& engine);
  void CloseForceWindows();

  TrayService& tray_;
  HWND owner_ = nullptr;
  KeyboardBlocker blocker_;
  std::vector<HWND> forceWindows_;
  RestEngine* engine_ = nullptr;
  AppSettings forceSettings_;
};
