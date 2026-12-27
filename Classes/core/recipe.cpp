#include "core/recipe.h"

#include <map>

namespace kitchen {
namespace {

// 盘面用“类型+状态”计数表示，匹配时按计数比较，避免依赖摆放顺序。
using PlateCount = std::map<std::pair<IngredientType, ProcessState>, int>;

PlateCount CountPlate(const std::vector<std::pair<IngredientType, ProcessState>>& plate) {
  PlateCount counts;
  for (const auto& entry : plate) {
    ++counts[entry];
  }
  return counts;
}

PlateCount CountRequirements(const std::vector<RecipeRequirement>& requirements) {
  PlateCount counts;
  for (const auto& requirement : requirements) {
    counts[std::make_pair(requirement.type, requirement.state)] += requirement.count;
  }
  return counts;
}

}  // namespace

Recipe::Recipe(std::string id, std::string display_name,
               std::vector<RecipeRequirement> requirements, int score, float order_seconds)
    : id_(std::move(id)),
      display_name_(std::move(display_name)),
      requirements_(std::move(requirements)),
      score_(score),
      order_seconds_(order_seconds) {}

bool Recipe::Matches(const std::vector<std::pair<IngredientType, ProcessState>>& plate) const {
  if (requirements_.empty()) {
    return false;
  }
  return CountPlate(plate) == CountRequirements(requirements_);
}

bool Recipe::IsSatisfiedBy(
    const std::vector<std::pair<IngredientType, ProcessState>>& plate) const {
  if (requirements_.empty()) {
    return false;
  }
  const PlateCount plate_counts = CountPlate(plate);
  for (const auto& entry : CountRequirements(requirements_)) {
    const auto found = plate_counts.find(entry.first);
    const int available = found == plate_counts.end() ? 0 : found->second;
    if (available < entry.second) {
      return false;
    }
  }
  return true;
}

std::string Recipe::Describe() const {
  std::string text;
  for (const auto& requirement : requirements_) {
    if (!text.empty()) {
      text += " + ";
    }
    text += std::string(DisplayName(requirement.state)) + DisplayName(requirement.type);
    if (requirement.count > 1) {
      text += " x" + std::to_string(requirement.count);
    }
  }
  return text;
}

void RecipeBook::Add(Recipe recipe) { recipes_.push_back(std::move(recipe)); }

const Recipe* RecipeBook::FindById(const std::string& id) const {
  for (const auto& recipe : recipes_) {
    if (recipe.id() == id) {
      return &recipe;
    }
  }
  return nullptr;
}

const Recipe* RecipeBook::Match(
    const std::vector<std::pair<IngredientType, ProcessState>>& plate) const {
  for (const auto& recipe : recipes_) {
    if (recipe.Matches(plate)) {
      return &recipe;
    }
  }
  return nullptr;
}

}  // namespace kitchen
