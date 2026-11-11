#include "UiWindows.h"
#include "WallpaperCarousel.h"
#include "AppPaths.h"
#include "Theme.h"
#include <commctrl.h>
#include <string>
#include <vector>

#pragma comment(lib, "comctl32.lib")

namespace {
  enum : int {
    IDC_STATUS = 1001,
    IDC_COUNTDOWN = 1002,
    IDC_HINT = 1003,
    IDC_PAUSE = 1004,
    IDC_RESTNOW = 1005,
    IDC_SETTINGS = 1006,
    IDC_INTERVAL = 2001,
    IDC_REST = 2002,
    IDC_PRE = 2003,
    IDC_TITLE = 2004,
    IDC_CONTENT = 2005,
    IDC_AUTOSTART = 2006,
    IDC_MODE_TRAY = 2010,
    IDC_MODE_POPUP = 2011,
    IDC_MODE_LOCK = 2012,
    IDC_MODE_FORCE = 2013,
    IDC_SAVE = 2020,
    IDC_CANCEL = 2021,
    IDC_RESET = 2022,
    IDC_REST_LABEL = 2023,
    IDC_HEADING = 2024,
    IDC_OK = 3001,
    IDC_POPUP_TITLE = 3002,
    IDC_POPUP_CONTENT = 3003,
    IDC_UNINSTALL_OK = 4001,
    IDC_UNINSTALL_CANCEL = 4002,
    IDC_DELETE_CONFIG = 4003,
    IDC_UNINSTALL_TITLE = 4004,
    IDC_UNINSTALL_DESC = 4005,
    IDC_UNINSTALL_PATH = 4006,
  };

  struct MainState {
    RestEngine* engine = nullptr;
    AppSettings* settings = nullptr;
    void (*openSettings)() = nullptr;
    HFONT titleFont = nullptr;
    HFONT bigFont = nullptr;
    HFONT normalFont = nullptr;
    HFONT statusFont = nullptr;
    HBRUSH bgBrush = nullptr;
  };

  struct ForceState {
    RestEngine* engine = nullptr;
    AppSettings settings;
    bool primary = false;
    bool allowClose = false;
    RECT monitor{};
    UINT_PTR focusTimer = 0;
    wchar_t lastCd[32]{};
    wchar_t lastClock[32]{};
    RECT cardRc{};
  };

  struct SettingsDlgData {
    AppSettings current;
    AppSettings* result = nullptr;
    bool ok = false;
    int restKeep = 2;
    HFONT titleFont = nullptr;
    HFONT normalFont = nullptr;
    HFONT mutedFont = nullptr;
    HBRUSH bgBrush = nullptr;
  };

  MainState* MainFrom(HWND hwnd) {
    return reinterpret_cast<MainState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }

  void FormatMmSs(std::chrono::milliseconds ms, wchar_t* buf, size_t n) {
    auto total = ms.count() / 1000;
    if (total < 0) total = 0;
    swprintf_s(buf, n, L"%02d:%02d", (int)(total / 60), (int)(total % 60));
  }

  void GetForceCardRect(const RECT& client, RECT& card) {
    const int cw = 480, ch = 360;
    card.left = (client.right - cw) / 2;
    card.top = (client.bottom - ch) / 2;
    card.right = card.left + cw;
    card.bottom = card.top + ch;
  }

  /** 格式化当前系统时间 HH:MM:SS */
  void FormatSystemClock(wchar_t* buf, size_t n) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    swprintf_s(buf, n, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
  }

