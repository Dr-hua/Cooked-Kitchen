#include "config_store.h"

#include "cocos2d.h"

USING_NS_CC;

ConfigStore& ConfigStore::Get() {
  static ConfigStore instance;
  return instance;
}

bool ConfigStore::Load(std::string* error) {
  if (loaded_) {
    return true;
  }
  const std::string path = FileUtils::getInstance()->fullPathForFilename("res/kitchen.json");
  const std::string text = FileUtils::getInstance()->getStringFromFile(path);
  if (text.empty()) {
    *error = "读不到配置 res/kitchen.json";
    return false;
  }
  std::string parse_error;
  if (!kitchen::LoadGameConfig(text, &config_, &parse_error)) {
    *error = parse_error;
    return false;
  }
  loaded_ = true;
  return true;
}
