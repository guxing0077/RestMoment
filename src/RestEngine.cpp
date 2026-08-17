#include "RestEngine.h"
#include <algorithm>

using SysClock = std::chrono::system_clock;

RestEngine::RestEngine(const AppSettings& settings) : settings_(settings) {
  ResetWorkCountdown();
}

std::chrono::milliseconds RestEngine::Remaining() const {
  if (state_ == State::Paused) return pausedRemaining_;
  if (state_ == State::Resting && hasRestEnd_) {
    auto d = restEndAt_ - SysClock::now();
    return d.count() > 0 ? std::chrono::duration_cast<std::chrono::milliseconds>(d) : std::chrono::milliseconds(0);
  }
  auto d = nextRestAt_ - SysClock::now();
  return d.count() > 0 ? std::chrono::duration_cast<std::chrono::milliseconds>(d) : std::chrono::milliseconds(0);
}

void RestEngine::Start() { running_ = true; }
void RestEngine::Stop() { running_ = false; }

void RestEngine::ApplySettings(const AppSettings& settings) {
  settings_ = settings;
  if (state_ == State::Working) {
    ResetWorkCountdown();
    if (OnTick) OnTick();
  }
}

void RestEngine::Pause() {
  if (state_ != State::Working) return;
  pausedRemaining_ = Remaining();
  state_ = State::Paused;
  if (OnTick) OnTick();
}

void RestEngine::Resume() {
  if (state_ != State::Paused) return;
  nextRestAt_ = SysClock::now() + pausedRemaining_;
  double mins = pausedRemaining_.count() / 60000.0;
  preNotified_ = mins <= settings_.PreNotifyMinutes;
  state_ = State::Working;
  if (OnTick) OnTick();
}

void RestEngine::StartRestNow() { BeginRest(); }

void RestEngine::SkipRest() {
  if (state_ != State::Resting) return;
  EndRest();
}

void RestEngine::OnTimerTick() {
  if (!running_) return;
  if (state_ == State::Paused) {
    if (OnTick) OnTick();
    return;
  }
  if (state_ == State::Resting) {
    if (hasRestEnd_ && SysClock::now() >= restEndAt_) EndRest();
    else if (OnTick) OnTick();
    return;
  }

  auto remain = Remaining();
  double mins = remain.count() / 60000.0;
  if (settings_.PreNotifyMinutes > 0 && !preNotified_
      && mins <= settings_.PreNotifyMinutes && remain.count() > 0) {
    preNotified_ = true;
    if (OnPreNotify) OnPreNotify();
  }
  if (SysClock::now() >= nextRestAt_) BeginRest();
  else if (OnTick) OnTick();
}

void RestEngine::BeginRest() {
  if (settings_.ReminderModeValue != ReminderMode::ForceIsolate) {
    state_ = State::Resting;
    hasRestEnd_ = false;
    if (OnRestStarted) OnRestStarted();
    EndRest();
    return;
  }
  state_ = State::Resting;
  restEndAt_ = SysClock::now() + std::chrono::minutes(std::max(1, settings_.RestMinutes));
  hasRestEnd_ = true;
  if (OnRestStarted) OnRestStarted();
  if (OnTick) OnTick();
}

void RestEngine::EndRest() {
  state_ = State::Working;
  hasRestEnd_ = false;
  ResetWorkCountdown();
  if (OnRestEnded) OnRestEnded();
  if (OnTick) OnTick();
}

void RestEngine::ResetWorkCountdown() {
  nextRestAt_ = SysClock::now() + std::chrono::minutes(std::max(1, settings_.IntervalMinutes));
  preNotified_ = false;
}
