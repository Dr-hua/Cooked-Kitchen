#ifndef COOKED_KITCHEN_CONFIG_STORE_H_
#define COOKED_KITCHEN_CONFIG_STORE_H_

#include <string>

#include "core/level_loader.h"

// 配置单例。第一次访问时读取 Resources/res/kitchen.json，
// 之后各场景共享同一份只读数据，避免重复解析。
class ConfigStore {
 public:
  static ConfigStore& Get();

  // 加载配置。失败时 error 里带原因，界面上直接显示出来。
  bool Load(std::string* error);

  const kitchen::GameConfig& config() const { return config_; }
  bool loaded() const { return loaded_; }

 private:
  ConfigStore() = default;
  ConfigStore(const ConfigStore&) = delete;
  ConfigStore& operator=(const ConfigStore&) = delete;

  kitchen::GameConfig config_;
  bool loaded_ = false;
};

#endif  // COOKED_KITCHEN_CONFIG_STORE_H_
