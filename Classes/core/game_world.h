#ifndef COOKED_KITCHEN_CORE_GAME_WORLD_H_
#define COOKED_KITCHEN_CORE_GAME_WORLD_H_

#include <memory>
#include <string>
#include <vector>

#include "core/character.h"
#include "core/level_data.h"
#include "core/order.h"
#include "core/recipe.h"
#include "core/station.h"

namespace kitchen {

// 一局游戏的全部状态。它实现 StationHost，把工位需要的服务
// （结算订单、查菜谱、发提示）都收在这里，场景层只负责画面与输入。
class GameWorld : public StationHost {
 public:
  GameWorld(const LevelData& level, const RecipeBook& recipes);

  // 开始新一局，重置所有工位、订单与计时。
  void Start();

  // 推进一帧。返回 true 表示本帧有状态变化需要刷新界面。
  void Update(float dt);

  // 输入接口。移动与交互的判定都在这里转给角色和工位。
  void MoveCharacter(Direction direction);
  void Interact();

  // StationHost 接口。
  bool DeliverDish(const Dish& dish, int* score_out) override;
  const RecipeBook& recipes() const override { return recipes_; }
  void ShowMessage(const std::string& message) override;

  const LevelData& level() const { return level_; }
  Character& character() { return character_; }
  const Character& character() const { return character_; }
  const OrderBoard& orders() const { return orders_; }
  // 订单面板要不要显示常驻的"下一单"卡片。开局常驻一张，
  // 剩下的按时间投放：每过 interval 秒补一张，最多同时 concurrency 张。
  bool orders_continuous() const { return level_.orders_continuous; }
  float orders_interval() const { return level_.orders_interval; }
  int orders_concurrency() const { return level_.orders_concurrency; }
  const std::vector<std::unique_ptr<Station>>& stations() const { return stations_; }

  int score() const { return score_; }
  float remaining() const { return remaining_; }
  int target_score() const { return level_.target_score; }
  LevelPhase phase() const { return phase_; }
  bool paused() const { return paused_; }
  void set_paused(bool paused) { paused_ = paused; }

  // 关卡是否达成目标分数。
  bool Succeeded() const { return score_ >= level_.target_score; }
  // 是否已经结束（时间耗尽且没有进行中订单）。
  bool Finished() const { return phase_ == LevelPhase::kFinished; }

  // 最近一条提示文字，界面读取后不清空，由界面自己控制显示时长。
  const std::string& message() const { return message_; }
  // 提示文字的序号，每次 ShowMessage 递增，界面据此判断是否是新提示。
  int message_seq() const { return message_seq_; }

  // 每帧递增的版本号，界面用它判断要不要重绘工位状态文字。
  int version() const { return version_; }

  // 当前空格实际会操作的工位，以及操作时要转去的方向。
  // 界面高亮和提示必须复用这一套选择规则，不能各算各的。
  const Station* InteractionTarget(Direction* target_direction = nullptr) const;

  // 查某个格子上的工位，没有则返回 nullptr。
  const Station* StationAt(int x, int y) const;

  // 把第 y 排里第 from_index 个工位挪到第 to_index 个槽位，其余工位按原
  // 顺序让位。索引按该排从左到右（x 升序）数，从 0 开始。越界或没动时
  // 返回 false。只改内存里的坐标，不回写关卡数据文件。
  bool ReorderStationRow(int y, int from_index, int to_index);

  // 关卡结束后的剩余订单与统计，供结算界面使用。
  int served_count() const { return orders_.served_count(); }
  int expired_count() const { return orders_.expired_count(); }
  int total_orders() const { return orders_.total_orders(); }

  // 检查角色所在格是否可通行。工位占位不可通行，墙也不可通行。
  bool CanEnter(int x, int y) const;

 private:
  void SpawnDueOrders();
  // 按时间与并发上限补订单。返回是否放出了新单。
  bool SpawnFromPool();
  // 从候选菜里挑一道：优先场上没有的，避免同时在做的菜撞车。
  const Recipe* PickRecipe() const;
  void CheckFinish();
  Station* MutableStationAt(int x, int y);

  LevelData level_;
  RecipeBook recipes_;
  Character character_;
  std::vector<std::unique_ptr<Station>> stations_;
  OrderBoard orders_;

  int score_ = 0;
  float elapsed_ = 0.0f;
  float remaining_ = 0.0f;
  int next_order_index_ = 0;
  // 连续投放的计时器与已放出张数。
  float order_clock_ = 0.0f;
  float order_gap_ = 0.0f;
  int orders_spawned_ = 0;
  LevelPhase phase_ = LevelPhase::kPlaying;
  bool paused_ = false;
  std::string message_;
  int message_seq_ = 0;
  int version_ = 0;
};

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_GAME_WORLD_H_
