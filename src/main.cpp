#include "AppPaths.h"
#include "AppSettings.h"
#include "RestEngine.h"
#include "TrayService.h"
#include "ReminderService.h"
#include "UiWindows.h"
#include "Uninstall.h"
#include "WallpaperCarousel.h"
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <memory>

#pragma comment(lib, "gdiplus.lib")

namespace {
  constexpr UINT_PTR TIMER_ENGINE = 1;
  constexpr UINT_PTR TIMER_TRAY_RETRY = 2;
  constexpr UINT WM_WALLPAPER = WM_APP + 20;
  /** Explorer 重建任务栏后重发此消息，用于重新挂托盘图标 */
  UINT g_taskbarCreated = 0;
  constexpr wchar_t kSingleInstanceMutex[] = L"Local\\RestMoment_SingleInstance";
  int g_trayRetryLeft = 0;

  struct AppCtx {
    HINSTANCE inst = nullptr;
    HWND hwnd = nullptr;
    HWND mainHwnd = nullptr;
    HANDLE singleInstanceMutex = nullptr;
    AppSettings settings;
    std::unique_ptr<RestEngine> engine;
    std::unique_ptr<TrayService> tray;
    std::unique_ptr<ReminderService> reminder;
    bool exiting = false;
  };

  AppCtx* g = nullptr;

  /** 已有实例时激活主窗口（若隐藏则显示） */
  void ActivateExistingInstance() {
    HWND main = FindWindowW(L"RestMomentMain", nullptr);
    if (!main) return;
    ShowWindow(main, SW_SHOW);
    ShowWindow(main, SW_RESTORE);
    SetForegroundWindow(main);
  }

  bool HasArg(const std::vector<std::wstring>& args, const wchar_t* name) {
    for (auto& a : args)
      if (_wcsicmp(a.c_str(), name) == 0) return true;
    return false;
  }

