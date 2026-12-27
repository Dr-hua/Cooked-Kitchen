#ifndef COOKED_KITCHEN_CORE_LEVEL_LOADER_H_
#define COOKED_KITCHEN_CORE_LEVEL_LOADER_H_

#include <string>

#include "core/level_data.h"
#include "core/recipe.h"

namespace kitchen {

// 配置解析结果。菜谱与关卡都从同一份 JSON 里读出来，
// 两者在游戏开始前一次性加载，运行期只读。
struct GameConfig {
  RecipeBook recipes;
  LevelList levels;
};

// 从 JSON 文本解析配置。不直接读文件，方便在单元测试里喂字符串。
// 解析失败时返回 false，error 里带出错位置说明。
bool LoadGameConfig(const std::string& json_text, GameConfig* config, std::string* error);

}  // namespace kitchen

#endif  // COOKED_KITCHEN_CORE_LEVEL_LOADER_H_
