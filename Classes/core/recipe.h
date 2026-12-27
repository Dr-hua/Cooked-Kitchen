#ifndef COOKED_KITCHEN_CORE_RECIPE_H_
#define COOKED_KITCHEN_CORE_RECIPE_H_

#include <string>
#include <vector>

#include "core/game_types.h"

namespace kitchen {

// 菜谱要求的一项内容：某种食材处于某种状态，需要若干份。
struct RecipeRequirement {
  IngredientType type = IngredientType::kTomato;
  ProcessState state = ProcessState::kRaw;
  int count = 1;
};

// 菜谱。判定逻辑集中在 Matches，界面与工位都只调用它，
// 新增菜品只需要往数据表里加一条记录，不需要改判定代码。
class Recipe {
 public:
  Recipe() = default;
  Recipe(std::string id, std::string display_name, std::vector<RecipeRequirement> requirements,
         int score, float order_seconds);

  // 盘面内容是否满足本菜谱。plate 以“食材类型+状态”的形式传入，
  // 顺序无关，数量必须完全一致，多放或少放都不算命中。
  bool Matches(const std::vector<std::pair<IngredientType, ProcessState>>& plate) const;

  // 检查盘面是否至少包含菜谱要求的全部内容（允许盘上有冗余食材）。
  // 装盘工位用它做“还差什么”的提示。
  bool IsSatisfiedBy(const std::vector<std::pair<IngredientType, ProcessState>>& plate) const;

  const std::string& id() const { return id_; }
  const std::string& display_name() const { return display_name_; }
  const std::vector<RecipeRequirement>& requirements() const { return requirements_; }
  int score() const { return score_; }
  float order_seconds() const { return order_seconds_; }
  bool empty() const { return requirements_.empty(); }

  // 菜谱要求的文字描述，例如“切好的番茄 + 切好的生菜”。
  std::string Describe() const;

 private:
  std::string id_;
  std::string display_name_;
  std::vector<RecipeRequirement> requirements_;
  int score_ = 0;
  float order_seconds_ = 30.0f;
};

// 菜谱表。负责按 id 查询和按盘面内容匹配。
class RecipeBook {
 public:
  void Add(Recipe recipe);
  const Recipe* FindById(const std::string& id) const;
  // 返回第一个完全匹配的菜谱，没有命中时返回 nullptr。
  const Recipe* Match(const std::vector<std::pair<IngredientType, ProcessState>>& plate) const;
  const std::vector<Recipe>& all() const { return recipes_; }
  bool empty() const { return recipes_.empty(); }

 private:
  std::vector<Recipe> recipes_;
};

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_RECIPE_H_
