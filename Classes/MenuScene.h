#ifndef COOKED_KITCHEN_MENU_SCENE_H_
#define COOKED_KITCHEN_MENU_SCENE_H_

#include "cocos2d.h"

// 主菜单。进入后先加载配置，失败时把原因显示在界面上。
class MenuScene : public cocos2d::Scene {
 public:
  static cocos2d::Scene* createScene();

  bool init() override;

  CREATE_FUNC(MenuScene);

 private:
  void OnStartClicked(cocos2d::Ref* sender);
  void ShowConfigError(const std::string& error);
};

#endif  // COOKED_KITCHEN_MENU_SCENE_H_
