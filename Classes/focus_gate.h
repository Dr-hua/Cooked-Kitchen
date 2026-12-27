#ifndef COOKED_KITCHEN_FOCUS_GATE_H_
#define COOKED_KITCHEN_FOCUS_GATE_H_

#include "cocos2d.h"

// 键盘归属判定。
//
// 原来的判据是「GetForegroundWindow 的进程是不是自己」，这在两种情况下会
// 判错：窗口被顶到最前面但键盘焦点仍在别的输入框里时，前台窗口是自己、
// 焦点却不是，于是角色跟着走、字符也照样落进别人的输入框。
//
// 这里改成查 GUI 线程的焦点窗口（GetGUIThreadInfo.hwndFocus），它才是
// WM_KEYDOWN 真正的投递目标。前台窗口和焦点窗口都必须属于本进程才算
// 「键盘在我手上」。
namespace cooked_kitchen {
namespace focus_gate {

// 键盘事件此刻是否归本进程所有。
bool KeyboardIsOurs();

// 当前实际持有键盘焦点的顶层窗口；没有则返回 nullptr。
// 只在 Windows 上有意义，其它平台恒为 nullptr。
void* FocusedTopWindow();

// 诊断用：把两个判据的进程号打包成一个字符串，供 CK_FOCUS_PROBE 打印。
// 形如 "fg=<pid> focus=<pid> ours=<0|1>"。
std::string ProbeLine();

}  // namespace focus_gate
}  // namespace cooked_kitchen

#endif  // COOKED_KITCHEN_FOCUS_GATE_H_
