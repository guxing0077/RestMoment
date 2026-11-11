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
  /** Explorer 重启或开机托盘未就绪时重新加入图标 */
  void Recreate();
  /** 图标未挂上时重试 NIM_ADD（开机自启常用） */
  void EnsureVisible();
  bool IsAdded() const { return added_; }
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
