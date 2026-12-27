#ifndef COOKED_KITCHEN_GAME_SCENE_H_
#define COOKED_KITCHEN_GAME_SCENE_H_

#include <memory>
#include <string>

#include <vector>
#include "cocos2d.h"
#include "core/game_world.h"
#include "key_edge.h"

// 游戏主场景。负责把 GameWorld 的状态画出来，并把键盘输入转给它。
// 所有游戏规则都在 core 层，这里只做渲染与输入。
class GameScene : public cocos2d::Scene {
 public:
  static cocos2d::Scene* createScene();

  // 由关卡选择界面在切场景前设置，createScene 时读取。
  static void set_pending_level(int index);
  static int pending_level();

  bool init() override;
  void update(float dt) override;

  CREATE_FUNC(GameScene);

 private:
  void BuildBackground();
  void BuildHud();
  void SetupInput();
  // 开局布置用的鼠标拖拽：按住工位拖动，松手把它插到那一格，
  // 同一排的其余工位按原顺序让位。
  void SetupMouseInput();
  void OnMouseDown(cocos2d::EventMouse* event);
  void OnMouseMove(cocos2d::EventMouse* event);
  void OnMouseUp(cocos2d::EventMouse* event);
  // 屏幕点命中的工位在它那一排里的序号，没命中返回 -1。
  int HitTestStationRow(const cocos2d::Vec2& point, int* row_y) const;
  // 该排现有槽位的 x，按从左到右排列；稀疏排也保留空档。
  std::vector<int> StationRowSlots(int y) const;
  // 该排的工位个数与最左格 x。没有工位时 count 为 0。
  void StationRowSpan(int y, int* count, int* first_x) const;
  // 拖到某点时落在离指针最近的原槽位，超出两端就夹到端点。
  int DragTargetIndex(int y) const;
  // 拖拽时的浮层：高亮目标格、画出跟随指针的影子。
  void DrawDragOverlay();

  void OnKeyPressed(cocos2d::EventKeyboard::KeyCode key, cocos2d::Event* event);
  void OnKeyReleased(cocos2d::EventKeyboard::KeyCode key, cocos2d::Event* event);

  // Windows 下每帧直接读系统按键状态，统一处理首格与长按连发。
  void PollKeyboard(float dt);
  void HandleAction(cocos2d::EventKeyboard::KeyCode key);
  void ApplyAction(kitchen::Action action);
  kitchen::EdgeDetector edge_{16};
  // 按住方向键时的连发节奏，见 kitchen::HoldRepeater。
  std::vector<kitchen::HoldRepeater> hold_;
  // 每个方向键最近一次按下的序号。同按多个方向只让最后按下的键移动。
  std::vector<int> direction_press_order_;
  // 轮询用的临时缓冲，按按键数量复用，避免每帧重新分配。
  std::vector<bool> key_down_;
  std::vector<kitchen::Action> key_actions_;
  int direction_press_serial_ = 0;
  int active_direction_slot_ = -1;
  // 只有游戏窗口在前台时才响应全局键盘状态，否则在别的程序里打字也会
  // 把角色带着跑。其他平台的键盘事件仍走 HandleAction。
  bool WindowFocused() const;

  // 把格子坐标换成屏幕坐标（格子中心）。
  cocos2d::Vec2 CellToScreen(int x, int y) const;
  // 格子底边的屏幕 y，立体台面从这里往上长。
  float CellFootY(int y) const;

  void DrawTiles();
  // 墙上的装饰：窗、菜谱便签、挂钟、挂杆上的锅。只挂在顶排确实是墙的位置。
  void DrawWallDecor(cocos2d::DrawNode* node);
  // 一张菜谱便签：纸、图钉、菜名、配方行、末行要去的工位。
  void DrawRecipeNote(cocos2d::DrawNode* node, const cocos2d::Vec2& origin,
                      const cocos2d::Size& size, const kitchen::Recipe& recipe);
  // 工位与角色统一按屏幕纵向位置排序后绘制，靠下的盖住靠上的。
  void DrawEntities();
  void DrawStation(const kitchen::Station& station);
  // 灶台进度条。fill_ratio 是可见填充比例（熟后直接顶满并转红），
  // warn 越高越偏红并轻微跳动。
  void DrawProgressPip(cocos2d::Node* parent, const cocos2d::Vec2& center, float width,
                       const kitchen::StoveProgress& info, float fill_ratio);
  void DrawCharacter();

