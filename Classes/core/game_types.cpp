#include "core/game_types.h"

namespace kitchen {
namespace {

struct IngredientName {
  IngredientType type;
  const char* text;
};

const IngredientName kIngredientNames[] = {
    {IngredientType::kTomato, "tomato"},
    {IngredientType::kLettuce, "lettuce"},
    {IngredientType::kMeat, "meat"},
    {IngredientType::kBread, "bread"},
    {IngredientType::kCheese, "cheese"},
};

struct ProcessName {
  ProcessState state;
  const char* text;
};

const ProcessName kProcessNames[] = {
    {ProcessState::kRaw, "raw"},
    {ProcessState::kChopped, "chopped"},
    {ProcessState::kCooked, "cooked"},
    {ProcessState::kBurnt, "burnt"},
};

struct StationName {
  StationType type;
  const char* text;
};

const StationName kStationNames[] = {
    {StationType::kCrate, "crate"},
    {StationType::kCuttingBoard, "cutting_board"},
    {StationType::kStove, "stove"},
    {StationType::kPlate, "plate"},
    {StationType::kServing, "serving"},
    {StationType::kTrash, "trash"},
};

}  // namespace

const char* ToString(IngredientType type) {
  for (const auto& entry : kIngredientNames) {
    if (entry.type == type) {
      return entry.text;
    }
  }
  return "unknown";
}

const char* ToString(ProcessState state) {
  for (const auto& entry : kProcessNames) {
    if (entry.state == state) {
      return entry.text;
    }
  }
  return "unknown";
}

const char* ToString(StationType type) {
  for (const auto& entry : kStationNames) {
    if (entry.type == type) {
      return entry.text;
    }
  }
  return "unknown";
}

const char* DisplayName(IngredientType type) {
  switch (type) {
    case IngredientType::kTomato: return "番茄";
    case IngredientType::kLettuce: return "生菜";
    case IngredientType::kMeat: return "肉";
    case IngredientType::kBread: return "面包";
    case IngredientType::kCheese: return "奶酪";
  }
  return "?";
}

const char* DisplayName(ProcessState state) {
  switch (state) {
    case ProcessState::kRaw: return "生的";
    case ProcessState::kChopped: return "切好的";
    case ProcessState::kCooked: return "煎熟的";
    case ProcessState::kBurnt: return "糊的";
  }
  return "?";
}

bool ParseIngredientType(const std::string& text, IngredientType* out) {
  for (const auto& entry : kIngredientNames) {
    if (text == entry.text) {
      *out = entry.type;
      return true;
    }
  }
  return false;
}

bool ParseProcessState(const std::string& text, ProcessState* out) {
  for (const auto& entry : kProcessNames) {
    if (text == entry.text) {
      *out = entry.state;
      return true;
    }
  }
  return false;
}

bool ParseStationType(const std::string& text, StationType* out) {
  for (const auto& entry : kStationNames) {
    if (text == entry.text) {
      *out = entry.type;
      return true;
    }
  }
  return false;
}

}  // namespace kitchen
