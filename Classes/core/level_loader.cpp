#include "core/level_loader.h"

#include <algorithm>
#include <exception>
#include <set>
#include <utility>

#include "json/document.h"

namespace kitchen {
namespace {

// 读取 JSON 对象里的字符串字段，缺字段时保留默认值并记录缺失。
bool ReadString(const rapidjson::Value& object, const char* key, std::string* out,
                std::string* error) {
  auto found = object.FindMember(key);
  if (found == object.MemberEnd() || !found->value.IsString()) {
    *error = std::string("缺少字符串字段 ") + key;
    return false;
  }
  *out = found->value.GetString();
  return true;
}

bool ReadInt(const rapidjson::Value& object, const char* key, int* out, std::string* error) {
  auto found = object.FindMember(key);
  if (found == object.MemberEnd() || !found->value.IsInt()) {
    *error = std::string("缺少整数字段 ") + key;
    return false;
  }
  *out = found->value.GetInt();
  return true;
}

bool ReadFloat(const rapidjson::Value& object, const char* key, float* out, std::string* error) {
  auto found = object.FindMember(key);
  if (found == object.MemberEnd() || !found->value.IsNumber()) {
    *error = std::string("缺少数值字段 ") + key;
    return false;
  }
  *out = found->value.GetFloat();
  return true;
}

bool ParseRecipe(const rapidjson::Value& node, Recipe* recipe, std::string* error) {
  if (!node.IsObject()) {
    *error = "recipes 元素不是对象";
    return false;
  }
  std::string id;
  std::string name;
  if (!ReadString(node, "id", &id, error) || !ReadString(node, "name", &name, error)) {
    return false;
  }
  int score = 0;
  float order_seconds = 30.0f;
  if (!ReadInt(node, "score", &score, error)) {
    return false;
  }
  // 订单时长可选，缺省时按 30 秒处理。
  auto seconds = node.FindMember("order_seconds");
  if (seconds != node.MemberEnd() && seconds->value.IsNumber()) {
    order_seconds = seconds->value.GetFloat();
  }
  if (id.empty() || name.empty() || score <= 0 || order_seconds <= 0.0f) {
    *error = "菜谱 id/name 不能为空，score 与 order_seconds 必须为正";
    return false;
  }

  auto requirements = node.FindMember("requirements");
  if (requirements == node.MemberEnd() || !requirements->value.IsArray()) {
    *error = "菜谱 " + id + " 缺少 requirements 数组";
    return false;
  }

  std::vector<RecipeRequirement> parsed;
  for (const auto& entry : requirements->value.GetArray()) {
    if (!entry.IsObject()) {
      *error = "菜谱 " + id + " 的 requirements 元素不是对象";
      return false;
    }
    std::string ingredient_text;
    std::string state_text;
    if (!ReadString(entry, "ingredient", &ingredient_text, error) ||
        !ReadString(entry, "state", &state_text, error)) {
      return false;
    }
    RecipeRequirement requirement;
    if (!ParseIngredientType(ingredient_text, &requirement.type)) {
      *error = "未知食材 " + ingredient_text;
      return false;
    }
    if (!ParseProcessState(state_text, &requirement.state)) {
      *error = "未知状态 " + state_text;
      return false;
    }
    auto count = entry.FindMember("count");
    requirement.count = (count != entry.MemberEnd() && count->value.IsInt())
                            ? count->value.GetInt()
                            : 1;
    if (requirement.count <= 0) {
      *error = "菜谱 " + id + " 的 requirements.count 必须为正";
      return false;
    }
    parsed.push_back(requirement);
  }
  if (parsed.empty()) {
    *error = "菜谱 " + id + " 的 requirements 不能为空";
    return false;
  }
  *recipe = Recipe(id, name, parsed, score, order_seconds);
  return true;
}

bool ParseStation(const rapidjson::Value& node, StationSpec* spec, std::string* error) {
  if (!node.IsObject()) {
    *error = "stations 元素不是对象";
    return false;
  }
  std::string type_text;
  if (!ReadString(node, "type", &type_text, error)) {
    return false;
  }
  if (!ParseStationType(type_text, &spec->type)) {
    *error = "未知工位类型 " + type_text;
    return false;
  }
  if (!ReadInt(node, "x", &spec->x, error) || !ReadInt(node, "y", &spec->y, error)) {
    return false;
  }
  auto ingredient = node.FindMember("ingredient");
  if (ingredient != node.MemberEnd() && ingredient->value.IsString()) {
    if (!ParseIngredientType(ingredient->value.GetString(), &spec->ingredient)) {
      *error = std::string("未知食材 ") + ingredient->value.GetString();
      return false;
    }
  }
  return true;
}

bool ParseLevel(const rapidjson::Value& node, LevelData* level, std::string* error) {
  if (!node.IsObject()) {
    *error = "levels 元素不是对象";
    return false;
  }
  if (!ReadString(node, "id", &level->id, error) || !ReadString(node, "name", &level->name, error)) {
    return false;
  }
  if (!ReadInt(node, "width", &level->width, error) ||
      !ReadInt(node, "height", &level->height, error) ||
      !ReadInt(node, "start_x", &level->start_x, error) ||
      !ReadInt(node, "start_y", &level->start_y, error) ||
      !ReadInt(node, "target_score", &level->target_score, error)) {
    return false;
  }
  if (!ReadFloat(node, "duration", &level->duration, error)) {
    return false;
  }
  if (level->id.empty() || level->name.empty() || level->width <= 0 || level->height <= 0 ||
      level->target_score <= 0 || level->duration <= 0.0f) {
    *error = "关卡尺寸、目标分数和时长必须为正，id/name 不能为空";
    return false;
  }

  auto tiles = node.FindMember("tiles");
  if (tiles == node.MemberEnd() || !tiles->value.IsArray()) {
    *error = "关卡 " + level->id + " 缺少 tiles 数组";
    return false;
  }
  for (const auto& row : tiles->value.GetArray()) {
    if (!row.IsString()) {
      *error = "关卡 " + level->id + " 的地形行不是字符串";
      return false;
    }
    level->tiles.emplace_back(row.GetString());
  }
  if (static_cast<int>(level->tiles.size()) != level->height) {
    *error = "关卡 " + level->id + " 地形行数与 height 不一致";
    return false;
  }
  for (const auto& row : level->tiles) {
    if (static_cast<int>(row.size()) != level->width) {
      *error = "关卡 " + level->id + " 地形列数与 width 不一致";
      return false;
    }
  }
  if (level->IsWall(level->start_x, level->start_y)) {
    *error = "关卡 " + level->id + " 的起点越界或在墙体里";
    return false;
  }

  auto stations = node.FindMember("stations");
  if (stations == node.MemberEnd() || !stations->value.IsArray()) {
    *error = "关卡 " + level->id + " 缺少 stations 数组";
    return false;
  }
  std::set<std::pair<int, int>> occupied;
  for (const auto& entry : stations->value.GetArray()) {
    StationSpec spec;
    if (!ParseStation(entry, &spec, error)) {
      return false;
    }
    if (level->IsWall(spec.x, spec.y)) {
      *error = "关卡 " + level->id + " 的工位越界或落在墙体里";
      return false;
    }
    if (!occupied.insert(std::make_pair(spec.x, spec.y)).second) {
      *error = "关卡 " + level->id + " 有重叠工位";
      return false;
    }
    level->stations.push_back(spec);
  }
  if (occupied.count(std::make_pair(level->start_x, level->start_y)) != 0) {
    *error = "关卡 " + level->id + " 的起点被工位占用";
    return false;
  }

  auto orders = node.FindMember("orders");
  if (orders != node.MemberEnd() && !orders->value.IsArray()) {
    *error = "关卡 " + level->id + " 的 orders 不是数组";
    return false;
  }
  if (orders != node.MemberEnd()) {
    for (const auto& entry : orders->value.GetArray()) {
      if (!entry.IsObject()) {
        *error = "关卡 " + level->id + " 的 orders 元素不是对象";
        return false;
      }
      OrderSpec spec;
      if (!ReadString(entry, "recipe", &spec.recipe_id, error)) {
        return false;
      }
      auto delay = entry.FindMember("delay");
      if (delay != entry.MemberEnd() && !delay->value.IsNumber()) {
        *error = "关卡 " + level->id + " 的订单 delay 不是数值";
        return false;
      }
      spec.delay = (delay != entry.MemberEnd()) ? delay->value.GetFloat() : 0.0f;
      if (spec.delay < 0.0f) {
        *error = "关卡 " + level->id + " 的订单 delay 不能为负";
        return false;
      }
      level->orders.push_back(spec);
    }
  }
  // 订单投放模式：continuous 存在则走随机池，忽略上面 orders 列表里的 delay。
  auto continuous = node.FindMember("orders_continuous");
  if (continuous != node.MemberEnd() && continuous->value.IsBool()) {
    level->orders_continuous = continuous->value.GetBool();
  }
  auto interval = node.FindMember("orders_interval");
  if (interval != node.MemberEnd() && interval->value.IsNumber()) {
    level->orders_interval = std::max(1.0f, interval->value.GetFloat());
  }
  auto concurrency = node.FindMember("orders_concurrency");
  if (concurrency != node.MemberEnd() && concurrency->value.IsInt()) {
    level->orders_concurrency = std::max(1, concurrency->value.GetInt());
  }
  auto pool = node.FindMember("order_pool");
  if (pool != node.MemberEnd() && !pool->value.IsArray()) {
    *error = "关卡 " + level->id + " 的 order_pool 不是数组";
    return false;
  }
  if (pool != node.MemberEnd()) {
    for (const auto& entry : pool->value.GetArray()) {
      if (!entry.IsString()) {
        *error = "关卡 " + level->id + " 的 order_pool 元素不是字符串";
        return false;
      }
      level->order_pool.push_back(entry.GetString());
    }
  }
  return true;
}

}  // namespace

bool LoadGameConfig(const std::string& json_text, GameConfig* config, std::string* error) {
  rapidjson::Document document;
  document.Parse(json_text.c_str());
  if (document.HasParseError()) {
    *error = "JSON 解析失败，偏移 " + std::to_string(document.GetErrorOffset());
    return false;
  }
  if (!document.IsObject()) {
    *error = "配置根节点不是对象";
    return false;
  }

  GameConfig parsed;
  auto recipes = document.FindMember("recipes");
  if (recipes == document.MemberEnd() || !recipes->value.IsArray()) {
    *error = "缺少 recipes 数组";
    return false;
  }
  for (const auto& entry : recipes->value.GetArray()) {
    Recipe recipe;
    if (!ParseRecipe(entry, &recipe, error)) {
      return false;
    }
    if (parsed.recipes.FindById(recipe.id()) != nullptr) {
      *error = "菜谱 id 重复：" + recipe.id();
      return false;
    }
    parsed.recipes.Add(std::move(recipe));
  }

  if (parsed.recipes.empty()) {
    *error = "配置里没有任何菜谱";
    return false;
  }
  auto levels = document.FindMember("levels");
  if (levels == document.MemberEnd() || !levels->value.IsArray()) {
    *error = "缺少 levels 数组";
    return false;
  }
  for (const auto& entry : levels->value.GetArray()) {
    LevelData level;
    if (!ParseLevel(entry, &level, error)) {
      return false;
    }
    for (const auto& recipe_id : level.order_pool) {
      if (parsed.recipes.FindById(recipe_id) == nullptr) {
        *error = "关卡 " + level.id + " 的 order_pool 引用了不存在的菜谱 " + recipe_id;
        return false;
      }
    }
    for (const auto& order : level.orders) {
      if (parsed.recipes.FindById(order.recipe_id) == nullptr) {
        *error = "关卡 " + level.id + " 的订单引用了不存在的菜谱 " + order.recipe_id;
        return false;
      }
    }
    parsed.levels.levels.push_back(std::move(level));
  }

  if (parsed.levels.levels.empty()) {
    *error = "配置里没有任何关卡";
    return false;
  }
  *config = std::move(parsed);
  return true;
}

}  // namespace kitchen
