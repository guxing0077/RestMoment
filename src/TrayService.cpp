#include "TrayService.h"
#include "AppPaths.h"
#include <shellapi.h>

TrayService::TrayService(HWND hwnd) : hwnd_(hwnd) {}

TrayService::~TrayService() {
  if (added_) {
    Shell_NotifyIconW(NIM_DELETE, &nid_);
    added_ = false;
  }
  if (icon_) { DestroyIcon(icon_); icon_ = nullptr; }
}

HICON TrayService::LoadAppIcon() {
  auto path = AppPaths::AppIconFile();
  if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
    path = AppPaths::BundledAssetsDir() + L"\\app.ico";
  HICON h = (HICON)LoadImageW(nullptr, path.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
  if (!h) h = LoadIconW(nullptr, IDI_APPLICATION);
  return h;
}

void TrayService::Init() {
  icon_ = LoadAppIcon();
  ZeroMemory(&nid_, sizeof(nid_));
  nid_.cbSize = sizeof(nid_);
  nid_.hWnd = hwnd_;
  nid_.uID = 1;
  nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
  nid_.uCallbackMessage = WM_TRAYICON;
  nid_.hIcon = icon_;
  wcsncpy_s(nid_.szTip, L"RestMoment 休息提醒", _TRUNCATE);
  Shell_NotifyIconW(NIM_ADD, &nid_);
  nid_.uVersion = NOTIFYICON_VERSION_4;
  Shell_NotifyIconW(NIM_SETVERSION, &nid_);
  added_ = true;
}

void TrayService::ShowBalloon(const std::wstring& title, const std::wstring& text, int timeoutMs) {
  if (!added_) return;
  nid_.uFlags = NIF_INFO | NIF_ICON | NIF_TIP | NIF_SHOWTIP | NIF_MESSAGE;
  wcsncpy_s(nid_.szInfoTitle, title.c_str(), _TRUNCATE);
  wcsncpy_s(nid_.szInfo, text.c_str(), _TRUNCATE);
  nid_.dwInfoFlags = NIIF_INFO;
  nid_.uTimeout = timeoutMs;
  Shell_NotifyIconW(NIM_MODIFY, &nid_);
}

void TrayService::UpdateTooltip(const std::wstring& text) {
  if (!added_) return;
  std::wstring t = text.size() > 63 ? text.substr(0, 63) : text;
  nid_.uFlags = NIF_TIP | NIF_ICON | NIF_MESSAGE | NIF_SHOWTIP;
  wcsncpy_s(nid_.szTip, t.c_str(), _TRUNCATE);
  Shell_NotifyIconW(NIM_MODIFY, &nid_);
}

void TrayService::ShowMenu() {
  POINT pt;
  GetCursorPos(&pt);
  HMENU menu = CreatePopupMenu();
  AppendMenuW(menu, MF_STRING, 1, L"打开主界面");
  AppendMenuW(menu, MF_STRING, 2, L"立即休息");
  AppendMenuW(menu, MF_STRING, 3, L"暂停/继续");
  AppendMenuW(menu, MF_STRING, 4, L"设置");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, 5, L"退出");
  SetForegroundWindow(hwnd_);
  int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd_, nullptr);
  DestroyMenu(menu);
  PostMessageW(hwnd_, WM_NULL, 0, 0);
  switch (cmd) {
    case 1: if (OpenMainRequested) OpenMainRequested(); break;
    case 2: if (StartRestRequested) StartRestRequested(); break;
    case 3: if (PauseResumeRequested) PauseResumeRequested(); break;
    case 4: if (OpenSettingsRequested) OpenSettingsRequested(); break;
    case 5: if (ExitRequested) ExitRequested(); break;
  }
}

bool TrayService::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
  if (msg != WM_TRAYICON) return false;
  if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) {
    ShowMenu();
    return true;
  }
  if (LOWORD(lParam) == WM_LBUTTONDBLCLK || LOWORD(lParam) == NIN_SELECT) {
    if (OpenMainRequested) OpenMainRequested();
    return true;
  }
  return true;
}
