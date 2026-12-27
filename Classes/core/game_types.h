#ifndef COOKED_KITCHEN_CORE_GAME_TYPES_H_
#define COOKED_KITCHEN_CORE_GAME_TYPES_H_

#include <string>

namespace kitchen {

// 食材种类。kCount 只作为遍历上界使用，本身不是合法食材。
enum class IngredientType {
  kTomato = 0,
  kLettuce,
  kMeat,
  kBread,
  kCheese,
  kCount
};

// 食材加工状态。加热过度时由 kCooked 迁移到 kBurnt。
enum class ProcessState {
  kRaw = 0,
  kChopped,
  kCooked,
  kBurnt
};

// 工位种类。
enum class StationType {
  kCrate = 0,
  kCuttingBoard,
  kStove,
  kPlate,
  kServing,
  kTrash
};

// 订单状态。
enum class OrderState {
  kActive = 0,
  kServed,
  kExpired
};

// 角色朝向，同时用作移动方向。
enum class Direction {
  kUp = 0,
  kDown,
  kLeft,
  kRight
};

// 关卡运行阶段。
enum class LevelPhase {
  kPlaying = 0,
  kFinished
};

// 加工计时参数，单位为秒。
constexpr float kChopSeconds = 1.5f;
constexpr float kCookSeconds = 2.5f;
constexpr float kBurnSeconds = 3.0f;

const char* ToString(IngredientType type);
const char* ToString(ProcessState state);
// 界面显示用的中文名。ToString 返回的是配置里的英文 ID，不要混用。
const char* DisplayName(IngredientType type);
const char* DisplayName(ProcessState state);
const char* ToString(StationType type);

bool ParseIngredientType(const std::string& text, IngredientType* out);
bool ParseProcessState(const std::string& text, ProcessState* out);
bool ParseStationType(const std::string& text, StationType* out);

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_GAME_TYPES_H_
