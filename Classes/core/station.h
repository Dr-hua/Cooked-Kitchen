#ifndef COOKED_KITCHEN_CORE_STATION_H_
#define COOKED_KITCHEN_CORE_STATION_H_

#include <memory>
#include <string>
#include <vector>

#include "core/game_types.h"
#include "core/item.h"
#include "core/recipe.h"

namespace kitchen {

class Character;
class StationHost;

// 工位基类。所有具体工位通过 Interact 提供统一的操作入口，
// 角色不需要知道自己面对的是哪一种工位，扩展新工位只需新增子类。
class Station {
 public:
  Station(StationType type, int x, int y);
  virtual ~Station() = default;

  StationType type() const { return type_; }
  int x() const { return x_; }
  int y() const { return y_; }

  // 开局布置阶段允许换格子。只改坐标，不动工位内容，
  // 所以正在计时/正在烤的东西会跟着一起搬走。
  void SetPosition(int x, int y) {
    x_ = x;
    y_ = y;
  }

  // 工位上是否放着东西。取料口和出餐口不存物品，始终返回 false。
  virtual bool occupied() const { return slot_ != nullptr; }

  // 角色与本工位交互。返回值表示这次交互是否改变了状态，
  // 返回 false 时由上层给出无效操作提示。
  virtual bool Interact(Character& character, StationHost& host) = 0;

  // 每帧推进。只有需要计时的工位会覆写。
  virtual void Update(float dt, StationHost& host) {}

  // 界面展示用的状态文字，例如“切配中 60%”。
  virtual std::string StatusText() const { return std::string(); }

  // 工位自身的提示名，用于无效操作的反馈文字。
  virtual const char* ActionHint() const { return "工位"; }

  // 这个工位接不接受这件物品。角色同一时间只持有一件，
  // 交互时工位按 Accepts 判断手上这件能不能放上来。
  virtual bool Accepts(const Item& item) const { return true; }

  // 供装盘工位和出餐工位读取的内容。
  const Item* slot() const { return slot_.get(); }

  // 复位到关卡初始状态，重开关卡时调用。
  virtual void Reset();

 protected:
  // 把角色手上的物品放到工位，成功返回 true。
  // 角色可能两手各拿一件，这里按 Accepts 自动挑合适的那件；
  // 没有可接受的物品时返回 false，不做任何改动。
  bool TakeFromCharacter(Character& character);
  // 把工位上的物品交到角色手上，成功返回 true。
  // 角色两手都满时返回 false。
  bool GiveToCharacter(Character& character);
  // 角色手里有没有本工位能收下的东西。
  bool CharacterHasAccepted(const Character& character) const;

  StationType type_;
  int x_;
  int y_;
  std::unique_ptr<Item> slot_;
};

// 取料口。角色空手交互时无限供应该工位配置的食材。
class CrateStation : public Station {
 public:
  CrateStation(int x, int y, IngredientType ingredient);

  bool Interact(Character& character, StationHost& host) override;
  const char* ActionHint() const override { return "取料口"; }
  std::string StatusText() const override;
  // 这个取料口供应哪种食材。界面直接读它，不去反解 StatusText 的文字。
  IngredientType ingredient() const { return ingredient_; }

 private:
  IngredientType ingredient_;
};

// 切配工位。放入生食材后开始计时，完成后状态变为已切好。
class CuttingBoardStation : public Station {
 public:
  CuttingBoardStation(int x, int y);

  bool Interact(Character& character, StationHost& host) override;
  void Update(float dt, StationHost& host) override;
  const char* ActionHint() const override { return "切配台"; }
  std::string StatusText() const override;
  void Reset() override;
  // 只收还能切的食材。手上两件时据此挑出该放哪一件。
  bool Accepts(const Item& item) const override;

 private:
  bool CanStartChopping() const;

  float progress_ = 0.0f;
  bool chopping_ = false;
};

// 加热进度。界面用它画两段式进度条：熟之前白到绿，熟了之后绿到红。
// 同一个条在不同阶段含义不同，玩家不必读数字就知道还剩多久。
struct StoveProgress {
  // 进度条填充比例，0 到 1。
  float ratio = 0.0f;
  // 警告强度，0 表示不警告，1 表示马上要糊。
  float warn = 0.0f;
  // 是否已经过了熟点。界面据此把进度条换成烧焦预警色。
  bool after_cooked = false;
};

// 加热工位。放入食材后计时，到时间变为已熟，继续放着会烧焦。
class StoveStation : public Station {
 public:
  StoveStation(int x, int y);

  bool Interact(Character& character, StationHost& host) override;
  void Update(float dt, StationHost& host) override;
  const char* ActionHint() const override { return "灶台"; }
  std::string StatusText() const override;
  void Reset() override;
  // 只收还能加热的食材。
  bool Accepts(const Item& item) const override;

  bool burning() const { return burning_; }
  StoveProgress Progress() const;

 private:
  bool CanStartCooking() const;

  float progress_ = 0.0f;
  bool cooking_ = false;
  bool burning_ = false;
};

// 装盘工位。可以放多份食材，凑齐菜谱后合成成品菜。
class PlateStation : public Station {
 public:
  PlateStation(int x, int y);

  bool Interact(Character& character, StationHost& host) override;
  const char* ActionHint() const override { return "装盘台"; }
  std::string StatusText() const override;
  void Reset() override;

  bool occupied() const override { return !contents_.empty(); }
  const std::vector<std::unique_ptr<Item>>& contents() const { return contents_; }

  // 盘上食材的类型与状态序列，交给菜谱匹配。
  std::vector<std::pair<IngredientType, ProcessState>> PlateSnapshot() const;

 private:
  std::vector<std::unique_ptr<Item>> contents_;
};

// 出餐口。把成品菜交上去即结算对应订单。
class ServingStation : public Station {
 public:
  explicit ServingStation(int x, int y);

  bool Interact(Character& character, StationHost& host) override;
  const char* ActionHint() const override { return "出餐口"; }
  std::string StatusText() const override;
};

// 垃圾桶。丢弃角色手上的物品，用于清理烧焦食材。
class TrashStation : public Station {
 public:
  explicit TrashStation(int x, int y);

  bool Interact(Character& character, StationHost& host) override;
  const char* ActionHint() const override { return "垃圾桶"; }
  std::string StatusText() const override;
};

// 工位访问游戏世界的接口。具体实现由关卡持有，
// 这样工位逻辑不需要依赖场景层。
class StationHost {
 public:
  virtual ~StationHost() = default;

  // 交付一份成品，返回是否命中订单。
  virtual bool DeliverDish(const Dish& dish, int* score_out) = 0;
  // 取当前所有未完成订单需要的菜谱 id，装盘台用它给提示。
  virtual const RecipeBook& recipes() const = 0;
  // 显示一条反馈文字。
  virtual void ShowMessage(const std::string& message) = 0;
};

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_STATION_H_