  void PaintForceContent(HWND hwnd, ForceState* st, HDC hdc, const RECT& rc) {
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    Gdiplus::SolidBrush black(Gdiplus::Color(255, 0, 0, 0));
    g.FillRectangle(&black, 0, 0, rc.right, rc.bottom);
    Theme::DrawImageCover(g, WallpaperCarousel::Instance().Current(), rc.right, rc.bottom);

    if (!st) return;

    // 所有屏幕绘制相同内容（标题 / 倒计时 / 系统时间）
    RECT cardRc{};
    GetForceCardRect(rc, cardRc);
    st->cardRc = cardRc;
    int x = cardRc.left, y = cardRc.top, cw = cardRc.right - cardRc.left, ch = cardRc.bottom - cardRc.top;

    Gdiplus::SolidBrush cardBrush(Theme::Gp(Theme::Bg));
    Theme::FillRoundRect(g, cardBrush, x, y, cw, ch, 12);

    Gdiplus::FontFamily ffUi(Theme::FontUi());
    Gdiplus::FontFamily ffAlt(Theme::FontUiAlt());
    const Gdiplus::FontFamily* ff = (ffUi.GetLastStatus() == Gdiplus::Ok) ? &ffUi : &ffAlt;

    Gdiplus::Font titleFont(ff, 28, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font bodyFont(ff, 15, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font countFont(ff, 48, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font clockFont(ff, 22, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font hintFont(ff, 12, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

    Gdiplus::SolidBrush textBrush(Theme::Gp(Theme::Text));
    Gdiplus::SolidBrush mutedBrush(Theme::Gp(Theme::Muted));
    Gdiplus::SolidBrush accentBrush(Theme::Gp(Theme::Accent));

    Gdiplus::StringFormat center;
    center.SetAlignment(Gdiplus::StringAlignmentCenter);
    center.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    Gdiplus::RectF rTitle((Gdiplus::REAL)(x + 40), (Gdiplus::REAL)(y + 36), (Gdiplus::REAL)(cw - 80), 40);
    g.DrawString(st->settings.ReminderTitle.c_str(), -1, &titleFont, rTitle, &center, &textBrush);

    Gdiplus::RectF rBody((Gdiplus::REAL)(x + 40), (Gdiplus::REAL)(y + 80), (Gdiplus::REAL)(cw - 80), 48);
    g.DrawString(st->settings.ReminderContent.c_str(), -1, &bodyFont, rBody, &center, &mutedBrush);

    wchar_t cd[32]{};
    if (st->engine) FormatMmSs(st->engine->Remaining(), cd, 32);
    else wcscpy_s(cd, L"00:00");
    wcscpy_s(st->lastCd, cd);
    Gdiplus::RectF rCd((Gdiplus::REAL)x, (Gdiplus::REAL)(y + 140), (Gdiplus::REAL)cw, 64);
    g.DrawString(cd, -1, &countFont, rCd, &center, &accentBrush);

    wchar_t clock[32]{};
    FormatSystemClock(clock, 32);
    wcscpy_s(st->lastClock, clock);
    wchar_t clockLine[64]{};
    swprintf_s(clockLine, L"当前时间  %s", clock);
    Gdiplus::RectF rClock((Gdiplus::REAL)(x + 40), (Gdiplus::REAL)(y + 214), (Gdiplus::REAL)(cw - 80), 36);
    g.DrawString(clockLine, -1, &clockFont, rClock, &center, &textBrush);

    Gdiplus::RectF rHint((Gdiplus::REAL)(x + 40), (Gdiplus::REAL)(y + 280), (Gdiplus::REAL)(cw - 80), 28);
    g.DrawString(L"请稍作休息，倒计时结束后自动恢复", -1, &hintFont, rHint, &center, &mutedBrush);
  }

  void PaintForceDoubleBuffered(HWND hwnd, ForceState* st) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc; GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) { EndPaint(hwnd, &ps); return; }

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    PaintForceContent(hwnd, st, mem, rc);
    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
  }

  void KeepForceOnTop(HWND hwnd, ForceState* st) {
    if (!st || !IsWindowVisible(hwnd)) return;
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
      SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOSENDCHANGING);
    if (st->primary) {
      HWND fg = GetForegroundWindow();
      DWORD pid = 0;
      GetWindowThreadProcessId(fg, &pid);
      if (pid != GetCurrentProcessId()) {
        // 仅在焦点被其他进程抢走时轻量抢回，避免反复 Activate 造成闪烁
        BringWindowToTop(hwnd);
        SetForegroundWindow(hwnd);
      }
    }
  }

  void DrawOwnerButton(const DRAWITEMSTRUCT* dis, bool primary) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    bool hot = (dis->itemState & ODS_SELECTED) != 0;
    bool focus = (dis->itemState & ODS_FOCUS) != 0;

    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    Gdiplus::SolidBrush bg(Theme::Gp(Theme::Bg));
    g.FillRectangle(&bg, rc.left - 2, rc.top - 2, rc.right - rc.left + 4, rc.bottom - rc.top + 4);

    COLORREF fill = primary ? (hot ? Theme::AccentHover : Theme::Accent) : Theme::Bg;
    COLORREF border = Theme::Accent;
    COLORREF text = primary ? RGB(255, 255, 255) : Theme::Accent;
    if (disabled) {
      fill = Theme::Line;
      border = Theme::Line;
      text = Theme::Muted;
    }

    Gdiplus::SolidBrush fillBrush(Theme::Gp(fill));
    Theme::FillRoundRect(g, fillBrush, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, 6);
    if (!primary && !disabled) {
      Gdiplus::Pen pen(Theme::Gp(border), 1.5f);
      Theme::DrawRoundRect(g, pen, rc.left + 1, rc.top + 1, rc.right - rc.left - 2, rc.bottom - rc.top - 2, 6);
    }

    wchar_t textBuf[64]{};
    GetWindowTextW(dis->hwndItem, textBuf, 64);
    Gdiplus::FontFamily ff(Theme::FontUi());
    Gdiplus::Font font(&ff, 14, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush textBrush(Theme::Gp(text));
    Gdiplus::StringFormat fmt;
    fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
    fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::RectF r((Gdiplus::REAL)rc.left, (Gdiplus::REAL)rc.top,
                     (Gdiplus::REAL)(rc.right - rc.left), (Gdiplus::REAL)(rc.bottom - rc.top));
    g.DrawString(textBuf, -1, &font, r, &fmt, &textBrush);
    if (focus && !disabled) {
      RECT fr = rc;
      InflateRect(&fr, -4, -4);
      DrawFocusRect(hdc, &fr);
    }
  }

  LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = MainFrom(hwnd);
    switch (msg) {
      case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        st = new MainState();
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        st->bgBrush = CreateSolidBrush(Theme::Bg);
        st->titleFont = Theme::MakeFont(28, FW_SEMIBOLD);
        st->bigFont = Theme::MakeFont(64, FW_LIGHT);
        st->normalFont = Theme::MakeFont(14, FW_NORMAL);
        st->statusFont = Theme::MakeFont(13, FW_NORMAL);

        CreateWindowW(L"STATIC", L"RestMoment", WS_CHILD | WS_VISIBLE,
          28, 28, 340, 36, hwnd, nullptr, cs->hInstance, nullptr);
        CreateWindowW(L"STATIC", L"工作中", WS_CHILD | WS_VISIBLE,
          28, 68, 340, 22, hwnd, (HMENU)IDC_STATUS, cs->hInstance, nullptr);
        CreateWindowW(L"STATIC", L"50:00", WS_CHILD | WS_VISIBLE | SS_CENTER,
          28, 130, 340, 80, hwnd, (HMENU)IDC_COUNTDOWN, cs->hInstance, nullptr);
        CreateWindowW(L"STATIC", L"距离下次休息", WS_CHILD | WS_VISIBLE | SS_CENTER,
          28, 218, 340, 22, hwnd, (HMENU)IDC_HINT, cs->hInstance, nullptr);
        CreateWindowW(L"BUTTON", L"暂停", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
          28, 280, 160, 36, hwnd, (HMENU)IDC_PAUSE, cs->hInstance, nullptr);
        CreateWindowW(L"BUTTON", L"立即休息", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
          208, 280, 160, 36, hwnd, (HMENU)IDC_RESTNOW, cs->hInstance, nullptr);
        CreateWindowW(L"BUTTON", L"设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
          28, 328, 340, 36, hwnd, (HMENU)IDC_SETTINGS, cs->hInstance, nullptr);

        EnumChildWindows(hwnd, [](HWND child, LPARAM lp) -> BOOL {
          auto* s = reinterpret_cast<MainState*>(lp);
          int id = GetDlgCtrlID(child);
          wchar_t cls[32]{};
          GetClassNameW(child, cls, 32);
          if (_wcsicmp(cls, L"Static") == 0) {
            if (id == IDC_COUNTDOWN) SendMessageW(child, WM_SETFONT, (WPARAM)s->bigFont, TRUE);
            else if (id == 0) SendMessageW(child, WM_SETFONT, (WPARAM)s->titleFont, TRUE);
            else if (id == IDC_STATUS || id == IDC_HINT)
              SendMessageW(child, WM_SETFONT, (WPARAM)s->statusFont, TRUE);
            else SendMessageW(child, WM_SETFONT, (WPARAM)s->normalFont, TRUE);
          }
          return TRUE;
        }, (LPARAM)st);
        return 0;
      }
      case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (dis->CtlType == ODT_BUTTON) {
          bool primary = dis->CtlID == IDC_RESTNOW;
          DrawOwnerButton(dis, primary);
          return TRUE;
        }
        break;
      }
      case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        int id = GetDlgCtrlID((HWND)lParam);
        SetBkColor(hdc, Theme::Bg);
        if (id == IDC_COUNTDOWN) SetTextColor(hdc, Theme::Accent);
        else if (id == IDC_STATUS || id == IDC_HINT) SetTextColor(hdc, Theme::Muted);
        else SetTextColor(hdc, Theme::Text);
        return (LRESULT)(st ? st->bgBrush : GetStockObject(WHITE_BRUSH));
      }
      case WM_ERASEBKGND: {
        RECT rc; GetClientRect(hwnd, &rc);
        FillRect((HDC)wParam, &rc, st ? st->bgBrush : (HBRUSH)GetStockObject(WHITE_BRUSH));
        return 1;
      }
      case WM_COMMAND: {
        if (!st || !st->engine) break;
        switch (LOWORD(wParam)) {
          case IDC_PAUSE:
            if (st->engine->CurrentState() == RestEngine::State::Paused) st->engine->Resume();
            else if (st->engine->CurrentState() == RestEngine::State::Working) st->engine->Pause();
            MainWindow_Refresh(hwnd);
            break;
          case IDC_RESTNOW:
            st->engine->StartRestNow();
            break;
          case IDC_SETTINGS:
            if (st->openSettings) st->openSettings();
            break;
        }
        return 0;
      }
      case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
      case WM_DESTROY:
        if (st) {
          if (st->titleFont) DeleteObject(st->titleFont);
          if (st->bigFont) DeleteObject(st->bigFont);
          if (st->normalFont) DeleteObject(st->normalFont);
          if (st->statusFont) DeleteObject(st->statusFont);
          if (st->bgBrush) DeleteObject(st->bgBrush);
          delete st;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }

