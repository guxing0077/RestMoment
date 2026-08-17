#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <functional>
#include <string>
#include <vector>

class WallpaperCarousel {
public:
  using ChangedFn = std::function<void()>;

  static WallpaperCarousel& Instance();

  void Start(HWND notifyHwnd, UINT notifyMsg);
  void Stop();
  void OnTimer();
  Gdiplus::Image* Current() const { return current_; }
  void AddListener(ChangedFn fn) { listeners_.push_back(std::move(fn)); }
  void ClearListeners() { listeners_.clear(); }

private:
  WallpaperCarousel() = default;
  void EnsureLoaded();
  void ShowAt(size_t index);

  std::vector<std::wstring> files_;
  size_t index_ = 0;
  Gdiplus::Image* current_ = nullptr;
  HWND notifyHwnd_ = nullptr;
  UINT notifyMsg_ = 0;
  bool timerRunning_ = false;
  std::vector<ChangedFn> listeners_;
};
