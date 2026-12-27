#include "LevelSelectScene.h"

#include <string>
#include <vector>

#include "GameScene.h"
#include "MenuScene.h"
#include "art.h"
#include "config_store.h"
#include "ui_helper.h"

#include <cstdio>

#include "cocos2d.h"

USING_NS_CC;

Scene* LevelSelectScene::createScene() {
  return LevelSelectScene::create();
}

bool LevelSelectScene::init() {
  if (!Scene::init()) {
    return false;
  }

  const Size visible = Director::getInstance()->getVisibleSize();
  const float cx = visible.width * 0.5f;

  // 菜单底色。
  art::AddMenuBackdrop(this);

  Node* title = uikit::MakeStickerTitle("选择关卡", 64);
  title->setPosition(Vec2(cx, visible.height - 170));
  addChild(title);

  // 直接进本页（调试用 CK_SCENE=select）时配置还没加载过，这里补一次；
  // 从菜单点进来的情况已经加载好，这一步是空操作。
  if (ConfigStore::Get().config().levels.levels.empty()) {
    std::string ignored;
    ConfigStore::Get().Load(&ignored);
  }
  const std::vector<kitchen::LevelData>& levels = ConfigStore::Get().config().levels.levels;
  if (levels.empty()) {
    Label* empty = uikit::MakeLabel("配置里没有关卡", 30, Color4B(240, 120, 108, 255));
    empty->setPosition(Vec2(cx, visible.height * 0.5f));
    addChild(empty);
  }

  // 卡片竖排：奶油色卡片 + 软影 + 细描边，右侧琥珀色"进入"胶囊。
  const float card_width = 860.0f;
  const float card_height = 124.0f;
  const float top = visible.height * 0.60f;
  const float gap = 152.0f;
  const int count = static_cast<int>(levels.size());
  // 卡片组整体按屏幕垂直居中，三关以内不会偏上。
  const float first_y =
      count > 0 ? visible.height * 0.5f + (static_cast<float>(count - 1) * gap) * 0.5f + 90.0f
                : top;
  for (int i = 0; i < count; ++i) {
    const kitchen::LevelData& level = levels[i];
    const float card_y = first_y - static_cast<float>(i) * gap;

    Node* card = Node::create();
    const Vec2 card_origin(-card_width * 0.5f, -card_height * 0.5f);
    DrawNode* bg = DrawNode::create();
    art::SoftShadow(bg, card_origin, Size(card_width, card_height), 24.0f, 0.80f,
                    Vec2(8.0f, -10.0f));
    // 厚度：先在下面垫一层深一点的板，卡片才不像一张纸。
    art::RoundRect(bg, card_origin + Vec2(0.0f, -7.0f), Size(card_width, card_height), 24.0f,
                   Color4F(0.760f, 0.680f, 0.570f, 1.0f));
    art::RoundRect(bg, card_origin, Size(card_width, card_height), 24.0f, art::Theme::kCream);
    art::RoundRectFrame(bg, card_origin, Size(card_width, card_height), 24.0f,
                        art::Theme::kCreamEdge, 2.5f);
    card->addChild(bg);

    // 左侧序号圆角块：琥珀色底 + 关卡序号。
    const float badge = 76.0f;
    DrawNode* badge_bg = DrawNode::create();
    art::RoundRect(badge_bg, Vec2(card_origin.x + 22.0f, -badge * 0.5f), Size(badge, badge),
                   20.0f, art::Theme::kAmber);
    card->addChild(badge_bg);

    char index_buffer[16];
    snprintf(index_buffer, sizeof(index_buffer), "%d", i + 1);
    Label* index = uikit::MakeDisplayLabel(index_buffer, 44, Color4B(74, 51, 33, 255));
    index->setPosition(Vec2(card_origin.x + 22.0f + badge * 0.5f, 0.0f));
    card->addChild(index);

    Label* name = uikit::MakeDisplayLabel(level.name, 36, Color4B(74, 51, 33, 255));
    name->setAnchorPoint(Vec2(0, 0.5f));
    name->setPosition(Vec2(card_origin.x + 122.0f, 22.0f));
    card->addChild(name);

    char buffer[256];
    snprintf(buffer, sizeof(buffer), "%d×%d　%.0f 秒　目标 %d 分",
             level.width, level.height, level.duration, level.target_score);
    Label* info = uikit::MakeLabel(buffer, 24, Color4B(143, 115, 86, 255));
    info->setAnchorPoint(Vec2(0, 0.5f));
    info->setPosition(Vec2(card_origin.x + 122.0f, -24.0f));
    card->addChild(info);

    // 右侧"进入"按钮：琥珀胶囊。优先用按钮贴图，缺图才画代码胶囊。
    const float btn_w = 148.0f;
    const float btn_h = 64.0f;
    const Vec2 btn_origin(card_width * 0.5f - 28.0f - btn_w, -btn_h * 0.5f);
    Node* btn_sprite = art::MakeNineSlice("button_amber", Size(btn_w, btn_h), btn_h * 0.5f, 0.48f);
    if (btn_sprite != nullptr) {
      btn_sprite->setPosition(btn_origin);
      card->addChild(btn_sprite);
    } else {
      DrawNode* btn_bg = DrawNode::create();
      art::SoftShadow(btn_bg, btn_origin, Size(btn_w, btn_h), btn_h * 0.5f, 0.45f,
                      Vec2(0.0f, -5.0f));
      art::RoundRect(btn_bg, btn_origin, Size(btn_w, btn_h), btn_h * 0.5f, art::Theme::kAmber);
      art::RoundRectFrame(btn_bg, btn_origin, Size(btn_w, btn_h), btn_h * 0.5f,
                          art::Theme::kAmberDeep, 2.5f);
      card->addChild(btn_bg);
    }

    Label* button_label = uikit::MakeDisplayLabel("进入", 30, Color4B(74, 51, 33, 255));
    button_label->setDimensions(btn_w, btn_h);
    button_label->setHorizontalAlignment(TextHAlignment::CENTER);
    button_label->setVerticalAlignment(TextVAlignment::CENTER);
    MenuItemLabel* button = MenuItemLabel::create(
        button_label, CC_CALLBACK_1(LevelSelectScene::OnLevelClicked, this, i));
    button->setPosition(Vec2(btn_origin.x + btn_w * 0.5f, btn_origin.y + btn_h * 0.5f));
    Menu* menu = Menu::create(button, nullptr);
    menu->setPosition(Vec2::ZERO);
    card->addChild(menu);

    card->setPosition(Vec2(cx, card_y));
    addChild(card);
  }

  Label* back_label = uikit::MakeDisplayLabel("返回主菜单", 30, Color4B(143, 115, 86, 255));
  back_label->setDimensions(300.0f, 70.0f);
  back_label->setHorizontalAlignment(TextHAlignment::CENTER);
  back_label->setVerticalAlignment(TextVAlignment::CENTER);
  MenuItemLabel* back = MenuItemLabel::create(
      back_label, CC_CALLBACK_1(LevelSelectScene::OnBackClicked, this));
  back->setPosition(Vec2(cx, 75));
  Menu* back_menu = Menu::create(back, nullptr);
  back_menu->setPosition(Vec2::ZERO);
  addChild(back_menu);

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


  // 键盘快捷：数字键 1-9 直接进入对应关卡，ESC 返回主菜单。
  // 加这条是为了不依赖鼠标也能选关，自动化验证和纯键盘操作都用得上。
  auto listener = EventListenerKeyboard::create();
  listener->onKeyPressed = [this, levels](EventKeyboard::KeyCode code, Event*) {
    if (code == EventKeyboard::KeyCode::KEY_ESCAPE) {
      OnBackClicked(nullptr);
      return;
    }
    const int key = static_cast<int>(code) - static_cast<int>(EventKeyboard::KeyCode::KEY_1);
    if (key >= 0 && key < static_cast<int>(levels.size())) {
      OnLevelClicked(nullptr, key);
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);

  return true;
}

void LevelSelectScene::OnLevelClicked(Ref* sender, int level_index) {
  printf("LevelSelect: clicked level %d", level_index); fflush(stdout);
  GameScene::set_pending_level(level_index);
  Director::getInstance()->replaceScene(GameScene::createScene());
}

void LevelSelectScene::OnBackClicked(Ref* sender) {
  Director::getInstance()->replaceScene(MenuScene::createScene());
}