  void UpdateRestVisibility(HWND hwnd) {
    BOOL force = IsDlgButtonChecked(hwnd, IDC_MODE_FORCE) == BST_CHECKED;
    ShowWindow(GetDlgItem(hwnd, IDC_REST_LABEL), force ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(hwnd, IDC_REST), force ? SW_SHOW : SW_HIDE);
  }

  void FillSettings(HWND hwnd, const AppSettings& s, SettingsDlgData* data) {
    SetDlgItemInt(hwnd, IDC_INTERVAL, s.IntervalMinutes, FALSE);
    SetDlgItemInt(hwnd, IDC_REST, s.RestMinutes, FALSE);
    SetDlgItemInt(hwnd, IDC_PRE, s.PreNotifyMinutes, FALSE);
    SetDlgItemTextW(hwnd, IDC_TITLE, s.ReminderTitle.c_str());
    SetDlgItemTextW(hwnd, IDC_CONTENT, s.ReminderContent.c_str());
    CheckDlgButton(hwnd, IDC_AUTOSTART, s.AutoStart ? BST_CHECKED : BST_UNCHECKED);
    CheckRadioButton(hwnd, IDC_MODE_TRAY, IDC_MODE_FORCE, IDC_MODE_TRAY + (int)s.ReminderModeValue);
    data->restKeep = s.RestMinutes;
    UpdateRestVisibility(hwnd);
  }

  void ApplyChildFonts(HWND hwnd, SettingsDlgData* data) {
    EnumChildWindows(hwnd, [](HWND child, LPARAM lp) -> BOOL {
      auto* d = reinterpret_cast<SettingsDlgData*>(lp);
      int id = GetDlgCtrlID(child);
      wchar_t cls[32]{};
      GetClassNameW(child, cls, 32);
      if (_wcsicmp(cls, L"Static") == 0) {
        if (id == IDC_HEADING) SendMessageW(child, WM_SETFONT, (WPARAM)d->titleFont, TRUE);
        else SendMessageW(child, WM_SETFONT, (WPARAM)d->mutedFont, TRUE);
      } else {
        SendMessageW(child, WM_SETFONT, (WPARAM)d->normalFont, TRUE);
      }
      return TRUE;
    }, (LPARAM)data);
  }

  LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* data = reinterpret_cast<SettingsDlgData*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
      case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        data = reinterpret_cast<SettingsDlgData*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)data);
        data->bgBrush = CreateSolidBrush(Theme::Bg);
        data->titleFont = Theme::MakeFont(20, FW_SEMIBOLD);
        data->normalFont = Theme::MakeFont(14, FW_NORMAL);
        data->mutedFont = Theme::MakeFont(13, FW_NORMAL);
        HINSTANCE inst = cs->hInstance;
        int y = 20;
        auto addLabel = [&](const wchar_t* t, int id = 0) {
          CreateWindowW(L"STATIC", t, WS_CHILD | WS_VISIBLE, 24, y, 380, 20, hwnd, (HMENU)(INT_PTR)id, inst, nullptr);
          y += 22;
        };
        CreateWindowW(L"STATIC", L"休息设置", WS_CHILD | WS_VISIBLE,
          24, y, 380, 28, hwnd, (HMENU)IDC_HEADING, inst, nullptr); y += 40;
        addLabel(L"休息间隔（分钟）");
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_NUMBER,
          24, y, 380, 28, hwnd, (HMENU)IDC_INTERVAL, inst, nullptr); y += 40;
        addLabel(L"提醒方式（单选）");
        CreateWindowW(L"BUTTON", L"托盘提示", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | WS_GROUP,
          24, y, 380, 22, hwnd, (HMENU)IDC_MODE_TRAY, inst, nullptr); y += 24;
        CreateWindowW(L"BUTTON", L"弹框提示", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
          24, y, 380, 22, hwnd, (HMENU)IDC_MODE_POPUP, inst, nullptr); y += 24;
        CreateWindowW(L"BUTTON", L"电脑锁屏", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
          24, y, 380, 22, hwnd, (HMENU)IDC_MODE_LOCK, inst, nullptr); y += 24;
        CreateWindowW(L"BUTTON", L"强制屏幕隔离（无法中断）", WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
          24, y, 380, 22, hwnd, (HMENU)IDC_MODE_FORCE, inst, nullptr); y += 30;
        CreateWindowW(L"STATIC", L"休息时长（分钟）", WS_CHILD | WS_VISIBLE,
          24, y, 380, 20, hwnd, (HMENU)IDC_REST_LABEL, inst, nullptr); y += 22;
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_NUMBER,
          24, y, 380, 28, hwnd, (HMENU)IDC_REST, inst, nullptr); y += 40;
        addLabel(L"休息前提醒（分钟，0=关闭）");
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_NUMBER,
          24, y, 380, 28, hwnd, (HMENU)IDC_PRE, inst, nullptr); y += 40;
        addLabel(L"提醒标题");
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE,
          24, y, 380, 28, hwnd, (HMENU)IDC_TITLE, inst, nullptr); y += 40;
        addLabel(L"提醒内容");
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
          24, y, 380, 72, hwnd, (HMENU)IDC_CONTENT, inst, nullptr); y += 84;
        CreateWindowW(L"BUTTON", L"开机自启", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
          24, y, 380, 24, hwnd, (HMENU)IDC_AUTOSTART, inst, nullptr); y += 36;
        CreateWindowW(L"BUTTON", L"恢复默认设置", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
          24, y, 380, 34, hwnd, (HMENU)IDC_RESET, inst, nullptr); y += 46;
        CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
          24, y, 180, 34, hwnd, (HMENU)IDC_CANCEL, inst, nullptr);
        CreateWindowW(L"BUTTON", L"保存", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
          224, y, 180, 34, hwnd, (HMENU)IDC_SAVE, inst, nullptr);
        ApplyChildFonts(hwnd, data);
        FillSettings(hwnd, data->current, data);
        return 0;
      }
      case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (dis->CtlType == ODT_BUTTON) {
          DrawOwnerButton(dis, dis->CtlID == IDC_SAVE);
          return TRUE;
        }
        break;
      }
      case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, Theme::Bg);
        int id = GetDlgCtrlID((HWND)lParam);
        SetTextColor(hdc, id == IDC_HEADING ? Theme::Text : Theme::Muted);
        return (LRESULT)(data ? data->bgBrush : GetStockObject(WHITE_BRUSH));
      }
      case WM_CTLCOLORBTN: {
        SetBkColor((HDC)wParam, Theme::Bg);
        return (LRESULT)(data ? data->bgBrush : GetStockObject(WHITE_BRUSH));
      }
      case WM_ERASEBKGND: {
        RECT rc; GetClientRect(hwnd, &rc);
        FillRect((HDC)wParam, &rc, data ? data->bgBrush : (HBRUSH)GetStockObject(WHITE_BRUSH));
        return 1;
      }
      case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id >= IDC_MODE_TRAY && id <= IDC_MODE_FORCE) UpdateRestVisibility(hwnd);
        if (id == IDC_RESET) {
          FillSettings(hwnd, AppSettings::CreateDefault(), data);
          MessageBoxW(hwnd, L"已恢复默认值，请点击「保存」生效。", L"恢复默认设置", MB_OK);
        } else if (id == IDC_CANCEL) {
          DestroyWindow(hwnd);
        } else if (id == IDC_SAVE) {
          BOOL ok = FALSE;
          int interval = GetDlgItemInt(hwnd, IDC_INTERVAL, &ok, FALSE);
          if (!ok || interval < 1) {
            MessageBoxW(hwnd, L"休息间隔请输入 ≥1 的整数（分钟）", L"提示", MB_OK | MB_ICONWARNING);
            return 0;
          }
          ReminderMode mode = ReminderMode::ForceIsolate;
          if (IsDlgButtonChecked(hwnd, IDC_MODE_TRAY)) mode = ReminderMode::Tray;
          else if (IsDlgButtonChecked(hwnd, IDC_MODE_POPUP)) mode = ReminderMode::Popup;
          else if (IsDlgButtonChecked(hwnd, IDC_MODE_LOCK)) mode = ReminderMode::LockScreen;
          int rest = data->restKeep;
          if (mode == ReminderMode::ForceIsolate) {
            rest = GetDlgItemInt(hwnd, IDC_REST, &ok, FALSE);
            if (!ok || rest < 1) {
              MessageBoxW(hwnd, L"休息时长请输入 ≥1 的整数（分钟）", L"提示", MB_OK | MB_ICONWARNING);
              return 0;
            }
            data->restKeep = rest;
          }
          int pre = GetDlgItemInt(hwnd, IDC_PRE, &ok, FALSE);
          if (!ok || pre < 0) {
            MessageBoxW(hwnd, L"提前提醒请输入 ≥0 的整数（分钟）", L"提示", MB_OK | MB_ICONWARNING);
            return 0;
          }
          wchar_t title[256]{}, content[1024]{};
          GetDlgItemTextW(hwnd, IDC_TITLE, title, 256);
          GetDlgItemTextW(hwnd, IDC_CONTENT, content, 1024);
          AppSettings r;
          r.IntervalMinutes = interval;
          r.RestMinutes = rest;
          r.PreNotifyMinutes = pre;
          r.ReminderModeValue = mode;
          r.ReminderTitle = title[0] ? title : L"该休息一下了";
          r.ReminderContent = content[0] ? content : L"站起来走走，看看远处，让眼睛放松一下。";
          r.AutoStart = IsDlgButtonChecked(hwnd, IDC_AUTOSTART) == BST_CHECKED;
          *data->result = r;
          data->ok = true;
          DestroyWindow(hwnd);
        }
        return 0;
      }
      case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
      case WM_DESTROY:
        if (data) {
          if (data->titleFont) DeleteObject(data->titleFont);
          if (data->normalFont) DeleteObject(data->normalFont);
          if (data->mutedFont) DeleteObject(data->mutedFont);
          if (data->bgBrush) DeleteObject(data->bgBrush);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }

  struct PopupState {
    HFONT titleFont = nullptr;
    HFONT bodyFont = nullptr;
    HFONT btnFont = nullptr;
    HBRUSH bgBrush = nullptr;
  };

  LRESULT CALLBACK PopupProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<PopupState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
      case WM_CREATE: {
        st = new PopupState();
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        st->bgBrush = CreateSolidBrush(Theme::Bg);
        st->titleFont = Theme::MakeFont(18, FW_SEMIBOLD);
        st->bodyFont = Theme::MakeFont(14, FW_NORMAL);
        st->btnFont = Theme::MakeFont(14, FW_NORMAL);
        return 0;
      }
      case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (dis->CtlType == ODT_BUTTON) {
          DrawOwnerButton(dis, true);
          return TRUE;
        }
        break;
      }
      case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, Theme::Bg);
        int id = GetDlgCtrlID((HWND)lParam);
        SetTextColor(hdc, id == IDC_POPUP_TITLE ? Theme::Text : Theme::Muted);
        return (LRESULT)(st ? st->bgBrush : GetStockObject(WHITE_BRUSH));
      }
      case WM_ERASEBKGND: {
        RECT rc; GetClientRect(hwnd, &rc);
        FillRect((HDC)wParam, &rc, st ? st->bgBrush : (HBRUSH)GetStockObject(WHITE_BRUSH));
        return 1;
      }
      case WM_COMMAND:
        if (LOWORD(wParam) == IDC_OK) DestroyWindow(hwnd);
        return 0;
      case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
      case WM_DESTROY:
        if (st) {
          if (st->titleFont) DeleteObject(st->titleFont);
          if (st->bodyFont) DeleteObject(st->bodyFont);
          if (st->btnFont) DeleteObject(st->btnFont);
          if (st->bgBrush) DeleteObject(st->bgBrush);
          delete st;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }

  struct UninstallState {
    int* result = nullptr;
    HFONT titleFont = nullptr;
    HFONT normalFont = nullptr;
    HFONT smallFont = nullptr;
    HBRUSH whiteBrush = nullptr;
    HBRUSH accentBrush = nullptr;
  };

  LRESULT CALLBACK UninstallProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<UninstallState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    constexpr int kSide = 180;
    switch (msg) {
      case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        st = new UninstallState();
        st->result = reinterpret_cast<int*>(cs->lpCreateParams);
        st->whiteBrush = CreateSolidBrush(RGB(255, 255, 255));
        st->accentBrush = CreateSolidBrush(Theme::Accent);
        st->titleFont = Theme::MakeFont(20, FW_SEMIBOLD);
        st->normalFont = Theme::MakeFont(14, FW_NORMAL);
        st->smallFont = Theme::MakeFont(12, FW_NORMAL);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        const int x = kSide + 28;
        const int contentW = 300;
        HINSTANCE inst = cs->hInstance;

        HWND title = CreateWindowW(L"STATIC", L"卸载 RestMoment", WS_CHILD | WS_VISIBLE,
          x, 24, contentW, 28, hwnd, (HMENU)IDC_UNINSTALL_TITLE, inst, nullptr);
        HWND desc = CreateWindowW(L"STATIC",
          L"即将从本机移除 RestMoment。程序文件、快捷方式与开机自启将被清除。",
          WS_CHILD | WS_VISIBLE, x, 60, contentW, 48, hwnd, (HMENU)IDC_UNINSTALL_DESC, inst, nullptr);

        // 默认不删除配置，由用户自行勾选
        HWND chk = CreateWindowW(L"BUTTON", L"同时删除本地配置",
          WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
          x, 160, contentW, 26, hwnd, (HMENU)IDC_DELETE_CONFIG, inst, nullptr);
        CheckDlgButton(hwnd, IDC_DELETE_CONFIG, BST_UNCHECKED);

        std::wstring path = L"配置目录：" + AppPaths::Root();
        HWND pathHwnd = CreateWindowW(L"STATIC", path.c_str(), WS_CHILD | WS_VISIBLE,
          x, 196, contentW, 48, hwnd, (HMENU)IDC_UNINSTALL_PATH, inst, nullptr);

        CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
          x + contentW - 88 - 10 - 88, 330, 88, 30, hwnd, (HMENU)IDC_UNINSTALL_CANCEL, inst, nullptr);
        CreateWindowW(L"BUTTON", L"卸载", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
          x + contentW - 88, 330, 88, 30, hwnd, (HMENU)IDC_UNINSTALL_OK, inst, nullptr);

        SendMessageW(title, WM_SETFONT, (WPARAM)st->titleFont, TRUE);
        SendMessageW(desc, WM_SETFONT, (WPARAM)st->smallFont, TRUE);
        SendMessageW(chk, WM_SETFONT, (WPARAM)st->normalFont, TRUE);
        SendMessageW(pathHwnd, WM_SETFONT, (WPARAM)st->smallFont, TRUE);
        return 0;
      }
      case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        RECT side{ 0, 0, kSide, rc.bottom };
        RECT right{ kSide, 0, rc.right, rc.bottom };
        FillRect(hdc, &side, st ? st->accentBrush : (HBRUSH)GetStockObject(DKGRAY_BRUSH));
        FillRect(hdc, &right, st ? st->whiteBrush : (HBRUSH)GetStockObject(WHITE_BRUSH));

        // 左侧文案
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(255, 255, 255));
        HFONT old = (HFONT)SelectObject(hdc, st ? st->titleFont : GetStockObject(DEFAULT_GUI_FONT));
        TextOutW(hdc, 20, rc.bottom - 70, L"RestMoment", 10);
        SetTextColor(hdc, RGB(0xCC, 0xEE, 0xE8));
        SelectObject(hdc, st ? st->smallFont : GetStockObject(DEFAULT_GUI_FONT));
        TextOutW(hdc, 20, rc.bottom - 42, L"卸载向导", 4);

        // 底部分割线
        HPEN pen = CreatePen(PS_SOLID, 1, Theme::Line);
        HGDIOBJ oldPen = SelectObject(hdc, pen);
        MoveToEx(hdc, kSide + 28, 310, nullptr);
        LineTo(hdc, rc.right - 28, 310);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);

        SelectObject(hdc, old);
        EndPaint(hwnd, &ps);
        return 0;
      }
      case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (dis->CtlType == ODT_BUTTON) {
          // 卸载页右侧白底，临时用白底画按钮
          HDC hdc = dis->hDC;
          RECT rc = dis->rcItem;
          bool primary = dis->CtlID == IDC_UNINSTALL_OK;
          bool hot = (dis->itemState & ODS_SELECTED) != 0;
          Gdiplus::Graphics g(hdc);
          g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
          g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);
          Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
          g.FillRectangle(&white, rc.left - 1, rc.top - 1, rc.right - rc.left + 2, rc.bottom - rc.top + 2);
          COLORREF fill = primary ? (hot ? Theme::AccentHover : Theme::Accent) : RGB(255, 255, 255);
          COLORREF text = primary ? RGB(255, 255, 255) : Theme::Text;
          Gdiplus::SolidBrush fillBrush(Theme::Gp(fill));
          Theme::FillRoundRect(g, fillBrush, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, 4);
          if (!primary) {
            Gdiplus::Pen pen(Theme::Gp(Theme::Line), 1.0f);
            Theme::DrawRoundRect(g, pen, rc.left, rc.top, rc.right - rc.left - 1, rc.bottom - rc.top - 1, 4);
          }
          wchar_t textBuf[32]{};
          GetWindowTextW(dis->hwndItem, textBuf, 32);
          Gdiplus::FontFamily ff(Theme::FontUi());
          Gdiplus::Font font(&ff, 13, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
          Gdiplus::SolidBrush textBrush(Theme::Gp(text));
          Gdiplus::StringFormat fmt;
          fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
          fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
          Gdiplus::RectF r((Gdiplus::REAL)rc.left, (Gdiplus::REAL)rc.top,
                           (Gdiplus::REAL)(rc.right - rc.left), (Gdiplus::REAL)(rc.bottom - rc.top));
          g.DrawString(textBuf, -1, &font, r, &fmt, &textBrush);
          return TRUE;
        }
        break;
      }
      case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, RGB(255, 255, 255));
        int id = GetDlgCtrlID((HWND)lParam);
        if (id == IDC_UNINSTALL_TITLE) SetTextColor(hdc, Theme::Text);
        else SetTextColor(hdc, Theme::Muted);
        return (LRESULT)(st ? st->whiteBrush : GetStockObject(WHITE_BRUSH));
      }
      case WM_CTLCOLORBTN: {
        // 复选框必须白底，否则主题下勾选框容易看不见
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, RGB(255, 255, 255));
        SetTextColor(hdc, Theme::Text);
        return (LRESULT)(st ? st->whiteBrush : GetStockObject(WHITE_BRUSH));
      }
      case WM_ERASEBKGND:
        return 1;
      case WM_COMMAND:
        if (LOWORD(wParam) == IDC_UNINSTALL_CANCEL) {
          *st->result = 0;
          DestroyWindow(hwnd);
        } else if (LOWORD(wParam) == IDC_UNINSTALL_OK) {
          *st->result = IsDlgButtonChecked(hwnd, IDC_DELETE_CONFIG) == BST_CHECKED ? 2 : 1;
          DestroyWindow(hwnd);
        }
        return 0;
      case WM_CLOSE:
        *st->result = 0;
        DestroyWindow(hwnd);
        return 0;
      case WM_DESTROY:
        if (st) {
          if (st->titleFont) DeleteObject(st->titleFont);
          if (st->normalFont) DeleteObject(st->normalFont);
          if (st->smallFont) DeleteObject(st->smallFont);
          if (st->whiteBrush) DeleteObject(st->whiteBrush);
          if (st->accentBrush) DeleteObject(st->accentBrush);
          delete st;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }

  LRESULT CALLBACK ForceProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<ForceState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
      case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        st = reinterpret_cast<ForceState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
        st->focusTimer = SetTimer(hwnd, 1, 800, nullptr);
        SetWindowPos(hwnd, HWND_TOPMOST, st->monitor.left, st->monitor.top,
          st->monitor.right - st->monitor.left, st->monitor.bottom - st->monitor.top, SWP_SHOWWINDOW);
        return 0;
      }
      case WM_ERASEBKGND:
        return 1; // 禁止背景擦除，配合双缓冲避免白闪
      case WM_TIMER:
        if (wParam == 1) KeepForceOnTop(hwnd, st);
        return 0;
      case WM_PAINT:
        PaintForceDoubleBuffered(hwnd, st);
        return 0;
      case WM_KEYDOWN:
      case WM_SYSKEYDOWN:
        return 0;
      case WM_CLOSE:
        if (!st || !st->allowClose) return 0;
        DestroyWindow(hwnd);
        return 0;
      case WM_DESTROY:
        if (st) {
          if (st->focusTimer) KillTimer(hwnd, st->focusTimer);
          delete st;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }

  void EnsureClasses(HINSTANCE inst) {
    static bool done = false;
    if (done) return;
    done = true;
    WNDCLASSW wc{};
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(Theme::Bg);

    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = L"RestMomentMain";
    RegisterClassW(&wc);

    wc.lpfnWndProc = SettingsWndProc;
    wc.lpszClassName = L"RestMomentSettings";
    RegisterClassW(&wc);

    wc.lpfnWndProc = PopupProc;
    wc.lpszClassName = L"RestMomentPopup";
    RegisterClassW(&wc);

    wc.lpfnWndProc = UninstallProc;
    wc.lpszClassName = L"RestMomentUninstall";
    RegisterClassW(&wc);

    wc.lpfnWndProc = ForceProc;
    wc.hbrBackground = (HBRUSH)GetStockObject(NULL_BRUSH);
    wc.lpszClassName = L"RestMomentForce";
    RegisterClassW(&wc);
  }
}

