#ifndef COOKED_KITCHEN_ART_H_
#define COOKED_KITCHEN_ART_H_

#include <string>

#include "cocos2d.h"
#include "core/game_types.h"

// 程序化绘图。项目没有美术资源，所有画面元素都用 DrawNode 的图元拼出来。
// 这里集中放基础图元与图标，场景层只负责摆放位置。
namespace art {

// ---------------------------------------------------------------------------
// B 方案配色。整套界面只用这一组颜色，保证同色系：
// 暖棕做底、奶油做面、琥珀做强调，绿色只留给"进度正常"。
// ---------------------------------------------------------------------------
struct Theme {
  static const cocos2d::Color4F kBackdropTop;     // 画面外围：上
  static const cocos2d::Color4F kBackdropBottom;  // 画面外围：下
  static const cocos2d::Color4F kWood;            // 木框主色
  static const cocos2d::Color4F kWoodLight;       // 木框受光边
  static const cocos2d::Color4F kWoodDark;        // 木框背光边
  static const cocos2d::Color4F kHudFill;         // 状态栏底
  static const cocos2d::Color4F kHudEdge;         // 状态栏奶油描边
  static const cocos2d::Color4F kHudTrack;        // 状态栏进度条槽
  static const cocos2d::Color4F kCream;           // 奶油色（订单面板）
  static const cocos2d::Color4F kCreamCard;       // 订单卡片
  static const cocos2d::Color4F kCreamEdge;       // 卡片描边
  static const cocos2d::Color4F kAmber;           // 琥珀强调
  static const cocos2d::Color4F kAmberDeep;       // 琥珀压暗
  static const cocos2d::Color4F kInk;             // 深棕文字
  static const cocos2d::Color4F kInkSoft;         // 次要文字
  static const cocos2d::Color4F kGreen;           // 进度绿
  static const cocos2d::Color4F kRed;             // 警示红
  static const cocos2d::Color4F kFloorLight;      // 地砖亮
  static const cocos2d::Color4F kFloorDark;       // 地砖暗
  static const cocos2d::Color4F kGrout;           // 地砖缝
  static const cocos2d::Color4F kBrick;           // 墙面砖
  static const cocos2d::Color4F kBrickAlt;        // 墙面砖（隔层压暗）
  static const cocos2d::Color4F kBrickSeam;       // 墙面砖缝
  static const cocos2d::Color4F kPaper;           // 便签纸
  static const cocos2d::Color4F kPaperEdge;       // 便签纸描边
};

// 画面外围的暖色渐变底（上深下浅）。游戏内用这一套。
void AddBackdrop(cocos2d::Node* parent);

// 任意纯色底。
void AddSolidBackdrop(cocos2d::Node* parent, const cocos2d::Color4F& color);

// 菜单、选关、结算三页的底色。默认燕麦米；设环境变量 CK_BG=#RRGGBB 可临时换色对比。
void AddMenuBackdrop(cocos2d::Node* parent);

// 圆角矩形。DrawNode 没有现成实现，用多边形近似四角圆弧。
// 尺寸非法（宽高为负或含 NaN）时直接返回，避免把垃圾三角形送进显卡。
void RoundRect(cocos2d::DrawNode* node, const cocos2d::Vec2& origin,
               const cocos2d::Size& size, float radius, const cocos2d::Color4F& fill);

// 圆角矩形的描边。用分段线段画，粗细不受 setLineWidth 影响。
void RoundRectFrame(cocos2d::DrawNode* node, const cocos2d::Vec2& origin,
                    const cocos2d::Size& size, float radius,
                    const cocos2d::Color4F& color, float width);

// 圆角矩形的柔和投影：三层由外到内叠，边缘是渐隐的。
// offset 用来把影子往右下偏，和全场"光从左上来"的方向一致。
void SoftShadow(cocos2d::DrawNode* node, const cocos2d::Vec2& origin,
                const cocos2d::Size& size, float radius, float alpha,
                const cocos2d::Vec2& offset = cocos2d::Vec2(0.0f, -6.0f));

// 椭圆。借 drawSolidCircle 的缩放参数实现。
void Ellipse(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float rx, float ry,
             const cocos2d::Color4F& fill);

// 圆弧。a0 到 a1 为角度（度），width 为线宽。
void Arc(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float radius, float a0,
         float a1, float width, const cocos2d::Color4F& color, int segments = 20);

// 椭圆形的柔和投影，中心压在物体落脚点上。
void GroundShadow(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float rx, float ry,
                  float alpha);

// 立体台面。foot 是台子在地面上的中心点，height 是可见厚度。
// shadow 与 body 分开传，方便控制投影压在角色脚下还是台面之下。
// trim 非透明时，在顶面四边压一圈描边色（灶台、出餐口用金边）。
extern const float kCounterTopRatio;

void Counter(cocos2d::DrawNode* shadow, cocos2d::DrawNode* body, const cocos2d::Vec2& foot,
             float size, float height, const cocos2d::Color4F& top,
             const cocos2d::Color4F& trim = cocos2d::Color4F(0, 0, 0, 0));

// 纵向透视。设定棋盘的远端（屏幕上方）与近端（屏幕下方）的 y 坐标，
// 之后 Counter / Character 按脚点位置做近大远小。
// 参考 Kitchen-Chaos 的相机（FOV 20°、俯角 46°）反推，画面上下差约 6%。
// 不调用时全部按 1.0 处理，等价于正交投影。
void SetDepthRange(float far_y, float near_y);

// 某个脚点高度的透视系数：远端约 0.968、近端约 1.032、中值 1.0。
float DepthFactor(float foot_y);

// 食材图标。center 为中心，size 为外接方框边长。
void IngredientIcon(cocos2d::DrawNode* node, kitchen::IngredientType type,
                    kitchen::ProcessState state, const cocos2d::Vec2& center, float size);

// 成品菜图标。
void DishIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float size);

