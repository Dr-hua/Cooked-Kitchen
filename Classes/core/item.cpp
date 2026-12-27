#include "core/item.h"

namespace kitchen {
namespace {

// 食材种类的中文名，仅用于界面显示。
const char* IngredientTypeText(IngredientType type) {
  switch (type) {
    case IngredientType::kTomato:
      return "番茄";
    case IngredientType::kLettuce:
      return "生菜";
    case IngredientType::kMeat:
      return "肉";
    case IngredientType::kBread:
      return "面包";
    case IngredientType::kCheese:
      return "奶酪";
    default:
      return "未知";
  }
}

const char* ProcessStateText(ProcessState state) {
  switch (state) {
    case ProcessState::kRaw:
      return "生";
    case ProcessState::kChopped:
      return "切好";
    case ProcessState::kCooked:
      return "熟";
    case ProcessState::kBurnt:
      return "烧焦";
    default:
      return "未知";
  }
}

}  // namespace

Ingredient::Ingredient(IngredientType type, ProcessState state)
    : type_(type), state_(state) {}

std::string Ingredient::DisplayName() const {
  return std::string(ProcessStateText(state_)) + IngredientTypeText(type_);
}

std::unique_ptr<Item> Ingredient::Clone() const {
  return std::unique_ptr<Item>(new Ingredient(type_, state_));
}

bool Ingredient::CanBeChopped() const {
  return state_ == ProcessState::kRaw;
}

bool Ingredient::CanBeCooked() const {
  return state_ == ProcessState::kRaw || state_ == ProcessState::kChopped;
}

Dish::Dish(std::string recipe_id, std::string display_name,
           std::vector<std::unique_ptr<Item>> contents)
    : recipe_id_(std::move(recipe_id)),
      display_name_(std::move(display_name)),
      contents_(std::move(contents)) {}

std::string Dish::DisplayName() const { return display_name_; }

std::unique_ptr<Item> Dish::Clone() const {
  std::vector<std::unique_ptr<Item>> copy;
  copy.reserve(contents_.size());
  for (const auto& item : contents_) {
    copy.push_back(item->Clone());
  }
  return std::unique_ptr<Item>(new Dish(recipe_id_, display_name_, std::move(copy)));
}

}  // namespace kitchen
