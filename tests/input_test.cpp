// 键盘边沿检测的无窗口验证。
// 不创建任何窗口，只跑纯逻辑 + 只读调用 GetAsyncKeyState 确认 API 可用。
#include <cstdio>
#include <windows.h>

#include "key_edge.h"

static int g_pass = 0;
static int g_fail = 0;

static void Check(bool cond, const char* what) {
  if (cond) {
    ++g_pass;
    printf("  [ok]   %s\n", what);
  } else {
    ++g_fail;
    printf("  [FAIL] %s\n", what);
  }
}

int main() {
  printf("== EdgeDetector 边沿检测 ==\n");

  kitchen::EdgeDetector edge(16);
  Check(edge.slots() == 16, "槽位数 = 16");

  // 第一次按下：应当触发
  Check(edge.Pressed(0, true) == true, "首次按下触发一次");
  // 按住不放：不应连发
  Check(edge.Pressed(0, true) == false, "按住不放不重复触发");
  Check(edge.Pressed(0, true) == false, "第三帧仍不触发");
  // 松开
  Check(edge.Pressed(0, false) == false, "松开不触发");
  // 再按下：应当再次触发
  Check(edge.Pressed(0, true) == true, "松开后再次按下重新触发");

  // 各槽位互相独立
  kitchen::EdgeDetector multi(16);
  Check(multi.Pressed(0, true) == true, "槽0 按下触发");
  Check(multi.Pressed(1, true) == true, "槽1 同时按下也触发");
  Check(multi.Pressed(2, false) == false, "槽2 未按下不触发");
  Check(multi.Pressed(0, true) == false, "槽0 保持按住不重复");

  // 越界槽位不得崩溃、不得触发
  Check(multi.Pressed(-1, true) == false, "负槽位安全返回 false");
  Check(multi.Pressed(16, true) == false, "越界槽位安全返回 false");

  // Reset 后重新算作首次按下
  multi.Reset();
  Check(multi.Pressed(0, true) == true, "Reset 后槽0 重新触发");

  // 模拟真实连招序列：W 按下 -> 松开 -> D 按下
  printf("== 模拟一段按键序列 ==\n");
  kitchen::EdgeDetector seq(16);
  const bool seq_in[8][16] = {
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // W 按下
      {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // W 按住
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // 全松
      {0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // D 按下
      {0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // D 按住
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // 全松
      {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // Space
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  };
  int fired[16] = {0};
  for (int f = 0; f < 8; ++f) {
    for (int k = 0; k < 16; ++k) {
      if (seq.Pressed(k, seq_in[f][k] != 0)) {
        ++fired[k];
      }
    }
  }
  Check(fired[0] == 1, "W 整段只触发 1 次");
  Check(fired[3] == 1, "D 整段只触发 1 次");
  Check(fired[4] == 1, "Space 整段只触发 1 次");
  Check(fired[1] == 0 && fired[2] == 0 && fired[5] == 0, "未按的键零触发");


  // 键位表映射
  printf("== 键位映射 ActionFromVirtualKey ==\n");
  Check(kitchen::ActionFromVirtualKey(0x57) == kitchen::Action::kUp, "W -> Up");
  Check(kitchen::ActionFromVirtualKey(0x26) == kitchen::Action::kUp, "Up -> Up");
  Check(kitchen::ActionFromVirtualKey(0x53) == kitchen::Action::kDown, "S -> Down");
  Check(kitchen::ActionFromVirtualKey(0x28) == kitchen::Action::kDown, "Down -> Down");
  Check(kitchen::ActionFromVirtualKey(0x41) == kitchen::Action::kLeft, "A -> Left");
  Check(kitchen::ActionFromVirtualKey(0x25) == kitchen::Action::kLeft, "Left -> Left");
  Check(kitchen::ActionFromVirtualKey(0x44) == kitchen::Action::kRight, "D -> Right");
  Check(kitchen::ActionFromVirtualKey(0x27) == kitchen::Action::kRight, "Right -> Right");
  Check(kitchen::ActionFromVirtualKey(0x20) == kitchen::Action::kInteract, "Space -> Interact");
  Check(kitchen::ActionFromVirtualKey(0x1B) == kitchen::Action::kPause, "Esc -> Pause");
  Check(kitchen::ActionFromVirtualKey(0x5A) == kitchen::Action::kNone, "Z 无绑定");

  // 轮询键表必须每个键都能映射出动作，否则就是白查
  int n = 0;
  const int* polled = kitchen::PolledVirtualKeys(&n);
  Check(n == 10, "轮询键表 10 个键");
  bool all_mapped = true;
  for (int i = 0; i < n; ++i) {
    if (kitchen::ActionFromVirtualKey(polled[i]) == kitchen::Action::kNone) {
      all_mapped = false;
      printf("  [note] vk=0x%02X 未映射\n", polled[i]);
    }
  }
  Check(all_mapped, "键表内每个键都有动作");

  // 键表不能有重复，否则同一帧会触发两次同一动作
  bool dup = false;
  for (int i = 0; i < n; ++i) {
    for (int j = i + 1; j < n; ++j) {
      if (polled[i] == polled[j]) dup = true;
    }
  }
  Check(!dup, "键表无重复键");

  // 只读确认 GetAsyncKeyState 在本进程可用（不注入任何按键）
  printf("== GetAsyncKeyState 可读性 ==\n");
  const int vks[6] = {0x57, 0x41, 0x53, 0x44, 0x20, 0x1B};
  const char* names[6] = {"W", "A", "S", "D", "Space", "Esc"};
  for (int i = 0; i < 6; ++i) {
    const SHORT st = GetAsyncKeyState(vks[i]);
    printf("  %-6s vk=0x%02X state=0x%04X %s\n", names[i], vks[i],
           static_cast<unsigned short>(st),
           (st & 0x8000) ? "(当前按下)" : "(当前未按)");
  }
  Check(true, "GetAsyncKeyState 调用未崩溃");

  printf("\n结果: %d 通过, %d 失败\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
