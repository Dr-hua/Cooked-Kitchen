#include "GameScene.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "ResultScene.h"
#include "SimpleAudioEngine.h"
#include "art.h"
#include "config_store.h"
#include "focus_gate.h"
#include "core/station.h"
#include "ui_helper.h"

#if (CC_TARGET_PLATFORM == CC_TARGET_PLATFORM_WIN32)
#include <windows.h>
#endif

USING_NS_CC;

namespace {

// 画面分区。顶部留给状态栏，左下角浮层放订单，中间是厨房。
constexpr float kHudHeight = 114.0f;
constexpr float kMarginLeft = 24.0f;
constexpr float kMarginBottom = 36.0f;
constexpr float kOrderPanelWidth = 336.0f;
constexpr float kOrderPanelGap = 30.0f;
// 右侧给右下角的设置齿轮留出的空档，避免齿轮压在最右一列工位上。
constexpr float kMarginRight = 96.0f;

// 台面与角色的相对厚度，都按格子边长缩放。
constexpr float kCounterHeight = 0.72f;
constexpr float kWallHeight = 0.92f;
constexpr float kCharacterSize = 1.50f;
// 纵向压缩比：一格占的纵向长度相对横向边长的比例。
constexpr float kTiltY = 0.78f;

// 主题色的 Color4B 版本。Label 只吃 Color4B，色值统一从 art::Theme 取。
Color4B Ink() { return Color4B(74, 51, 33, 255); }
Color4B InkSoft() { return Color4B(143, 115, 86, 255); }
Color4B Cream() { return Color4B(255, 244, 222, 255); }
Color4B CreamSoft() { return Color4B(214, 196, 170, 255); }
Color4B Amber() { return Color4B(245, 176, 64, 255); }

// 文字比工位还宽时整体缩小，绝不压到左右相邻的工位上。
// “已熟 1s 后烧焦”“生菜 + 番茄 + 面包”这类状态文字很容易超出一格。
void ClampLabelWidth(Label* label, float max_width) {
  if (label == nullptr) {
    return;
  }
  const float width = label->getContentSize().width * label->getScaleX();
  if (width > max_width && width > 0.0f) {
    label->setScale(label->getScaleX() * max_width / width);
  }
}

// 在标签下面垫一块半透明深色底。状态文字压在台面贴图和预警红框上，
// 没有底衬时会被锅沿、砖纹切碎，读起来很吃力。必须先于标签加入父节点。
void AddLabelBacking(Node* parent, Label* label, float pad_x, float pad_y,
                     const Color4F& fill) {
  if (parent == nullptr || label == nullptr) {
    return;
  }
  const Size size = label->getContentSize();
  const float w = size.width * label->getScaleX();
  const float h = size.height * label->getScaleY();
  if (!(w > 0.0f) || !(h > 0.0f)) {
    return;
  }
  const Vec2 pos = label->getPosition();
  DrawNode* plate = DrawNode::create();
  art::RoundRect(plate, Vec2(pos.x - w * 0.5f - pad_x, pos.y - h * 0.5f - pad_y),
                 Size(w + pad_x * 2.0f, h + pad_y * 2.0f),
                 (h + pad_y * 2.0f) * 0.5f, fill);
  parent->addChild(plate);
}

}  // namespace

int GameScene::pending_level_ = 0;

void GameScene::set_pending_level(int index) {
  pending_level_ = index;
}

int GameScene::pending_level() {
  return pending_level_;
}

Scene* GameScene::createScene() {
  return GameScene::create();
}

bool GameScene::init() {
  if (!Scene::init()) {
    return false;
  }

  const kitchen::GameConfig& config = ConfigStore::Get().config();
  const int count = static_cast<int>(config.levels.levels.size());
  if (count == 0) {
    return true;
  }
  const int index = std::max(0, std::min(pending_level_, count - 1));
  world_.reset(new kitchen::GameWorld(config.levels.levels[index], config.recipes));

  const Size visible = Director::getInstance()->getVisibleSize();
  const kitchen::LevelData& level = world_->level();

  // 地图要同时让开顶部状态栏、左下角订单面板和底部提示条。
  // 订单一度按浮层处理、厨房铺满整屏，结果面板正好压住最左一列的食材箱。
  // 现在把面板占的宽度从可用宽度里扣掉，棋盘整体右移让位。
  const float panel_right = kOrderPanelWidth + 3.0f;  // 底板左边 = 21 - 18 = 3
  const float board_left = panel_right + kOrderPanelGap;
  const float usable_w = visible.width - board_left - kMarginRight;
  const float usable_h = visible.height - kHudHeight - kMarginBottom;
  // 斜俯视：一格在纵向只占横向的 kTiltY 倍。工位的台面原本就按 0.5 倍进深画
  // （art 里的 kCounterTopRatio），地面以前按正方形铺，两套透视打架，
  // 所以整张棋盘看着像贴在纸上。这里把纵向统一压下来。
  tile_size_ = std::min(usable_w / static_cast<float>(level.width),
                        usable_h / (static_cast<float>(level.height) * kTiltY));
  tile_size_ = std::max(28.0f, tile_size_);
  tile_h_ = tile_size_ * kTiltY;

  const float board_w = tile_size_ * static_cast<float>(level.width);
  const float board_h = tile_h_ * static_cast<float>(level.height);
  // 居中只对着让位后剩下的那块空间，否则棋盘又会挤回面板底下。
  board_origin_ = Vec2(board_left + (usable_w - board_w) * 0.5f, kMarginBottom);

  // 纵向透视：棋盘最上一排的脚点在最远处，最下一排在最近处。
  // 之后 art::Counter / art::Character 按脚点高度做近大远小。
  art::SetDepthRange(board_origin_.y + board_h, board_origin_.y);

  BuildBackground();

  tile_layer_ = Node::create();
  tile_layer_->setLocalZOrder(-100);
  addChild(tile_layer_);

  // 工位与角色都放在这一层，靠 localZOrder 按脚下纵向位置排序，
  // 靠下的实体自然盖住靠上的。
  entity_layer_ = Node::create();
  addChild(entity_layer_);

  order_layer_ = Node::create();
  order_layer_->setLocalZOrder(2000);
  addChild(order_layer_);

  // 拖拽浮层夹在工位与 HUD 之间：压住工位，但不遮顶栏和订单。
  drag_layer_ = Node::create();
  drag_layer_->setLocalZOrder(1500);
  addChild(drag_layer_);

  hud_layer_ = Node::create();
  hud_layer_->setLocalZOrder(3000);
  addChild(hud_layer_);

  BuildHud();
  SetupInput();
  SetupMouseInput();

  scheduleUpdate();

  world_->Start();
  move_from_x_ = last_cell_x_ = world_->character().x();
  move_from_y_ = last_cell_y_ = world_->character().y();
  move_progress_ = 1.0f;
  // 短预警音预加载；文件缺失时视觉提示仍完整可用。
  CocosDenshion::SimpleAudioEngine::getInstance()->preloadEffect("audio/warning_stove.wav");
  CocosDenshion::SimpleAudioEngine::getInstance()->preloadEffect("audio/warning_order.wav");
  DrawTiles();
  DrawEntities();
  RefreshOrders();
  RefreshHud();

  return true;
}

void GameScene::BuildBackground() {
  const Size visible = Director::getInstance()->getVisibleSize();

  // 背景：上深下浅的暖棕渐变，把视线压到厨房区域。
  DrawNode* bg = DrawNode::create();
  bg->setLocalZOrder(-200);
  const int bands = 32;
  const Color4F top = art::Theme::kBackdropTop;
  const Color4F bottom = art::Theme::kBackdropBottom;
  for (int i = 0; i < bands; ++i) {
    const float t0 = static_cast<float>(i) / bands;
    const float t1 = static_cast<float>(i + 1) / bands;
    bg->drawSolidRect(Vec2(0, visible.height * t0), Vec2(visible.width, visible.height * t1 + 1),
                      Color4F(top.r + (bottom.r - top.r) * t0, top.g + (bottom.g - top.g) * t0,
                              top.b + (bottom.b - top.b) * t0, 1.0f));
  }
  addChild(bg);

  const kitchen::LevelData& level = world_->level();
  const float board_w = tile_size_ * static_cast<float>(level.width);
  // 底座高度必须跟棋盘一样按 tile_h_ 算：以前这里用 tile_size_，
  // 斜俯视下底座比棋盘高出一截，右侧和上沿会多出一条空木头。
  const float board_h = tile_h_ * static_cast<float>(level.height);

  // 木框：外圈深木、内圈亮木、上沿一道受光边，内侧再压一圈暗边，
  // 让地板看着是"陷在框里"而不是贴在框上。
  const Vec2 frame_origin(board_origin_.x - 24.0f, board_origin_.y - 26.0f);
  const Size frame_size(board_w + 48.0f, board_h + 52.0f);
  DrawNode* base = DrawNode::create();
  base->setLocalZOrder(-150);
  art::SoftShadow(base, frame_origin, frame_size, 28.0f, 0.90f, Vec2(10.0f, -14.0f));
  art::RoundRect(base, frame_origin, frame_size, 28.0f, art::Theme::kWoodDark);
  art::RoundRect(base, frame_origin + Vec2(4.0f, 4.0f),
                 Size(frame_size.width - 8.0f, frame_size.height - 8.0f), 25.0f,
                 art::Theme::kWood);
  art::RoundRect(base, Vec2(frame_origin.x + 8.0f, frame_origin.y + frame_size.height - 13.0f),
                 Size(frame_size.width - 16.0f, 6.0f), 3.0f, art::Theme::kWoodLight);
  art::RoundRectFrame(base, Vec2(board_origin_.x - 3.0f, board_origin_.y - 3.0f),
                      Size(board_w + 6.0f, board_h + 6.0f), 6.0f,
                      Color4F(0.10f, 0.06f, 0.04f, 0.55f), 5.0f);
  addChild(base);
}

void GameScene::BuildHud() {
  const Size visible = Director::getInstance()->getVisibleSize();
  const kitchen::LevelData& level = world_->level();

  const Vec2 bar_origin(24.0f, visible.height - kHudHeight + 15.0f);
  const Size bar_size(visible.width - 48.0f, kHudHeight - 33.0f);
  const float bar_mid_y = bar_origin.y + bar_size.height * 0.5f;
  const float text_y = bar_mid_y + 8.0f;

  // 顶栏：优先用木条贴图（九宫格，四角不变形），整体压成深棕才衬得住奶油色文字；
  // 缺图才回退代码绘制。文字行在上，进度条在下。
  Node* bar_sprite =
      art::MakeNineSlice("hud_bar", bar_size, 40.0f, 0.22f, Color3B(138, 94, 62));
  if (bar_sprite != nullptr) {
    bar_sprite->setPosition(bar_origin);
    hud_layer_->addChild(bar_sprite);
  } else {
    DrawNode* bar = DrawNode::create();
    art::SoftShadow(bar, bar_origin, bar_size, 21.0f, 0.75f, Vec2(0.0f, -8.0f));
    art::RoundRect(bar, bar_origin, bar_size, 21.0f, art::Theme::kHudFill);
    art::RoundRectFrame(bar, bar_origin, bar_size, 21.0f, art::Theme::kHudEdge, 3.0f);
    hud_layer_->addChild(bar);
  }

  // ---- 左侧：关卡名 / 分数 / 进度条 ----
  level_label_ = uikit::MakeDisplayLabel(level.name, 30, Cream());
  level_label_->setAnchorPoint(Vec2(0, 0.5f));
  level_label_->setPosition(Vec2(57.0f, text_y));
  hud_layer_->addChild(level_label_);

  // 分数接在关卡名右边，用关卡名实际宽度定位，避免长短关名互相压字。
  const float name_right = 57.0f + level_label_->getContentSize().width + 24.0f;
  score_label_ = uikit::MakeLabelBold("0 / 0", 30, Cream());
  score_label_->setAnchorPoint(Vec2(0, 0.5f));
  score_label_->setPosition(Vec2(name_right, text_y));
  hud_layer_->addChild(score_label_);

  score_bar_ = DrawNode::create();
  hud_layer_->addChild(score_bar_);

  // ---- 右侧：剩余时间 / 时间条 / 手上物品 ----
  timer_label_ = uikit::MakeLabelBold("", 38, Amber());
  timer_label_->setAnchorPoint(Vec2(1, 0.5f));
  timer_label_->setPosition(Vec2(visible.width - 57.0f, text_y));
  hud_layer_->addChild(timer_label_);

  time_bar_ = DrawNode::create();
  hud_layer_->addChild(time_bar_);

  held_label_ = uikit::MakeDisplayLabel("空手", 22, CreamSoft());
  held_label_->setAnchorPoint(Vec2(1, 0.5f));
  held_label_->setPosition(Vec2(visible.width - 57.0f - 96.0f, text_y));
  hud_layer_->addChild(held_label_);

  // 三段式：两条奶油色分隔线把顶栏切成 左状态 / 中提示 / 右状态。
  hud_left_div_ = name_right + 174.0f;
  hud_right_div_ = visible.width - 57.0f - 300.0f - 30.0f;
  score_bar_w_ = hud_left_div_ - 57.0f - 24.0f;
  time_bar_w_ = 300.0f;
  DrawNode* dividers = DrawNode::create();
  const Color4F div_color = Color4F(art::Theme::kHudEdge.r, art::Theme::kHudEdge.g,
                                    art::Theme::kHudEdge.b, 0.34f);
  dividers->drawSolidRect(Vec2(hud_left_div_, bar_origin.y + 14.0f),
                          Vec2(hud_left_div_ + 2.0f, bar_origin.y + bar_size.height - 14.0f),
                          div_color);
  dividers->drawSolidRect(Vec2(hud_right_div_, bar_origin.y + 14.0f),
                          Vec2(hud_right_div_ + 2.0f, bar_origin.y + bar_size.height - 14.0f),
                          div_color);
  hud_layer_->addChild(dividers);

  // 中间：操作提示。次要信息，字号小、颜色淡。
  hint_label_ = uikit::MakeDisplayLabel("长按 WASD 连续移动　空格交互　ESC 暂停", 20, CreamSoft());
  hint_label_->setAnchorPoint(Vec2(0.5f, 0.5f));
  hint_label_->setPosition(Vec2((hud_left_div_ + hud_right_div_) * 0.5f, bar_mid_y));
  hud_layer_->addChild(hint_label_);

  // 底部提示：加一块深色胶囊底，压在地板上也读得清。
  message_bg_ = DrawNode::create();
  hud_layer_->addChild(message_bg_);
  message_label_ = uikit::MakeLabel("", 26, Color4B(255, 236, 190, 255));
  message_label_->setPosition(Vec2(visible.width * 0.5f, 39.0f));
  message_label_->setVisible(false);
  hud_layer_->addChild(message_label_);

  // 右下角设置齿轮：点一下暂停/继续。
  gear_center_ = Vec2(visible.width - 58.0f, 54.0f);
  Sprite* gear_sprite = art::MakeSprite("gear", Size(42.0f, 42.0f));
  if (gear_sprite != nullptr) {
    // 齿轮贴图是奶油白的，直接放在地板上会飘，压一块深棕圆底托住它。
    DrawNode* gear_bg = DrawNode::create();
    art::SoftShadow(gear_bg, gear_center_ - Vec2(32.0f, 32.0f), Size(64.0f, 64.0f), 32.0f, 0.70f,
                    Vec2(0.0f, -5.0f));
    art::RoundRect(gear_bg, gear_center_ - Vec2(32.0f, 32.0f), Size(64.0f, 64.0f), 32.0f,
                   art::Theme::kHudFill);
    art::RoundRectFrame(gear_bg, gear_center_ - Vec2(32.0f, 32.0f), Size(64.0f, 64.0f), 32.0f,
                        art::Theme::kHudEdge, 2.5f);
    hud_layer_->addChild(gear_bg);
    gear_sprite->setPosition(gear_center_);
    hud_layer_->addChild(gear_sprite);
  } else {
    DrawNode* gear = DrawNode::create();
    art::SoftShadow(gear, gear_center_ - Vec2(30.0f, 30.0f), Size(60.0f, 60.0f), 30.0f, 0.70f,
                    Vec2(0.0f, -5.0f));
    art::RoundRect(gear, gear_center_ - Vec2(30.0f, 30.0f), Size(60.0f, 60.0f), 30.0f,
                   art::Theme::kHudFill);
    art::RoundRectFrame(gear, gear_center_ - Vec2(30.0f, 30.0f), Size(60.0f, 60.0f), 30.0f,
                        art::Theme::kHudEdge, 2.5f);
    art::GearIcon(gear, gear_center_, 17.0f, art::Theme::kHudEdge);
    hud_layer_->addChild(gear);
  }

  // 暂停遮罩：整屏压一层暖色暗幕 + 大字。默认隐藏。
  pause_overlay_ = Node::create();
  pause_overlay_->setLocalZOrder(50);
  DrawNode* veil = DrawNode::create();
  veil->drawSolidRect(Vec2::ZERO, Vec2(visible.width, visible.height - kHudHeight),
                      Color4F(0.06f, 0.04f, 0.03f, 0.55f));
  pause_overlay_->addChild(veil);
  Label* paused = uikit::MakeDisplayLabel("已暂停", 72, Cream());
  paused->enableOutline(Color4B(74, 51, 33, 255), 7);
  paused->setPosition(Vec2(visible.width * 0.5f, visible.height * 0.5f + 20.0f));
  pause_overlay_->addChild(paused);
  Label* resume = uikit::MakeDisplayLabel("按 ESC 或点右下角齿轮继续", 26, CreamSoft());
  resume->setPosition(Vec2(visible.width * 0.5f, visible.height * 0.5f - 48.0f));
  pause_overlay_->addChild(resume);
  pause_overlay_->setVisible(false);
  hud_layer_->addChild(pause_overlay_);
}

