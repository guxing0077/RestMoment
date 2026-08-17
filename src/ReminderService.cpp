#include "ReminderService.h"
#include "UiWindows.h"
#include "WallpaperCarousel.h"
#include <shellapi.h>

namespace {
  struct MonitorCtx {
    std::vector<RECT> rects;
    int primaryIndex = 0;
  };

  BOOL CALLBACK MonitorEnum(HMONITOR hMon, HDC, LPRECT, LPARAM lp) {
    auto* ctx = reinterpret_cast<MonitorCtx*>(lp);
    MONITORINFO mi{ sizeof(mi) };
    if (GetMonitorInfoW(hMon, &mi)) {
      if (mi.dwFlags & MONITORINFOF_PRIMARY) ctx->primaryIndex = (int)ctx->rects.size();
      ctx->rects.push_back(mi.rcMonitor);
    }
    return TRUE;
  }
}

ReminderService::ReminderService(TrayService& tray, HWND owner) : tray_(tray), owner_(owner) {}

void ReminderService::ShowPreNotify(const AppSettings& settings) {
  wchar_t buf[128];
  swprintf_s(buf, L"约 %d 分钟后进入休息。", settings.PreNotifyMinutes);
  tray_.ShowBalloon(L"休息即将开始", buf);
}

void ReminderService::StartRest(const AppSettings& settings, RestEngine& engine) {
  switch (settings.ReminderModeValue) {
    case ReminderMode::Tray:
      tray_.ShowBalloon(settings.ReminderTitle, settings.ReminderContent);
      break;
    case ReminderMode::Popup:
      ShowPopupReminder(owner_, settings);
      break;
    case ReminderMode::LockScreen:
      LockWorkStation();
      break;
    case ReminderMode::ForceIsolate:
      ShowForceWindows(settings, engine);
      break;
  }
}

void ReminderService::EndRest() {
  CloseForceWindows();
}

void ReminderService::ShowForceWindows(const AppSettings& settings, RestEngine& engine) {
  CloseForceWindows();
  engine_ = &engine;
  forceSettings_ = settings;
  blocker_.Start();
  WallpaperCarousel::Instance().Start(owner_, WM_APP + 20);

  MonitorCtx ctx;
  EnumDisplayMonitors(nullptr, nullptr, MonitorEnum, (LPARAM)&ctx);
  if (ctx.rects.empty()) {
    RECT rc{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rc, 0);
    ctx.rects.push_back(rc);
    ctx.primaryIndex = 0;
  }

  HINSTANCE inst = (HINSTANCE)GetWindowLongPtrW(owner_, GWLP_HINSTANCE);
  for (size_t i = 0; i < ctx.rects.size(); ++i) {
    bool primary = (int)i == ctx.primaryIndex;
    HWND w = CreateForceBreakWindow(inst, settings, &engine, ctx.rects[i], primary);
    if (w) {
      forceWindows_.push_back(w);
      ShowWindow(w, SW_SHOW);
    }
  }
  WallpaperCarousel::Instance().AddListener([this] {
    for (HWND w : forceWindows_) ForceBreak_NotifyWallpaperChanged(w);
  });
  if (!forceWindows_.empty()) {
    int idx = ctx.primaryIndex < (int)forceWindows_.size() ? ctx.primaryIndex : 0;
    SetForegroundWindow(forceWindows_[idx]);
  }
}

void ReminderService::CloseForceWindows() {
  WallpaperCarousel::Instance().Stop();
  for (HWND w : forceWindows_) {
    ForceBreak_SetAllowClose(w, true);
    DestroyWindow(w);
  }
  forceWindows_.clear();
  blocker_.Stop();
  engine_ = nullptr;
}

void ReminderService::RefreshForceWindows() {
  for (HWND w : forceWindows_) ForceBreak_OnEngineTick(w);
}
