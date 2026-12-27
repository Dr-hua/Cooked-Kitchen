// 用轮询键表的映射结果直接驱动 GameWorld，验证“按键 -> 角色真的动了”。
// 不创建窗口、不依赖事件链路，纯逻辑。
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "core/game_world.h"
#include "core/level_loader.h"
#include "key_edge.h"

static int g_pass = 0;
static int g_fail = 0;

static void Check(bool cond, const std::string& what) {
  if (cond) {
    ++g_pass;
    printf("  [ok]   %s\n", what.c_str());
  } else {
    ++g_fail;
    printf("  [FAIL] %s\n", what.c_str());
  }
}

// 模拟一帧轮询：给定“当前按下的虚拟键码集合”，产出本帧应触发的动作。
static kitchen::Action PollOnce(kitchen::EdgeDetector* edge,
                                const bool* down_by_index, int n) {
  int count = 0;
  const int* keys = kitchen::PolledVirtualKeys(&count);
  kitchen::Action fired = kitchen::Action::kNone;
  for (int i = 0; i < count; ++i) {
    if (edge->Pressed(i, down_by_index[i])) {
      fired = kitchen::ActionFromVirtualKey(keys[i]);
    }
  }
  return fired;
}

static std::string ReadFile(const char* path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return std::string();
  }
  std::ostringstream oss;
  oss << in.rdbuf();
  return oss.str();
}

int main(int argc, char** argv) {
  const char* config_path =
      (argc > 1) ? argv[1] : "..\\Resources\\res\\kitchen.json";
  const std::string text = ReadFile(config_path);
  if (text.empty()) {
    printf("[FAIL] 读不到配置 %s\n", config_path);
    return 1;
  }
  kitchen::GameConfig config;
  std::string err;
  if (!kitchen::LoadGameConfig(text, &config, &err)) {
    printf("[FAIL] 配置解析失败: %s\n", err.c_str());
    return 1;
  }
  const kitchen::LevelData& level = config.levels.levels[0];
  kitchen::GameWorld world(level, config.recipes);
  world.Start();

  const int start_x = world.character().x();
  const int start_y = world.character().y();
  printf("起点 (%d,%d)\n", start_x, start_y);

  kitchen::EdgeDetector edge(16);
  int count = 0;
  const int* keys = kitchen::PolledVirtualKeys(&count);

  // 构造“只按下某个 vk”的一帧状态
  auto frame = [&](int vk) {
    bool st[16] = {false};
    for (int i = 0; i < count; ++i) {
      st[i] = (keys[i] == vk);
    }
    return PollOnce(&edge, st, count);
  };
  auto idle = [&]() {
    bool st[16] = {false};
    return PollOnce(&edge, st, count);
  };

  printf("== 按键驱动角色移动 ==\n");
  kitchen::Action a = frame(0x44);  // D 右
  Check(a == kitchen::Action::kRight, "按 D 解析出 Right 动作");
  world.MoveCharacter(kitchen::Direction::kRight);
  Check(world.character().x() == start_x + 1 && world.character().y() == start_y,
        "执行 Right 后角色 x+1");

  // 按住不放，不应再触发
  Check(frame(0x44) == kitchen::Action::kNone, "按住 D 第二帧不触发");

  idle();
  Check(frame(0x41) == kitchen::Action::kLeft, "松开后再按 A 触发 Left");
  world.MoveCharacter(kitchen::Direction::kLeft);
  Check(world.character().x() == start_x, "执行 Left 后回到原列");

  idle();
  Check(frame(0x26) == kitchen::Action::kUp, "方向键 Up 也能触发 Up");
  world.MoveCharacter(kitchen::Direction::kUp);
  Check(world.character().y() == start_y - 1, "执行 Up 后角色 y-1");

  idle();
  Check(frame(0x28) == kitchen::Action::kDown, "方向键 Down 触发 Down");
  world.MoveCharacter(kitchen::Direction::kDown);
  Check(world.character().y() == start_y, "执行 Down 后回到原行");

  printf("== 交互键 ==\n");
  idle();
  Check(frame(0x20) == kitchen::Action::kInteract, "空格解析出 Interact");
  // 起点空地交互不应崩溃、不应改变位置
  const int ix = world.character().x();
  const int iy = world.character().y();
  world.Interact();
  Check(world.character().x() == ix && world.character().y() == iy,
        "空地按空格位置不变");

  printf("== 暂停键 ==\n");
  idle();
  Check(frame(0x1B) == kitchen::Action::kPause, "Esc 解析出 Pause");
  Check(!world.paused(), "初始未暂停");
  world.set_paused(!world.paused());
  Check(world.paused(), "Esc 后暂停");
  idle();
  frame(0x1B);
  world.set_paused(!world.paused());
  Check(!world.paused(), "再按 Esc 恢复");

  printf("== 无绑定键 ==\n");
  idle();
  Check(frame(0x5A) == kitchen::Action::kNone, "Z 不产生动作");

  printf("\n结果: %d 通过, %d 失败\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
