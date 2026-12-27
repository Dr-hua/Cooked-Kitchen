// 端到端一单：取肉 -> 灶台加热 -> 装盘 -> 出餐，验证分数与订单结算。
// 全程无窗口，直接驱动 core 层。
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "core/game_world.h"
#include "core/level_loader.h"

namespace {

int g_fail = 0;
int g_pass = 0;

void Check(bool ok, const std::string& what) {
  if (ok) { ++g_pass; std::printf("  [PASS] %s\n", what.c_str()); }
  else { ++g_fail; std::printf("  [FAIL] %s\n", what.c_str()); }
}

std::string ReadFile(const char* path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream ss; ss << in.rdbuf();
  return ss.str();
}

// 站到 (x, y) 正下方，面朝上。
void StandBelow(kitchen::GameWorld* w, int x, int y) {
  kitchen::Character& c = w->character();
  c.set_position(x, y + 1);
  w->MoveCharacter(kitchen::Direction::kUp);
}

void Tick(kitchen::GameWorld* w, float seconds, float step = 0.1f) {
  for (float t = 0; t < seconds; t += step) w->Update(step);
}

}  // namespace

int main(int argc, char** argv) {
  const char* cfg = (argc > 1) ? argv[1] : "res/kitchen.json";
  const std::string text = ReadFile(cfg);
  if (text.empty()) { std::printf("[FATAL] 读不到 %s\n", cfg); return 2; }

  kitchen::GameConfig config;
  std::string err;
  if (!kitchen::LoadGameConfig(text, &config, &err)) {
    std::printf("[FATAL] %s\n", err.c_str());
    return 2;
  }

  const kitchen::LevelData& level = config.levels.levels[0];
  kitchen::GameWorld w(level, config.recipes);
  w.Start();

  // 找三个关键工位坐标。
  int meat_x = -1, meat_y = -1, stove_x = -1, stove_y = -1;
  int plate_x = -1, plate_y = -1, serve_x = -1, serve_y = -1;
  for (const auto& s : w.stations()) {
    switch (s->type()) {
      case kitchen::StationType::kStove: stove_x = s->x(); stove_y = s->y(); break;
      case kitchen::StationType::kPlate: plate_x = s->x(); plate_y = s->y(); break;
      case kitchen::StationType::kServing: serve_x = s->x(); serve_y = s->y(); break;
      default: break;
    }
  }
  // 取料口按食材找，肉在第三个。
  for (const auto& s : w.stations()) {
    if (s->type() == kitchen::StationType::kCrate &&
        s->StatusText() == "meat") {
      meat_x = s->x(); meat_y = s->y();
    }
  }
  Check(meat_x >= 0 && stove_x >= 0 && plate_x >= 0 && serve_x >= 0, "关键工位齐全");
  std::printf("  肉取料口(%d,%d) 灶台(%d,%d) 盘子(%d,%d) 出餐(%d,%d)\n",
              meat_x, meat_y, stove_x, stove_y, plate_x, plate_y, serve_x, serve_y);

  std::printf("\n== 1. 取肉 ==\n");
  StandBelow(&w, meat_x, meat_y);
  w.Interact();
  Check(!w.character().empty_handed(), "拿到肉");
  std::printf("  手上：%s\n", w.character().HeldName().c_str());
  Check(w.character().HeldName() == "生肉", "拿到的是生肉");

  std::printf("\n== 2. 灶台加热 ==\n");
  StandBelow(&w, stove_x, stove_y);
  w.Interact();
  Check(w.character().empty_handed(), "肉放上灶台");
  Tick(&w, 3.0f);   // 覆盖 kCookSeconds=2.5
  const kitchen::Station* st = w.StationAt(stove_x, stove_y);
  std::printf("  灶台状态：%s\n", st ? st->StatusText().c_str() : "null");
  Check(st != nullptr && st->StatusText().find("熟") != std::string::npos, "肉已加热成熟");
  w.Interact();
  Check(!w.character().empty_handed(), "熟肉回到手上");
  std::printf("  手上：%s\n", w.character().HeldName().c_str());

  std::printf("\n== 3. 装盘 ==\n");
  StandBelow(&w, plate_x, plate_y);
  w.Interact();
  Check(w.character().empty_handed(), "熟肉放上盘子");
  const kitchen::Station* pl = w.StationAt(plate_x, plate_y);
  std::printf("  盘子状态：%s\n", pl ? pl->StatusText().c_str() : "null");
  Check(pl != nullptr && pl->StatusText().find("香煎肉排") != std::string::npos,
        "自动合成为香煎肉排");
  w.Interact();
  Check(!w.character().empty_handed(), "成品菜回到手上");
  std::printf("  手上：%s\n", w.character().HeldName().c_str());

  std::printf("\n== 4. 出餐 ==\n");
  const int score_before = w.score();
  StandBelow(&w, serve_x, serve_y);
  w.Interact();
  std::printf("  提示：%s\n", w.message().c_str());
  Check(w.character().empty_handed(), "成品菜已交付");
  Check(w.score() > score_before, "分数增加");
  std::printf("  得分 %d（+%d），完成 %d 单，过期 %d 单\n",
              w.score(), w.score() - score_before, w.served_count(), w.expired_count());
  Check(w.served_count() == 1, "完成订单数 = 1");

  std::printf("\n== 结果 ==\n  通过 %d 项，失败 %d 项\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
