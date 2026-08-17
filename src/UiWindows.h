#pragma once
#include "AppSettings.h"
#include "RestEngine.h"
#include <windows.h>
#include <optional>

HWND CreateMainWindow(HINSTANCE inst, RestEngine* engine, AppSettings* settings);
void MainWindow_Refresh(HWND hwnd);
void MainWindow_SetCallbacks(HWND hwnd, void (*openSettings)());

std::optional<AppSettings> ShowSettingsDialog(HWND owner, const AppSettings& current);
void ShowPopupReminder(HWND owner, const AppSettings& settings);
bool ShowUninstallDialog(HWND owner, bool& deleteLocalConfig);

HWND CreateForceBreakWindow(HINSTANCE inst, const AppSettings& settings, RestEngine* engine,
                            const RECT& monitorRect, bool isPrimary);
void ForceBreak_SetAllowClose(HWND hwnd, bool allow);
void ForceBreak_NotifyWallpaperChanged(HWND hwnd);
void ForceBreak_OnEngineTick(HWND hwnd);
