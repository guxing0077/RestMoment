#pragma once
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <functional>

class TrayService {
public:
  using Callback = std::function<void()>;

  explicit TrayService(HWND hwnd);
  ~TrayService();

  void Init();
  void ShowBalloon(const std::wstring& title, const std::wstring& text, int timeoutMs = 5000);
  void UpdateTooltip(const std::wstring& text);
  bool HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

  Callback OpenMainRequested;
  Callback OpenSettingsRequested;
  Callback StartRestRequested;
  Callback PauseResumeRequested;
  Callback ExitRequested;

  static constexpr UINT WM_TRAYICON = WM_APP + 1;

private:
  HICON LoadAppIcon();
  void ShowMenu();

  HWND hwnd_ = nullptr;
  NOTIFYICONDATAW nid_{};
  HICON icon_ = nullptr;
  bool added_ = false;
};
