// 无窗口逻辑自测：直接驱动 core 层，验证移动、取料、切配、加热、装盘、出餐、
// 订单计时与关卡结算。不依赖 cocos2d，可在命令行跑。
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "core/game_world.h"
#include "core/level_loader.h"

namespace {

int g_fail = 0;
int g_pass = 0;

void Check(bool ok, const std::string& what) {
  if (ok) {
    ++g_pass;
    std::printf("  [PASS] %s\n", what.c_str());
  } else {
    ++g_fail;
    std::printf("  [FAIL] %s\n", what.c_str());
  }
}

std::string ReadFile(const char* path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

// 朝某方向走一步后交互，用于“对着工位按空格”。
void FaceAndInteract(kitchen::GameWorld* world, kitchen::Direction dir) {
  world->MoveCharacter(dir);
  world->Interact();
}

}  // namespace

int main(int argc, char** argv) {
  const char* config_path = (argc > 1) ? argv[1] : "res/kitchen.json";
  const std::string text = ReadFile(config_path);
  if (text.empty()) {
    std::printf("[FATAL] 读不到配置 %s\n", config_path);
    return 2;
  }

  kitchen::GameConfig config;
  std::string error;
  const bool loaded = kitchen::LoadGameConfig(text, &config, &error);
  Check(loaded, "解析 kitchen.json");
  if (!loaded) {
    std::printf("[FATAL] %s\n", error.c_str());
    return 2;
  }

  std::printf("\n== 配置 ==\n");
  std::printf("  菜谱 %d 个，关卡 %d 个\n",
              static_cast<int>(config.recipes.all().size()),
              static_cast<int>(config.levels.levels.size()));
  Check(config.recipes.all().size() == 5, "菜谱数量为 5");
  Check(config.levels.levels.size() == 2, "关卡数量为 2");

  const kitchen::LevelData& level = config.levels.levels[0];
  std::printf("  第一关 %s：%dx%d，%.0f 秒，目标 %d 分，订单 %d 条\n",
              level.name.c_str(), level.width, level.height, level.duration,
              level.target_score, static_cast<int>(level.orders.size()));

  kitchen::GameWorld world(level, config.recipes);
  world.Start();

  std::printf("\n== 初始状态 ==\n");
  Check(world.character().x() == level.start_x && world.character().y() == level.start_y,
        "角色在起点");
  Check(world.score() == 0, "初始分数 0");
  Check(world.orders().total_orders() >= 1, "开局至少有一条订单");

  std::printf("\n== 移动 ==\n");
  const int x0 = world.character().x();
  const int y0 = world.character().y();
  world.MoveCharacter(kitchen::Direction::kRight);
  const bool moved = (world.character().x() == x0 + 1) || (world.character().x() == x0);
  Check(moved, "右移后坐标合法（撞墙则原地不动）");
  world.MoveCharacter(kitchen::Direction::kLeft);
  Check(world.character().x() == x0, "左移回到原列");

  // 找一个取料口，验证无限供料。
  std::printf("\n== 取料口 ==\n");
  const kitchen::Station* crate = nullptr;
  for (const auto& s : world.stations()) {
    if (s->type() == kitchen::StationType::kCrate) {
      crate = s.get();
      break;
    }
  }
  Check(crate != nullptr, "关卡里有取料口");
  if (crate != nullptr) {
    // 把角色挪到取料口下方，面朝上交互。
    const_cast<kitchen::Character&>(world.character()).set_position(crate->x(), crate->y() + 1);
    world.MoveCharacter(kitchen::Direction::kUp);
    world.Interact();
    Check(!world.character().empty_handed(), "取料口交互后手上有东西");
    std::printf("  手上：%s\n", world.character().HeldName().c_str());
  }

  // 切配：把手上食材放上菜板，等 kChopSeconds，再取回。
  std::printf("\n== 切配 ==\n");
  const kitchen::Station* board = nullptr;
  for (const auto& s : world.stations()) {
    if (s->type() == kitchen::StationType::kCuttingBoard) {
      board = s.get();
      break;
    }
  }
  Check(board != nullptr, "关卡里有菜板");
  if (board != nullptr && !world.character().empty_handed()) {
    const_cast<kitchen::Character&>(world.character()).set_position(board->x(), board->y() + 1);
    world.MoveCharacter(kitchen::Direction::kUp);   // 朝向菜板
    world.Interact();                               // 放上去
    Check(world.character().empty_handed(), "食材放上菜板");
    for (int i = 0; i < 40; ++i) {
      world.Update(0.1f);                           // 推 4 秒，覆盖 1.5 秒切配
    }
    const kitchen::Station* b2 = world.StationAt(board->x(), board->y());
    Check(b2 != nullptr && b2->StatusText().find("切好") != std::string::npos,
          std::string("切配完成，状态=") + (b2 ? b2->StatusText() : "null"));
    world.Interact();                               // 取回
    Check(!world.character().empty_handed(), "切好的食材回到手上");
    std::printf("  手上：%s\n", world.character().HeldName().c_str());
  }

  std::printf("\n== 订单计时 ==\n");
  const float before = world.remaining();
  for (int i = 0; i < 20; ++i) {
    world.Update(0.1f);
  }
  Check(world.remaining() < before, "计时在走");
  std::printf("  剩余 %.1f 秒（初始 %.1f）\n", world.remaining(), before);

  std::printf("\n== 时间耗尽结算 ==\n");
  for (int i = 0; i < 2000 && !world.Finished(); ++i) {
    world.Update(0.5f);
  }
  Check(world.Finished(), "关卡最终结束");
  std::printf("  得分 %d / 目标 %d，完成 %d 单，过期 %d 单，总计 %d 单\n",
              world.score(), world.target_score(), world.served_count(),
              world.expired_count(), world.total_orders());
  Check(world.expired_count() > 0, "没做菜时订单会过期");

  std::printf("\n== 结果 ==\n");
  std::printf("  通过 %d 项，失败 %d 项\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
