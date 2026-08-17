#pragma once
#include <windows.h>

class KeyboardBlocker {
public:
  void Start();
  void Stop();
  ~KeyboardBlocker() { Stop(); }

private:
  static LRESULT CALLBACK HookProc(int nCode, WPARAM wParam, LPARAM lParam);
  HHOOK hook_ = nullptr;
  static KeyboardBlocker* instance_;
};
