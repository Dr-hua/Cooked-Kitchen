#ifndef COOKED_KITCHEN_CORE_LEVEL_DATA_H_
#define COOKED_KITCHEN_CORE_LEVEL_DATA_H_

#include <string>
#include <vector>

#include "core/game_types.h"

namespace kitchen {

// 一个工位的布置。取料口需要额外的食材字段，其余工位忽略它。
struct StationSpec {
  StationType type = StationType::kCrate;
  int x = 0;
  int y = 0;
  IngredientType ingredient = IngredientType::kTomato;
};

// 一条订单投放计划。delay 是从关卡开始到投放该订单的秒数。
struct OrderSpec {
  std::string recipe_id;
  float delay = 0.0f;
};

// 关卡静态数据。由配置文件解析得到，游戏过程中不再修改，
// 重开关卡时直接用它重新构造世界。
struct LevelData {
  std::string id;
  std::string name;
  int width = 0;
  int height = 0;
  // 逐行的地形图，'#' 表示墙，'.' 表示可通行地板。
  std::vector<std::string> tiles;
  std::vector<StationSpec> stations;
  std::vector<OrderSpec> orders;
  // 订单投放模式。orders_continuous 为 true 时忽略 orders 里的 delay，
  // 改成从菜谱池里按间隔持续投放，最多同时 concurrency 张。
  // 池子为空时用全部菜谱当候选。这是参考 Kitchen-Chaos 的做法：
  // 固定脚本化的订单列表玩第二遍就背下来了，随机池才有重复可玩性。
  bool orders_continuous = false;
  float orders_interval = 7.0f;
  int orders_concurrency = 4;
  std::vector<std::string> order_pool;
  int start_x = 0;
  int start_y = 0;
  float duration = 120.0f;
  int target_score = 0;

  // 地形字符查询。越界按墙处理，避免调用方额外判边界。
  bool IsWall(int x, int y) const;
};

// 关卡列表。关卡选择界面读取它。
struct LevelList {
  std::vector<LevelData> levels;
};

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_LEVEL_DATA_H_
