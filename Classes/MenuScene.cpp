#include "MenuScene.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#include "art.h"

#include "LevelSelectScene.h"
#include "config_store.h"
#include "ui_helper.h"

USING_NS_CC;

Scene* MenuScene::createScene() {
  return MenuScene::create();
}

bool MenuScene::init() {
  if (!Scene::init()) {
    return false;
  }

  const Size visible = Director::getInstance()->getVisibleSize();
  const Vec2 origin = Director::getInstance()->getVisibleOrigin();
  const float cx = origin.x + visible.width * 0.5f;
  const float cy = origin.y + visible.height * 0.5f;

  // 菜单底色。
  art::AddMenuBackdrop(this);

  // 主卡片：奶油色面板，和游戏里的订单面板同一套语言。
  const Vec2 card_origin(cx - 480.0f, cy - 330.0f);
  const Size card_size(960.0f, 660.0f);
  DrawNode* card = DrawNode::create();
  art::SoftShadow(card, card_origin, card_size, 36.0f, 0.90f, Vec2(10.0f, -14.0f));
  // 厚度：先在下面垫一层深一点的板。
  art::RoundRect(card, card_origin + Vec2(0.0f, -9.0f), card_size, 36.0f,
                 Color4F(0.760f, 0.680f, 0.570f, 1.0f));
  art::RoundRect(card, card_origin, card_size, 36.0f, art::Theme::kCream);
  art::RoundRectFrame(card, card_origin, card_size, 36.0f, art::Theme::kCreamEdge, 3.0f);
  addChild(card);

  Node* title = uikit::MakeStickerTitle("限时餐厅", 96, Color4B(255, 200, 80, 255),
                                       Color4B(74, 51, 33, 255));
  title->setPosition(Vec2(cx, cy + 196.0f));
  addChild(title);

  Label* subtitle = uikit::MakeDisplayLabel("在倒计时结束前，把订单做出来", 30,
                                          Color4B(143, 115, 86, 255));
  subtitle->setPosition(Vec2(cx, cy + 112.0f));
  addChild(subtitle);

  // 一排工位图标，交代厨房里有什么。
  DrawNode* icons = DrawNode::create();
  const kitchen::StationType kinds[5] = {
      kitchen::StationType::kCrate, kitchen::StationType::kCuttingBoard,
      kitchen::StationType::kStove, kitchen::StationType::kPlate,
      kitchen::StationType::kServing};
  for (int i = 0; i < 5; ++i) {
    art::StationIcon(icons, kinds[i], Vec2(cx + (static_cast<float>(i) - 2.0f) * 120.0f,
                                           cy + 8.0f),
                     78.0f);
  }
  addChild(icons);

  // 先加载配置，失败时把原因直接摆出来，避免点进去黑屏。
  std::string error;
  if (!ConfigStore::Get().Load(&error)) {
    ShowConfigError(error);
    return true;
  }

  // 琥珀色胶囊按钮，带一层软影。优先用按钮贴图，缺图才画代码胶囊。
  const float btn_w = 420.0f;
  const float btn_h = 104.0f;
  const float btn_cy = cy - 150.0f;
  Node* btn_sprite = art::MakeNineSlice("button_amber", Size(btn_w, btn_h), btn_h * 0.5f, 0.48f);
  if (btn_sprite != nullptr) {
    btn_sprite->setPosition(Vec2(cx - btn_w * 0.5f, btn_cy - btn_h * 0.5f));
    addChild(btn_sprite);
  } else {
    DrawNode* btn_bg = DrawNode::create();
    art::SoftShadow(btn_bg, Vec2(cx - btn_w * 0.5f, btn_cy - btn_h * 0.5f),
                    Size(btn_w, btn_h), btn_h * 0.5f, 0.55f, Vec2(0.0f, -8.0f));
    art::RoundRect(btn_bg, Vec2(cx - btn_w * 0.5f, btn_cy - btn_h * 0.5f),
                   Size(btn_w, btn_h), btn_h * 0.5f, art::Theme::kAmber);
    art::RoundRectFrame(btn_bg, Vec2(cx - btn_w * 0.5f, btn_cy - btn_h * 0.5f),
                        Size(btn_w, btn_h), btn_h * 0.5f, art::Theme::kAmberDeep, 3.0f);
    addChild(btn_bg);
  }

  Label* start_label = uikit::MakeDisplayLabel("开始游戏", 46, Color4B(74, 51, 33, 255));
  // 点击热区必须覆盖整个按钮，不只是文字那几笔。
  start_label->setDimensions(btn_w, btn_h);
  start_label->setHorizontalAlignment(TextHAlignment::CENTER);
  start_label->setVerticalAlignment(TextVAlignment::CENTER);
  MenuItemLabel* start =
      MenuItemLabel::create(start_label, CC_CALLBACK_1(MenuScene::OnStartClicked, this));
  start->setPosition(Vec2(cx, btn_cy));
  Menu* menu = Menu::create(start, nullptr);
  menu->setPosition(Vec2::ZERO);
  addChild(menu);

  Label* hint = uikit::MakeDisplayLabel("WASD / 方向键移动　空格交互　ESC 暂停", 24,
                                      Color4B(143, 115, 86, 255));
  hint->setPosition(Vec2(cx, origin.y + 66.0f));
  addChild(hint);

  // 自动化截图：CK_SHOT=<绝对路径> 时延时一秒抓图并退出，供排版校对用。
  if (const char* shot = std::getenv("CK_SHOT")) {
    const std::string out(shot);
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
        1.0f, "shot");
  }


  return true;
}

void MenuScene::OnStartClicked(Ref* sender) {
  Director::getInstance()->replaceScene(LevelSelectScene::createScene());
}

void MenuScene::ShowConfigError(const std::string& error) {
  const Size visible = Director::getInstance()->getVisibleSize();

  Label* title = uikit::MakeLabelBold("配置加载失败", 42, Color4B(240, 120, 108, 255));
  title->setPosition(Vec2(visible.width * 0.5f, visible.height * 0.45f));
  addChild(title);

  Label* detail = uikit::MakeLabel(error, 27, Color4B(74, 51, 33, 255));
  detail->setPosition(Vec2(visible.width * 0.5f, visible.height * 0.38f));
  addChild(detail);

  Label* tip = uikit::MakeLabel("请检查 Resources/res/kitchen.json", 24,
                             Color4B(143, 115, 86, 255));
  tip->setPosition(Vec2(visible.width * 0.5f, visible.height * 0.30f));
  addChild(tip);
}
