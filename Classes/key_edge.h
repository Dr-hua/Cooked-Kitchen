#ifndef COOKED_KITCHEN_KEY_EDGE_H_
#define COOKED_KITCHEN_KEY_EDGE_H_

#include <algorithm>
#include <vector>

namespace kitchen {

// 游戏动作。与平台键码解耦，方便无窗口测试。
enum class Action {
  kNone = 0,
  kUp,
  kDown,
  kLeft,
  kRight,
  kInteract,
  kPause,
};

// 按键边沿检测。只做纯逻辑：给定当前按键是否按下，判断这次是否属于
// “刚按下”的瞬间。抽出来是为了能在没有窗口的环境里直接测。
class EdgeDetector {
 public:
  explicit EdgeDetector(int slots) : prev_(slots > 0 ? slots : 0, false) {}

  // 返回 true 表示该槽位从“没按下”变成“按下”，即本帧应当触发一次。
  bool Pressed(int slot, bool down) {
    if (slot < 0 || slot >= static_cast<int>(prev_.size())) {
      return false;
    }
    const bool fired = down && !prev_[slot];
    prev_[slot] = down;
    return fired;
  }

  // 重置所有槽位，用于切场景或恢复焦点时避免误判。
  void Reset() {
    for (size_t i = 0; i < prev_.size(); ++i) {
      prev_[i] = false;
    }
  }

  int slots() const { return static_cast<int>(prev_.size()); }

 private:
  std::vector<bool> prev_;
};

// 按住方向键时的连发节奏。首格由 EdgeDetector 负责，这里只管“按住满 delay
// 之后每隔 interval 再补一格”。抽成纯逻辑类，方便没有窗口时直接测。
class HoldRepeater {
 public:
  // 返回本帧应当补发的次数（0 或 1）。
  int Poll(bool down, float dt, float delay, float interval) {
    if (!down) {
      Reset();
      return 0;
    }
    if (interval < 0.001f) {
      interval = 0.001f;
    }
    if (delay < 0.0f) {
      delay = 0.0f;
    }
    timer_ += dt;
    // 掉帧时不要攒成一串，最多按四个间隔封顶。
    if (timer_ > interval * 4.0f) {
      timer_ = interval * 4.0f;
    }
    if (!started_) {
      if (timer_ < delay) {
        return 0;
      }
      started_ = true;
      timer_ = 0.0f;
      return 1;
    }
    if (timer_ < interval) {
      return 0;
    }
    timer_ -= interval;
    return 1;
  }

  void Reset() {
    timer_ = 0.0f;
    started_ = false;
  }

 private:
  float timer_ = 0.0f;
  bool started_ = false;
};

inline bool IsDirectionAction(Action action) {
  return action == Action::kUp || action == Action::kDown ||
         action == Action::kLeft || action == Action::kRight;
}

// 同按多个方向时，只返回“最近按下且仍按住”的一个槽位。
// 这样不会同一帧走两格，也不会斜向获得双倍移速。
inline int SelectLastPressedDirection(const std::vector<Action>& actions,
                                      const std::vector<bool>& down,
                                      const std::vector<int>& press_order) {
  int selected = -1;
  int newest = -1;
  const size_t count = std::min(actions.size(), std::min(down.size(), press_order.size()));
  for (size_t i = 0; i < count; ++i) {
    if (down[i] && IsDirectionAction(actions[i]) && press_order[i] > newest) {
      selected = static_cast<int>(i);
      newest = press_order[i];
    }
  }
  return selected;
}

// Win32 虚拟键码 -> 动作。返回 kNone 表示这个键不绑定任何动作。
// 单独成函数是为了让“键位表”能被单元测试直接覆盖。
inline Action ActionFromVirtualKey(int vk) {
  switch (vk) {
    case 0x57:  // W
    case 0x26:  // Up
      return Action::kUp;
    case 0x53:  // S
    case 0x28:  // Down
      return Action::kDown;
    case 0x41:  // A
    case 0x25:  // Left
      return Action::kLeft;
    case 0x44:  // D
    case 0x27:  // Right
      return Action::kRight;
    case 0x20:  // Space
      return Action::kInteract;
    case 0x1B:  // Esc
      return Action::kPause;
    default:
      return Action::kNone;
  }
}

// 轮询时实际检查的虚拟键码清单。方向键与 WASD 都查，保证两种习惯都能用。
inline const int* PolledVirtualKeys(int* count) {
  static const int kKeys[] = {
      0x57, 0x41, 0x53, 0x44,          // W A S D
      0x26, 0x28, 0x25, 0x27,          // Up Down Left Right
      0x20, 0x1B,                      // Space Esc
  };
  if (count != nullptr) {
    *count = static_cast<int>(sizeof(kKeys) / sizeof(kKeys[0]));
  }
  return kKeys;
}

}  // namespace kitchen

#endif  // COOKED_KITCHEN_KEY_EDGE_H_
