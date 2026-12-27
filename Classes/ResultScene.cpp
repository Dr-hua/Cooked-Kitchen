#include "ResultScene.h"
#include <cstdlib>
#include <cstdio>

#include <cmath>
#include <string>

#include "GameScene.h"
#include "LevelSelectScene.h"
#include "MenuScene.h"
#include "art.h"
#include "ui_helper.h"

USING_NS_CC;

bool ResultScene::success_ = false;
int ResultScene::score_ = 0;
int ResultScene::target_ = 0;
int ResultScene::served_ = 0;
int ResultScene::expired_ = 0;
int ResultScene::total_ = 0;
std::string ResultScene::level_name_ = "第一关 · 街角小店";

namespace {

const Color4B kInk(74, 51, 33, 255);
const Color4B kInkSoft(143, 115, 86, 255);
const Color4B kFail(196, 78, 66, 255);
const Color4B kWin(66, 150, 84, 255);
const Color4B kStar(240, 176, 46, 255);
const Color4B kStarEmpty(222, 204, 178, 255);

// 五角星。顶点用查表，避免依赖 M_PI 系列常量在不同标准库下的可见性。
void DrawStar(DrawNode* node, const Vec2& center, float r, const Color4B& color) {
  // 五角星是凹多边形，drawPolygon 走三角扇，凹进去的地方会被填平，
  // 画出来就是个五边形。这里从中心连到相邻两点，逐片画十个三角形。
  static const float kX[10] = {0.0f,   -0.259f, -0.951f, -0.418f, -0.588f,
                               0.0f,   0.588f,  0.418f,  0.951f,  0.259f};
  static const float kY[10] = {1.0f,   0.356f,  0.309f,  -0.136f, -0.809f,
                               -0.44f, -0.809f, -0.136f, 0.309f,  0.356f};
  const Color4F fill(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f,
                     color.a / 255.0f);
  Vec2 points[10];
  for (int i = 0; i < 10; ++i) {
    points[i] = Vec2(center.x + kX[i] * r, center.y + kY[i] * r);
  }
  for (int i = 0; i < 10; ++i) {
    Vec2 slice[3] = {center, points[i], points[(i + 1) % 10]};
    node->drawSolidPoly(slice, 3, fill);
  }
}

}  // namespace

Scene* ResultScene::createScene() {
  return ResultScene::create();
}

void ResultScene::SetResult(bool success, int score, int target, int served,
                            int expired, int total, const std::string& level_name) {
  success_ = success;
  score_ = score;
  target_ = target;
  served_ = served;
  expired_ = expired;
  total_ = total;
  level_name_ = level_name;
}

