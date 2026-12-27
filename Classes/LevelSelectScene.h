#ifndef COOKED_KITCHEN_LEVEL_SELECT_SCENE_H_
#define COOKED_KITCHEN_LEVEL_SELECT_SCENE_H_

#include "cocos2d.h"

// 关卡选择。关卡数据全部来自配置，界面按数量动态排布。
class LevelSelectScene : public cocos2d::Scene {
 public:
  static cocos2d::Scene* createScene();

  bool init() override;

  CREATE_FUNC(LevelSelectScene);

 private:
  void OnLevelClicked(cocos2d::Ref* sender, int level_index);
  void OnBackClicked(cocos2d::Ref* sender);
};

#endif  // COOKED_KITCHEN_LEVEL_SELECT_SCENE_H_