HWND CreateMainWindow(HINSTANCE inst, RestEngine* engine, AppSettings* settings) {
  EnsureClasses(inst);
  HWND hwnd = CreateWindowExW(0, L"RestMomentMain", L"RestMoment",
    WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
    CW_USEDEFAULT, CW_USEDEFAULT, 420, 420, nullptr, nullptr, inst, nullptr);
  if (auto* st = MainFrom(hwnd)) {
    st->engine = engine;
    st->settings = settings;
  }
  auto iconPath = AppPaths::AppIconFile();
  if (GetFileAttributesW(iconPath.c_str()) == INVALID_FILE_ATTRIBUTES)
    iconPath = AppPaths::BundledAssetsDir() + L"\\app.ico";
  HICON icon = (HICON)LoadImageW(nullptr, iconPath.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
  if (icon) {
    SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)icon);
    SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)icon);
  }
  return hwnd;
}

void MainWindow_SetCallbacks(HWND hwnd, void (*openSettings)()) {
  if (auto* st = MainFrom(hwnd)) st->openSettings = openSettings;
}

void MainWindow_Refresh(HWND hwnd) {
  auto* st = MainFrom(hwnd);
  if (!st || !st->engine) return;
  wchar_t cd[32]{};
  FormatMmSs(st->engine->Remaining(), cd, 32);
  SetDlgItemTextW(hwnd, IDC_COUNTDOWN, cd);
  switch (st->engine->CurrentState()) {
    case RestEngine::State::Working:
      SetDlgItemTextW(hwnd, IDC_STATUS, L"工作中");
      SetDlgItemTextW(hwnd, IDC_HINT, L"距离下次休息");
      SetDlgItemTextW(hwnd, IDC_PAUSE, L"暂停");
      EnableWindow(GetDlgItem(hwnd, IDC_PAUSE), TRUE);
      EnableWindow(GetDlgItem(hwnd, IDC_RESTNOW), TRUE);
      break;
    case RestEngine::State::Paused:
      SetDlgItemTextW(hwnd, IDC_STATUS, L"已暂停");
      SetDlgItemTextW(hwnd, IDC_HINT, L"倒计时已冻结");
      SetDlgItemTextW(hwnd, IDC_PAUSE, L"继续");
      EnableWindow(GetDlgItem(hwnd, IDC_PAUSE), TRUE);
      EnableWindow(GetDlgItem(hwnd, IDC_RESTNOW), TRUE);
      break;
    case RestEngine::State::Resting:
      SetDlgItemTextW(hwnd, IDC_STATUS, L"休息中");
      SetDlgItemTextW(hwnd, IDC_HINT, L"距离休息结束");
      EnableWindow(GetDlgItem(hwnd, IDC_PAUSE), FALSE);
      EnableWindow(GetDlgItem(hwnd, IDC_RESTNOW), FALSE);
      break;
  }
  InvalidateRect(GetDlgItem(hwnd, IDC_PAUSE), nullptr, FALSE);
  InvalidateRect(GetDlgItem(hwnd, IDC_RESTNOW), nullptr, FALSE);
  InvalidateRect(GetDlgItem(hwnd, IDC_SETTINGS), nullptr, FALSE);
}

