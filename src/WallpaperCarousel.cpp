#include "WallpaperCarousel.h"
#include "AppPaths.h"
#include <algorithm>
#include <random>
#include <filesystem>

namespace fs = std::filesystem;

WallpaperCarousel& WallpaperCarousel::Instance() {
  static WallpaperCarousel inst;
  return inst;
}

void WallpaperCarousel::EnsureLoaded() {
  if (!files_.empty()) return;
  auto dir = AppPaths::WallpapersDir();
  if (!fs::exists(dir)) return;
  for (auto& e : fs::directory_iterator(dir)) {
    if (!e.is_regular_file()) continue;
    auto ext = e.path().extension().wstring();
    for (auto& c : ext) c = (wchar_t)towlower(c);
    if (ext == L".png" || ext == L".jpg" || ext == L".jpeg" || ext == L".bmp" || ext == L".webp")
      files_.push_back(e.path().wstring());
  }
  std::sort(files_.begin(), files_.end());
  if (files_.size() > 1) {
    std::mt19937 rng{ std::random_device{}() };
    std::shuffle(files_.begin(), files_.end(), rng);
  }
  index_ = 0;
}

void WallpaperCarousel::ShowAt(size_t index) {
  if (files_.empty()) return;
  delete current_;
  current_ = nullptr;
  try {
    current_ = new Gdiplus::Image(files_[index].c_str());
    if (current_->GetLastStatus() != Gdiplus::Ok) {
      delete current_;
      current_ = nullptr;
      return;
    }
  } catch (...) {
    current_ = nullptr;
    return;
  }
  for (auto& fn : listeners_) fn();
  if (notifyHwnd_) PostMessageW(notifyHwnd_, notifyMsg_, 0, 0);
}

void WallpaperCarousel::Start(HWND notifyHwnd, UINT notifyMsg) {
  notifyHwnd_ = notifyHwnd;
  notifyMsg_ = notifyMsg;
  EnsureLoaded();
  if (files_.empty()) return;
  ShowAt(index_);
  if (notifyHwnd_) {
    SetTimer(notifyHwnd_, 1002, 5000, nullptr);
    timerRunning_ = true;
  }
}

void WallpaperCarousel::Stop() {
  if (timerRunning_ && notifyHwnd_) {
    KillTimer(notifyHwnd_, 1002);
    timerRunning_ = false;
  }
  listeners_.clear();
}

void WallpaperCarousel::OnTimer() {
  if (files_.empty()) return;
  index_ = (index_ + 1) % files_.size();
  ShowAt(index_);
}
