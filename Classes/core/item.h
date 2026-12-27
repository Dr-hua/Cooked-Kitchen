#ifndef COOKED_KITCHEN_CORE_ITEM_H_
#define COOKED_KITCHEN_CORE_ITEM_H_

#include <memory>
#include <string>
#include <vector>

#include "core/game_types.h"

namespace kitchen {

// 物品基类。角色手上和工位上可以放的东西都从这里派生，
// 由虚函数提供统一的显示名与复制能力，避免上层判断具体类型。
class Item {
 public:
  virtual ~Item() = default;

  // 用于界面显示的名称，例如“切好的番茄”。
  virtual std::string DisplayName() const = 0;

  // 深拷贝。工位取料口需要不断产出新的食材实例。
  virtual std::unique_ptr<Item> Clone() const = 0;

  // 是否为可继续加工的食材。装盘工位用它区分食材与成品。
  virtual bool IsIngredient() const { return false; }
};

// 食材。加工状态是它唯一的可变部分，切配和加热都只改这个字段。
class Ingredient : public Item {
 public:
  Ingredient(IngredientType type, ProcessState state);

  std::string DisplayName() const override;
  std::unique_ptr<Item> Clone() const override;
  bool IsIngredient() const override { return true; }

  IngredientType type() const { return type_; }
  ProcessState state() const { return state_; }
  void set_state(ProcessState state) { state_ = state; }

  // 当前状态是否还能被切配工位处理。
  bool CanBeChopped() const;
  // 当前状态是否还能被加热工位处理。
  bool CanBeCooked() const;

 private:
  IngredientType type_;
  ProcessState state_;
};

// 成品菜。由装盘工位根据菜谱生成，记录了参与合成的食材，便于界面与文档展示。
class Dish : public Item {
 public:
  Dish(std::string recipe_id, std::string display_name,
       std::vector<std::unique_ptr<Item>> contents);

  std::string DisplayName() const override;
  std::unique_ptr<Item> Clone() const override;

  const std::string& recipe_id() const { return recipe_id_; }
  const std::vector<std::unique_ptr<Item>>& contents() const { return contents_; }

 private:
  std::string recipe_id_;
  std::string display_name_;
  std::vector<std::unique_ptr<Item>> contents_;
};

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_ITEM_H_