std::optional<AppSettings> ShowSettingsDialog(HWND owner, const AppSettings& current) {
  EnsureClasses((HINSTANCE)GetWindowLongPtrW(owner, GWLP_HINSTANCE));
  AppSettings result;
  SettingsDlgData data{ current, &result, false, current.RestMinutes };
  HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RestMomentSettings", L"设置",
    WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
    0, 0, 452, 700, owner, nullptr, (HINSTANCE)GetWindowLongPtrW(owner, GWLP_HINSTANCE), &data);
  RECT rcOwner{}, rc{};
  GetWindowRect(owner, &rcOwner);
  GetWindowRect(hwnd, &rc);
  int w = rc.right - rc.left, h = rc.bottom - rc.top;
  SetWindowPos(hwnd, nullptr,
    rcOwner.left + ((rcOwner.right - rcOwner.left) - w) / 2,
    rcOwner.top + ((rcOwner.bottom - rcOwner.top) - h) / 2,
    0, 0, SWP_NOSIZE | SWP_NOZORDER);
  EnableWindow(owner, FALSE);
  MSG msg;
  while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
    if (!IsDialogMessageW(hwnd, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  EnableWindow(owner, TRUE);
  SetForegroundWindow(owner);
  if (data.ok) return result;
  return std::nullopt;
}

void ShowPopupReminder(HWND owner, const AppSettings& settings) {
  HINSTANCE inst = (HINSTANCE)GetWindowLongPtrW(owner, GWLP_HINSTANCE);
  EnsureClasses(inst);
  HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"RestMomentPopup", L"休息提醒",
    WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
    0, 0, 380, 220, owner, nullptr, inst, nullptr);
  auto* st = reinterpret_cast<PopupState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  HWND title = CreateWindowW(L"STATIC", settings.ReminderTitle.c_str(), WS_CHILD | WS_VISIBLE,
    24, 20, 320, 28, hwnd, (HMENU)IDC_POPUP_TITLE, inst, nullptr);
  HWND body = CreateWindowW(L"STATIC", settings.ReminderContent.c_str(), WS_CHILD | WS_VISIBLE,
    24, 56, 320, 70, hwnd, (HMENU)IDC_POPUP_CONTENT, inst, nullptr);
  HWND ok = CreateWindowW(L"BUTTON", L"知道了", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
    240, 140, 100, 34, hwnd, (HMENU)IDC_OK, inst, nullptr);
  if (st) {
    SendMessageW(title, WM_SETFONT, (WPARAM)st->titleFont, TRUE);
    SendMessageW(body, WM_SETFONT, (WPARAM)st->bodyFont, TRUE);
    SendMessageW(ok, WM_SETFONT, (WPARAM)st->btnFont, TRUE);
  }
  RECT wa{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
  SetWindowPos(hwnd, HWND_TOPMOST,
    (wa.left + wa.right - 380) / 2, (wa.top + wa.bottom - 220) / 2,
    380, 220, SWP_SHOWWINDOW);
}

bool ShowUninstallDialog(HWND owner, bool& deleteLocalConfig) {
  HINSTANCE inst = GetModuleHandleW(nullptr);
  EnsureClasses(inst);
  int result = 0;
  HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"RestMomentUninstall", L"卸载 RestMoment",
    WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
    CW_USEDEFAULT, CW_USEDEFAULT, 560, 420, owner, nullptr, inst, &result);
  RECT wa{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
  RECT rc; GetWindowRect(hwnd, &rc);
  SetWindowPos(hwnd, nullptr,
    (wa.left + wa.right - (rc.right - rc.left)) / 2,
    (wa.top + wa.bottom - (rc.bottom - rc.top)) / 2,
    0, 0, SWP_NOSIZE);
  MSG msg;
  while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (result == 0) return false;
  deleteLocalConfig = (result == 2);
  return true;
}

HWND CreateForceBreakWindow(HINSTANCE inst, const AppSettings& settings, RestEngine* engine,
                            const RECT& monitorRect, bool isPrimary) {
  EnsureClasses(inst);
  auto* st = new ForceState();
  st->engine = engine;
  st->settings = settings;
  st->primary = isPrimary;
  st->monitor = monitorRect;
  // WS_EX_COMPOSITED 进一步减少子层闪烁
  return CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_COMPOSITED, L"RestMomentForce", L"",
    WS_POPUP, monitorRect.left, monitorRect.top,
    monitorRect.right - monitorRect.left, monitorRect.bottom - monitorRect.top,
    nullptr, nullptr, inst, st);
}

void ForceBreak_SetAllowClose(HWND hwnd, bool allow) {
  auto* st = reinterpret_cast<ForceState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (st) st->allowClose = allow;
}

void ForceBreak_NotifyWallpaperChanged(HWND hwnd) {
  InvalidateRect(hwnd, nullptr, FALSE);
}

void ForceBreak_OnEngineTick(HWND hwnd) {
  auto* st = reinterpret_cast<ForceState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!st || !st->engine) return;
  wchar_t cd[32]{};
  FormatMmSs(st->engine->Remaining(), cd, 32);
  wchar_t clock[32]{};
  FormatSystemClock(clock, 32);
  // 倒计时或系统秒变化时刷新卡片（各屏幕均刷新）
  if (wcscmp(cd, st->lastCd) == 0 && wcscmp(clock, st->lastClock) == 0) return;
  RECT client{};
  GetClientRect(hwnd, &client);
  RECT card{};
  GetForceCardRect(client, card);
  InvalidateRect(hwnd, &card, FALSE);
}
