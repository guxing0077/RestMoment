#include "KeyboardBlocker.h"

KeyboardBlocker* KeyboardBlocker::instance_ = nullptr;

void KeyboardBlocker::Start() {
  if (hook_) return;
  instance_ = this;
  hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, HookProc, GetModuleHandleW(nullptr), 0);
}

void KeyboardBlocker::Stop() {
  if (!hook_) return;
  UnhookWindowsHookEx(hook_);
  hook_ = nullptr;
  if (instance_ == this) instance_ = nullptr;
}

LRESULT CALLBACK KeyboardBlocker::HookProc(int nCode, WPARAM wParam, LPARAM lParam) {
  if (nCode >= 0 && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
    auto* info = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
    int vk = (int)info->vkCode;
    bool alt = (GetAsyncKeyState(VK_LMENU) & 0x8000) || (GetAsyncKeyState(VK_RMENU) & 0x8000);
    if (vk == VK_LWIN || vk == VK_RWIN || vk == VK_ESCAPE
        || (alt && vk == VK_TAB) || (alt && vk == VK_F4)) {
      return 1;
    }
  }
  return CallNextHookEx(instance_ ? instance_->hook_ : nullptr, nCode, wParam, lParam);
}