  // 与 GameWorld::Interact 共用目标选择，返回底部上下文操作提示。
  std::string InteractionPrompt() const;
  // 检测进入危险状态的瞬间，预警音只播一次，不随每帧刷新连响。
  void UpdateWarnings();

  void RefreshHud();
  void RefreshOrders();
  void RefreshMessage();

  void FinishLevel();

  // 自动化截图：设置环境变量 CK_SHOT=<输出路径> 后，跑满 CK_SHOT_FRAME 帧
  // 截一张图再退出，用于不依赖窗口叠放顺序地验证画面。
  void MaybeCaptureScreen();
  // 按 CK_SCRIPT 派发预录的动作序列，仅用于自动化截图。
  void DriveScriptedInput();
  // 已经派发到第几条。
  int scripted_step_ = 0;

  static int pending_level_;

  int frame_count_ = 0;
  bool capturing_ = false;
  bool capture_done_ = false;

  std::unique_ptr<kitchen::GameWorld> world_;
  cocos2d::Node* tile_layer_ = nullptr;
  cocos2d::Node* shadow_layer_ = nullptr;
  cocos2d::Node* entity_layer_ = nullptr;
  cocos2d::Node* order_layer_ = nullptr;
  cocos2d::Node* hud_layer_ = nullptr;
  // 拖拽浮层，压在工位之上、HUD 之下。
  cocos2d::Node* drag_layer_ = nullptr;

  cocos2d::Label* score_label_ = nullptr;
  cocos2d::Label* timer_label_ = nullptr;
  cocos2d::Label* target_label_ = nullptr;
  cocos2d::Label* held_label_ = nullptr;
  cocos2d::Label* message_label_ = nullptr;
  cocos2d::Label* hint_label_ = nullptr;
  cocos2d::Label* level_label_ = nullptr;
  cocos2d::DrawNode* time_bar_ = nullptr;
  cocos2d::DrawNode* score_bar_ = nullptr;
  // 顶栏三段式的两条分隔线位置、两条进度条的宽度。BuildHud 里算一次。
  float hud_left_div_ = 0.0f;
  float hud_right_div_ = 0.0f;
  float score_bar_w_ = 430.0f;
  float time_bar_w_ = 300.0f;
  // 右下角设置齿轮的中心，点它等于按 ESC。
  cocos2d::Vec2 gear_center_ = cocos2d::Vec2::ZERO;
  // 提示文字下面的胶囊底。
  cocos2d::DrawNode* message_bg_ = nullptr;
  // 暂停遮罩。
  cocos2d::Node* pause_overlay_ = nullptr;

  int last_message_seq_ = -1;
  float message_timer_ = 0.0f;
  std::string shown_message_;
  bool finished_ = false;
  // 正/背面是独立的视觉状态：左右移动只平移，不应把背面强制换成正面。
  // 向上进入背面，向下回到正面，左右与横向交互都保持原状态。
  bool chef_back_view_ = false;
  // 走路挤压动画的相位，静止时不推进。
  float walk_phase_ = 0.0f;
  // 界面动画时钟。暂停和摆位时冻结，预警闪烁不会偷偷计时。
  float visual_time_ = 0.0f;
  // 只插值绘制位置；逻辑位置、碰撞与交互仍始终按格子即时结算。
  int move_from_x_ = -1;
  int move_from_y_ = -1;
  float move_progress_ = 1.0f;
  int last_cell_x_ = -1;
  int last_cell_y_ = -1;
  bool stove_warning_active_ = false;
  bool order_warning_active_ = false;
  // 诊断用：CK_FOCUS_PROBE 打开时，角色每换一格就打一行到 stderr，
  // 用来在真实按键下核对步数与方向，而不是只看截图猜。
  int probe_x_ = -1;
  int probe_y_ = -1;

  // 开局布置的拖拽状态。dragging_ 为真时世界不推进，玩家可以从容摆位。
  bool dragging_ = false;
  int drag_row_y_ = -1;
  int drag_from_index_ = -1;
  int drag_to_index_ = -1;
  cocos2d::Vec2 drag_point_;
  // 拖动期间被按住的那个工位，用来画影子。
  int drag_hold_x_ = -1;
  int drag_hold_y_ = -1;

  float tile_size_ = 48.0f;
  // 一格在纵向的投影边长。斜俯视下纵向被压缩，不等于 tile_size_。
  float tile_h_ = 48.0f;
  cocos2d::Vec2 board_origin_;
};

#endif  // COOKED_KITCHEN_GAME_SCENE_H_
