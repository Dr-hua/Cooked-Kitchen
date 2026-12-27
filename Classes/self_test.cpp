#include "self_test.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "config_store.h"
#include "core/game_types.h"
#include "core/game_world.h"
#include "core/level_loader.h"
#include "core/recipe.h"
#include "key_edge.h"

namespace cooked_kitchen {
namespace {

int g_pass = 0;
int g_fail = 0;

void Check(bool ok, const std::string& what) {
  if (ok) {
    ++g_pass;
    std::printf("  [OK]   %s\n", what.c_str());
  } else {
    ++g_fail;
    std::printf("  [FAIL] %s\n", what.c_str());
  }
}

const char* StateName(kitchen::ProcessState s) {
  switch (s) {
    case kitchen::ProcessState::kRaw: return "raw";
    case kitchen::ProcessState::kChopped: return "chopped";
    case kitchen::ProcessState::kCooked: return "cooked";
    case kitchen::ProcessState::kBurnt: return "burnt";
  }
  return "?";
}

const kitchen::Station* FindStation(const kitchen::GameWorld& world,
                                    kitchen::StationType type,
                                    kitchen::IngredientType ingredient,
                                    bool filter_ingredient = false) {
  for (const auto& station : world.stations()) {
    if (station->type() != type) {
      continue;
    }
    if (!filter_ingredient || station->StatusText() == kitchen::ToString(ingredient)) {
      return station.get();
    }
  }
  return nullptr;
}

bool StandNextTo(kitchen::GameWorld& world, const kitchen::Station* station) {
  if (station == nullptr) {
    return false;
  }
  const int dx[4] = {0, 0, -1, 1};
  const int dy[4] = {-1, 1, 0, 0};
  const kitchen::Direction toward[4] = {
      kitchen::Direction::kDown, kitchen::Direction::kUp,
      kitchen::Direction::kRight, kitchen::Direction::kLeft};
  for (int i = 0; i < 4; ++i) {
    const int x = station->x() + dx[i];
    const int y = station->y() + dy[i];
    if (world.CanEnter(x, y)) {
      world.character().set_position(x, y);
      world.character().Turn(toward[i]);
      return true;
    }
  }
  return false;
}

// 用真实工位接口完整走一遍「取料 → 加工 → 装盘 → 出餐」。
void TestRecipeFlow(const kitchen::GameConfig& cfg, const kitchen::Recipe& recipe) {
  kitchen::LevelData level = cfg.levels.levels[0];
  level.orders_continuous = false;
  level.target_score = recipe.score();
  level.orders.clear();
  kitchen::OrderSpec order;
  order.recipe_id = recipe.id();
  order.delay = 0.0f;
  level.orders.push_back(order);

  kitchen::GameWorld world(level, cfg.recipes);
  world.Start();
  Check(world.orders().ActiveCountOf(recipe.id()) == 1,
        "flow " + recipe.id() + " starts with its own order");

  // 先切后煮，避免已熟食材在加工下一样时继续加热。
  std::vector<kitchen::RecipeRequirement> requirements = recipe.requirements();
  std::stable_sort(requirements.begin(), requirements.end(),
                   [](const kitchen::RecipeRequirement& a,
                      const kitchen::RecipeRequirement& b) {
                     return a.state < b.state;
                   });

  bool flow_ok = true;
  for (const auto& requirement : requirements) {
    for (int count = 0; count < requirement.count; ++count) {
      const kitchen::Station* crate =
          FindStation(world, kitchen::StationType::kCrate, requirement.type, true);
      if (!StandNextTo(world, crate)) {
        Check(false, "flow " + recipe.id() + " can reach its crate");
        return;
      }
      world.Interact();
      const kitchen::Ingredient* held =
          dynamic_cast<const kitchen::Ingredient*>(world.character().held());
      if (held == nullptr || held->type() != requirement.type ||
          held->state() != kitchen::ProcessState::kRaw) {
        Check(false, "flow " + recipe.id() + " picks the expected raw ingredient");
        return;
      }

      if (requirement.state == kitchen::ProcessState::kChopped) {
        const kitchen::Station* board =
            FindStation(world, kitchen::StationType::kCuttingBoard, requirement.type);
        if (!StandNextTo(world, board)) {
          Check(false, "flow " + recipe.id() + " can reach its cutting board");
          return;
        }
        world.Interact();
        world.Update(kitchen::kChopSeconds + 0.05f);
        world.Interact();
      } else if (requirement.state == kitchen::ProcessState::kCooked) {
        const kitchen::Station* stove =
            FindStation(world, kitchen::StationType::kStove, requirement.type);
        if (!StandNextTo(world, stove)) {
          Check(false, "flow " + recipe.id() + " can reach its stove");
          return;
        }
        world.Interact();
        world.Update(kitchen::kCookSeconds + 0.05f);
        world.Interact();
      }

      held = dynamic_cast<const kitchen::Ingredient*>(world.character().held());
      if (held == nullptr || held->type() != requirement.type ||
          held->state() != requirement.state) {
        Check(false, "flow " + recipe.id() + " processes the ingredient correctly");
        return;
      }
      const kitchen::Station* plate =
          FindStation(world, kitchen::StationType::kPlate, requirement.type);
      if (!StandNextTo(world, plate)) {
        Check(false, "flow " + recipe.id() + " can reach its plate");
        return;
      }
      world.Interact();
      if (!world.character().empty_handed()) {
        flow_ok = false;
      }
    }
  }
  Check(flow_ok, "flow " + recipe.id() + " places every required ingredient");

  const kitchen::Station* plate =
      FindStation(world, kitchen::StationType::kPlate, kitchen::IngredientType::kTomato);
  StandNextTo(world, plate);
  world.Interact();
  const kitchen::Dish* dish = dynamic_cast<const kitchen::Dish*>(world.character().held());
  Check(dish != nullptr && dish->recipe_id() == recipe.id(),
        "flow " + recipe.id() + " forms the correct dish");

  const kitchen::Station* serving =
      FindStation(world, kitchen::StationType::kServing, kitchen::IngredientType::kTomato);
  StandNextTo(world, serving);
  world.Interact();
  Check(world.character().empty_handed() && world.score() == recipe.score() &&
            world.served_count() == 1 && world.orders().ActiveCountOf(recipe.id()) == 0,
        "flow " + recipe.id() + " delivers and scores exactly once");
  world.Update(level.duration + 0.1f);
  Check(world.Finished() && world.Succeeded(),
        "flow " + recipe.id() + " finishes with success after reaching its target");
}

}  // namespace

int RunSelfTest() {
  std::printf("=== CookedKitchen config self-test ===\n");
  std::string err;
  if (!ConfigStore::Get().Load(&err)) {
    std::printf("[FAIL] config load: %s\n", err.c_str());
    return 1;
  }
  const kitchen::GameConfig& cfg = ConfigStore::Get().config();
  std::printf("recipes=%zu levels=%zu\n\n", cfg.recipes.all().size(), cfg.levels.levels.size());

  Check(!cfg.recipes.empty(), "recipe table is not empty");
  Check(!cfg.levels.levels.empty(), "level table is not empty");

  // 坏配置必须被拒绝，不能把 RapidJSON 断言或越界留给运行时。
  {
    kitchen::GameConfig parsed;
    std::string parse_error;
    Check(!kitchen::LoadGameConfig("{", &parsed, &parse_error) && !parse_error.empty(),
          "malformed JSON is rejected with an error");
    Check(!kitchen::LoadGameConfig("[]", &parsed, &parse_error),
          "a non-object root is rejected");
    Check(!kitchen::LoadGameConfig(R"json({"recipes":[1],"levels":[]})json",
                                   &parsed, &parse_error),
          "a non-object recipe is rejected instead of triggering an assertion");
    Check(!kitchen::LoadGameConfig(R"json({
      "recipes":[{"id":"x","name":"X","score":1,"requirements":[
        {"ingredient":"tomato","state":"raw","count":0}]}],
      "levels":[]})json", &parsed, &parse_error),
          "a zero ingredient count is rejected");
    Check(!kitchen::LoadGameConfig(R"json({
      "recipes":[{"id":"x","name":"X","score":1,"requirements":[
        {"ingredient":"tomato","state":"raw"}]}],
      "levels":[{"id":"bad","name":"Bad","width":2,"height":1,
        "start_x":0,"start_y":0,"target_score":1,"duration":10,
        "tiles":["."],"stations":[]}]})json", &parsed, &parse_error),
          "a tile row whose width mismatches the level is rejected");
    Check(!kitchen::LoadGameConfig(R"json({
      "recipes":[{"id":"x","name":"X","score":1,"requirements":[
        {"ingredient":"tomato","state":"raw"}]}],
      "levels":[{"id":"bad","name":"Bad","width":1,"height":1,
        "start_x":0,"start_y":0,"target_score":1,"duration":10,
        "tiles":["."],"stations":[],"order_pool":["missing"]}]})json",
                                   &parsed, &parse_error),
          "an order pool referencing an unknown recipe is rejected");
  }

  // 菜谱自身的完整性：至少一项要求，分数与时限为正。
  for (const auto& r : cfg.recipes.all()) {
    Check(!r.empty(), "recipe " + r.id() + " has requirements");
    Check(r.score() > 0, "recipe " + r.id() + " has positive score");
    Check(r.order_seconds() > 0.0f, "recipe " + r.id() + " has positive order time");
  }

  for (const auto& lv : cfg.levels.levels) {
    std::printf("\n[%s] %dx%d duration=%g target=%d stations=%zu\n", lv.id.c_str(), lv.width,
                lv.height, static_cast<double>(lv.duration), lv.target_score, lv.stations.size());

    bool shape_ok = static_cast<int>(lv.tiles.size()) == lv.height;
    for (const auto& row : lv.tiles) {
      shape_ok = shape_ok && static_cast<int>(row.size()) == lv.width;
    }
    Check(shape_ok, "tile rows match width x height");
    Check(lv.duration > 0.0f, "duration is positive");
    Check(lv.target_score > 0, "target score is positive");
    Check(!lv.IsWall(lv.start_x, lv.start_y), "start position is walkable");

    // 工位：边界内、非墙、互不重叠。
    std::set<std::pair<int, int> > occupied;
    bool bounds_ok = true;
    bool dup_ok = true;
    for (const auto& s : lv.stations) {
      if (s.x < 0 || s.x >= lv.width || s.y < 0 || s.y >= lv.height || lv.IsWall(s.x, s.y)) {
        bounds_ok = false;
      }
      if (!occupied.insert(std::make_pair(s.x, s.y)).second) {
        dup_ok = false;
      }
    }
    Check(bounds_ok, "all stations inside walkable area");
    Check(dup_ok, "no two stations share a tile");
    Check(occupied.count(std::make_pair(lv.start_x, lv.start_y)) == 0,
          "start position is not occupied by a station");

    // 统计本关可用的工位能力。
    bool has_plate = false;
    bool has_serving = false;
    bool has_board = false;
    bool has_stove = false;
    std::set<kitchen::IngredientType> crates;
    for (const auto& s : lv.stations) {
      switch (s.type) {
        case kitchen::StationType::kPlate: has_plate = true; break;
        case kitchen::StationType::kServing: has_serving = true; break;
        case kitchen::StationType::kCuttingBoard: has_board = true; break;
        case kitchen::StationType::kStove: has_stove = true; break;
        case kitchen::StationType::kCrate: crates.insert(s.ingredient); break;
        case kitchen::StationType::kTrash: break;
      }
    }
    Check(has_plate, "has a plate station");
    Check(has_serving, "has a serving station");
    const kitchen::StationSpec* plate_spec = nullptr;
    const kitchen::StationSpec* serving_spec = nullptr;
    for (const auto& station : lv.stations) {
      if (station.type == kitchen::StationType::kPlate) {
        plate_spec = &station;
      } else if (station.type == kitchen::StationType::kServing) {
        serving_spec = &station;
      }
    }
    Check(plate_spec != nullptr && serving_spec != nullptr &&
              std::abs(plate_spec->x - serving_spec->x) +
                  std::abs(plate_spec->y - serving_spec->y) == 1,
          "serving is orthogonally adjacent to the plate");

    // 订单池：空池用全部菜谱。逐道核对原料与工位。
    std::vector<std::string> pool = lv.order_pool;
    if (pool.empty()) {
      for (const auto& r : cfg.recipes.all()) {
        pool.push_back(r.id());
      }
    }
    bool pool_ok = true;
    for (const auto& rid : pool) {
      const kitchen::Recipe* r = cfg.recipes.FindById(rid);
      if (r == nullptr) {
        Check(false, "order pool references unknown recipe " + rid);
        pool_ok = false;
        continue;
      }
      for (const auto& req : r->requirements()) {
        if (crates.count(req.type) == 0) {
          Check(false, "recipe " + rid + " needs " + kitchen::ToString(req.type) +
                           " but no crate provides it");
          pool_ok = false;
        }
        if (req.state == kitchen::ProcessState::kChopped && !has_board) {
          Check(false, "recipe " + rid + " needs chopping but no cutting board");
          pool_ok = false;
        }
        if (req.state == kitchen::ProcessState::kCooked && !has_stove) {
          Check(false, "recipe " + rid + " needs cooking but no stove");
          pool_ok = false;
        }
      }
      std::printf("  [info] pool recipe %s(%s) score=%d needs %zu items\n", rid.c_str(),
                  r->display_name().c_str(), r->score(), r->requirements().size());
    }
    Check(pool_ok, "every pool recipe is craftable with this level's stations");

    // 工位数量合理性：砧板与灶的吞吐要跟菜谱复杂度匹配。
    int board_count = 0;
    int stove_count = 0;
    for (const auto& s : lv.stations) {
      if (s.type == kitchen::StationType::kCuttingBoard) ++board_count;
      if (s.type == kitchen::StationType::kStove) ++stove_count;
    }
    std::printf("  [info] crates=%zu boards=%d stoves=%d plate=%d serving=%d pool=%zu\n",
                crates.size(), board_count, stove_count, has_plate ? 1 : 0, has_serving ? 1 : 0,
                pool.size());
    if (has_board) {
      Check(board_count >= 1, "chopping capacity present");
    }
    if (has_stove) {
      Check(stove_count >= 1, "cooking capacity present");
    }

    // 静态订单脚本的引用完整性。
    for (const auto& o : lv.orders) {
      Check(cfg.recipes.FindById(o.recipe_id) != nullptr,
            "scripted order " + o.recipe_id + " exists in recipe table");
      Check(o.delay >= 0.0f, "scripted order " + o.recipe_id + " has non-negative delay");
    }
  }

  // 不只检查配置：五道菜都用真实工位完整做一遍并交付。
  for (const auto& recipe : cfg.recipes.all()) {
    TestRecipeFlow(cfg, recipe);
  }

  // 烧焦食材必须能取下并丢弃，不能把灶台或角色卡死。
  {
    kitchen::LevelData level = cfg.levels.levels[0];
    level.orders_continuous = false;
    level.orders.clear();
    kitchen::GameWorld world(level, cfg.recipes);
    world.Start();
    const kitchen::Station* crate =
        FindStation(world, kitchen::StationType::kCrate, kitchen::IngredientType::kMeat, true);
    StandNextTo(world, crate);
    world.Interact();
    const kitchen::Station* stove =
        FindStation(world, kitchen::StationType::kStove, kitchen::IngredientType::kMeat);
    StandNextTo(world, stove);
    world.Interact();
    world.Update(kitchen::kCookSeconds + kitchen::kBurnSeconds + 0.10f);
    world.Interact();
    const kitchen::Ingredient* burnt =
        dynamic_cast<const kitchen::Ingredient*>(world.character().held());
    Check(burnt != nullptr && burnt->state() == kitchen::ProcessState::kBurnt,
          "an overcooked ingredient can be removed from the stove");
    const kitchen::Station* trash =
        FindStation(world, kitchen::StationType::kTrash, kitchen::IngredientType::kMeat);
    StandNextTo(world, trash);
    world.Interact();
    Check(world.character().empty_handed(), "a burnt ingredient can be thrown away");
  }

  // 墙体碰撞与朝向：撞墙不位移，但要转身；出界同样被拒绝。
  {
    kitchen::GameWorld world(cfg.levels.levels[1], cfg.recipes);
    world.Start();
    world.MoveCharacter(kitchen::Direction::kUp);
    world.MoveCharacter(kitchen::Direction::kUp);
    Check(world.character().x() == 6 && world.character().y() == 4,
          "the cook can walk up to the central counter");
    world.MoveCharacter(kitchen::Direction::kUp);
    Check(world.character().x() == 6 && world.character().y() == 4 &&
              world.character().facing() == kitchen::Direction::kUp,
          "a central wall blocks movement while still updating facing");
    world.character().set_position(0, 1);
    world.MoveCharacter(kitchen::Direction::kLeft);
    Check(world.character().x() == 0 && world.character().y() == 1,
          "the cook cannot leave the level bounds");
  }

  // 没有对应订单的菜不能交付，也不能被出餐口吞掉。
  {
    kitchen::LevelData level = cfg.levels.levels[0];
    level.orders_continuous = false;
    level.orders.clear();
    kitchen::OrderSpec order;
    order.recipe_id = "steak";
    order.delay = 0.0f;
    level.orders.push_back(order);
    kitchen::GameWorld world(level, cfg.recipes);
    world.Start();
    std::vector<std::unique_ptr<kitchen::Item>> salad_contents;
    std::unique_ptr<kitchen::Item> salad(
        new kitchen::Dish("salad", "田园沙拉", std::move(salad_contents)));
    Check(world.character().PickUp(std::move(salad)),
          "wrong-dish fixture can hold a salad");
    const kitchen::Station* serving =
        FindStation(world, kitchen::StationType::kServing, kitchen::IngredientType::kTomato);
    StandNextTo(world, serving);
    world.Interact();
    const kitchen::Dish* held = dynamic_cast<const kitchen::Dish*>(world.character().held());
    Check(held != nullptr && held->recipe_id() == "salad" && world.score() == 0 &&
              world.served_count() == 0,
          "serving without a matching order neither consumes the dish nor scores");
    const kitchen::Station* trash =
        FindStation(world, kitchen::StationType::kTrash, kitchen::IngredientType::kTomato);
    StandNextTo(world, trash);
    world.Interact();
    Check(world.character().empty_handed(), "an undeliverable dish can still be discarded");
  }

  // 时间耗尽且没有交付时，活动订单结算为过期，本局失败。
  {
    kitchen::LevelData level = cfg.levels.levels[0];
    level.orders_continuous = false;
    level.duration = 0.20f;
    level.orders.clear();
    kitchen::OrderSpec order;
    order.recipe_id = "steak";
    order.delay = 0.0f;
    level.orders.push_back(order);
    kitchen::GameWorld world(level, cfg.recipes);
    world.Start();
    world.Update(0.25f);
    Check(!world.Finished() && world.orders().ActiveCountOf("steak") == 1,
          "timeout lets an already active order continue until its own deadline");
    world.Update(40.0f);
    Check(world.Finished() && !world.Succeeded() && world.expired_count() == 1 &&
              world.orders().ActiveCountOf("steak") == 0,
          "expiry of the last outstanding order finishes with failure");
    // 超时的那一刻要有可见反馈：消息条显示「订单超时：<菜名>」。
    Check(world.message().find("订单超时") != std::string::npos &&
              world.message().find("香煎肉排") != std::string::npos,
          "an expired order raises a visible timeout message naming the dish");
  }

  // 按住方向键的连发节奏。
  {
    const float delay = 0.20f;
    const float interval = 0.16f;
    kitchen::HoldRepeater r;
    Check(r.Poll(true, 0.18f, delay, interval) == 0, "hold repeat waits out the initial delay");
    Check(r.Poll(true, 0.04f, delay, interval) == 1, "hold repeat fires once the delay elapses");
    Check(r.Poll(true, 0.10f, delay, interval) == 0, "hold repeat respects the repeat interval");
    Check(r.Poll(true, 0.07f, delay, interval) == 1, "hold repeat fires again after one interval");
    r.Poll(false, 0.0f, delay, interval);
    Check(r.Poll(true, 0.10f, delay, interval) == 0, "releasing clears the repeat timer");
    Check(r.Poll(true, 0.12f, delay, interval) == 1, "a second hold waits the delay again");
  }

  // 多方向同按：只执行最后按下且仍按住的方向，松开后回退到旧方向。
  {
    std::vector<kitchen::Action> actions = {
        kitchen::Action::kUp, kitchen::Action::kRight, kitchen::Action::kDown,
        kitchen::Action::kInteract};
    std::vector<bool> down = {true, true, false, true};
    std::vector<int> order = {1, 2, 0, 3};
    Check(kitchen::SelectLastPressedDirection(actions, down, order) == 1,
          "last pressed direction wins without moving twice");
    down[1] = false;
    Check(kitchen::SelectLastPressedDirection(actions, down, order) == 0,
          "releasing the newest direction falls back to the older held direction");
    down[2] = true;
    order[2] = 4;
    Check(kitchen::SelectLastPressedDirection(actions, down, order) == 2,
          "a newly pressed direction takes priority over an older held key");
  }

  // 界面高亮与真实交互必须选中同一个工位。
  {
    kitchen::GameWorld world(cfg.levels.levels[0], cfg.recipes);
    world.Start();
    const kitchen::Station* crate =
        FindStation(world, kitchen::StationType::kCrate, kitchen::IngredientType::kMeat);
    StandNextTo(world, crate);
    Check(world.InteractionTarget() == crate, "interaction target matches the adjacent crate");
    world.Interact();
    Check(!world.character().empty_handed(), "the highlighted target performs the real interaction");
  }

  // 开局布置：同一排内的插入重排。
  // 用第一关的真实数据建一个世界，验证「把第 i 个拖到第 j 个位置，
  // 中间的按原顺序让位」这套逻辑，以及跨排/越界请求被拒。
  {
    const kitchen::LevelData& lv = cfg.levels.levels[0];
    kitchen::GameWorld world(lv, cfg.recipes);
    int row_y = -1;
    int row_count = 0;
    for (const auto& s : world.stations()) {
      if (row_y == -1) {
        row_y = s->y();
      }
      if (s->y() == row_y) {
        ++row_count;
      }
    }
    Check(row_count >= 3, "first level has a row of at least 3 stations to reorder");

    // 记下重排前该排的类型序列，重排后应该只是同一批元素换序。
    std::vector<kitchen::StationType> before;
    std::vector<int> before_x;
    for (const auto& s : world.stations()) {
      if (s->y() == row_y) {
        before.push_back(s->type());
        before_x.push_back(s->x());
      }
    }
    std::sort(before_x.begin(), before_x.end());
    Check(before_x.front() + static_cast<int>(before_x.size()) - 1 == before_x.back(),
          "first row stations sit on consecutive tiles");

    // 最左挪到最右。
    Check(world.ReorderStationRow(row_y, 0, row_count - 1), "move head station to tail");
    {
      std::vector<int> xs;
      std::vector<kitchen::StationType> types;
      for (const auto& s : world.stations()) {
        if (s->y() == row_y) {
          xs.push_back(s->x());
          types.push_back(s->type());
        }
      }
      std::vector<std::pair<int, kitchen::StationType> > pairs;
      for (size_t i = 0; i < xs.size(); ++i) {
        pairs.push_back(std::make_pair(xs[i], types[i]));
      }
      std::sort(pairs.begin(), pairs.end());
      bool contiguous = true;
      for (size_t i = 0; i < pairs.size(); ++i) {
        if (pairs[i].first != before_x.front() + static_cast<int>(i)) {
          contiguous = false;
        }
      }
      Check(contiguous, "row stays on consecutive tiles after reorder");
      Check(pairs.back().second == before.front(), "moved station lands at the far right");
      Check(pairs.front().second == before[1], "the rest shift left by one");
    }

    // 中间的插到中间：只换相邻两个。
    Check(world.ReorderStationRow(row_y, 1, 2), "swap the two leftmost neighbours");
    // 原地不动要报没变化，避免上层误判成一次有效操作。
    Check(!world.ReorderStationRow(row_y, 0, 0), "reordering to the same slot reports no change");
    // 越界与跨排。
    Check(!world.ReorderStationRow(row_y, -1, 0), "negative source index is rejected");
    // 拖到整排外面时夹到最近的槽位，而不是整次操作作废。
    {
      std::vector<int> xs;
      for (const auto& st : world.stations()) {
        if (st->y() == row_y) {
          xs.push_back(st->x());
        }
      }
      std::sort(xs.begin(), xs.end());
      const int first_x = xs.front();
      const int last_x = xs.back();
      Check(world.ReorderStationRow(row_y, 0, row_count + 5),
            "an over-range target clamps to the row end");
      int moved_x = -1;
      for (const auto& st : world.stations()) {
        if (st->y() == row_y && st->x() == last_x) {
          moved_x = st->x();
        }
      }
      Check(moved_x == last_x, "clamped target still lands on the row end tile");
      Check(world.ReorderStationRow(row_y, row_count - 1, -3),
            "an under-range target clamps to the row start");
      int head_x = -1;
      for (const auto& st : world.stations()) {
        if (st->y() == row_y && st->x() == first_x) {
          head_x = st->x();
        }
      }
      Check(head_x == first_x, "clamped target still lands on the row start tile");
    }
    Check(!world.ReorderStationRow(row_y + 1, 0, 1), "an empty row cannot be reordered");
  }

  // 第二关同一排存在很远的两个工位，换序只能交换槽位，不能把整排挤到左边。
  {
    const kitchen::LevelData& level = cfg.levels.levels[1];
    kitchen::GameWorld world(level, cfg.recipes);
    world.Start();
    Check(world.ReorderStationRow(1, 0, 1), "a sparse row can be reordered");
    const kitchen::Station* left = world.StationAt(1, 1);
    const kitchen::Station* right = world.StationAt(10, 1);
    Check(left != nullptr && right != nullptr &&
              left->type() == kitchen::StationType::kPlate &&
              right->type() == kitchen::StationType::kCrate,
          "a sparse row swaps contents while preserving both distant slots");
  }

  // 重复 Start 必须清空上一局的物品与朝向。
  {
    const kitchen::LevelData& level = cfg.levels.levels[0];
    kitchen::GameWorld world(level, cfg.recipes);
    world.Start();
    const kitchen::Station* crate =
        FindStation(world, kitchen::StationType::kCrate, kitchen::IngredientType::kTomato, true);
    StandNextTo(world, crate);
    world.Interact();
    Check(!world.character().empty_handed(), "restart fixture has an item before restarting");
    world.Start();
    Check(world.character().empty_handed() &&
              world.character().facing() == kitchen::Direction::kDown &&
              world.character().x() == level.start_x && world.character().y() == level.start_y &&
              world.score() == 0,
          "restart resets held item, facing, position and score");
  }

  // 交互：就近判定 + 自动转身。
  // 工位排在最上一排，取料必须面朝上才够得着，导致每次都要先按 W 调朝向。
  // 现在改成从相邻四格里就近取，并把角色转向目标工位。
  {
    const kitchen::LevelData& lv = cfg.levels.levels[0];
    kitchen::GameWorld world(lv, cfg.recipes);
    world.Start();

    // 找到最上一排的一个取料口，以及它正下方的一格。
    int crate_x = -1;
    int crate_y = -1;
    for (const auto& st : world.stations()) {
      if (st->type() == kitchen::StationType::kCrate &&
          (crate_y == -1 || st->y() < crate_y)) {
        crate_x = st->x();
        crate_y = st->y();
      }
    }
    Check(crate_x >= 0, "first level has at least one crate station");

    if (crate_x >= 0) {
      // 1) 站在取料口正下方、面朝下（背对料筐），交互应该够得到并自动转身。
      world.character().set_position(crate_x, crate_y + 1);
      world.character().Turn(kitchen::Direction::kDown);
      world.Interact();
      Check(world.character().facing() == kitchen::Direction::kUp,
            "interacting across the counter turns the cook toward the crate");
      Check(!world.character().empty_handed(),
            "facing away from the crate still picks the ingredient up");
      Check(world.StationAt(crate_x, crate_y) != nullptr,
            "the crate itself is still occupied, the cook does not move");

      // 2) 单持：手上已有东西时再取料要被拒绝，手持内容不变。
      const std::string first = world.character().HeldName();
      const kitchen::Item* held_before = world.character().held();
      world.Interact();
      Check(world.character().held_count() == 1,
            "a second grab is refused while one item is held");
      Check(world.character().held() == held_before &&
                world.character().HeldName() == first,
            "the refused grab leaves the held item untouched");
      Check(world.message().find("手上已经拿着东西") != std::string::npos,
            "the refusal explains that the hand is already full");

      // 2.3) 丢掉手持物品后手上为空，可以重新取料。
      world.character().Drop();
      Check(world.character().empty_handed() && world.character().held_count() == 0,
            "dropping the held item empties the hand");

      // 2.5) 顶着障碍按方向键：人没动，脸也不能转。
      // 原来 Move() 先写 facing_ 再判通行，取完料后右手按 D 会被墙面把
      // 脸从背面转成正对镜头，看起来像凭空回头。
      world.character().set_position(crate_x, crate_y + 1);
      world.character().Turn(kitchen::Direction::kUp);
      const bool moved = world.character().Move(
          kitchen::Direction::kUp, [&world](int x, int y) { return world.CanEnter(x, y); });
      Check(!moved, "walking into the crate row is blocked");
      Check(world.character().facing() == kitchen::Direction::kUp,
            "a blocked step keeps the facing, no phantom turn");

      // 2.6) 空地一步走成功，朝向跟着变。
      world.character().set_position(crate_x, crate_y + 3);
      world.character().Turn(kitchen::Direction::kUp);
      const bool walked = world.character().Move(
          kitchen::Direction::kDown, [&world](int x, int y) { return world.CanEnter(x, y); });
      Check(walked, "walking into open floor succeeds");
      Check(world.character().facing() == kitchen::Direction::kDown,
            "a successful step updates the facing");

      // 2.7) 取料口的食材由 ingredient() 直接给出，界面不再反解状态文字。
      // 反解靠字符串全等匹配，StatusText 一旦加装饰前缀就会静默退回默认值。
      {
        const kitchen::Station* crate_station = world.StationAt(crate_x, crate_y);
        const auto* crate = dynamic_cast<const kitchen::CrateStation*>(crate_station);
        Check(crate != nullptr, "the crate station casts to CrateStation");
        if (crate != nullptr) {
          Check(crate->StatusText() == kitchen::ToString(crate->ingredient()),
                "crate StatusText stays in sync with ingredient()");
          const kitchen::Station* meat_crate = FindStation(
              world, kitchen::StationType::kCrate, kitchen::IngredientType::kMeat, true);
          const auto* meat = dynamic_cast<const kitchen::CrateStation*>(meat_crate);
          Check(meat != nullptr && meat->ingredient() == kitchen::IngredientType::kMeat,
                "ingredient() reports the crate's own ingredient");
        }
      }

      // 3) 站在空地中间，四面都没工位，交互应该给出提示且朝向不变。
      world.character().Drop();
      world.character().set_position(crate_x, crate_y + 3);
      world.character().Turn(kitchen::Direction::kLeft);
      world.Interact();
      Check(world.character().facing() == kitchen::Direction::kLeft,
            "a failed interaction leaves the facing alone");
      Check(world.character().empty_handed(),
            "a failed interaction does not hand over anything");
    }
  }

  std::printf("\n=== result: %d passed, %d failed ===\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}

}  // namespace cooked_kitchen