void GameScene::SetupInput() {
  auto listener = EventListenerKeyboard::create();
  listener->onKeyPressed = CC_CALLBACK_2(GameScene::OnKeyPressed, this);
  listener->onKeyReleased = CC_CALLBACK_2(GameScene::OnKeyReleased, this);
  _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
}

void GameScene::OnKeyPressed(EventKeyboard::KeyCode key, Event* event) {
  if (finished_ || world_ == nullptr) {
    return;
  }
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
  // Windows 统一交给 PollKeyboard：GLFW 不派发 GLFW_REPEAT，事件链路只负责
  // 按下/松开，若在这里移动并关掉轮询，长按就只能走一格。
  // 首格与连发都由轮询处理，也不会同一次按键走两格。
  (void)key;
  (void)event;
  return;
#else
  HandleAction(key);
#endif
}

void GameScene::HandleAction(EventKeyboard::KeyCode key) {
  if (finished_ || world_ == nullptr) {
    return;
  }
  switch (key) {
    case EventKeyboard::KeyCode::KEY_W:
    case EventKeyboard::KeyCode::KEY_UP_ARROW:
      ApplyAction(kitchen::Action::kUp);
      break;
    case EventKeyboard::KeyCode::KEY_S:
    case EventKeyboard::KeyCode::KEY_DOWN_ARROW:
      ApplyAction(kitchen::Action::kDown);
      break;
    case EventKeyboard::KeyCode::KEY_A:
    case EventKeyboard::KeyCode::KEY_LEFT_ARROW:
      ApplyAction(kitchen::Action::kLeft);
      break;
    case EventKeyboard::KeyCode::KEY_D:
    case EventKeyboard::KeyCode::KEY_RIGHT_ARROW:
      ApplyAction(kitchen::Action::kRight);
      break;
    case EventKeyboard::KeyCode::KEY_SPACE:
      ApplyAction(kitchen::Action::kInteract);
      break;
    case EventKeyboard::KeyCode::KEY_ESCAPE:
      ApplyAction(kitchen::Action::kPause);
      break;
    default:
      break;
  }
}

// 把抽象动作落到世界状态并刷新画面。事件链路与轮询兜底都走这里，
// 保证两条输入路径的行为完全一致。
void GameScene::ApplyAction(kitchen::Action action) {
  if (finished_ || world_ == nullptr || action == kitchen::Action::kNone) {
    return;
  }
  const int old_x = world_->character().x();
  const int old_y = world_->character().y();
  switch (action) {
    case kitchen::Action::kUp:
      world_->MoveCharacter(kitchen::Direction::kUp);
      break;
    case kitchen::Action::kDown:
      world_->MoveCharacter(kitchen::Direction::kDown);
      break;
    case kitchen::Action::kLeft:
      world_->MoveCharacter(kitchen::Direction::kLeft);
      break;
    case kitchen::Action::kRight:
      world_->MoveCharacter(kitchen::Direction::kRight);
      break;
    case kitchen::Action::kInteract:
      world_->Interact();
      break;
    case kitchen::Action::kPause:
      world_->set_paused(!world_->paused());
      RefreshHud();
      return;
    case kitchen::Action::kNone:
      return;
  }
  // 碰撞与逻辑位置立即更新，仅把角色贴图从旧格平滑插值到新格。
  if (world_->character().x() != old_x || world_->character().y() != old_y) {
    move_from_x_ = old_x;
    move_from_y_ = old_y;
    move_progress_ = 0.0f;
  }
  DrawEntities();
  RefreshHud();
  RefreshMessage();
}

void GameScene::OnKeyReleased(EventKeyboard::KeyCode key, Event* event) {
  (void)key;
  (void)event;
}

