#include "focus_gate.h"

#include <cstdio>
#include <string>

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
#include <windows.h>
#endif

namespace cooked_kitchen {
namespace focus_gate {

#if (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)

namespace {

// 取某个窗口所属进程号；hwnd 无效时返回 0。
DWORD PidOfWindow(HWND hwnd) {
  if (hwnd == nullptr) {
    return 0;
  }
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  return pid;
}

// 把子窗口一路往上收，直到它的父窗口不属于同一进程。
// 焦点可能落在一个子控件上（比如浏览器渲染子窗口），
// 这时要拿顶层窗口的进程号来判断归属。
HWND TopLevelOf(HWND hwnd) {
  if (hwnd == nullptr) {
    return nullptr;
  }
  const DWORD self = GetCurrentProcessId();
  HWND current = hwnd;
  for (int guard = 0; guard < 64; ++guard) {
    HWND parent = GetParent(current);
    if (parent == nullptr) {
      // 没有父窗口，但可能是 owner 关系（弹出窗口），继续用 GA_ROOT 兜一次。
      HWND root = GetAncestor(current, GA_ROOT);
      if (root != nullptr && PidOfWindow(root) == self) {
        return root;
      }
      return current;
    }
    current = parent;
  }
  return current;
}

// 键盘焦点窗口。GetFocus 只对调用线程自己的队列有效，跨进程必须走
// GetGUIThreadInfo：它给出目标线程队列里的 hwndFocus。
// 焦点来源，仅用于诊断打印。
enum FocusSource { kSourceNone = 0, kSourceFocus = 1, kSourceActive = 2, kSourceFg = 3 };
FocusSource g_last_source = kSourceNone;
HWND g_last_focus = nullptr;
HWND g_last_active = nullptr;

HWND FocusWindow() {
  g_last_focus = nullptr;
  g_last_active = nullptr;
  g_last_source = kSourceNone;
  const HWND fg = GetForegroundWindow();
  if (fg == nullptr) {
    return nullptr;
  }
  const DWORD fg_thread = GetWindowThreadProcessId(fg, nullptr);
  if (fg_thread == 0) {
    return nullptr;
  }
  GUITHREADINFO info;
  info.cbSize = sizeof(info);
  if (GetGUIThreadInfo(fg_thread, &info) == FALSE) {
    g_last_source = kSourceFg;
    return nullptr;
  }
  g_last_focus = info.hwndFocus;
  g_last_active = info.hwndActive;
  if (info.hwndFocus != nullptr) {
    g_last_source = kSourceFocus;
    return info.hwndFocus;
  }
  // 有些窗口（全屏 GL 窗口、没有子控件的原生窗口）不设 hwndFocus，
  // 这时前台窗口自己就是键盘目标。
  if (info.hwndActive != nullptr) {
    g_last_source = kSourceActive;
    return info.hwndActive;
  }
  g_last_source = kSourceFg;
  return fg;
}

}  // namespace

bool KeyboardIsOurs() {
  const DWORD self = GetCurrentProcessId();
  const HWND fg = GetForegroundWindow();
  if (PidOfWindow(fg) != self) {
    return false;
  }
  const HWND focus = FocusWindow();
  if (focus == nullptr) {
    // 拿不到焦点信息时退回只看前台，宁可让角色能动，也不要整局失灵。
    return true;
  }
  return PidOfWindow(TopLevelOf(focus)) == self;
}

void* FocusedTopWindow() {
  return static_cast<void*>(FocusWindow());
}

std::string ProbeLine() {
  const DWORD self = GetCurrentProcessId();
  // 先问一次归属：KeyboardIsOurs() 内部会刷新 g_last_source/g_last_focus，
  // 之后再从这些静态量取诊断值，顺序不能反，否则读到上一次的残留。
  // 先无条件问一次焦点，把 g_last_* 刷新到当前帧；KeyboardIsOurs 在前台
  // 不是自己时会提前返回、不刷新这些量，靠这次调用保证诊断值不过期。
  FocusWindow();
  const bool ours = KeyboardIsOurs();
  const HWND fg = GetForegroundWindow();
  const DWORD fg_pid = PidOfWindow(fg);
  const DWORD focus_pid = PidOfWindow(TopLevelOf(g_last_focus));
  char buf[256];
  std::snprintf(buf, sizeof(buf),
                "self=%lu fg=%lu focus=%lu ours=%d src=%d hwndFocus=%p hwndActive=%p",
                static_cast<unsigned long>(self), static_cast<unsigned long>(fg_pid),
                static_cast<unsigned long>(focus_pid), ours ? 1 : 0,
                static_cast<int>(g_last_source), static_cast<void*>(g_last_focus),
                static_cast<void*>(g_last_active));
  return std::string(buf);
}

#else  // 非 Windows：没有跨进程焦点概念，保持原有行为。

bool KeyboardIsOurs() { return true; }
void* FocusedTopWindow() { return nullptr; }
std::string ProbeLine() { return std::string("non-win32"); }

#endif

}  // namespace focus_gate
}  // namespace cooked_kitchen
