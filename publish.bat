@echo off
chcp 65001 >nul
echo Publishing RestMoment (C++ / Win32)...
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0publish.ps1"
if errorlevel 1 (
  echo.
  echo publish failed.
) else (
  echo.
  echo publish ok.
)
pause