// 工位功能图标。
void StationIcon(cocos2d::DrawNode* node, kitchen::StationType type,
                 const cocos2d::Vec2& center, float size);

// 灶台上的平底锅。加热时垫在食材下面，空台时不出。
void PanIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float size);

// 汤锅。挂在墙上或放在台面上做装饰。
void PotIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float size);

// 一摞盘子。
void PlateStackIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float size);

// 盆栽。窗台上那一棵。
void PlantIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float size);

// 窗：木框 + 窗外天光。origin 是窗框左下角。
void WindowIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& origin,
                const cocos2d::Size& size);

// 烤炉小图标。菜谱便签与订单卡片里表示"要加热"。
void OvenIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float size);

// 设置齿轮。
void GearIcon(cocos2d::DrawNode* node, const cocos2d::Vec2& center, float radius,
              const cocos2d::Color4F& color);

// 角色。foot 为脚下中心，size 为身高基准，squash 为走动挤压系数（1.0 静止）。
// carrying 为真时在胸前画一只红色托盘，返回托盘中心（场景层把手上物品画在这里）；
// 空手时返回 Vec2::ZERO。
cocos2d::Vec2 Character(cocos2d::DrawNode* node, const cocos2d::Vec2& foot, float size,
                        kitchen::Direction facing, float squash, bool carrying);

// 食材与加工状态的中文名，界面统一从这里取。
std::string IngredientName(kitchen::IngredientType type);
std::string ProcessName(kitchen::ProcessState state);
std::string StationName(kitchen::StationType type);

// 工位顶面的主色。
cocos2d::Color4F StationTopColor(kitchen::StationType type);

// 工位顶面的描边色。透明表示不描边。
cocos2d::Color4F StationTrimColor(kitchen::StationType type);

// ---------------------------------------------------------------------------
// 贴图层。Resources/art/<name>.png 存在就用贴图，缺图时返回 nullptr，
// 调用方回退到上面的代码绘制，两条路可以逐项混用。
// ---------------------------------------------------------------------------

// 贴图文件在不在。
bool SpriteAvailable(const std::string& name);

// 等比缩放塞进 box（不拉伸），返回的 Sprite 已经按 box 缩好。
cocos2d::Sprite* MakeSprite(const std::string& name, const cocos2d::Size& box);

// 拉伸到 size（地砖、砖墙这类要铺满格子的贴图用）。
cocos2d::Sprite* MakeStretchedSprite(const std::string& name, const cocos2d::Size& size);

// 工位贴图名：取料口按食材分，其余按类型。找不到对应贴图返回空串。
std::string StationSpriteName(kitchen::StationType type,
                              kitchen::IngredientType ingredient);

// 食材贴图名（按食材 + 加工状态）。没有对应贴图返回空串。
std::string IngredientSpriteName(kitchen::IngredientType type, kitchen::ProcessState state);

// 在 parent 上放一个食材：优先贴图，缺图时画进 fallback 这个 DrawNode。
void PlaceIngredient(cocos2d::Node* parent, cocos2d::DrawNode* fallback,
                     kitchen::IngredientType type, kitchen::ProcessState state,
                     const cocos2d::Vec2& center, float size);

// 九宫格面板。cocos/ui 没有编进 libcocos2d，这里用 9 张精灵自己拼：
// 四角按原始比例贴，边缘和中心各自拉伸，圆角不会被拉变形。
// corner 是四角在屏幕上的边长；ratio 是圆角在贴图短边里占的比例。
// tint 用来整体压暗贴图（比如浅色木条压成深棕，才衬得住奶油色文字）。
cocos2d::Node* MakeNineSlice(const std::string& name, const cocos2d::Size& size, float corner,
                             float ratio = 0.22f,
                             const cocos2d::Color3B& tint = cocos2d::Color3B::WHITE);

}  // namespace art

#endif  // COOKED_KITCHEN_ART_H_