bool ResultScene::init() {
  if (!Scene::init()) {
    return false;
  }

  const Size visible = Director::getInstance()->getVisibleSize();
  const float cx = visible.width * 0.5f;

  // 菜单底色。
  art::AddMenuBackdrop(this);

  // 内容收进一张奶油色大卡里，和菜单、订单面板同一套语言。
  const Vec2 card_origin(cx - 560.0f, 120.0f);
  const Size card_size(1120.0f, 860.0f);
  DrawNode* card = DrawNode::create();
  art::SoftShadow(card, card_origin, card_size, 36.0f, 0.90f, Vec2(10.0f, -14.0f));
  // 厚度：先在下面垫一层深一点的板。
  art::RoundRect(card, card_origin + Vec2(0.0f, -9.0f), card_size, 36.0f,
                 Color4F(0.760f, 0.680f, 0.570f, 1.0f));
  art::RoundRect(card, card_origin, card_size, 36.0f, art::Theme::kCream);
  art::RoundRectFrame(card, card_origin, card_size, 36.0f, art::Theme::kCreamEdge, 3.0f);
  addChild(card);

  Label* title = uikit::MakeDisplayLabel(success_ ? "达标通关" : "没达标", 84, kInk);
  title->setPosition(Vec2(cx, 905.0f));
  addChild(title);

  Label* subtitle = uikit::MakeDisplayLabel(level_name_, 36, kInkSoft);
  subtitle->setPosition(Vec2(cx, 818.0f));
  addChild(subtitle);

  // 评级三星。按目标分数占比给星。
  const float ratio = (target_ > 0) ? static_cast<float>(score_) / target_ : 0.0f;
  int stars = 0;
  if (ratio >= 0.5f) ++stars;
  if (ratio >= 0.8f) ++stars;
  if (ratio >= 1.0f) ++stars;

  DrawNode* star_node = DrawNode::create();
  for (int i = 0; i < 3; ++i) {
    const float sx = cx + (static_cast<float>(i) - 1.0f) * 144.0f;
    DrawStar(star_node, Vec2(sx, 745.0f), 45.0f, (i < stars) ? kStar : kStarEmpty);
  }
  addChild(star_node);

  // 分数：数字与单位共用一条底边，不再让单位吊在右下角翘出去。
  Label* score = uikit::MakeLabelBold(std::to_string(score_), 132,
                                      success_ ? kWin : kFail);
  score->setAnchorPoint(Vec2(1.0f, 0.0f));
  score->setPosition(Vec2(cx + 27.0f, 528.0f));
  addChild(score);

  Label* unit = uikit::MakeLabelBold("/ " + std::to_string(target_), 46, kInkSoft);
  unit->setAnchorPoint(Vec2(0.0f, 0.0f));
  unit->setPosition(Vec2(cx + 39.0f, 546.0f));
  addChild(unit);

  DrawNode* rule = DrawNode::create();
  art::RoundRect(rule, Vec2(cx - 470.0f, 499.0f), Size(940.0f, 3.0f), 1.5f,
                 Color4F(art::Theme::kCreamEdge.r, art::Theme::kCreamEdge.g,
                         art::Theme::kCreamEdge.b, 0.90f));
  addChild(rule);

  // 三张统计小卡，比裸数字加分隔线更像成品。
  const float stat_x[3] = {cx - 315.0f, cx, cx + 315.0f};
  const char* captions[3] = {"完成订单", "超时订单", "订单总数"};
  const int values[3] = {served_, expired_, total_};

  DrawNode* tiles = DrawNode::create();
  for (int i = 0; i < 3; ++i) {
    const Vec2 tile_origin(stat_x[i] - 142.5f, 324.0f);
    art::RoundRect(tiles, tile_origin, Size(285.0f, 144.0f), 30.0f, art::Theme::kCreamCard);
    art::RoundRectFrame(tiles, tile_origin, Size(285.0f, 144.0f), 30.0f,
                        art::Theme::kCreamEdge, 2.5f);
  }
  addChild(tiles);

  for (int i = 0; i < 3; ++i) {
    Label* value = uikit::MakeLabelBold(std::to_string(values[i]), 78, kInk);
    value->setPosition(Vec2(stat_x[i], 420.0f));
    addChild(value);

    Label* caption = uikit::MakeDisplayLabel(captions[i], 33, kInkSoft);
    caption->setPosition(Vec2(stat_x[i], 352.0f));
    addChild(caption);
  }

  // 两个等宽等高的按钮，主按钮琥珀色，次按钮奶油白描边，都带一层软影。
  // 优先用贴图（和主菜单、选关界面同一套），缺图才画代码胶囊。
  auto make_button = [&](const std::string& text, float center_x, const char* sprite_name,
                         const Color4F& fill, const Color4F& edge,
                         const Color4F& shadow_color, const Color4B& text_color,
                         const ccMenuCallback& callback) -> MenuItemLabel* {
    const float width = 450.0f;
    const float height = 126.0f;
    const float y = 170.0f;

    Node* sprite = art::MakeNineSlice(sprite_name, Size(width, height), height * 0.5f, 0.48f);
    if (sprite != nullptr) {
      sprite->setPosition(Vec2(center_x - width * 0.5f, y));
      addChild(sprite);
    } else {
      DrawNode* drop = DrawNode::create();
      art::RoundRect(drop, Vec2(center_x - width * 0.5f, y - 9.0f),
                     Size(width, height), height * 0.5f, shadow_color);
      addChild(drop);

      DrawNode* body = DrawNode::create();
      art::RoundRect(body, Vec2(center_x - width * 0.5f, y), Size(width, height),
                     height * 0.5f, fill);
      art::RoundRectFrame(body, Vec2(center_x - width * 0.5f, y), Size(width, height),
                          height * 0.5f, edge, 3.0f);
      addChild(body);
    }

    Label* label = uikit::MakeDisplayLabel(text, 52, text_color);
    label->setDimensions(width, height);
    label->setHorizontalAlignment(TextHAlignment::CENTER);
    label->setVerticalAlignment(TextVAlignment::CENTER);
    MenuItemLabel* item = MenuItemLabel::create(label, callback);
    item->setPosition(Vec2(center_x, y + height * 0.5f));
    return item;
  };

  MenuItemLabel* retry = make_button(
      "再来一次", cx - 252.0f, "button_amber", art::Theme::kAmber, art::Theme::kAmberDeep,
      Color4F(art::Theme::kAmberDeep.r, art::Theme::kAmberDeep.g,
              art::Theme::kAmberDeep.b, 0.45f),
      kInk, CC_CALLBACK_1(ResultScene::OnRetryClicked, this));
  MenuItemLabel* select = make_button(
      "选关卡", cx + 252.0f, "button_cream", art::Theme::kCreamCard, art::Theme::kCreamEdge,
      Color4F(0.30f, 0.20f, 0.12f, 0.22f), kInk,
      CC_CALLBACK_1(ResultScene::OnMenuClicked, this));

  Menu* menu = Menu::create(retry, select, nullptr);
  menu->setPosition(Vec2::ZERO);
  addChild(menu);

  // 自动化截图：只在本进程被要求出图时执行一次，截完直接退出。
  if (const char* shot = std::getenv("CK_SHOT")) {
    std::string out(shot);
    scheduleOnce(
        [out](float) {
          utils::captureScreen(
              [](bool ok, const std::string& f) {
                FILE* fp = fopen("ck_shot_result.txt", "w");
                if (fp != nullptr) {
                  fprintf(fp, "ok=%d\nactual=%s\n", ok ? 1 : 0, f.c_str());
                  fclose(fp);
                }
                Director::getInstance()->end();
              },
              out);
        },
        2.0f, "rshot");
  }
  return true;
}


void ResultScene::OnRetryClicked(Ref* sender) {
  Director::getInstance()->replaceScene(GameScene::createScene());
}

void ResultScene::OnMenuClicked(Ref* sender) {
  Director::getInstance()->replaceScene(LevelSelectScene::createScene());
}
