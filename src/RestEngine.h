#pragma once
#include "AppSettings.h"
#include <functional>
#include <chrono>

class RestEngine {
public:
  enum class State { Working, Paused, Resting };

  using Callback = std::function<void()>;

  explicit RestEngine(const AppSettings& settings);

  State CurrentState() const { return state_; }
  const AppSettings& Settings() const { return settings_; }
  std::chrono::milliseconds Remaining() const;

  void Start();
  void Stop();
  void OnTimerTick(); // 由主窗口 WM_TIMER 调用

  void ApplySettings(const AppSettings& settings);
  void Pause();
  void Resume();
  void StartRestNow();
  void SkipRest();

  Callback OnTick;
  Callback OnPreNotify;
  Callback OnRestStarted;
  Callback OnRestEnded;

private:
  void BeginRest();
  void EndRest();
  void ResetWorkCountdown();

  AppSettings settings_;
  State state_ = State::Working;
  std::chrono::system_clock::time_point nextRestAt_{};
  std::chrono::system_clock::time_point restEndAt_{};
  bool hasRestEnd_ = false;
  std::chrono::milliseconds pausedRemaining_{};
  bool preNotified_ = false;
  bool running_ = false;
};