// Windows 下统一用 GetAsyncKeyState 做首格与长按连发，避免 GLFW 丢掉重复事件。
// 只在窗口处于前台时轮询，避免在别的程序里打字把角色带着跑。
void GameScene::PollKeyboard(float dt) {
  if (finished_ || world_ == nullptr) {
    return;
  }
  // 诊断开关：设了 CK_FOCUS_PROBE=1 就把焦点归属每 30 帧打一行到 stderr，
  // 用于人工验证「前台/焦点不一致时键盘到底判给谁」。不设则完全无输出。
  if (std::getenv("CK_FOCUS_PROBE") != nullptr) {
    static int probe_tick = 0;
    if (++probe_tick % 30 == 0) {
      std::fprintf(stderr, "[focus] %s\n", cooked_kitchen::focus_gate::ProbeLine().c_str());
      std::fflush(stderr);
    }
  }

  if (!WindowFocused()) {
    edge_.Reset();
    for (size_t k = 0; k < hold_.size(); ++k) {
      hold_[k].Reset();
    }
    std::fill(direction_press_order_.begin(), direction_press_order_.end(), 0);
    active_direction_slot_ = -1;
    return;
  }

  // 按住连发：按下瞬间走一格，之后先等 kHoldDelay，再每 kHoldInterval 走一格。
  // 同按多个方向只执行最后按下且仍按住的那个，杜绝同帧双格和斜向倍速。
  constexpr float kHoldDelay = 0.20f;
  constexpr float kHoldInterval = 0.16f;

  int count = 0;
  const int* keys = kitchen::PolledVirtualKeys(&count);
  if (static_cast<int>(hold_.size()) != count) {
    hold_.assign(static_cast<size_t>(count), kitchen::HoldRepeater());
    direction_press_order_.assign(static_cast<size_t>(count), 0);
    key_down_.assign(static_cast<size_t>(count), false);
    key_actions_.assign(static_cast<size_t>(count), kitchen::Action::kNone);
    active_direction_slot_ = -1;
  }
  std::vector<bool>& down = key_down_;
  std::vector<kitchen::Action>& actions = key_actions_;
  for (int i = 0; i < count; ++i) {
    const size_t slot = static_cast<size_t>(i);
    down[slot] = (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
    actions[slot] = kitchen::ActionFromVirtualKey(keys[i]);
    const bool pressed = edge_.Pressed(i, down[slot]);
    if (kitchen::IsDirectionAction(actions[slot])) {
      if (pressed) {
        direction_press_order_[slot] = ++direction_press_serial_;
      }
    } else {
      // 交互和暂停永远单次触发，不受方向优先级影响。
      hold_[slot].Reset();
      if (pressed) {
        ApplyAction(actions[slot]);
      }
    }
  }

  const int selected =
      kitchen::SelectLastPressedDirection(actions, down, direction_press_order_);
  for (int i = 0; i < count; ++i) {
    if (i != selected) {
      hold_[static_cast<size_t>(i)].Reset();
    }
  }
  if (selected >= 0) {
    kitchen::HoldRepeater& repeater = hold_[static_cast<size_t>(selected)];
    if (selected != active_direction_slot_) {
      // 新按下，或松开后来的方向后回退到仍按住的旧方向，都立即响应一次。
      repeater.Reset();
      ApplyAction(actions[static_cast<size_t>(selected)]);
    } else if (repeater.Poll(true, dt, kHoldDelay, kHoldInterval) > 0) {
      ApplyAction(actions[static_cast<size_t>(selected)]);
    }
  }
  active_direction_slot_ = selected;
}

// 自动化操作脚本。CK_SCRIPT 里放逗号分隔的 u/d/l/r/s，x 表示等待一步（12 帧），
// 用来在没有人的情况下复现一段操作再截图。
// 例：CK_SCRIPT=u,s,d CK_SHOT=out.png 就能复现「走到料筐前、取料、往右走」。
void GameScene::DriveScriptedInput() {
  static bool parsed = false;
  static std::vector<kitchen::Action> script;
  if (!parsed) {
    parsed = true;
    const char* raw = getenv("CK_SCRIPT");
    if (raw != nullptr && raw[0] != '\0') {
      std::string token;
      const std::string all(raw);
      for (size_t i = 0; i <= all.size(); ++i) {
        if (i == all.size() || all[i] == ',') {
          if (token == "u") script.push_back(kitchen::Action::kUp);
          else if (token == "d") script.push_back(kitchen::Action::kDown);
          else if (token == "l") script.push_back(kitchen::Action::kLeft);
          else if (token == "r") script.push_back(kitchen::Action::kRight);
          else if (token == "s") script.push_back(kitchen::Action::kInteract);
          else if (token == "x") script.push_back(kitchen::Action::kNone);
          token.clear();
        } else if (all[i] != ' ') {
          token.push_back(all[i]);
        }
      }
    }
  }
  if (script.empty()) {
    return;
  }
  // 前 10 帧留给场景初始化，之后每 12 帧走一步，动画不至于叠在一起。
  const int step = 10 + static_cast<int>(scripted_step_) * 12;
  if (frame_count_ < step) {
    return;
  }
  if (scripted_step_ < static_cast<int>(script.size())) {
    ApplyAction(script[scripted_step_]);
    ++scripted_step_;
  }
}

// 键盘是否归本进程。只看前台窗口不够：窗口被顶到最前、键盘焦点却还留在
// 别的输入框里时，前台是自己、焦点不是，于是角色跟着走、字符也漏进对方的
// 输入框。焦点判据在 focus_gate 里，见那里的注释。
bool GameScene::WindowFocused() const {
  return cooked_kitchen::focus_gate::KeyboardIsOurs();
}

void GameScene::update(float dt) {
  if (world_ == nullptr || finished_) {
    return;
  }

  // 摆位时把世界冻住：计时不走、订单不老化、角色不吃键，
  // 否则玩家在拖工位的同时被倒计时追着跑。
  if (dragging_) {
    DrawEntities();
    DrawDragOverlay();
    RefreshHud();
    return;
  }

  PollKeyboard(dt);
  DriveScriptedInput();
  world_->Update(dt);
  if (!world_->paused()) {
    visual_time_ += dt;
    move_progress_ = std::min(1.0f, move_progress_ + dt / 0.10f);
  }
  UpdateWarnings();

  // 走路时推进挤压相位，停下后慢慢回正。
  const kitchen::Character& hero = world_->character();
  if (hero.x() != last_cell_x_ || hero.y() != last_cell_y_) {
    last_cell_x_ = hero.x();
    last_cell_y_ = hero.y();
    walk_phase_ += 2.2f;
  } else {
    walk_phase_ *= 0.82f;
  }

  DrawEntities();
  DrawDragOverlay();
  RefreshHud();
  RefreshMessage();
  RefreshOrders();

  if (std::getenv("CK_FOCUS_PROBE") != nullptr) {
    const kitchen::Character& hero = world_->character();
    if (hero.x() != probe_x_ || hero.y() != probe_y_) {
      probe_x_ = hero.x();
      probe_y_ = hero.y();
      std::fprintf(stderr, "[pos] x=%d y=%d facing=%d\n", probe_x_, probe_y_,
                   static_cast<int>(hero.facing()));
      std::fflush(stderr);
    }
  }

  ++frame_count_;
  MaybeCaptureScreen();

  if (world_->Finished()) {
    FinishLevel();
  }
}

Vec2 GameScene::CellToScreen(int x, int y) const {
  const float cx = board_origin_.x + (static_cast<float>(x) + 0.5f) * tile_size_;
  // 纵向用 tile_h_：斜俯视下一格的高度是 tile_h_，用 tile_size_ 会让
  // 「格子中心」比真实中心偏上，实体和落点会整体错位。
  const float cy = board_origin_.y +
                   (static_cast<float>(world_->level().height - 1 - y) + 0.5f) * tile_h_;
  return Vec2(cx, cy);
}

float GameScene::CellFootY(int y) const {
  return board_origin_.y + static_cast<float>(world_->level().height - 1 - y) * tile_h_;
}

void GameScene::DrawTiles() {
  tile_layer_->removeAllChildren();
  const kitchen::LevelData& level = world_->level();

  // 贴图层夹在中间：地砖贴图在最底下，地面光影叠在它上面，
  // 砖墙贴图再压住地面光影，墙帽和描边照旧画在最上面。
  Node* floor_sprites = Node::create();
  tile_layer_->addChild(floor_sprites);
  DrawNode* floor = DrawNode::create();
  tile_layer_->addChild(floor);
  Node* wall_sprites = Node::create();
  tile_layer_->addChild(wall_sprites);
  DrawNode* walls = DrawNode::create();
  tile_layer_->addChild(walls);

  const bool tile_sprite = art::SpriteAvailable("floor_tile");
  const bool brick_sprite = art::SpriteAvailable("wall_brick");

  const float gap = std::max(1.0f, tile_size_ * 0.030f);

  // 地板：整块铺底，再按 2x2 一大块画砖缝。
  // 逐格描边会让地面像网格纸，厨房地板应该是大块砖。
  const float board_left = board_origin_.x;
  const float board_right = board_origin_.x + tile_size_ * static_cast<float>(level.width);
  const float board_top = CellFootY(0) + tile_h_;
  const float board_bottom = board_origin_.y;

  // 地板铺砖：长条砖，每块 2 格宽、1 格高，行与行错开半块。
  // 先铺一层砖缝色打底，再把砖块缩进 halfgap 画上去，缝就是底透出来的暗线。
  // 横向长条 + 错缝比正方形棋盘更像真实地砖，也给俯视画面一个水平方向的纹理，
  // 不至于所有线都正交对齐成一张方格纸。
  // 砖缝色：暖灰棕。地板整体走奶油色系，和暖棕的墙面砖拉开明度，
  // 但不再用冷灰——冷灰地砖会把整屏拉成两个色温。
  // 一格地砖的尺寸：贴图和代码两条路都要用，提到分支外面。
  const float bw = tile_size_;
  const float bh = tile_h_;
  if (!tile_sprite) {
  const Color4F grout = art::Theme::kGrout;
  floor->drawSolidRect(Vec2(board_left, board_bottom), Vec2(board_right, board_top), grout);

  // 地砖取近似方形、不做错缝。砖块尺寸取整格，保证纵向每一列的末块都完整，
  // 不会被 board_right 裁窄。
  const float halfgap = std::max(0.8f, std::min(bw, bh) * 0.030f);
  const Color4F tile_light = art::Theme::kFloorLight;
  const Color4F tile_dark = art::Theme::kFloorDark;
  const float bevel = std::max(1.2f, std::min(bw, bh) * 0.052f);

  const int row_count = static_cast<int>((board_top - board_bottom) / bh) + 2;
  const int col_count = static_cast<int>((board_right - board_left) / bw) + 3;
  for (int ry = 0; ry < row_count; ++ry) {
    const float rb = board_bottom + bh * static_cast<float>(ry);
    if (rb >= board_top) {
      break;
    }
    const float shift = 0.0f;  // 地砖网格对齐，错缝会立刻变成砖墙
    for (int cx = 0; cx < col_count; ++cx) {
      float l = board_left + bw * static_cast<float>(cx) + shift + halfgap;
      float r = l + bw - halfgap * 2.0f;
      const float b = rb + halfgap;
      const float t = std::min(rb + bh, board_top) - halfgap;
      if (r <= board_left || l >= board_right || t <= b + 1.0f) {
        continue;
      }
      l = std::max(l, board_left);
      r = std::min(r, board_right);
      if (r - l < 2.0f) {
        continue;
      }

      const bool light = ((ry + cx) & 1) == 0;
      const Color4F tone = light ? tile_light : tile_dark;
      // 每块砖给一点确定性的明度扰动（由位置算出来，不是随机数）。
      // 一整片同色地砖看着像贴图，几百块各有微差才像铺出来的。
      const float noise = std::sin(l * 0.0131f + b * 0.0179f) * 0.5f + 0.5f;
      const float delta = (noise - 0.5f) * 0.048f;
      const Color4F base(tone.r + delta, tone.g + delta, tone.b + delta, 1.0f);
      floor->drawSolidRect(Vec2(l, b), Vec2(r, t), base);

      // 上沿：迎光的一条亮边
      floor->drawSolidRect(Vec2(l, t - bevel), Vec2(r, t),
                           Color4F(std::min(1.0f, base.r + 0.050f),
                                   std::min(1.0f, base.g + 0.048f),
                                   std::min(1.0f, base.b + 0.044f), 0.92f));
      // 下沿：压在最前面的一条落影，砖从这里"陷"进地面
      floor->drawSolidRect(Vec2(l, b), Vec2(r, b + bevel),
                           Color4F(base.r * 0.66f, base.g * 0.66f, base.b * 0.66f, 0.90f));
      // 左缘微亮、右缘微暗，把砖从缝里顶起来
      floor->drawSolidRect(Vec2(l, b), Vec2(l + bevel * 0.42f, t),
                           Color4F(1.0f, 0.99f, 0.96f, 0.20f));
      floor->drawSolidRect(Vec2(r - bevel * 0.42f, b), Vec2(r, t),
                           Color4F(0.090f, 0.060f, 0.040f, 0.16f));
    }
  }
  } else {
    // 地砖贴图：每格一张，拉伸铺满，光影仍由下面的地面层叠上去。
    for (int y = 0; y < level.height; ++y) {
      for (int x = 0; x < level.width; ++x) {
        Sprite* tile = art::MakeStretchedSprite("floor_tile", Size(tile_size_, tile_h_));
        if (tile == nullptr) {
          continue;
        }
        tile->setAnchorPoint(Vec2(0.0f, 0.0f));
        tile->setPosition(Vec2(board_left + tile_size_ * static_cast<float>(x),
                               board_bottom + tile_h_ * static_cast<float>(y)));
        floor_sprites->addChild(tile);
      }
    }
  }

  // 每格的淡格线：让玩家看得出可走的格子，但不抢地砖的视觉。
  const Color4F cell_line(0.360f, 0.300f, 0.240f, 0.11f);
  for (int x = 0; x <= level.width; ++x) {
    const float px = board_left + tile_size_ * static_cast<float>(x);
    floor->drawSolidRect(Vec2(px - 0.5f, board_bottom), Vec2(px + 0.5f, board_top), cell_line);
  }
  for (int y = 0; y <= level.height; ++y) {
    const float py = board_bottom + tile_h_ * static_cast<float>(y);
    floor->drawSolidRect(Vec2(board_left, py - 0.5f), Vec2(board_right, py + 0.5f), cell_line);
  }

  // 砖面靠上的柔光，整体加一点亮度层次
  for (float b = board_bottom; b < board_top; b += bh) {
    floor->drawSolidRect(Vec2(board_left, b + bh - 2.5f), Vec2(board_right, b + bh),
                         Color4F(1.0f, 0.99f, 0.95f, 0.16f));
  }

  // 纵向光：靠上（远）暗、靠下（近）亮。地面因此有个统一的受光方向。
  {
    const int layers = 14;
    const float h = board_top - board_bottom;
    for (int i = 0; i < layers; ++i) {
      const float t0 = static_cast<float>(i) / layers;
      const float t1 = static_cast<float>(i + 1) / layers;
      const float k = 1.0f - t0;
      floor->drawSolidRect(Vec2(board_left, board_bottom + h * t0),
                           Vec2(board_right, board_bottom + h * t1 + 1.0f),
                           Color4F(1.0f, 0.955f, 0.875f, 0.110f * k * k));
    }
  }

  // 天花板灯光打在地面上的暖色光斑：同心椭圆叠出柔边。
  {
    const Vec2 lc((board_left + board_right) * 0.5f,
                  board_bottom + (board_top - board_bottom) * 0.62f);
    const float rx = (board_right - board_left) * 0.42f;
    const float ry = (board_top - board_bottom) * 0.46f;
    for (int i = 7; i >= 1; --i) {
      const float k = static_cast<float>(i) / 7.0f;
      art::Ellipse(floor, lc, rx * k, ry * k, Color4F(1.0f, 0.93f, 0.76f, 0.016f));
    }
  }

  // 窗光：左上角的窗往右下斜射在地板上的一块暖色亮斑。
  // 四层由外到内叠，越靠里越亮，边缘是渐隐的。
  {
    const float w0 = tile_size_ * 2.6f;
    const float h0 = tile_size_ * 1.7f;
    const float base_x = board_left + tile_size_ * 0.20f;
    const float base_y = board_top - tile_size_ * 0.12f;
    const float shear = tile_size_ * 0.70f;
    for (int i = 0; i < 4; ++i) {
      const float k = 1.0f - 0.19f * static_cast<float>(i);
      const float w = w0 * k;
      const float h = h0 * k;
      const float ox = base_x + (w0 - w) * 0.5f;
      const float oy = base_y - (h0 - h) * 0.5f;
      const Vec2 quad[4] = {
          Vec2(ox, oy),
          Vec2(ox + w, oy),
          Vec2(ox + w + shear * k, oy - h),
          Vec2(ox + shear * k, oy - h),
      };
      floor->drawSolidPoly(quad, 4, Color4F(1.0f, 0.94f, 0.78f, 0.045f));
    }
  }

  // 四边暗角：靠近画面边缘压暗，视线聚到中间。
  {
    const float vig = tile_size_ * 0.95f;
    const int steps = 9;
    for (int i = 0; i < steps; ++i) {
      const float a = 0.150f * (1.0f - static_cast<float>(i) / steps);
      const float d = vig * static_cast<float>(i) / steps;
      const float e = vig * static_cast<float>(i + 1) / steps;
      const Color4F vc(0.060f, 0.045f, 0.030f, a);
      floor->drawSolidRect(Vec2(board_left, board_top - e), Vec2(board_right, board_top - d), vc);
      floor->drawSolidRect(Vec2(board_left, board_bottom + d), Vec2(board_right, board_bottom + e), vc);
      floor->drawSolidRect(Vec2(board_left + d, board_bottom), Vec2(board_left + e, board_top), vc);
      floor->drawSolidRect(Vec2(board_right - e, board_bottom), Vec2(board_right - d, board_top), vc);
    }
  }

  // 上方墙投到地板上的阴影：几层递减的横向半透明带。
  {
    DrawNode* shadow = DrawNode::create();
    tile_layer_->addChild(shadow);
    const int top_wall_y = 0;
    const float shadow_top = CellFootY(top_wall_y);
    const float bands = 7;
    const float band_h = tile_size_ * 0.14f;
    for (int i = 0; i < static_cast<int>(bands); ++i) {
      const float a = 0.22f * (1.0f - static_cast<float>(i) / bands);
      shadow->drawSolidRect(
          Vec2(board_origin_.x, shadow_top - band_h * (i + 1)),
          Vec2(board_origin_.x + tile_size_ * static_cast<float>(level.width),
               shadow_top - band_h * i),
          Color4F(0.10f, 0.07f, 0.05f, a));
    }
  }

  // 墙。全部画在格子内，不向上溢出：
  // 上方没有墙的格子带一条压顶（亮面），侧墙只有正面。
  const float cap_h = tile_size_ * 0.22f;
  const int bottom_row = level.height - 1;
  for (int y = 0; y < level.height; ++y) {
    for (int x = 0; x < level.width; ++x) {
      if (!level.IsWall(x, y)) {
        continue;
      }
      const float left = board_origin_.x + static_cast<float>(x) * tile_size_;
      const float right = left + tile_size_;
      const float bottom = CellFootY(y);

      if (y == bottom_row) {
        // 前景矮墙
        const float low_h = tile_size_ * 0.34f;
        walls->drawSolidRect(Vec2(left, bottom), Vec2(right, bottom + low_h),
                             art::Theme::kBrickAlt);
        walls->drawSolidRect(Vec2(left, bottom + low_h * 0.72f), Vec2(right, bottom + low_h),
                             art::Theme::kBrick);
        walls->drawSolidRect(Vec2(left, bottom), Vec2(right, bottom + tile_size_ * 0.05f),
                             art::Theme::kBrickSeam);
        continue;
      }

      const bool capped = (y == 0) || !level.IsWall(x, y - 1);
      // 墙的立面高度是真实高度，不随地板压缩；格子的纵向纵深用 tile_h_。
      // 只有顶排墙一路画到状态栏下沿：镜头里没有"墙上面"，留一条空棕色像漏画。
      // 关卡中间的矮墙不能这么干——它头顶是地板，画到状态栏会把砖块拉成竖条。
      float top = bottom + tile_size_ * kWallHeight * 0.95f;
      if (capped && y == 0) {
        top = std::max(top, Director::getInstance()->getVisibleSize().height - kHudHeight);
      }
      const float face_top = top - (capped ? cap_h : 0.0f);

      if (brick_sprite) {
        // 砖墙贴图：拉伸铺满这一格的立面，砖缝连续性交给贴图自己。
        Sprite* brick = art::MakeStretchedSprite("wall_brick",
                                                 Size(right - left, face_top - bottom));
        if (brick != nullptr) {
          brick->setAnchorPoint(Vec2(0.0f, 0.0f));
          brick->setPosition(Vec2(left, bottom));
          wall_sprites->addChild(brick);
        }
      } else {
      walls->drawSolidRect(Vec2(left, bottom), Vec2(right, face_top), art::Theme::kBrick);
      // 墙面砖缝必须跨格连续：格子各画各的，横缝就会在格子接缝处错位，
      // 竖缝也会在右边留下一块不到半砖的碎块。所以层号与缝位置一律用
      // 全局坐标算，格子只负责裁剪自己那一段。
      {
        const float course = tile_size_ * 0.30f;
        const float brick_w = tile_size_ / 3.0f;
        const float seam = std::max(1.0f, tile_size_ * 0.014f);
        const float wall_left = board_origin_.x;
        const float wall_right = wall_left + tile_size_ * static_cast<float>(level.width);

        const int first_row = static_cast<int>(std::floor(bottom / course));
        for (int ci = first_row;; ++ci) {
          const float y0 = course * static_cast<float>(ci);
          if (y0 >= face_top - 1.0f) {
            break;
          }
          if (y0 + course <= bottom) {
            continue;
          }
          const float ya = std::max(y0, bottom);
          const float y1 = std::min(face_top, y0 + course);
          if (y1 - ya < 0.5f) {
            continue;
          }
          if ((ci & 1) == 1) {
            walls->drawSolidRect(Vec2(left, ya), Vec2(right, y1), art::Theme::kBrickAlt);
          }
          // 本层底部的横缝
          const float sy = std::max(ya, y0);
          walls->drawSolidRect(Vec2(left, sy), Vec2(right, std::min(y1, sy + seam)),
                               Color4F(art::Theme::kBrickSeam.r, art::Theme::kBrickSeam.g,
                                       art::Theme::kBrickSeam.b, 0.85f));
          // 竖缝：奇数层错半块，缝位置按整面墙的绝对 x 排布。
          const float offset = ((ci & 1) == 1) ? brick_w * 0.5f : 0.0f;
          const float start = wall_left + offset;
          for (float bx = start; bx < wall_right; bx += brick_w) {
            const float sl = std::max(bx, left);
            const float sr = std::min(bx + seam, right);
            if (sr > sl && bx > wall_left + 0.5f) {
              walls->drawSolidRect(Vec2(sl, ya), Vec2(sr, y1),
                                   Color4F(art::Theme::kBrickSeam.r, art::Theme::kBrickSeam.g,
                                           art::Theme::kBrickSeam.b, 0.55f));
            }
          }
        }
      }
      }
      if (capped) {
        walls->drawSolidRect(Vec2(left, face_top), Vec2(right, top),
                             Color4F(0.800f, 0.580f, 0.400f, 1.0f));
        walls->drawSolidRect(Vec2(left, top - cap_h * 0.42f), Vec2(right, top),
                             Color4F(0.900f, 0.700f, 0.500f, 1.0f));
      }
      // 与地板交界处压一条暗边（只有正下方是地板时）
      if (!level.IsWall(x, y + 1)) {
        walls->drawSolidRect(Vec2(left, bottom), Vec2(right, bottom + tile_size_ * 0.085f),
                             Color4F(0.260f, 0.160f, 0.110f, 1.0f));
      }
      // 竖向砖缝
      if (level.IsWall(x - 1, y)) {
        walls->drawSolidRect(Vec2(left, bottom),
                             Vec2(left + std::max(1.0f, tile_size_ * 0.018f), face_top),
                             Color4F(art::Theme::kBrickSeam.r, art::Theme::kBrickSeam.g,
                                     art::Theme::kBrickSeam.b, 0.95f));
      }
    }
  }

  DrawWallDecor(walls);
}

// 墙上挂的东西。空白砖墙是画面里最大的一块"死区"，挂几件道具之后
// 厨房才像有人用过，而不是一张贴图。
//
// 顺序固定为：窗 → 菜谱便签（最多两张）→ 挂钟 → 挂杆上的锅。
// 从左往右依次占位，摆不下就少摆几件，后面的先让位。
void GameScene::DrawWallDecor(DrawNode* node) {
  const kitchen::LevelData& level = world_->level();
  if (node == nullptr || !level.IsWall(0, 0)) {
    return;
  }
  const Size visible = Director::getInstance()->getVisibleSize();
  const float y0 = CellFootY(0);
  const float hud_top = visible.height - kHudHeight;
  // 墙面可见段：下沿是顶排墙的墙脚，上沿是状态栏底边。挂件只落在这一段里，
  // 再往下会被最前排工位挡住，再往上会钻到状态栏底下。
  const float band_bottom = y0 + tile_size_ * 0.16f;
  const float band_top = hud_top - tile_size_ * 0.10f;
  const float band_h = band_top - band_bottom;
  if (band_h < tile_size_ * 0.55f) {
    return;
  }
  const float mid_y = band_bottom + band_h * 0.52f;
  const float board_left = board_origin_.x;
  const float board_right = board_left + tile_size_ * static_cast<float>(level.width);

  float cursor = board_left + tile_size_ * 0.22f;
  // 占一段横向位置，返回这一段的中心 x；右边放不下就返回 -1。
  auto reserve = [&](float w) -> float {
    const float left = cursor;
    const float right = left + w;
    if (right > board_right - tile_size_ * 0.20f) {
      return -1.0f;
    }
    cursor = right + tile_size_ * 0.28f;
    return left + w * 0.5f;
  };

  // ---- 窗 + 窗台盆栽 ----
  {
    const float w = tile_size_ * 0.98f;
    const float h = std::min(tile_size_ * 0.74f, band_h * 0.80f);
    const float cx = reserve(w);
    if (cx > 0.0f) {
      const Vec2 origin(cx - w * 0.5f, mid_y - h * 0.5f);
      Sprite* window_sprite = art::MakeSprite("window", Size(w, h));
      if (window_sprite != nullptr) {
        // 窗贴图自带窗台盆栽，不再单独画一盆。
        window_sprite->setPosition(Vec2(cx, mid_y));
        tile_layer_->addChild(window_sprite);
      } else {
        art::WindowIcon(node, origin, Size(w, h));
        art::PlantIcon(node, Vec2(cx - w * 0.16f, origin.y + h * 0.06f), tile_size_ * 0.46f);
      }
      // 窗光落在墙面上的暖色亮块：往右下斜的一块半透明四边形。
      const Vec2 patch[4] = {
          Vec2(origin.x + w * 0.20f, origin.y),
          Vec2(origin.x + w * 1.10f, origin.y),
          Vec2(origin.x + w * 1.55f, origin.y - h * 0.55f),
          Vec2(origin.x + w * 0.65f, origin.y - h * 0.55f),
      };
      node->drawSolidPoly(patch, 4, Color4F(1.0f, 0.94f, 0.78f, 0.10f));
    }
  }

  // ---- 菜谱便签：本关会出现的菜，最多两张 ----
  {
    std::vector<const kitchen::Recipe*> recipes;
    const kitchen::RecipeBook& book = world_->recipes();
    for (const std::string& id : level.order_pool) {
      const kitchen::Recipe* r = book.FindById(id);
      if (r != nullptr && !r->empty() &&
          std::find(recipes.begin(), recipes.end(), r) == recipes.end()) {
        recipes.push_back(r);
      }
    }
    if (recipes.empty()) {
      for (const kitchen::OrderSpec& spec : level.orders) {
        const kitchen::Recipe* r = book.FindById(spec.recipe_id);
        if (r != nullptr && !r->empty() &&
            std::find(recipes.begin(), recipes.end(), r) == recipes.end()) {
          recipes.push_back(r);
        }
      }
    }
    if (recipes.empty()) {
      for (const kitchen::Recipe& r : book.all()) {
        if (!r.empty()) {
          recipes.push_back(&r);
        }
      }
    }
    const size_t note_count = std::min<size_t>(2, recipes.size());
    for (size_t i = 0; i < note_count; ++i) {
      const float w = tile_size_ * 1.36f;
      const float h = std::min(tile_size_ * 0.88f, band_h * 0.88f);
      const float cx = reserve(w);
      if (cx < 0.0f) {
        break;
      }
      DrawRecipeNote(node, Vec2(cx - w * 0.5f, mid_y - h * 0.5f), Size(w, h), *recipes[i]);
    }
  }

  // ---- 挂钟 ----
  {
    const float r = tile_size_ * 0.30f;
    const float cx = reserve(r * 2.0f + tile_size_ * 0.10f);
    if (cx > 0.0f) {
      const Vec2 c(cx, mid_y);
      Sprite* clock_sprite = art::MakeSprite("clock", Size(r * 2.0f + 12.0f, r * 2.0f + 12.0f));
      if (clock_sprite != nullptr) {
        clock_sprite->setPosition(c);
        tile_layer_->addChild(clock_sprite);
      } else {
        node->drawSolidCircle(c, r + 5.0f, 0.0f, 28, Color4F(0.280f, 0.175f, 0.118f, 1.0f));
        node->drawSolidCircle(c, r, 0.0f, 28, Color4F(0.985f, 0.972f, 0.940f, 1.0f));
        node->drawCircle(c, r, 0.0f, 28, false, 1.0f, 1.0f, Color4F(0.430f, 0.300f, 0.220f, 1.0f));
        node->drawSegment(c, Vec2(c.x, c.y + r * 0.54f), 1.8f,
                          Color4F(0.180f, 0.150f, 0.120f, 1.0f));
        node->drawSegment(c, Vec2(c.x + r * 0.40f, c.y - r * 0.16f), 1.8f,
                          Color4F(0.180f, 0.150f, 0.120f, 1.0f));
        node->drawSolidCircle(c, r * 0.10f, 0.0f, 10, Color4F(0.180f, 0.150f, 0.120f, 1.0f));
      }
    }
  }

  // ---- 挂杆 + 一口汤锅 + 一只平底锅 ----
  {
    const float w = tile_size_ * 1.06f;
    const float cx = reserve(w);
    if (cx > 0.0f) {
      Sprite* rail_sprite = art::MakeSprite("rail_pans", Size(w, w * 0.52f));
      if (rail_sprite != nullptr) {
        rail_sprite->setPosition(Vec2(cx, mid_y));
        tile_layer_->addChild(rail_sprite);
      } else {
        const float bar_y = mid_y + tile_size_ * 0.30f;
        node->drawSolidRect(Vec2(cx - w * 0.5f, bar_y), Vec2(cx + w * 0.5f, bar_y + 6.0f),
                            Color4F(0.300f, 0.205f, 0.142f, 1.0f));
        node->drawSegment(Vec2(cx - w * 0.24f, bar_y),
                          Vec2(cx - w * 0.24f, bar_y - tile_size_ * 0.12f), 2.4f,
                          Color4F(0.255f, 0.180f, 0.132f, 1.0f));
        node->drawSegment(Vec2(cx + w * 0.24f, bar_y),
                          Vec2(cx + w * 0.24f, bar_y - tile_size_ * 0.12f), 2.4f,
                          Color4F(0.255f, 0.180f, 0.132f, 1.0f));
        art::PotIcon(node, Vec2(cx - w * 0.24f, bar_y - tile_size_ * 0.34f), tile_size_ * 0.46f);
        art::PanIcon(node, Vec2(cx + w * 0.20f, bar_y - tile_size_ * 0.30f), tile_size_ * 0.40f);
      }
    }
  }
}

// 一张菜谱便签：图钉 + 菜名 + 配方行（图标 + 名称）+ 最后一步要去的工位。
// 文字用 Label 画，挂到 tile_layer_ 上，位置跟便签纸对齐。
void GameScene::DrawRecipeNote(DrawNode* node, const Vec2& origin, const Size& size,
                               const kitchen::Recipe& recipe) {
  const float w = size.width;
  const float h = size.height;
  // 便签纸：优先用贴图（裁掉挂绳的纸面主体，九宫格拉伸），缺图才画代码纸张。
  Node* paper_sprite = art::MakeNineSlice("note_paper_body", size, 10.0f, 0.10f);
  if (paper_sprite != nullptr) {
    paper_sprite->setPosition(origin);
    tile_layer_->addChild(paper_sprite);
  } else {
    art::SoftShadow(node, origin, size, 6.0f, 0.60f, Vec2(3.0f, -4.0f));
    art::RoundRect(node, origin, size, 6.0f, art::Theme::kPaper);
    art::RoundRectFrame(node, origin, size, 6.0f, art::Theme::kPaperEdge, 2.0f);
    node->drawSolidCircle(Vec2(origin.x + w * 0.5f, origin.y + h - 9.0f), 5.0f, 0.0f, 12,
                          art::Theme::kRed);
  }

  Label* title = uikit::MakeDisplayLabel(recipe.display_name(),
                                         std::max(12, static_cast<int>(tile_size_ * 0.165f)),
                                         Ink());
  title->setAnchorPoint(Vec2(0.5f, 0.5f));
  title->setPosition(Vec2(origin.x + w * 0.5f, origin.y + h * 0.78f));
  tile_layer_->addChild(title);
  node->drawSolidRect(Vec2(origin.x + w * 0.12f, origin.y + h * 0.64f),
                      Vec2(origin.x + w * 0.88f, origin.y + h * 0.64f + 1.5f),
                      Color4F(art::Theme::kPaperEdge.r, art::Theme::kPaperEdge.g,
                              art::Theme::kPaperEdge.b, 0.90f));

  const std::vector<kitchen::RecipeRequirement>& reqs = recipe.requirements();
  const int lines = std::min(2, static_cast<int>(reqs.size()));
  const float line_h = h * 0.19f;
  const int small_size = std::max(10, static_cast<int>(tile_size_ * 0.125f));
  for (int i = 0; i < lines; ++i) {
    const kitchen::RecipeRequirement& req = reqs[static_cast<size_t>(i)];
    const float ly = origin.y + h * 0.50f - static_cast<float>(i) * line_h;
    art::PlaceIngredient(tile_layer_, node, req.type, req.state, Vec2(origin.x + w * 0.19f, ly),
                         tile_size_ * 0.16f);
    std::string text = art::ProcessName(req.state) + art::IngredientName(req.type);
    if (req.count > 1) {
      text += " x" + std::to_string(req.count);
    }
    Label* label = uikit::MakeLabel(text, small_size, InkSoft());
    label->setAnchorPoint(Vec2(0, 0.5f));
    label->setPosition(Vec2(origin.x + w * 0.32f, ly));
    tile_layer_->addChild(label);
  }

  // 末行：最后一步要去的工位。菜谱里没有加工步骤就不画。
  bool needs_cook = false;
  bool needs_chop = false;
  for (const kitchen::RecipeRequirement& req : reqs) {
    if (req.state == kitchen::ProcessState::kCooked) {
      needs_cook = true;
    }
    if (req.state == kitchen::ProcessState::kChopped) {
      needs_chop = true;
    }
  }
  const float last_y = origin.y + h * 0.50f - static_cast<float>(lines) * line_h;
  if ((needs_cook || needs_chop) && last_y - line_h * 0.45f > origin.y) {
    if (needs_cook) {
      art::OvenIcon(node, Vec2(origin.x + w * 0.19f, last_y), tile_size_ * 0.17f);
    } else {
      art::StationIcon(node, kitchen::StationType::kCuttingBoard,
                       Vec2(origin.x + w * 0.19f, last_y), tile_size_ * 0.17f);
    }
    Label* step = uikit::MakeDisplayLabel(needs_cook ? "→ 灶台" : "→ 菜板", small_size, Ink());
    step->setAnchorPoint(Vec2(0, 0.5f));
    step->setPosition(Vec2(origin.x + w * 0.32f, last_y));
    tile_layer_->addChild(step);
  }
}
void GameScene::DrawEntities() {
  if (world_ == nullptr) {
    return;
  }
  entity_layer_->removeAllChildren();

  for (const auto& station : world_->stations()) {
    DrawStation(*station);
  }
  DrawCharacter();
}

void GameScene::DrawStation(const kitchen::Station& station) {
  const Vec2 center = CellToScreen(station.x(), station.y());
  const float foot_y = CellFootY(station.y());
  const float foot_x = center.x;
  const float height = tile_size_ * kCounterHeight;

  Node* node = Node::create();
  // 纵向位置决定遮挡：脚在下面（屏幕 y 小）的先画。
  node->setLocalZOrder(static_cast<int>(1000.0f - foot_y));
  entity_layer_->addChild(node);

  DrawNode* shadow = DrawNode::create();
  DrawNode* body = DrawNode::create();
  node->addChild(shadow);
  node->addChild(body);

  // 0.96 而不是 1.06：工位之间留一道缝，不然并排几个会连成一条长柜子。
  const float counter_size = tile_size_ * 0.96f;

  // 有贴图就用贴图，没有才回退到代码画的台子。
  kitchen::IngredientType crate_type = kitchen::IngredientType::kTomato;
  if (station.type() == kitchen::StationType::kCrate) {
    const auto* crate = dynamic_cast<const kitchen::CrateStation*>(&station);
    if (crate != nullptr) {
      crate_type = crate->ingredient();
    }
  }
  const std::string sprite_name = art::StationSpriteName(station.type(), crate_type);
  // 贴图按格子收：宽度不超过一格（并排的工位之间留一道缝），
  // 高度只比格子略高一点，后面那排的工位不会被盖掉大半。
  Sprite* station_sprite =
      art::MakeSprite(sprite_name, Size(tile_size_ * 0.98f, tile_size_ * 0.95f));

  // 台面顶面中心：贴图按贴图自己的比例算，代码台子沿用 art::Counter 的算法。
  const float depth = art::DepthFactor(foot_y);
  float top_center_y =
      foot_y + height * depth + counter_size * art::kCounterTopRatio * depth * 0.50f;
  // 工位实际画到多高。高亮框和警示框都贴着它收，不往砖墙上多画一截。
  float body_top = foot_y + height * depth;
  if (station_sprite != nullptr) {
    const float lift = tile_size_ * 0.04f;
    station_sprite->setAnchorPoint(Vec2(0.5f, 0.0f));
    station_sprite->setPosition(Vec2(foot_x, foot_y - lift));
    node->addChild(station_sprite);
    art::GroundShadow(shadow, Vec2(foot_x, foot_y + tile_size_ * 0.06f),
                      tile_size_ * 0.60f, tile_size_ * 0.17f, 0.55f);
    const float sprite_h =
        station_sprite->getContentSize().height * station_sprite->getScaleY();
    top_center_y = foot_y - lift + sprite_h * 0.70f;
    body_top = foot_y - lift + sprite_h;
  } else {
    art::Counter(shadow, body, Vec2(foot_x, foot_y), counter_size, height,
                 art::StationTopColor(station.type()), art::StationTrimColor(station.type()));
  }
  const Vec2 icon_center(foot_x, top_center_y);

  // 当前真正会被空格操作的工位：柔和金色描边并缓慢呼吸。
  // 选择结果直接来自 GameWorld，不会出现高亮 A、实际却操作 B。
  if (!world_->paused() && world_->InteractionTarget() == &station) {
    DrawNode* focus = DrawNode::create();
    const float pulse = 0.5f + 0.5f * std::sin(visual_time_ * 5.0f);
    const Vec2 focus_origin(foot_x - tile_size_ * 0.51f, foot_y - tile_size_ * 0.055f);
    const Size focus_size(tile_size_ * 1.02f, body_top - foot_y + tile_size_ * 0.09f);
    art::RoundRectFrame(focus, focus_origin, focus_size, tile_size_ * 0.13f,
                        Color4F(1.0f, 0.68f, 0.20f, 0.16f + 0.12f * pulse), 7.0f);
    art::RoundRectFrame(focus, focus_origin, focus_size, tile_size_ * 0.13f,
                        Color4F(1.0f, 0.84f, 0.43f, 0.68f + 0.26f * pulse), 2.4f);
    node->addChild(focus);
  }

  // 灶台本体的加热光，放在图标之前画，作为背景辉光。
  const kitchen::StoveStation* stove =
      dynamic_cast<const kitchen::StoveStation*>(&station);
  if (stove != nullptr && stove->slot() != nullptr) {
    const kitchen::StoveProgress glow = stove->Progress();
    const float pulse = 0.75f + 0.25f * std::sin(visual_time_ * 6.0f);
    const float glow_r = tile_size_ * (0.34f + 0.10f * pulse);
    // 熟后辉光压淡一点：红色警示要醒目，但不能把锅里的食材糊住。
    const Color4F warm = glow.after_cooked
                             ? Color4F(1.0f, 0.34f, 0.22f, 0.16f + 0.20f * glow.warn)
                             : Color4F(1.0f, 0.72f, 0.32f, 0.20f + 0.16f * glow.ratio);
    DrawNode* halo = DrawNode::create();
    node->addChild(halo);
    halo->drawSolidCircle(Vec2(foot_x, top_center_y), glow_r, 0, 40, warm);
    // 灶眼环：一圈亮边标出加热范围。
    art::Arc(halo, Vec2(foot_x, top_center_y), glow_r * 1.02f, 0.0f, 360.0f,
             std::max(1.5f, tile_size_ * 0.045f),
             Color4F(warm.r, warm.g, warm.b, std::min(0.85f, warm.a + 0.28f)), 32);
    if (glow.warn > 0.0f) {
      // 危险边框真正随时间闪烁，不再借用会衰减的走路相位。
      const float flash = 0.5f + 0.5f * std::sin(visual_time_ * 11.0f);
      art::RoundRectFrame(halo, Vec2(foot_x - tile_size_ * 0.49f, foot_y - tile_size_ * 0.03f),
                          Size(tile_size_ * 0.98f, body_top - foot_y + tile_size_ * 0.05f),
                          tile_size_ * 0.12f,
                          Color4F(1.0f, 0.20f, 0.12f,
                                  (0.28f + 0.58f * flash) * glow.warn),
                          3.5f);
    }
  }

  if (stove != nullptr && stove->slot() != nullptr) {
    const kitchen::StoveProgress progress = stove->Progress();
    Node* overlay = Node::create();
    // 进度条与感叹号压在下一排角色之上：厨师站在灶台前时也不会把预警挡住。
    overlay->setLocalZOrder(static_cast<int>(1000.0f - foot_y + tile_h_ + 4.0f));
    entity_layer_->addChild(overlay);
    // 进度条贴着灶台顶边、和预警红框上沿对齐，不再悬在砖墙上像脱节。
    const float pip_width = tile_size_ * 0.78f;
    const float pip_h = std::max(6.0f, pip_width * 0.095f);
    // 熟前显示真实加热进度；熟了以后顶满并转入红绿警示色。
    DrawProgressPip(overlay, Vec2(foot_x, body_top + pip_h * 0.5f + tile_size_ * 0.02f),
                    pip_width, progress, progress.after_cooked ? 1.0f : progress.ratio * 2.0f);
  }

  const bool has_item = station.slot() != nullptr ||
                        (station.type() == kitchen::StationType::kPlate && station.occupied());

  if (has_item) {
    // 台面上有东西时，图标换成那个东西。灶台上的东西垫一只平底锅，
    // 空台时仍然只画炉圈，"有没有在加热"一眼可辨。
    if (stove != nullptr) {
      art::PanIcon(body, icon_center + Vec2(0.0f, -tile_size_ * 0.04f), tile_size_ * 0.96f);
    }
    const kitchen::Item* item = station.slot();
    const Vec2 item_center =
        stove != nullptr ? icon_center + Vec2(0.0f, tile_size_ * 0.05f) : icon_center;
    const float item_size = stove != nullptr ? tile_size_ * 0.66f : tile_size_ * 0.74f;
    if (item != nullptr) {
      const kitchen::Ingredient* ing = dynamic_cast<const kitchen::Ingredient*>(item);
      if (ing != nullptr) {
        art::PlaceIngredient(node, body, ing->type(), ing->state(), item_center, item_size);
      } else {
        art::DishIcon(body, item_center, item_size);
      }
    } else {
      // 装盘台有内容但没有单个 slot，用菜盘图标表示
      art::DishIcon(body, item_center, item_size);
    }
  } else if (station_sprite == nullptr) {
    art::StationIcon(body, station.type(), icon_center, tile_size_ * 0.66f);
  }

  // 台身竖向分缝：把正面切成三格柜门，免得整块死板。贴图自带细节，不用再画。
  if (station_sprite == nullptr) {
    const float fw = std::max(1.0f, tile_size_ * 0.016f);
    for (int i = 1; i <= 2; ++i) {
      const float px = foot_x - tile_size_ * 0.53f + tile_size_ * 1.06f * (0.3333f * i);
      body->drawSolidRect(Vec2(px - fw * 0.5f, foot_y + tile_size_ * 0.12f),
                          Vec2(px + fw * 0.5f, foot_y + height * 0.92f),
                          Color4F(0.0f, 0.0f, 0.0f, 0.16f));
    }
  }

  // 柜门上的字，按台子"会不会变"分两套写法：
  //   固定台子（取料口 / 出餐口 / 垃圾桶）：永远单行。它是什么就是什么，
  //     取料口只在拿到料之后把名字换成食材名（生菜 / 肉 / 奶酪…）。
  //   变化台子（菜板 / 灶台 / 盘子）：空着时单行大字写名字；有东西时双行，
  //     上行写此刻内容或进度，下行保留铭牌，玩家一眼知道在哪一步。
  // 以前空台子没有任何文字，玩家只能靠图标猜这格能干什么。
  const kitchen::StationType type = station.type();

  if (type == kitchen::StationType::kCrate ||
      type == kitchen::StationType::kServing ||
      type == kitchen::StationType::kTrash) {
    // 出餐口/垃圾桶的名字本身就是它干的事，直接印名字；
    // 取料口有料时换成食材中文名。
    std::string shown = art::StationName(type);
    if (type == kitchen::StationType::kCrate) {
      const auto* crate = dynamic_cast<const kitchen::CrateStation*>(&station);
      if (crate != nullptr) {
        shown = art::IngredientName(crate->ingredient());
      }
    }
    if (!shown.empty()) {
      Label* label = uikit::MakeDisplayLabel(shown, static_cast<int>(tile_size_ * 0.21f),
                                             Cream());
      label->enableShadow(Color4B(0, 0, 0, 170), Size(1, -1), 1);
      label->setPosition(Vec2(foot_x, foot_y + height * 0.40f));
      ClampLabelWidth(label, tile_size_ * 0.94f);
      node->addChild(label);
    }
    return;
  }

  const std::string name = art::StationName(type);
  const std::string status = station.StatusText();

  if (status.empty()) {
    if (!name.empty()) {
      Label* label = uikit::MakeDisplayLabel(name, static_cast<int>(tile_size_ * 0.21f),
                                             Cream());
      label->enableShadow(Color4B(0, 0, 0, 170), Size(1, -1), 1);
      label->setPosition(Vec2(foot_x, foot_y + height * 0.40f));
      ClampLabelWidth(label, tile_size_ * 0.94f);
      node->addChild(label);
    }
    return;
  }

  if (!name.empty()) {
    Label* plate = uikit::MakeDisplayLabel(name, static_cast<int>(tile_size_ * 0.155f),
                                          Color4B(246, 236, 214, 205));
    plate->enableShadow(Color4B(0, 0, 0, 190), Size(1, -1), 1);
    plate->setPosition(Vec2(foot_x, foot_y + height * 0.25f));
    ClampLabelWidth(plate, tile_size_ * 0.94f);
    node->addChild(plate);
  }
  Label* label = uikit::MakeLabel(status, static_cast<int>(tile_size_ * 0.19f),
                                 Cream());
  label->enableShadow(Color4B(0, 0, 0, 170), Size(1, -1), 1);
  label->setPosition(Vec2(foot_x, foot_y + height * 0.66f));
  ClampLabelWidth(label, tile_size_ * 0.88f);
  AddLabelBacking(node, label, tile_size_ * 0.045f, tile_size_ * 0.012f,
                  Color4F(0.10f, 0.07f, 0.05f, 0.68f));
  node->addChild(label);
}

void GameScene::DrawProgressPip(Node* parent, const Vec2& center, float width,
                                const kitchen::StoveProgress& info, float fill_ratio) {
  DrawNode* pip = DrawNode::create();
  parent->addChild(pip);

  const float h = std::max(6.0f, width * 0.095f);
  const Vec2 origin(center.x - width * 0.5f, center.y - h * 0.5f);
  const float ratio = std::max(0.0f, std::min(1.0f, fill_ratio));

  // 底槽：外描边 + 深色槽 + 半透明白底，任何台面颜色上都读得清。
  art::RoundRect(pip, origin + Vec2(-2.0f, -2.0f), Size(width + 4.0f, h + 4.0f),
                 (h + 4.0f) * 0.5f, Color4F(0.09f, 0.06f, 0.04f, 0.90f));
  art::RoundRect(pip, origin, Size(width, h), h * 0.5f,
                 Color4F(0.255f, 0.190f, 0.140f, 1.0f));

  // 填充：熟前白→青绿，熟后绿→橙红，两段颜色不连续，越过熟点立刻变脸。
  if (ratio > 0.0f) {
    const float fill_w = std::max(h, width * ratio);
    Color4F fill(1.0f, 1.0f, 1.0f, 1.0f);
    if (info.after_cooked) {
      // 熟后统一青绿，越接近烧焦越红
      const float k = info.warn;
      fill = Color4F(0.42f + 0.54f * k, 0.86f - 0.52f * k, 0.55f - 0.30f * k, 1.0f);
    } else {
      // 熟前从灰白渐变到青绿
      const float k = std::min(1.0f, ratio * 2.0f);
      fill = Color4F(1.0f - 0.58f * k, 1.0f - 0.14f * k, 1.0f - 0.45f * k, 1.0f);
    }
    art::RoundRect(pip, origin, Size(fill_w, h), h * 0.5f, fill);
    // 顶部高光，做出一点体积感
    if (h > 7.0f) {
      art::RoundRect(pip, Vec2(origin.x + 2.0f, origin.y + h * 0.52f),
                     Size(std::max(0.0f, fill_w - 4.0f), h * 0.30f), h * 0.15f,
                     Color4F(1.0f, 1.0f, 1.0f, 0.26f));
    }
  }

  // 快糊时红光裹住整条
  if (info.warn > 0.0f) {
    art::RoundRect(pip, origin, Size(width, h), h * 0.5f,
                   Color4F(1.0f, 0.28f, 0.22f, 0.34f * info.warn));
  }

  // 快糊时在进度条右上方立一块红色圆形警示牌，感叹号用矩形和圆点画。
  // 之前用字体画 "!"：字形又细又小，贴在砖墙上几乎看不见，还会被误读成竖线。
  if (info.warn > 0.55f) {
    const float r = std::max(9.0f, h * 1.20f);
    DrawNode* badge = DrawNode::create();
    // 圆心压在条的右端上沿，整块牌子都在本列内，不压到右边相邻工位。
    badge->setPosition(Vec2(center.x + width * 0.5f - r * 0.55f,
                            center.y + h * 0.5f + r * 0.85f));
    badge->setScale(1.0f + 0.14f * std::sin(visual_time_ * 9.0f));
    badge->drawSolidCircle(Vec2::ZERO, r + 2.0f, 0.0f, 36, Color4F(0.09f, 0.06f, 0.04f, 0.92f));
    badge->drawSolidCircle(Vec2::ZERO, r, 0.0f, 36, Color4F(0.94f, 0.22f, 0.16f, 1.0f));
    badge->drawSolidRect(Vec2(-r * 0.15f, -r * 0.08f), Vec2(r * 0.15f, r * 0.62f),
                         Color4F(1.0f, 0.97f, 0.90f, 1.0f));
    badge->drawSolidCircle(Vec2(0.0f, -r * 0.42f), r * 0.17f, 0.0f, 16,
                           Color4F(1.0f, 0.97f, 0.90f, 1.0f));
    parent->addChild(badge);
  }
}

void GameScene::DrawCharacter() {
  const kitchen::Character& hero = world_->character();
  const Vec2 target_center = CellToScreen(hero.x(), hero.y());
  const float target_foot_y = CellFootY(hero.y());
  const int from_x = move_from_x_ >= 0 ? move_from_x_ : hero.x();
  const int from_y = move_from_y_ >= 0 ? move_from_y_ : hero.y();
  const float t = std::max(0.0f, std::min(1.0f, move_progress_));
  const float eased = t * t * (3.0f - 2.0f * t);
  const Vec2 from_center = CellToScreen(from_x, from_y);
  const float from_foot_y = CellFootY(from_y);
  const Vec2 center = from_center + (target_center - from_center) * eased;
  const float foot_y = from_foot_y + (target_foot_y - from_foot_y) * eased;

  Node* node = Node::create();
  // 比同格的工位稍靠前，避免被自己脚下的台面盖住。
  node->setLocalZOrder(static_cast<int>(1000.0f - foot_y) + 1);
  entity_layer_->addChild(node);

  DrawNode* body = DrawNode::create();
  node->addChild(body);

  // 走动时上下轻微挤压，幅度不大，避免看起来在抖。
  const float squash = 1.0f + std::sin(walk_phase_) * 0.055f;
  const bool carrying = !hero.empty_handed();

  // 有厨师贴图就用贴图；端着东西时在胸前垫一只托盘贴图。
  // 贴图连厨师帽一起算身高，所以框高只比代码版角色略高一点：
  // 再高就会把正上方那排工位整个挡住，站在台子前面时看不见台面上有什么。
  // 朝上时进入背面，朝下时回到正面；左右移动不改变正/背面状态。
  // 这样「向上 → 向右」仍是背影，不会因为逻辑朝向变成 right 就突然露脸。
  if (hero.facing() == kitchen::Direction::kUp) {
    chef_back_view_ = true;
  } else if (hero.facing() == kitchen::Direction::kDown) {
    chef_back_view_ = false;
  }
  const bool facing_up = chef_back_view_;
  const Size chef_box(tile_size_ * kCharacterSize * 0.95f,
                      tile_size_ * kCharacterSize * 1.08f);
  Sprite* chef = art::MakeSprite(facing_up ? "chef_back" : "chef", chef_box);
  if (chef == nullptr && facing_up) {
    chef = art::MakeSprite("chef", chef_box);
  }
  Vec2 tray;
  if (chef != nullptr) {
    // 贴图本身不带地面阴影，不补一个的话厨师会像浮在地砖上。
    art::GroundShadow(body, Vec2(center.x, foot_y + tile_size_ * 0.05f),
                      tile_size_ * 0.40f, tile_size_ * 0.12f, 0.46f);
    chef->setAnchorPoint(Vec2(0.5f, 0.0f));
    chef->setPosition(Vec2(center.x, foot_y));
    // 背面贴图左右对称，只在正面时按朝向镜像。
    if (!facing_up && hero.facing() == kitchen::Direction::kLeft) {
      chef->setScaleX(-chef->getScaleX());
    }
    node->addChild(chef);
    const float chef_h = chef->getContentSize().height * chef->getScaleY();
    // 背对镜头时东西在手里被身体挡住才对，别再把托盘架到胸前。
    tray = Vec2(center.x, foot_y + chef_h * (facing_up ? 0.30f : 0.40f));
    if (carrying && !facing_up) {
      Sprite* tray_sprite =
          art::MakeSprite("tray", Size(tile_size_ * 0.74f, tile_size_ * 0.52f));
      if (tray_sprite != nullptr) {
        tray_sprite->setPosition(tray);
        node->addChild(tray_sprite);
      }
    }
  } else {
    // 端着东西时 art::Character 会在胸前画一只红色托盘，并返回托盘中心，
    // 物品图标就画在托盘上（以前是举在头顶，和身体脱节）。
    const kitchen::Direction view_direction =
        facing_up ? kitchen::Direction::kUp : hero.facing();
    tray = art::Character(body, Vec2(center.x, foot_y), tile_size_ * kCharacterSize,
                          view_direction, squash, carrying);
  }

  // 背对镜头时，托盘和食材都被身体挡住；顶栏的「手上：…」仍显示当前物品。
  if (!carrying || (chef != nullptr && facing_up)) {
    return;
  }

  // 单持：手上只有一件，画在托盘正中。
  const kitchen::Item* item = hero.held();
  if (item == nullptr) {
    return;
  }
  const float icon_size = tile_size_ * 0.44f;
  const Vec2 icon_center(tray.x, tray.y + tile_size_ * 0.10f);
  const kitchen::Ingredient* ing = dynamic_cast<const kitchen::Ingredient*>(item);
  if (ing != nullptr) {
    art::PlaceIngredient(node, body, ing->type(), ing->state(), icon_center, icon_size);
  } else {
    art::DishIcon(body, icon_center, icon_size);
  }
}

std::string GameScene::InteractionPrompt() const {
  if (world_ == nullptr || finished_ || world_->paused()) {
    return std::string();
  }
  const kitchen::Station* station = world_->InteractionTarget();
  if (station == nullptr) {
    return std::string();
  }
  const kitchen::Character& hero = world_->character();
  const kitchen::Item* item = station->slot();
  const bool hands_full = !hero.has_free_hand();
  const bool has_free = hero.has_free_hand();
  // 手上能放进这个工位的那一件（按工位自己的 Accepts 判定），
  // 没有则为 nullptr。提示文案据此说「放上 X」，而不是笼统说「手里有东西」。
  const kitchen::Item* usable = nullptr;
  for (int hand = 0; hand < hero.held_count(); ++hand) {
    const kitchen::Item* candidate = hero.held(hand);
    if (candidate != nullptr && station->Accepts(*candidate)) {
      usable = candidate;
      break;
    }
  }

  switch (station->type()) {
    case kitchen::StationType::kCrate: {
      const auto* crate = dynamic_cast<const kitchen::CrateStation*>(station);
      const kitchen::IngredientType type = crate != nullptr
                                               ? crate->ingredient()
                                               : kitchen::IngredientType::kTomato;
      if (hands_full) {
        return "手上已经拿着东西，先放下再取" +
               std::string(art::IngredientName(type));
      }
      return "空格：取" + std::string(art::IngredientName(type));
    }
    case kitchen::StationType::kCuttingBoard:
      if (item == nullptr) {
        if (usable != nullptr) {
          return "空格：放上并切配" + usable->DisplayName();
        }
        return hero.empty_handed() ? "先把可切配的生食材放到菜板"
                                   : "手上没有能切的食材";
      }
      if (station->StatusText().find("切配中") != std::string::npos) {
        return "切配中，请稍候";
      }
      return has_free ? "空格：取下" + item->DisplayName()
                      : "手上已经拿着东西，先放下再取";
    case kitchen::StationType::kStove:
      if (item == nullptr) {
        if (usable != nullptr) {
          return "空格：放上并加热" + usable->DisplayName();
        }
        return hero.empty_handed() ? "先把可加热的食材放到灶台"
                                   : "手上没有能加热的食材";
      }
      return has_free ? "空格：取下" + item->DisplayName()
                      : "手上已经拿着东西，先放下再取";
    case kitchen::StationType::kPlate: {
      const kitchen::PlateStation* plate = dynamic_cast<const kitchen::PlateStation*>(station);
      if (plate != nullptr && !plate->contents().empty() &&
          !plate->contents().front()->IsIngredient()) {
        return has_free ? "空格：取走" + plate->contents().front()->DisplayName()
                        : "手上已经拿着东西，先放下再取";
      }
      if (usable != nullptr) {
        return "空格：放上" + usable->DisplayName() + "，尝试装盘";
      }
      if (!hero.empty_handed()) {
        return "成品菜请送到出餐口";
      }
      if (station->occupied()) {
        return "空格：取下一份食材";
      }
      return "把加工好的食材放这里装盘";
    }
    case kitchen::StationType::kServing:
      if (usable != nullptr) {
        return "空格：出餐" + usable->DisplayName();
      }
      return hero.empty_handed() ? "需要装好的成品菜才能出餐"
                                 : "手上没有成品菜";
    case kitchen::StationType::kTrash:
      return hero.empty_handed() ? "可丢弃手中不需要的物品"
                                 : "空格：丢弃" + hero.HeldName();
  }
  return std::string();
}

void GameScene::UpdateWarnings() {
  if (world_ == nullptr || finished_ || world_->paused() || dragging_) {
    return;
  }
  bool stove_danger = false;
  for (const auto& station : world_->stations()) {
    const kitchen::StoveStation* stove =
        dynamic_cast<const kitchen::StoveStation*>(station.get());
    if (stove != nullptr && stove->slot() != nullptr && stove->Progress().warn > 0.0f) {
      stove_danger = true;
      break;
    }
  }
  bool order_danger = false;
  const std::vector<const kitchen::Order*> active = world_->orders().ActiveOrders();
  for (const kitchen::Order* order : active) {
    if (order != nullptr && order->RemainingRatio() < 0.30f) {
      order_danger = true;
      break;
    }
  }
  CocosDenshion::SimpleAudioEngine* audio = CocosDenshion::SimpleAudioEngine::getInstance();
  if (stove_danger && !stove_warning_active_) {
    const unsigned int sound = audio->playEffect("audio/warning_stove.wav", false, 1.0f, 0.0f, 0.32f);
    if (std::getenv("CK_AUDIO_PROBE") != nullptr) {
      std::fprintf(stderr, "[audio] stove warning id=%u\n", sound);
    }
  }
  if (order_danger && !order_warning_active_) {
    const unsigned int sound = audio->playEffect("audio/warning_order.wav", false, 1.0f, 0.0f, 0.26f);
    if (std::getenv("CK_AUDIO_PROBE") != nullptr) {
      std::fprintf(stderr, "[audio] order warning id=%u\n", sound);
    }
  }
  stove_warning_active_ = stove_danger;
  order_warning_active_ = order_danger;
}

void GameScene::RefreshHud() {
  if (world_ == nullptr) {
    return;
  }
  const Size visible = Director::getInstance()->getVisibleSize();
  const int score = world_->score();
  const int target = world_->target_score();

  score_label_->setString(StringUtils::format("%d / %d", score, target));

  // 得分进度条：奶油色表示"还在追"，达标转绿。
  score_bar_->clear();
  const float bar_y = visible.height - kHudHeight + 19.5f;
  const float bar_h = 8.0f;
  art::RoundRect(score_bar_, Vec2(57.0f, bar_y), Size(score_bar_w_, bar_h), bar_h * 0.5f,
                 art::Theme::kHudTrack);
  const float ratio = target > 0 ? std::min(1.0f, static_cast<float>(score) / target) : 0.0f;
  if (ratio > 0.0f) {
    art::RoundRect(score_bar_, Vec2(57.0f, bar_y),
                   Size(std::max(bar_h, score_bar_w_ * ratio), bar_h), bar_h * 0.5f,
                   ratio >= 1.0f ? art::Theme::kGreen : art::Theme::kHudEdge);
  }

  const int seconds = static_cast<int>(std::ceil(world_->remaining()));
  timer_label_->setString(StringUtils::format("%d", seconds));
  Color4B time_color = Amber();
  Color4F time_fill = art::Theme::kAmber;
  if (seconds <= 20) {
    time_color = Color4B(240, 96, 88, 255);
    time_fill = art::Theme::kRed;
  } else if (seconds <= 45) {
    time_color = Color4B(250, 200, 110, 255);
    time_fill = art::Theme::kAmberDeep;
  }
  timer_label_->setTextColor(time_color);

  // 时间条：从右往左缩。
  time_bar_->clear();
  const float tb_x = visible.width - 57.0f - time_bar_w_;
  art::RoundRect(time_bar_, Vec2(tb_x, bar_y), Size(time_bar_w_, bar_h), bar_h * 0.5f,
                 art::Theme::kHudTrack);
  const float total = world_->level().duration;
  const float t_ratio = total > 0 ? std::max(0.0f, std::min(1.0f, world_->remaining() / total))
                                  : 0.0f;
  if (t_ratio > 0.0f) {
    art::RoundRect(time_bar_, Vec2(tb_x, bar_y),
                   Size(std::max(bar_h, time_bar_w_ * t_ratio), bar_h), bar_h * 0.5f, time_fill);
  }

  const kitchen::Character& hero = world_->character();
  if (hero.empty_handed()) {
    held_label_->setString("空手");
    held_label_->setTextColor(CreamSoft());
  } else {
    // 单持：只显示手上这一件。
    const kitchen::Item* item = hero.held();
    std::string name = "手上：";
    const kitchen::Ingredient* ing = dynamic_cast<const kitchen::Ingredient*>(item);
    if (ing != nullptr) {
      name += art::ProcessName(ing->state()) + art::IngredientName(ing->type());
    } else {
      name += item->DisplayName();
    }
    held_label_->setString(name);
    held_label_->setTextColor(Amber());
  }

  const bool paused = world_->paused();
  if (pause_overlay_ != nullptr) {
    pause_overlay_->setVisible(paused);
  }
  if (paused) {
    hint_label_->setString("已暂停　ESC 继续");
    hint_label_->setTextColor(Amber());
  } else {
    hint_label_->setString("长按 WASD 连续移动　空格交互　ESC 暂停");
    hint_label_->setTextColor(CreamSoft());
  }
}

void GameScene::RefreshOrders() {
  // 面板每帧重建。底板、描边、图标、文字各自带固定 z 序，
  // 同一节点内的绘制顺序被三角剖分打乱时也不会互相盖掉。
  order_layer_->removeAllChildren();
  if (world_ == nullptr) {
    return;
  }

  const std::vector<const kitchen::Order*> active = world_->orders().ActiveOrders();

  // 订单面板压在左下角：右侧原本挡住出餐台，底部这片空地不参与操作。
  const float panel_x = 21.0f;
  const float card_w = kOrderPanelWidth - 36.0f;
  const float card_h = 126.0f;
  const float card_gap = 12.0f;
  const int max_cards = 4;
  const int shown = std::min(static_cast<int>(active.size()), max_cards);

  const float panel_h = static_cast<float>(std::max(1, shown)) * (card_h + card_gap) + 78.0f;
  const float panel_bottom = 40.0f;
  const float panel_top = panel_bottom + panel_h;
  const Vec2 panel_origin(panel_x - 18.0f, panel_bottom);
  const Size panel_size(kOrderPanelWidth, panel_h);

  // —— 底板：优先用木板贴图（九宫格），缺图才画奶油色面板 ——
  const bool wood_panel = art::SpriteAvailable("order_panel");
  Node* panel_sprite = art::MakeNineSlice("order_panel", panel_size, 30.0f);
  if (panel_sprite != nullptr) {
    panel_sprite->setPosition(panel_origin);
    panel_sprite->setLocalZOrder(-30);
    order_layer_->addChild(panel_sprite);
  } else {
    DrawNode* panel_bg = DrawNode::create();
    panel_bg->setLocalZOrder(-30);
    art::SoftShadow(panel_bg, panel_origin, panel_size, 24.0f, 0.85f, Vec2(6.0f, -10.0f));
    art::RoundRect(panel_bg, panel_origin, panel_size, 24.0f, art::Theme::kCream);
    order_layer_->addChild(panel_bg);

    DrawNode* panel_line = DrawNode::create();
    panel_line->setLocalZOrder(-20);
    art::RoundRectFrame(panel_line, panel_origin, panel_size, 24.0f, art::Theme::kCreamEdge,
                        2.5f);
    order_layer_->addChild(panel_line);
  }

  // 标题 + 右侧一条琥珀色短横。木板底上文字换成奶油色，否则深棕字压深棕木看不清。
  Label* header = uikit::MakeDisplayLabel("订单", 25, wood_panel ? Cream() : Ink());
  header->setAnchorPoint(Vec2(0, 0.5f));
  header->setPosition(Vec2(panel_x + 3.0f, panel_top - 26.0f));
  order_layer_->addChild(header);

  DrawNode* header_rule = DrawNode::create();
  header_rule->setLocalZOrder(-10);
  art::RoundRect(header_rule, Vec2(panel_x + 66.0f, panel_top - 27.5f),
                 Size(panel_size.width - 102.0f, 3.0f), 1.5f,
                 Color4F(art::Theme::kAmber.r, art::Theme::kAmber.g, art::Theme::kAmber.b, 0.55f));
  order_layer_->addChild(header_rule);

  if (static_cast<int>(active.size()) > max_cards) {
    Label* more = uikit::MakeLabel(
        StringUtils::format("+%d", static_cast<int>(active.size()) - max_cards), 20,
        wood_panel ? CreamSoft() : InkSoft());
    more->setAnchorPoint(Vec2(1, 0.5f));
    more->setPosition(Vec2(panel_x + kOrderPanelWidth - 30.0f, panel_top - 26.0f));
    order_layer_->addChild(more);
  }

  if (shown == 0) {
    Label* idle = uikit::MakeLabel("等着上菜…", 21, wood_panel ? CreamSoft() : InkSoft());
    idle->setPosition(Vec2(panel_x + card_w * 0.5f, panel_top - 120.0f));
    order_layer_->addChild(idle);
    return;
  }

  for (int i = 0; i < shown; ++i) {
    const kitchen::Order* order = active[static_cast<size_t>(i)];
    const float ratio = order->RemainingRatio();
    const float top = panel_top - 60.0f - static_cast<float>(i) * (card_h + card_gap);
    const float bottom = top - card_h;
    const Vec2 card_origin(panel_x, bottom);

    // 紧迫度：正常琥珀，快超时转深琥珀，危险转红。
    const bool urgent = ratio < 0.30f;
    const bool warn = !urgent && ratio < 0.60f;
    const Color4F pill_fill =
        urgent ? art::Theme::kRed : (warn ? art::Theme::kAmberDeep : art::Theme::kAmber);

    // 卡片底：优先用奶油卡片贴图（九宫格），缺图才画代码卡片。
    Node* card_sprite = art::MakeNineSlice("order_card", Size(card_w, card_h), 18.0f);
    if (card_sprite != nullptr) {
      card_sprite->setPosition(card_origin);
      order_layer_->addChild(card_sprite);
    }

    DrawNode* card = DrawNode::create();
    if (card_sprite == nullptr) {
      art::SoftShadow(card, card_origin, Size(card_w, card_h), 16.0f, 0.30f, Vec2(0.0f, -4.0f));
      art::RoundRect(card, card_origin, Size(card_w, card_h), 16.0f, art::Theme::kCreamCard);
      art::RoundRectFrame(card, card_origin, Size(card_w, card_h), 16.0f,
                          urgent ? Color4F(art::Theme::kRed.r, art::Theme::kRed.g,
                                           art::Theme::kRed.b, 0.75f)
                                 : art::Theme::kCreamEdge,
                          2.0f);
    }
    // 时间标签：琥珀色小圆角。
    const float pill_w = 66.0f;
    const float pill_h = 28.0f;
    const Vec2 pill_origin(card_origin.x + card_w - 16.0f - pill_w, top - 32.0f - pill_h * 0.5f);
    art::RoundRect(card, pill_origin, Size(pill_w, pill_h), pill_h * 0.5f, pill_fill);
    // 倒计时条：槽 + 绿色填充 + 左端琥珀色小帽。槽和填充对齐同一条基线，
    // 以前填充比槽偏左偏下 7 像素，看着像没对齐。
    const float bar_x = card_origin.x + 16.0f;
    const float bar_w = card_w - 32.0f;
    const float bar_y = bottom + 16.0f;
    art::RoundRect(card, Vec2(bar_x, bar_y), Size(bar_w, 9.0f), 4.5f,
                   Color4F(art::Theme::kCreamEdge.r, art::Theme::kCreamEdge.g,
                           art::Theme::kCreamEdge.b, 0.90f));
    if (ratio > 0.0f) {
      const float fill_w = std::max(9.0f, bar_w * ratio);
      art::RoundRect(card, Vec2(bar_x, bar_y), Size(fill_w, 9.0f), 4.5f,
                     urgent ? art::Theme::kRed : art::Theme::kGreen);
      art::RoundRect(card, Vec2(bar_x, bar_y), Size(std::min(fill_w, 12.0f), 9.0f), 4.5f,
                     pill_fill);
    }
    order_layer_->addChild(card);

    Label* name = uikit::MakeDisplayLabel(order->dish_name(), 25, Ink());
    name->setAnchorPoint(Vec2(0, 0.5f));
    name->setPosition(Vec2(card_origin.x + 16.0f, top - 32.0f));
    order_layer_->addChild(name);

    Label* score = uikit::MakeLabel(StringUtils::format("%d 分", order->score()), 19, InkSoft());
    score->setAnchorPoint(Vec2(0, 0.5f));
    score->setPosition(Vec2(card_origin.x + 16.0f, top - 66.0f));
    order_layer_->addChild(score);

    // 配方图标行：食材图标 + 最后一步要去的工位图标。
    const kitchen::Recipe* recipe = world_->recipes().FindById(order->recipe_id());
    if (recipe != nullptr && !recipe->empty()) {
      DrawNode* icons = DrawNode::create();
      icons->setLocalZOrder(1);
      const float icon = 30.0f;
      float ix = card_origin.x + 16.0f + score->getContentSize().width + 22.0f;
      const float iy = top - 66.0f;
      int drawn = 0;
      for (const kitchen::RecipeRequirement& req : recipe->requirements()) {
        if (drawn++ >= 4) {
          break;
        }
        art::PlaceIngredient(order_layer_, icons, req.type, req.state, Vec2(ix, iy), icon);
        ix += icon + 6.0f;
      }
      bool needs_cook = false;
      bool needs_chop = false;
      for (const kitchen::RecipeRequirement& req : recipe->requirements()) {
        if (req.state == kitchen::ProcessState::kCooked) {
          needs_cook = true;
        }
        if (req.state == kitchen::ProcessState::kChopped) {
          needs_chop = true;
        }
      }
      if (needs_cook) {
        art::OvenIcon(icons, Vec2(ix, iy), icon);
      } else if (needs_chop) {
        art::StationIcon(icons, kitchen::StationType::kCuttingBoard, Vec2(ix, iy), icon);
      }
      order_layer_->addChild(icons);
    }

    const int secs = static_cast<int>(std::ceil(order->remaining()));
    Label* meta = uikit::MakeLabelBold(StringUtils::format(urgent ? "! %ds" : "%ds", secs), 18,
                                       Color4B(255, 252, 244, 255));
    meta->setAnchorPoint(Vec2(0.5f, 0.5f));
    meta->setPosition(Vec2(pill_origin.x + pill_w * 0.5f, pill_origin.y + pill_h * 0.5f));
    if (urgent) {
      meta->setScale(1.0f + 0.10f * std::sin(visual_time_ * 8.0f));
    }
    order_layer_->addChild(meta);

    // 进入最后 30% 后红色边框闪烁；最后 18% 再压一层红色呼吸光。
    if (urgent) {
      const float flash = 0.5f + 0.5f * std::sin(visual_time_ * 8.0f);
      DrawNode* pulse = DrawNode::create();
      pulse->setLocalZOrder(2);
      if (ratio < 0.18f) {
        art::RoundRect(pulse, card_origin, Size(card_w, card_h), 16.0f,
                       Color4F(1.0f, 0.25f, 0.20f, 0.05f + 0.13f * flash));
      }
      art::RoundRectFrame(pulse, card_origin, Size(card_w, card_h), 16.0f,
                          Color4F(1.0f, 0.22f, 0.16f, 0.35f + 0.60f * flash), 2.5f);
      order_layer_->addChild(pulse);
    }
  }
}

void GameScene::RefreshMessage() {
  if (world_ == nullptr) {
    return;
  }
  if (world_->message_seq() != last_message_seq_) {
    last_message_seq_ = world_->message_seq();
    message_timer_ = world_->message().empty() ? 0.0f : 2.0f;
  } else if (message_timer_ > 0.0f) {
    message_timer_ -= Director::getInstance()->getDeltaTime();
  }

  // 有操作结果时优先显示两秒；没有临时消息时，底部常驻当前工位的操作提示。
  const bool transient = message_timer_ > 0.0f && !world_->message().empty();
  const std::string text = transient ? world_->message() : InteractionPrompt();
  if (text == shown_message_) {
    return;
  }
  shown_message_ = text;
  if (text.empty()) {
    message_label_->setVisible(false);
    if (message_bg_ != nullptr) {
      message_bg_->clear();
    }
    return;
  }

  message_label_->setVisible(true);
  message_label_->setString(text);
  message_label_->setTextColor(transient ? Color4B(255, 236, 190, 255) : Amber());
  if (message_bg_ != nullptr) {
    message_bg_->clear();
    const Size size = message_label_->getContentSize();
    const Size visible = Director::getInstance()->getVisibleSize();
    const Vec2 center(visible.width * 0.5f, 39.0f);
    art::RoundRect(message_bg_,
                   Vec2(center.x - size.width * 0.5f - 22.0f,
                        center.y - size.height * 0.5f - 9.0f),
                   Size(size.width + 44.0f, size.height + 18.0f),
                   (size.height + 18.0f) * 0.5f,
                   Color4F(0.10f, 0.07f, 0.05f, transient ? 0.86f : 0.76f));
  }
}

void GameScene::FinishLevel() {
  if (finished_) {
    return;
  }
  finished_ = true;
  ResultScene::SetResult(world_->Succeeded(), world_->score(), world_->target_score(),
                         world_->served_count(), world_->expired_count(),
                         world_->total_orders(), world_->level().name);
  Director::getInstance()->replaceScene(ResultScene::createScene());
}

// 自动化截图。渲染走的是 RenderTexture，不依赖窗口是否在最前面，
// 因此在被其他窗口挡住时也能拿到真实画面。
void GameScene::MaybeCaptureScreen() {
  if (capture_done_) {
    return;
  }
  const char* out = getenv("CK_SHOT");
  if (out == nullptr || out[0] == '\0') {
    return;
  }
  int frame = 30;
  if (const char* f = getenv("CK_SHOT_FRAME")) {
    frame = atoi(f);
  }
  if (frame_count_ < frame) {
    return;
  }
  capture_done_ = true;
  // 用绝对路径，避免 captureScreen 拼到别处；同时把结果写进一个文本，
  // 便于自动化流程确认截图到底落在哪。
  std::string path = out;
  for (char& c : path) {
    if (c == '/') {
      c = '\\';
    }
  }
  utils::captureScreen(
      [path](bool ok, const std::string& file) {
        FILE* fp = fopen("ck_shot_result.txt", "w");
        if (fp != nullptr) {
          fprintf(fp, "ok=%d\nrequested=%s\nactual=%s\n", ok ? 1 : 0, path.c_str(),
                  file.c_str());
          fclose(fp);
        }
        Director::getInstance()->end();
      },
      path);
}

// ---------------------------------------------------------------------------
// 开局布置：鼠标拖拽重排
// ---------------------------------------------------------------------------

// 这个项目的 GLView 先把鼠标换算成左下原点，EventMouse::getLocation()
// 又经 Director::convertToGL 转成左上原点；场景坐标是左下原点，所以要翻回来。
// 不能只看 getLocation 的通用注释删掉这一步，否则齿轮和拖拽会上下镜像。
static Vec2 MousePoint(EventMouse* event) {
  const Vec2 raw = event->getLocation();
  const Size visible = Director::getInstance()->getVisibleSize();
  return Vec2(raw.x, visible.height - raw.y);
}

void GameScene::SetupMouseInput() {
  auto listener = EventListenerMouse::create();
  listener->onMouseDown = CC_CALLBACK_1(GameScene::OnMouseDown, this);
  listener->onMouseMove = CC_CALLBACK_1(GameScene::OnMouseMove, this);
  listener->onMouseUp = CC_CALLBACK_1(GameScene::OnMouseUp, this);
  _eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
}

std::vector<int> GameScene::StationRowSlots(int y) const {
  std::vector<int> slots;
  for (const auto& station : world_->stations()) {
    if (station->y() == y) {
      slots.push_back(station->x());
    }
  }
  std::sort(slots.begin(), slots.end());
  return slots;
}

void GameScene::StationRowSpan(int y, int* count, int* first_x) const {
  const std::vector<int> slots = StationRowSlots(y);
  *count = static_cast<int>(slots.size());
  *first_x = slots.empty() ? 0 : slots.front();
}

int GameScene::HitTestStationRow(const Vec2& point, int* row_y) const {
  // 从最近的一排往前找：脚点越靠下越靠近镜头，重叠时应该先命中它。
  const kitchen::Station* best = nullptr;
  float best_foot = -1.0f;
  for (const auto& station : world_->stations()) {
    const Vec2 center = CellToScreen(station->x(), station->y());
    const float foot_y = CellFootY(station->y());
    const float half = tile_size_ * 0.52f;
    // 台面本体：从脚点往上到台面顶再高一点，留出图标那一段。
    const float top = foot_y + tile_size_ * kCounterHeight * 1.28f;
    if (point.x < center.x - half || point.x > center.x + half) {
      continue;
    }
    if (point.y < foot_y || point.y > top) {
      continue;
    }
    if (foot_y > best_foot) {
      best_foot = foot_y;
      best = station.get();
    }
  }
  if (best == nullptr) {
    return -1;
  }
  *row_y = best->y();
  int count = 0;
  int first_x = 0;
  StationRowSpan(best->y(), &count, &first_x);
  // 序号按 x 升序数，和 GameWorld::ReorderStationRow 的口径一致。
  int index = 0;
  for (const auto& station : world_->stations()) {
    if (station->y() == best->y() && station->x() < best->x()) {
      ++index;
    }
  }
  return index;
}

int GameScene::DragTargetIndex(int y) const {
  // 槽位是这一排原本占用的格子，不把中间的空地吃掉。
  const std::vector<int> slots = StationRowSlots(y);
  if (slots.empty()) {
    return -1;
  }
  const float cell = (drag_point_.x - board_origin_.x) / std::max(1.0f, tile_size_) - 0.5f;
  int best = 0;
  float best_distance = std::fabs(cell - static_cast<float>(slots.front()));
  for (int i = 1; i < static_cast<int>(slots.size()); ++i) {
    const float distance = std::fabs(cell - static_cast<float>(slots[static_cast<size_t>(i)]));
    if (distance < best_distance) {
      best = i;
      best_distance = distance;
    }
  }
  return best;
}

void GameScene::OnMouseDown(EventMouse* event) {
  if (world_ == nullptr || finished_ || dragging_) {
    return;
  }
  if (event->getMouseButton() != EventMouse::MouseButton::BUTTON_LEFT) {
    return;
  }
  const Vec2 point = MousePoint(event);
  // 右下角齿轮：点一下暂停/继续，等价于按 ESC。
  if (point.x >= gear_center_.x - 34.0f && point.x <= gear_center_.x + 34.0f &&
      point.y >= gear_center_.y - 34.0f && point.y <= gear_center_.y + 34.0f) {
    ApplyAction(kitchen::Action::kPause);
    return;
  }
  // 暂停时只响应齿轮，不允许在遮罩后面拖动工位。
  if (world_->paused()) {
    return;
  }
  int row_y = -1;
  const int index = HitTestStationRow(point, &row_y);
  if (getenv("CK_DRAG_LOG") != nullptr) {
    FILE* fp = fopen("ck_drag.log", "a");
    if (fp != nullptr) {
      fprintf(fp, "down x=%.1f y=%.1f row=%d index=%d stations=%d\n", point.x, point.y,
              row_y, index, static_cast<int>(world_->stations().size()));
      for (const auto& st : world_->stations()) {
        const Vec2 c = CellToScreen(st->x(), st->y());
        fprintf(fp, "  st x=%d y=%d screen=(%.1f,%.1f) foot=%.1f\n", st->x(), st->y(), c.x,
                c.y, CellFootY(st->y()));
      }
      fclose(fp);
    }
  }
  if (index < 0) {
    return;
  }
  int count = 0;
  int first_x = 0;
  StationRowSpan(row_y, &count, &first_x);
  dragging_ = true;
  drag_row_y_ = row_y;
  drag_from_index_ = index;
  drag_to_index_ = index;
  drag_point_ = point;
  // 记下被按住那一格，画影子时按它取工位外观。
  for (const auto& station : world_->stations()) {
    if (station->y() != row_y) {
      continue;
    }
    int rank = 0;
    for (const auto& other : world_->stations()) {
      if (other->y() == row_y && other->x() < station->x()) {
        ++rank;
      }
    }
    if (rank == index) {
      drag_hold_x_ = station->x();
      drag_hold_y_ = station->y();
      break;
    }
  }
}

void GameScene::OnMouseMove(EventMouse* event) {
  if (!dragging_) {
    return;
  }
  drag_point_ = MousePoint(event);
  drag_to_index_ = DragTargetIndex(drag_row_y_);
}

void GameScene::OnMouseUp(EventMouse* event) {
  if (!dragging_) {
    return;
  }
  dragging_ = false;
  const int from = drag_from_index_;
  const int to = drag_to_index_;
  const int row_y = drag_row_y_;
  drag_row_y_ = -1;
  drag_from_index_ = -1;
  drag_to_index_ = -1;
  drag_hold_x_ = -1;
  drag_hold_y_ = -1;
  drag_layer_->removeAllChildren();
  if (from >= 0 && to >= 0 && from != to) {
    world_->ReorderStationRow(row_y, from, to);
  }
  DrawEntities();
  RefreshHud();
}

void GameScene::DrawDragOverlay() {
  if (drag_layer_ == nullptr) {
    return;
  }
  drag_layer_->removeAllChildren();
  if (!dragging_) {
    return;
  }
  const std::vector<int> slots = StationRowSlots(drag_row_y_);
  if (slots.empty()) {
    return;
  }
  const int count = static_cast<int>(slots.size());

  DrawNode* marks = DrawNode::create();
  drag_layer_->addChild(marks);

  // 目标槽位：一格宽的虚框，落在这一排的格子上。
  const int target = std::max(0, std::min(count - 1, drag_to_index_));
  const int slot_x = slots[static_cast<size_t>(target)];
  const Vec2 slot_center = CellToScreen(slot_x, drag_row_y_);
  const float foot_y = CellFootY(drag_row_y_);
  const float half = tile_size_ * 0.50f;
  const float h = tile_size_ * kCounterHeight * 1.12f;
  art::RoundRectFrame(marks, Vec2(slot_center.x - half, foot_y - 4.0f),
                      Size(half * 2.0f, h), tile_size_ * 0.10f,
                      Color4F(1.0f, 0.86f, 0.42f, 0.95f), 2.0f);

  // 被拖动的工位跟着指针走，画成半透明影子，落点处留空。
  const kitchen::Station* held = world_->StationAt(drag_hold_x_, drag_hold_y_);
  if (held != nullptr) {
    const Vec2 ghost(drag_point_.x,
                     drag_point_.y - tile_size_ * kCounterHeight * 0.55f);
    art::RoundRect(marks, Vec2(ghost.x - half, ghost.y - tile_size_ * 0.30f),
                   Size(half * 2.0f, tile_size_ * 0.62f), tile_size_ * 0.12f,
                   Color4F(0.12f, 0.09f, 0.06f, 0.42f));
    art::StationIcon(marks, held->type(), ghost, tile_size_ * 0.62f);
  }

  // 提示固定贴在画布顶部中央、自带深色胶囊底：跟着指针走会压到墙面上看不清。
  Label* tip = uikit::MakeDisplayLabel("松手放下 · 同排重排", 23, Color4B(255, 232, 186, 255));
  tip->enableShadow(Color4B(0, 0, 0, 160), Size(1, -1), 1);
  const Size visible = Director::getInstance()->getVisibleSize();
  const Size tip_size = tip->getContentSize();
  const Vec2 tip_center(visible.width * 0.5f, visible.height - 192.0f);
  art::RoundRect(marks, Vec2(tip_center.x - tip_size.width * 0.5f - 21.0f,
                             tip_center.y - tip_size.height * 0.5f - 9.0f),
                 Size(tip_size.width + 42.0f, tip_size.height + 18.0f),
                 (tip_size.height + 18.0f) * 0.5f, Color4F(0.06f, 0.05f, 0.04f, 0.72f));
  tip->setPosition(tip_center);
  drag_layer_->addChild(tip);
}
