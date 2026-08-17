#pragma once
#include <string>

enum class ReminderMode {
  Tray = 0,
  Popup = 1,
  LockScreen = 2,
  ForceIsolate = 3
};

struct AppSettings {
  int IntervalMinutes = 50;
  int RestMinutes = 2;
  int PreNotifyMinutes = 1;
  ReminderMode ReminderModeValue = ReminderMode::Tray;
  std::wstring ReminderTitle = L"该休息一下了";
  std::wstring ReminderContent = L"站起来走走，看看远处，让眼睛放松一下。";
  bool AutoStart = false;

  static AppSettings CreateDefault();
  static AppSettings Load();
  void Save() const;
};