  std::vector<std::wstring> ParseArgs() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::wstring> args;
    if (argv) {
      for (int i = 1; i < argc; ++i) args.emplace_back(argv[i]);
      LocalFree(argv);
    }
    return args;
  }

  void OpenSettings() {
    if (!g || !g->mainHwnd) return;
    g->settings.AutoStart = AutoStartService::IsEnabled();
    auto result = ShowSettingsDialog(g->mainHwnd, g->settings);
    if (!result) return;
    g->settings = *result;
    AutoStartService::SetEnabled(g->settings.AutoStart);
    g->settings.Save();
    g->engine->ApplySettings(g->settings);
    MainWindow_Refresh(g->mainHwnd);
  }

  void OnTick() {
    if (!g || !g->engine || !g->tray) return;
    auto r = g->engine->Remaining();
    auto total = r.count() / 1000;
    if (total < 0) total = 0;
    int m = (int)(total / 60), s = (int)(total % 60);
    const wchar_t* state = L"工作中";
    if (g->engine->CurrentState() == RestEngine::State::Paused) state = L"已暂停";
    else if (g->engine->CurrentState() == RestEngine::State::Resting) state = L"休息中";
    wchar_t tip[128];
    swprintf_s(tip, L"RestMoment · %s %02d:%02d", state, m, s);
    g->tray->UpdateTooltip(tip);
    if (g->mainHwnd) MainWindow_Refresh(g->mainHwnd);
    if (g->reminder) g->reminder->RefreshForceWindows();
  }

  LRESULT CALLBACK HiddenProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (!g) return DefWindowProcW(hwnd, msg, wParam, lParam);
    // 开机自启时 explorer 可能尚未就绪，或资源管理器重启后需重建托盘
    // 注意：必须用普通顶层窗口接收广播；HWND_MESSAGE 收不到 TaskbarCreated
    if (g_taskbarCreated && msg == g_taskbarCreated) {
      if (g->tray) g->tray->Recreate();
      return 0;
    }
    if (g->tray && g->tray->HandleMessage(msg, wParam, lParam)) return 0;

    switch (msg) {
      case WM_TIMER:
        if (wParam == TIMER_ENGINE && g->engine) g->engine->OnTimerTick();
        else if (wParam == TIMER_TRAY_RETRY) {
          if (g->tray) {
            g->tray->EnsureVisible();
            if (g->tray->IsAdded() || --g_trayRetryLeft <= 0)
              KillTimer(hwnd, TIMER_TRAY_RETRY);
          }
        } else if (wParam == 1002) WallpaperCarousel::Instance().OnTimer();
        return 0;
      case WM_WALLPAPER:
        // 强制隔离窗口自行 Invalidate；轮播监听也会触发
        return 0;
      case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }

  int RunUninstall(const std::vector<std::wstring>& args) {
    bool deleteConfig = false;
    if (HasArg(args, L"--quiet")) {
      deleteConfig = HasArg(args, L"--delete-config") || HasArg(args, L"--delete-local");
    } else {
      if (!ShowUninstallDialog(nullptr, deleteConfig)) return 0;
    }
    UninstallService::Run(deleteConfig);
    return 0;
  }
}

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
  HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  Gdiplus::GdiplusStartupInput gdiInput;
  ULONG_PTR gdiToken = 0;
  Gdiplus::GdiplusStartup(&gdiToken, &gdiInput, nullptr);

  INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES };
  InitCommonControlsEx(&icc);

  auto args = ParseArgs();
  if (HasArg(args, L"--uninstall")) {
    int code = RunUninstall(args);
    Gdiplus::GdiplusShutdown(gdiToken);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return code;
  }

  // 只允许一个进程：重复启动时激活已有实例并退出
  HANDLE mutex = CreateMutexW(nullptr, TRUE, kSingleInstanceMutex);
  if (!mutex) {
    Gdiplus::GdiplusShutdown(gdiToken);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return 1;
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    ActivateExistingInstance();
    CloseHandle(mutex);
    Gdiplus::GdiplusShutdown(gdiToken);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return 0;
  }

  g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

  AppCtx ctx;
  g = &ctx;
  ctx.inst = hInstance;
  ctx.singleInstanceMutex = mutex;

  AppPaths::EnsureInitialized();
  ctx.settings = AppSettings::Load();
  ctx.settings.AutoStart = AutoStartService::IsEnabled();

  WNDCLASSW wc{};
  wc.lpfnWndProc = HiddenProc;
  wc.hInstance = hInstance;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = L"RestMomentHidden";
  RegisterClassW(&wc);
  // 必须用顶层窗口（不可见）才能收到 TaskbarCreated 广播；HWND_MESSAGE 收不到
  ctx.hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, L"RestMomentHidden", L"RestMomentTrayHost",
    WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, hInstance, nullptr);
  if (g_taskbarCreated && ctx.hwnd) {
    // 允许跨完整性级别接收 TaskbarCreated（开机/Explorer 重建场景）
    ChangeWindowMessageFilterEx(ctx.hwnd, g_taskbarCreated, MSGFLT_ALLOW, nullptr);
  }

  ctx.engine = std::make_unique<RestEngine>(ctx.settings);
  ctx.tray = std::make_unique<TrayService>(ctx.hwnd);
  ctx.tray->Init();
  // 开机自启时托盘常未就绪：约 30 秒内每 2 秒重试挂图标
  g_trayRetryLeft = 15;
  SetTimer(ctx.hwnd, TIMER_TRAY_RETRY, 2000, nullptr);
  ctx.reminder = std::make_unique<ReminderService>(*ctx.tray, ctx.hwnd);

  ctx.mainHwnd = CreateMainWindow(hInstance, ctx.engine.get(), &ctx.settings);
  MainWindow_SetCallbacks(ctx.mainHwnd, OpenSettings);

  ctx.tray->OpenMainRequested = [] {
    ShowWindow(g->mainHwnd, SW_SHOW);
    ShowWindow(g->mainHwnd, SW_RESTORE);
    SetForegroundWindow(g->mainHwnd);
  };
  ctx.tray->OpenSettingsRequested = [] { OpenSettings(); };
  ctx.tray->StartRestRequested = [] { g->engine->StartRestNow(); };
  ctx.tray->PauseResumeRequested = [] {
    if (g->engine->CurrentState() == RestEngine::State::Paused) g->engine->Resume();
    else if (g->engine->CurrentState() == RestEngine::State::Working) g->engine->Pause();
  };
  ctx.tray->ExitRequested = [] {
    g->exiting = true;
    g->engine->Stop();
    g->reminder->EndRest();
    DestroyWindow(g->mainHwnd);
    DestroyWindow(g->hwnd);
  };

  ctx.engine->OnTick = OnTick;
  ctx.engine->OnPreNotify = [] { g->reminder->ShowPreNotify(g->settings); };
  ctx.engine->OnRestStarted = [] { g->reminder->StartRest(g->settings, *g->engine); };
  ctx.engine->OnRestEnded = [] { g->reminder->EndRest(); };

  SetTimer(ctx.hwnd, TIMER_ENGINE, 1000, nullptr);
  ctx.engine->Start();
  OnTick();

  bool startMinimized = HasArg(args, L"--minimized") || HasArg(args, L"--autostart");
  if (!startMinimized) ShowWindow(ctx.mainHwnd, SW_SHOW);

  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  KillTimer(ctx.hwnd, TIMER_ENGINE);
  KillTimer(ctx.hwnd, TIMER_TRAY_RETRY);
  ctx.tray.reset();
  if (ctx.singleInstanceMutex) {
    ReleaseMutex(ctx.singleInstanceMutex);
    CloseHandle(ctx.singleInstanceMutex);
    ctx.singleInstanceMutex = nullptr;
  }
  g = nullptr;

  Gdiplus::GdiplusShutdown(gdiToken);
  if (SUCCEEDED(hrCo)) CoUninitialize();
  return 0;
}
