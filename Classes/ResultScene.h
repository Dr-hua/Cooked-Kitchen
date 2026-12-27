#ifndef COOKED_KITCHEN_RESULT_SCENE_H_
#define COOKED_KITCHEN_RESULT_SCENE_H_

#include <string>

#include "cocos2d.h"

// 结算界面。数据由 GameScene 在切场景前塞进来。
class ResultScene : public cocos2d::Scene {
 public:
  static cocos2d::Scene* createScene();

  static void SetResult(bool success, int score, int target, int served,
                        int expired, int total,
                        const std::string& level_name = "第一关 · 街角小店");

  bool init() override;

  CREATE_FUNC(ResultScene);

 private:
  void OnRetryClicked(cocos2d::Ref* sender);
  void OnMenuClicked(cocos2d::Ref* sender);

  static bool success_;
  static int score_;
  static int target_;
  static int served_;
  static int expired_;
  static int total_;
  static std::string level_name_;
};

#endif  // COOKED_KITCHEN_RESULT_SCENE_H_
