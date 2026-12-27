#include "art.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

USING_NS_CC;

namespace art {
namespace {

constexpr float kPi = 3.14159265358979f;

Color4F Shade(const Color4F& c, float factor) {
  return Color4F(std::min(1.0f, c.r * factor), std::min(1.0f, c.g * factor),
                 std::min(1.0f, c.b * factor), c.a);
}

Color4F WithAlpha(const Color4F& c, float alpha) {
  return Color4F(c.r, c.g, c.b, alpha);
}

// 圆角矩形的轮廓点，逆时针。corner 段数越多越圆。
std::vector<Vec2> RoundRectPoints(const Vec2& origin, const Size& size, float radius,
                                  int corner_segments) {
  const float max_radius = std::min(size.width, size.height) * 0.5f;
  const float r = std::max(0.0f, std::min(radius, max_radius));
  std::vector<Vec2> pts;
  pts.reserve(static_cast<size_t>(corner_segments) * 4);

  // 四个圆心：右下、右上、左上、左下，按逆时针顺序衔接。
  const Vec2 centers[4] = {
      Vec2(origin.x + size.width - r, origin.y + r),
      Vec2(origin.x + size.width - r, origin.y + size.height - r),
      Vec2(origin.x + r, origin.y + size.height - r),
      Vec2(origin.x + r, origin.y + r),
  };
  const float start_angle[4] = {-90.0f, 0.0f, 90.0f, 180.0f};

  for (int c = 0; c < 4; ++c) {
    for (int s = 0; s <= corner_segments; ++s) {
      const float t = static_cast<float>(s) / static_cast<float>(corner_segments);
      const float a = (start_angle[c] + 90.0f * t) * kPi / 180.0f;
      pts.push_back(Vec2(centers[c].x + std::cos(a) * r, centers[c].y + std::sin(a) * r));
    }
  }
  return pts;
}

// 尺寸是否可用。NaN 与负数都算不可用：这种矩形一旦送进 drawPolygon，
// 三角剖分会算出无穷大的顶点，整屏会被一块纯色三角形糊住。
bool ValidRect(const Vec2& origin, const Size& size, float radius) {
  return std::isfinite(origin.x) && std::isfinite(origin.y) &&
         std::isfinite(size.width) && std::isfinite(size.height) &&
         std::isfinite(radius) && size.width > 0.0f && size.height > 0.0f;
}

// 三角形填充。
void Tri(DrawNode* node, const Vec2& a, const Vec2& b, const Vec2& c, const Color4F& color) {
  const Vec2 verts[3] = {a, b, c};
  node->drawPolygon(verts, 3, color, 0.0f, Color4F(0, 0, 0, 0));
}

// 四边形填充。
void Quad(DrawNode* node, const Vec2& a, const Vec2& b, const Vec2& c, const Vec2& d,
          const Color4F& color) {
  const Vec2 verts[4] = {a, b, c, d};
  node->drawPolygon(verts, 4, color, 0.0f, Color4F(0, 0, 0, 0));
}

// 纵向透视的上下文。场景在布局完成后调 SetDepthRange 一次性写入，
// 之后的图元按脚点高度查这两个值。没设过就恒返回 1.0。
float g_depth_far = 0.0f;
float g_depth_near = 0.0f;
bool g_depth_on = false;

// 远端 0.968、近端 1.032。差值 6.4%，来自相机 FOV 20°、俯角 46° 的估算：
// 视距约 30 单位、棋盘纵深按格子数铺开，画面上下两端的透视缩放比就在这个量级。
constexpr float kDepthScaleFar = 0.968f;
constexpr float kDepthScaleNear = 1.032f;

}  // namespace

// ---------------------------------------------------------------------------
// 主题色
// ---------------------------------------------------------------------------
const Color4F Theme::kBackdropTop(0.110f, 0.078f, 0.058f, 1.0f);
const Color4F Theme::kBackdropBottom(0.205f, 0.142f, 0.100f, 1.0f);
const Color4F Theme::kWood(0.560f, 0.400f, 0.260f, 1.0f);
const Color4F Theme::kWoodLight(0.760f, 0.580f, 0.400f, 1.0f);
const Color4F Theme::kWoodDark(0.340f, 0.235f, 0.155f, 1.0f);
const Color4F Theme::kHudFill(0.235f, 0.160f, 0.110f, 0.97f);
const Color4F Theme::kHudEdge(0.930f, 0.870f, 0.760f, 1.0f);
const Color4F Theme::kHudTrack(0.380f, 0.270f, 0.195f, 1.0f);
const Color4F Theme::kCream(0.965f, 0.925f, 0.845f, 1.0f);
const Color4F Theme::kCreamCard(0.992f, 0.975f, 0.930f, 1.0f);
const Color4F Theme::kCreamEdge(0.860f, 0.800f, 0.700f, 1.0f);
const Color4F Theme::kAmber(0.960f, 0.690f, 0.250f, 1.0f);
const Color4F Theme::kAmberDeep(0.850f, 0.560f, 0.160f, 1.0f);
const Color4F Theme::kInk(0.290f, 0.200f, 0.130f, 1.0f);
const Color4F Theme::kInkSoft(0.560f, 0.450f, 0.340f, 1.0f);
const Color4F Theme::kGreen(0.450f, 0.720f, 0.360f, 1.0f);
const Color4F Theme::kRed(0.900f, 0.340f, 0.290f, 1.0f);
const Color4F Theme::kFloorLight(0.935f, 0.900f, 0.835f, 1.0f);
const Color4F Theme::kFloorDark(0.870f, 0.830f, 0.760f, 1.0f);
const Color4F Theme::kGrout(0.700f, 0.640f, 0.560f, 1.0f);
const Color4F Theme::kBrick(0.700f, 0.450f, 0.310f, 1.0f);
const Color4F Theme::kBrickAlt(0.640f, 0.400f, 0.275f, 1.0f);
const Color4F Theme::kBrickSeam(0.470f, 0.290f, 0.200f, 1.0f);
const Color4F Theme::kPaper(0.975f, 0.945f, 0.875f, 1.0f);
const Color4F Theme::kPaperEdge(0.800f, 0.720f, 0.600f, 1.0f);

void SetDepthRange(float far_y, float near_y) {
  g_depth_far = far_y;
  g_depth_near = near_y;
  g_depth_on = (near_y - far_y) > 1.0f;
}

float DepthFactor(float foot_y) {
  if (!g_depth_on) {
    return 1.0f;
  }
  float t = (foot_y - g_depth_far) / (g_depth_near - g_depth_far);
  t = std::max(0.0f, std::min(1.0f, t));
  return kDepthScaleFar + (kDepthScaleNear - kDepthScaleFar) * t;
}

void AddBackdrop(Node* parent) {
  if (parent == nullptr) {
    return;
  }
  const Size visible = Director::getInstance()->getVisibleSize();
  DrawNode* bg = DrawNode::create();
  const int bands = 32;
  for (int i = 0; i < bands; ++i) {
    const float t0 = static_cast<float>(i) / bands;
    const float t1 = static_cast<float>(i + 1) / bands;
    bg->drawSolidRect(Vec2(0, visible.height * t0), Vec2(visible.width, visible.height * t1 + 1),
                      Color4F(Theme::kBackdropTop.r +
                                  (Theme::kBackdropBottom.r - Theme::kBackdropTop.r) * t0,
                              Theme::kBackdropTop.g +
                                  (Theme::kBackdropBottom.g - Theme::kBackdropTop.g) * t0,
                              Theme::kBackdropTop.b +
                                  (Theme::kBackdropBottom.b - Theme::kBackdropTop.b) * t0,
                              1.0f));
  }
  parent->addChild(bg);
}

void AddSolidBackdrop(Node* parent, const Color4F& color) {
  if (parent == nullptr) {
    return;
  }
  const Size visible = Director::getInstance()->getVisibleSize();
  DrawNode* bg = DrawNode::create();
  bg->drawSolidRect(Vec2::ZERO, Vec2(visible.width, visible.height), color);
  parent->addChild(bg);
}

void AddMenuBackdrop(Node* parent) {
  if (parent == nullptr) {
    return;
  }
  const Size visible = Director::getInstance()->getVisibleSize();

  // 有厨房场景贴图就铺满整屏，再盖一层暖白薄纱把背景压下去，界面卡片才立得住。
  // CK_VEIL=0~1 可以临时改薄纱浓度，方便对比。
  Sprite* scene = MakeStretchedSprite("menu_bg", visible);
  if (scene != nullptr) {
    scene->setPosition(Vec2(visible.width * 0.5f, visible.height * 0.5f));
    parent->addChild(scene);

    float veil_alpha = 0.34f;
    if (const char* env = std::getenv("CK_VEIL")) {
      const float parsed = static_cast<float>(std::atof(env));
      if (parsed >= 0.0f && parsed <= 1.0f) {
        veil_alpha = parsed;
      }
    }
    DrawNode* veil = DrawNode::create();
    veil->drawSolidRect(Vec2::ZERO, Vec2(visible.width, visible.height),
                        Color4F(1.0f, 0.972f, 0.925f, veil_alpha));
    parent->addChild(veil);
    return;
  }

  // 没有场景贴图时退回纯色底。CK_BG=#RRGGBB 可以临时换色，方便挑底色时对比。
  Color4F color(0.914f, 0.875f, 0.808f, 1.0f);
  if (const char* env = std::getenv("CK_BG")) {
    unsigned int r = 0;
    unsigned int g = 0;
    unsigned int b = 0;
    if (env[0] == '#' && std::strlen(env) == 7 &&
        std::sscanf(env + 1, "%2x%2x%2x", &r, &g, &b) == 3) {
      color = Color4F(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
    }
  }
  AddSolidBackdrop(parent, color);
}

void RoundRect(DrawNode* node, const Vec2& origin, const Size& size, float radius,
               const Color4F& fill) {
  if (node == nullptr || !ValidRect(origin, size, radius)) {
    return;
  }
  const float max_radius = std::min(size.width, size.height) * 0.5f;
  const float r = std::max(0.0f, std::min(radius, max_radius));

  // 按下、右、上、左四条边拆开画：每条边一个梯形（矩形减去两角的四分之一圆），
  // 每个角再补一个扇形。所有面都是凸的且互不重叠，不会像整体扇形那样
  // 在共线的圆角接缝上剖出反向三角形。drawPolygon 只用来画 3/4 顶点的小凸片。
  auto fill_poly = [&](const Vec2* verts, int n) {
    node->drawPolygon(verts, n, fill, 0.0f, Color4F(0, 0, 0, 0));
  };

  // 中间的十字矩形
  const Vec2 core[4] = {
      Vec2(origin.x + r, origin.y),
      Vec2(origin.x + size.width - r, origin.y),
      Vec2(origin.x + size.width - r, origin.y + size.height),
      Vec2(origin.x + r, origin.y + size.height),
  };
  fill_poly(core, 4);
  // 左右两侧的竖条（补上下两角之间的缺口）
  const Vec2 left[4] = {
      Vec2(origin.x, origin.y + r),
      Vec2(origin.x + r, origin.y + r),
      Vec2(origin.x + r, origin.y + size.height - r),
      Vec2(origin.x, origin.y + size.height - r),
  };
  fill_poly(left, 4);
  const Vec2 right[4] = {
      Vec2(origin.x + size.width - r, origin.y + r),
      Vec2(origin.x + size.width, origin.y + r),
      Vec2(origin.x + size.width, origin.y + size.height - r),
      Vec2(origin.x + size.width - r, origin.y + size.height - r),
  };
  fill_poly(right, 4);

  // 四个角：以角心为扇心，从外到内画扇形
  const Vec2 corners[4] = {
      Vec2(origin.x + r, origin.y + r),
      Vec2(origin.x + size.width - r, origin.y + r),
      Vec2(origin.x + size.width - r, origin.y + size.height - r),
      Vec2(origin.x + r, origin.y + size.height - r),
  };
  const float begin[4] = {180.0f, 270.0f, 0.0f, 90.0f};
  const int segments = 5;
  for (int c = 0; c < 4; ++c) {
    Vec2 prev(corners[c].x + std::cos(begin[c] * kPi / 180.0f) * r,
              corners[c].y + std::sin(begin[c] * kPi / 180.0f) * r);
    for (int i = 1; i <= segments; ++i) {
      const float a = (begin[c] + 90.0f * static_cast<float>(i) / segments) * kPi / 180.0f;
      const Vec2 cur(corners[c].x + std::cos(a) * r, corners[c].y + std::sin(a) * r);
      const Vec2 tri[3] = {corners[c], prev, cur};
      fill_poly(tri, 3);
      prev = cur;
    }
  }
}

void RoundRectFrame(DrawNode* node, const Vec2& origin, const Size& size, float radius,
                    const Color4F& color, float width) {
  if (node == nullptr || !ValidRect(origin, size, radius) || !(width > 0.0f)) {
    return;
  }
  const std::vector<Vec2> pts = RoundRectPoints(origin, size, radius, 5);
  for (size_t i = 0; i < pts.size(); ++i) {
    const Vec2& from = pts[i];
    const Vec2& to = pts[(i + 1) % pts.size()];
    node->drawSegment(from, to, width * 0.5f, color);
  }
}

void SoftShadow(DrawNode* node, const Vec2& origin, const Size& size, float radius, float alpha,
                const Vec2& offset) {
  if (node == nullptr || !ValidRect(origin, size, radius) || !(alpha > 0.0f)) {
    return;
  }
  // 三层由外到内：外圈最淡、最宽，往里逐层收紧加深。
  // 单层投影的边缘是硬边，垫在浅色面板下面会像贴了一块深色胶布。
  for (int i = 0; i < 3; ++i) {
    const float grow = 3.0f * static_cast<float>(i + 1);
    const float a = alpha * (0.26f - 0.07f * static_cast<float>(i));
    RoundRect(node, origin + offset - Vec2(grow, grow),
              Size(size.width + grow * 2.0f, size.height + grow * 2.0f), radius + grow,
              Color4F(0.05f, 0.03f, 0.02f, a));
  }
}

void Ellipse(DrawNode* node, const Vec2& center, float rx, float ry, const Color4F& fill) {
  if (node == nullptr || !(rx > 0.0f) || !(ry > 0.0f)) {
    return;
  }
  node->drawSolidCircle(center, 1.0f, 0.0f, 28, rx, ry, fill);
}

void Arc(DrawNode* node, const Vec2& center, float radius, float a0, float a1, float width,
         const Color4F& color, int segments) {
  if (node == nullptr || !(radius > 0.0f) || !(width > 0.0f)) {
    return;
  }
  if (segments < 2) {
    segments = 2;
  }
  Vec2 prev = center + Vec2(std::cos(a0 * kPi / 180.0f), std::sin(a0 * kPi / 180.0f)) * radius;
  for (int i = 1; i <= segments; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(segments);
    const float a = (a0 + (a1 - a0) * t) * kPi / 180.0f;
    const Vec2 cur = center + Vec2(std::cos(a), std::sin(a)) * radius;
    node->drawSegment(prev, cur, width * 0.5f, color);
    prev = cur;
  }
}

void GroundShadow(DrawNode* node, const Vec2& center, float rx, float ry, float alpha) {
  // 三层由外到内叠加，边缘柔和一些。
  Ellipse(node, center, rx, ry, Color4F(0.05f, 0.03f, 0.02f, alpha * 0.35f));
  Ellipse(node, center, rx * 0.78f, ry * 0.78f, Color4F(0.05f, 0.03f, 0.02f, alpha * 0.55f));
  Ellipse(node, center, rx * 0.52f, ry * 0.52f, Color4F(0.05f, 0.03f, 0.02f, alpha * 0.75f));
}

// 顶面高与宽的比例。
//
// 这个数是从 Kenney CC0「isometric-blocks」里量出来的：取一个立方体，
// 包围盒 96x105，顶面菱形高 48（正好是宽的一半）、立面高 57（宽的 0.59）。
// 也就是标准 2:1 等距方块。之前用的 0.60 让顶面比正面还抢眼，
// 整块工位看起来像一张竖起来的卡片，不像一个柜子。
const float kCounterTopRatio = 0.50f;

void Counter(DrawNode* shadow, DrawNode* body, const Vec2& foot, float size, float height,
             const Color4F& top, const Color4F& trim) {
  const float half = size * 0.5f;
  // 越靠屏幕下方离眼睛越近，顶面进深和台身高度都跟着放大一点点。
  const float depth = DepthFactor(foot.y);
  const float top_h = size * kCounterTopRatio * depth;
  const float top_y = foot.y + height * depth;
  const float face_bottom = foot.y + size * 0.02f;

  if (shadow != nullptr) {
    // 光从左上来：先铺一层往右下偏的软影，再压一层贴地的接触影。
    // 两层叠起来才有「东西是立在板上」的感觉，单层椭圆看着像贴纸。
    GroundShadow(shadow, Vec2(foot.x + size * 0.20f, foot.y + size * 0.02f - size * 0.13f),
                 half * 1.16f, half * 0.44f, 0.26f);
    GroundShadow(shadow, Vec2(foot.x + size * 0.06f, foot.y + size * 0.02f),
                 half * 1.04f, half * 0.30f, 0.52f);
  }

  // 台身正面画成一个底宽顶窄的梯形：脚底下那一线离眼睛最近，
  // 所以是最宽的一条边。之前的实现反过来了（底窄顶宽），
  // 等于把透视倒着画，是"没有体积"最直接的一个来源。
  const float inset = size * 0.045f;
  const float bx0 = foot.x - half;
  const float bx1 = foot.x + half;
  const float tx0 = foot.x - half + inset;
  const float tx1 = foot.x + half - inset;
  Quad(body, Vec2(bx0, face_bottom), Vec2(bx1, face_bottom), Vec2(tx1, top_y),
       Vec2(tx0, top_y), Shade(top, 0.56f));

  // 台沿往下一线阴影：顶面探出来，挡住了一点正面上缘。
  const float lip = size * 0.058f;
  Quad(body, Vec2(tx0, top_y), Vec2(tx1, top_y), Vec2(tx1, top_y - lip),
       Vec2(tx0, top_y - lip), Shade(top, 0.40f));

  // 正面中段一条横向分缝，避免台身是一整块死色。
  const float seam_y = face_bottom + (top_y - face_bottom) * 0.54f;
  const float seam_h = std::max(1.0f, size * 0.020f);
  const float seam_in = inset * 0.7f;
  Quad(body, Vec2(bx0 + seam_in, seam_y), Vec2(bx1 - seam_in, seam_y),
       Vec2(bx1 - seam_in, seam_y + seam_h), Vec2(bx0 + seam_in, seam_y + seam_h),
       Shade(top, 0.44f));

  // 踢脚：底部一条更深的窄带，落地感来源。
  const float kick_h = size * 0.085f;
  Quad(body, Vec2(bx0, face_bottom), Vec2(bx1, face_bottom),
       Vec2(bx1, face_bottom + kick_h), Vec2(bx0, face_bottom + kick_h), Shade(top, 0.32f));
  // 接地线再压一道几乎全黑的窄边，把台子和地板切开。
  Quad(body, Vec2(bx0, face_bottom), Vec2(bx1, face_bottom),
       Vec2(bx1, face_bottom + kick_h * 0.32f), Vec2(bx0, face_bottom + kick_h * 0.32f),
       Color4F(0.0f, 0.0f, 0.0f, 0.17f));

  // 正对视角看不到真正的侧面，用左右两条极窄的边把轮廓从地板色里挑出来：
  // 左缘受光提亮，右缘背光压暗。两侧都按台身的梯形斜度走，不是竖直的。
  const float edge_w = std::max(1.5f, size * 0.018f);
  Quad(body, Vec2(bx0, face_bottom), Vec2(bx0 + edge_w, face_bottom),
       Vec2(tx0 + edge_w, top_y), Vec2(tx0, top_y), Shade(top, 1.16f));
  Quad(body, Vec2(bx1 - edge_w, face_bottom), Vec2(bx1, face_bottom),
       Vec2(tx1, top_y), Vec2(tx1 - edge_w, top_y), Shade(top, 0.36f));

  // 顶面：上窄下宽的梯形，下边与正面顶边严丝合缝地接上。
  // taper 决定往后收多少，0.16 约合每边 9°，是从 46° 俯角看一个方台面的样子。
  const Color4F top_surface = Shade(top, 0.95f);
  const float taper = size * 0.16f;
  const float ux0 = tx0 + taper;
  const float ux1 = tx1 - taper;
  const float uy = top_y + top_h;
  Quad(body, Vec2(tx0, top_y), Vec2(tx1, top_y), Vec2(ux1, uy), Vec2(ux0, uy), top_surface);

  const float e = std::max(1.0f, size * 0.026f);
  // 顶面左右两条斜边压暗，读作台面的厚度。
  Quad(body, Vec2(tx0, top_y), Vec2(tx0 + e, top_y), Vec2(ux0 + e, uy), Vec2(ux0, uy),
       Shade(top_surface, 0.60f));
  Quad(body, Vec2(tx1 - e, top_y), Vec2(tx1, top_y), Vec2(ux1, uy), Vec2(ux1 - e, uy),
       Shade(top, 0.54f));
  // 近端下沿一条亮边：台面边缘迎着光。
  Quad(body, Vec2(tx0, top_y), Vec2(tx1, top_y), Vec2(tx1 - e, top_y + e),
       Vec2(tx0 + e, top_y + e), Shade(top_surface, 1.20f));
  // 远端上沿压暗：台子靠着墙，墙根有环境遮蔽，往后应该暗下去。
  Quad(body, Vec2(ux0, uy - e), Vec2(ux1, uy - e), Vec2(ux1, uy), Vec2(ux0, uy),
       Shade(top_surface, 0.70f));
  // 顶面中段一层很淡的柔光，避免大色块平得像贴纸。
  Quad(body, Vec2(tx0 + taper * 0.55f, top_y + top_h * 0.30f),
       Vec2(tx1 - taper * 0.55f, top_y + top_h * 0.30f),
       Vec2(ux1 - taper * 0.35f, top_y + top_h * 0.68f),
       Vec2(ux0 + taper * 0.35f, top_y + top_h * 0.68f),
       Color4F(1.0f, 1.0f, 1.0f, 0.08f));

  // 描边色：顶面四边压一圈，把工位从地砖里拎出来。灶台、出餐口用金边。
  if (trim.a > 0.0f) {
    const float tw = std::max(1.5f, size * 0.030f);
    body->drawSegment(Vec2(tx0, top_y), Vec2(tx1, top_y), tw, Shade(trim, 0.90f));
    body->drawSegment(Vec2(tx1, top_y), Vec2(ux1, uy), tw, Shade(trim, 0.82f));
    body->drawSegment(Vec2(ux1, uy), Vec2(ux0, uy), tw, Shade(trim, 0.74f));
    body->drawSegment(Vec2(ux0, uy), Vec2(tx0, top_y), tw, trim);
  }
}

void IngredientIcon(DrawNode* node, kitchen::IngredientType type, kitchen::ProcessState state,
                    const Vec2& center, float size) {
  const float r = size * 0.5f;
  // 食材落在台面上的投影
  Ellipse(node, Vec2(center.x, center.y - r * 0.72f), r * 0.84f, r * 0.24f,
          Color4F(0.05f, 0.03f, 0.02f, 0.30f));
  const bool chopped = state == kitchen::ProcessState::kChopped;
  const bool cooked = state == kitchen::ProcessState::kCooked;
  const bool burnt = state == kitchen::ProcessState::kBurnt;

  // 烧焦后整体压暗，熟了的稍微加深一点。
  float tone = 1.0f;
  if (burnt) {
    tone = 0.32f;
  } else if (cooked) {
    tone = 0.86f;
  }

  switch (type) {
    case kitchen::IngredientType::kTomato: {
      const Color4F body = Shade(Color4F(0.88f, 0.24f, 0.20f, 1.0f), tone);
      Ellipse(node, Vec2(center.x, center.y - r * 0.08f), r * 0.82f, r * 0.76f, body);
      // 高光
      Ellipse(node, Vec2(center.x - r * 0.28f, center.y + r * 0.22f), r * 0.20f, r * 0.15f,
              Color4F(1.0f, 1.0f, 1.0f, 0.30f));
      // 蒂
      const Color4F leaf = burnt ? Color4F(0.18f, 0.16f, 0.12f, 1.0f)
                                 : Color4F(0.28f, 0.62f, 0.28f, 1.0f);
      Tri(node, Vec2(center.x, center.y + r * 0.62f), Vec2(center.x - r * 0.30f, center.y + r * 0.92f),
          Vec2(center.x + r * 0.30f, center.y + r * 0.92f), leaf);
      break;
    }
    case kitchen::IngredientType::kLettuce: {
      const Color4F body = Shade(Color4F(0.42f, 0.74f, 0.34f, 1.0f), tone);
      // 三片叶子叠成波浪
      for (int i = -1; i <= 1; ++i) {
        const float off = static_cast<float>(i) * r * 0.34f;
        Ellipse(node, Vec2(center.x + off, center.y + r * 0.10f), r * 0.46f, r * 0.58f,
                Shade(body, 0.86f + 0.14f * static_cast<float>(i + 1)));
      }
      Ellipse(node, Vec2(center.x, center.y - r * 0.24f), r * 0.58f, r * 0.34f,
              Shade(body, 0.72f));
      break;
    }
    case kitchen::IngredientType::kMeat: {
      const Color4F body = Shade(Color4F(0.72f, 0.36f, 0.28f, 1.0f), tone);
      RoundRect(node, Vec2(center.x - r * 0.86f, center.y - r * 0.62f),
                Size(r * 1.72f, r * 1.24f), r * 0.34f, body);
      // 肥肉纹路
      const Color4F fat = burnt ? Color4F(0.30f, 0.24f, 0.20f, 1.0f)
                                : Color4F(0.94f, 0.82f, 0.74f, 0.85f);
      node->drawSegment(Vec2(center.x - r * 0.52f, center.y + r * 0.10f),
                        Vec2(center.x + r * 0.30f, center.y + r * 0.30f), r * 0.09f, fat);
      node->drawSegment(Vec2(center.x - r * 0.30f, center.y - r * 0.30f),
                        Vec2(center.x + r * 0.52f, center.y - r * 0.12f), r * 0.07f, fat);
      break;
    }
    case kitchen::IngredientType::kBread: {
      const Color4F body = Shade(Color4F(0.86f, 0.66f, 0.36f, 1.0f), tone);
      RoundRect(node, Vec2(center.x - r * 0.82f, center.y - r * 0.58f),
                Size(r * 1.64f, r * 1.16f), r * 0.46f, body);
      // 表皮
      RoundRect(node, Vec2(center.x - r * 0.82f, center.y + r * 0.16f),
                Size(r * 1.64f, r * 0.42f), r * 0.30f, Shade(body, 0.78f));
      break;
    }
    case kitchen::IngredientType::kCheese: {
      const Color4F body = Shade(Color4F(0.96f, 0.82f, 0.34f, 1.0f), tone);
      // 楔形
      Quad(node, Vec2(center.x - r * 0.80f, center.y - r * 0.56f),
           Vec2(center.x + r * 0.80f, center.y - r * 0.56f),
           Vec2(center.x + r * 0.80f, center.y + r * 0.20f),
           Vec2(center.x - r * 0.80f, center.y + r * 0.62f), body);
      // 孔洞
      Ellipse(node, Vec2(center.x - r * 0.18f, center.y - r * 0.14f), r * 0.16f, r * 0.12f,
              Shade(body, 0.74f));
      Ellipse(node, Vec2(center.x + r * 0.34f, center.y + r * 0.10f), r * 0.11f, r * 0.09f,
              Shade(body, 0.74f));
      break;
    }
    default:
      break;
  }

  // 切好的食材加两道刀口。
  if (chopped) {
    const Color4F cut(0.10f, 0.10f, 0.12f, 0.55f);
    node->drawSegment(Vec2(center.x - r * 0.30f, center.y - r * 0.60f),
                      Vec2(center.x - r * 0.30f, center.y + r * 0.60f), r * 0.055f, cut);
    node->drawSegment(Vec2(center.x + r * 0.30f, center.y - r * 0.60f),
                      Vec2(center.x + r * 0.30f, center.y + r * 0.60f), r * 0.055f, cut);
  }
  // 烧焦加裂纹。
  if (burnt) {
    const Color4F crack(0.06f, 0.06f, 0.07f, 0.85f);
    node->drawSegment(Vec2(center.x - r * 0.40f, center.y + r * 0.30f),
                      Vec2(center.x + r * 0.10f, center.y - r * 0.10f), r * 0.07f, crack);
    node->drawSegment(Vec2(center.x + r * 0.10f, center.y - r * 0.10f),
                      Vec2(center.x + r * 0.42f, center.y - r * 0.44f), r * 0.07f, crack);
  }
}

void DishIcon(DrawNode* node, const Vec2& center, float size) {
  Ellipse(node, Vec2(center.x, center.y - size * 0.34f), size * 0.46f, size * 0.15f,
          Color4F(0.05f, 0.03f, 0.02f, 0.30f));
  const float r = size * 0.5f;
  // 盘子
  Ellipse(node, Vec2(center.x, center.y - r * 0.16f), r * 0.92f, r * 0.44f,
          Color4F(0.95f, 0.95f, 0.97f, 1.0f));
  Ellipse(node, Vec2(center.x, center.y - r * 0.10f), r * 0.72f, r * 0.32f,
          Color4F(0.80f, 0.82f, 0.87f, 1.0f));
  // 盘上的菜
  Ellipse(node, Vec2(center.x - r * 0.22f, center.y + r * 0.10f), r * 0.30f, r * 0.24f,
          Color4F(0.80f, 0.30f, 0.24f, 1.0f));
  Ellipse(node, Vec2(center.x + r * 0.20f, center.y + r * 0.06f), r * 0.26f, r * 0.22f,
          Color4F(0.44f, 0.74f, 0.36f, 1.0f));
  Ellipse(node, Vec2(center.x, center.y + r * 0.26f), r * 0.20f, r * 0.16f,
          Color4F(0.96f, 0.86f, 0.44f, 1.0f));
  // 热气
  const Color4F steam(1.0f, 1.0f, 1.0f, 0.28f);
  Arc(node, Vec2(center.x - r * 0.22f, center.y + r * 0.62f), r * 0.16f, 30.0f, 150.0f,
      r * 0.05f, steam, 8);
  Arc(node, Vec2(center.x + r * 0.24f, center.y + r * 0.72f), r * 0.14f, 30.0f, 150.0f,
      r * 0.05f, steam, 8);
}

void PlateStackIcon(DrawNode* node, const Vec2& center, float size) {
  const float r = size * 0.5f;
  Ellipse(node, Vec2(center.x, center.y - r * 0.74f), r * 0.78f, r * 0.22f,
          Color4F(0.05f, 0.03f, 0.02f, 0.26f));
  for (int i = 2; i >= 0; --i) {
    const float oy = static_cast<float>(i) * r * 0.22f;
    Ellipse(node, Vec2(center.x, center.y - r * 0.30f + oy), r * 0.74f, r * 0.27f,
            Color4F(0.95f, 0.95f, 0.97f, 1.0f));
    Ellipse(node, Vec2(center.x, center.y - r * 0.26f + oy), r * 0.54f, r * 0.17f,
            Color4F(0.80f, 0.82f, 0.87f, 1.0f));
  }
}

void PanIcon(DrawNode* node, const Vec2& center, float size) {
  const float r = size * 0.5f;
  Ellipse(node, Vec2(center.x, center.y - r * 0.30f), r * 0.88f, r * 0.26f,
          Color4F(0.05f, 0.03f, 0.02f, 0.28f));
  // 锅身与锅底
  Ellipse(node, Vec2(center.x, center.y - r * 0.12f), r * 0.86f, r * 0.38f,
          Color4F(0.17f, 0.17f, 0.20f, 1.0f));
  Ellipse(node, Vec2(center.x, center.y - r * 0.05f), r * 0.72f, r * 0.29f,
          Color4F(0.27f, 0.27f, 0.31f, 1.0f));
  // 锅把
  node->drawSegment(Vec2(center.x + r * 0.70f, center.y + r * 0.02f),
                    Vec2(center.x + r * 1.32f, center.y + r * 0.26f), r * 0.16f,
                    Color4F(0.20f, 0.20f, 0.24f, 1.0f));
}

void PotIcon(DrawNode* node, const Vec2& center, float size) {
  const float r = size * 0.5f;
  const Color4F pot(0.56f, 0.43f, 0.32f, 1.0f);
  const Color4F pot_dark(0.36f, 0.27f, 0.20f, 1.0f);
  // 锅身
  RoundRect(node, Vec2(center.x - r * 0.72f, center.y - r * 0.62f),
            Size(r * 1.44f, r * 0.86f), r * 0.16f, pot);
  // 锅身高光
  RoundRect(node, Vec2(center.x - r * 0.60f, center.y - r * 0.10f),
            Size(r * 1.20f, r * 0.14f), r * 0.06f, Shade(pot, 1.14f));
  // 锅盖
  Ellipse(node, Vec2(center.x, center.y + r * 0.28f), r * 0.76f, r * 0.20f, Shade(pot, 1.06f));
  // 盖钮
  node->drawSolidCircle(Vec2(center.x, center.y + r * 0.50f), r * 0.12f, 0.0f, 12, pot_dark);
  // 双耳
  node->drawSegment(Vec2(center.x - r * 0.72f, center.y + r * 0.02f),
                    Vec2(center.x - r * 0.98f, center.y + r * 0.06f), r * 0.12f, pot_dark);
  node->drawSegment(Vec2(center.x + r * 0.72f, center.y + r * 0.02f),
                    Vec2(center.x + r * 0.98f, center.y + r * 0.06f), r * 0.12f, pot_dark);
}

void PlantIcon(DrawNode* node, const Vec2& center, float size) {
  const float r = size * 0.5f;
  const Color4F leaf_a(0.36f, 0.62f, 0.30f, 1.0f);
  const Color4F leaf_b(0.48f, 0.74f, 0.38f, 1.0f);
  // 叶子
  Ellipse(node, Vec2(center.x - r * 0.30f, center.y + r * 0.36f), r * 0.22f, r * 0.42f, leaf_a);
  Ellipse(node, Vec2(center.x + r * 0.30f, center.y + r * 0.36f), r * 0.22f, r * 0.42f, leaf_a);
  Ellipse(node, Vec2(center.x, center.y + r * 0.52f), r * 0.24f, r * 0.50f, leaf_b);
  // 盆
  Quad(node, Vec2(center.x - r * 0.52f, center.y - r * 0.66f),
       Vec2(center.x + r * 0.52f, center.y - r * 0.66f),
       Vec2(center.x + r * 0.64f, center.y - r * 0.06f),
       Vec2(center.x - r * 0.64f, center.y - r * 0.06f),
       Color4F(0.76f, 0.44f, 0.26f, 1.0f));
  RoundRect(node, Vec2(center.x - r * 0.70f, center.y - r * 0.12f),
            Size(r * 1.40f, r * 0.18f), r * 0.06f, Color4F(0.84f, 0.52f, 0.32f, 1.0f));
}

void WindowIcon(DrawNode* node, const Vec2& origin, const Size& size) {
  if (node == nullptr || !ValidRect(origin, size, 0.0f)) {
    return;
  }
  const Color4F frame(0.58f, 0.40f, 0.26f, 1.0f);
  const Color4F frame_light(0.76f, 0.57f, 0.40f, 1.0f);
  // 外框
  RoundRect(node, origin, size, size.height * 0.06f, frame);
  // 玻璃：上亮下暖的三层天光
  const float inset = size.height * 0.09f;
  const Vec2 glass = origin + Vec2(inset, inset);
  const Size gs(size.width - inset * 2.0f, size.height - inset * 2.0f);
  RoundRect(node, glass, gs, gs.height * 0.04f, Color4F(0.99f, 0.95f, 0.84f, 1.0f));
  RoundRect(node, glass, Size(gs.width, gs.height * 0.62f), gs.height * 0.04f,
            Color4F(0.97f, 0.91f, 0.74f, 1.0f));
  // 远处的树影
  Ellipse(node, Vec2(glass.x + gs.width * 0.30f, glass.y + gs.height * 0.16f),
          gs.width * 0.34f, gs.height * 0.20f, Color4F(0.86f, 0.84f, 0.60f, 0.90f));
  Ellipse(node, Vec2(glass.x + gs.width * 0.72f, glass.y + gs.height * 0.12f),
          gs.width * 0.30f, gs.height * 0.16f, Color4F(0.82f, 0.82f, 0.58f, 0.90f));
  // 窗棂
  const float bar = std::max(2.0f, size.height * 0.05f);
  node->drawSolidRect(Vec2(glass.x + gs.width * 0.5f - bar * 0.5f, glass.y),
                      Vec2(glass.x + gs.width * 0.5f + bar * 0.5f, glass.y + gs.height), frame);
  node->drawSolidRect(Vec2(glass.x, glass.y + gs.height * 0.5f - bar * 0.5f),
                      Vec2(glass.x + gs.width, glass.y + gs.height * 0.5f + bar * 0.5f), frame);
  // 窗台
  RoundRect(node, Vec2(origin.x - size.width * 0.06f, origin.y - size.height * 0.10f),
            Size(size.width * 1.12f, size.height * 0.12f), size.height * 0.04f, frame_light);
}

void OvenIcon(DrawNode* node, const Vec2& center, float size) {
  const float r = size * 0.5f;
  // 炉体
  RoundRect(node, Vec2(center.x - r * 0.80f, center.y - r * 0.78f),
            Size(r * 1.60f, r * 1.56f), r * 0.18f, Color4F(0.44f, 0.46f, 0.52f, 1.0f));
  // 炉门
  RoundRect(node, Vec2(center.x - r * 0.58f, center.y - r * 0.62f),
            Size(r * 1.16f, r * 0.82f), r * 0.10f, Color4F(0.20f, 0.21f, 0.25f, 1.0f));
  // 炉窗里的火光
  RoundRect(node, Vec2(center.x - r * 0.46f, center.y - r * 0.52f),
            Size(r * 0.92f, r * 0.52f), r * 0.08f, Color4F(0.96f, 0.62f, 0.22f, 1.0f));
  // 把手
  node->drawSegment(Vec2(center.x - r * 0.50f, center.y + r * 0.32f),
                    Vec2(center.x + r * 0.50f, center.y + r * 0.32f), r * 0.10f,
                    Color4F(0.88f, 0.90f, 0.94f, 1.0f));
  // 旋钮
  node->drawSolidCircle(Vec2(center.x - r * 0.42f, center.y + r * 0.58f), r * 0.10f, 0.0f, 10,
                        Color4F(0.90f, 0.92f, 0.96f, 1.0f));
  node->drawSolidCircle(Vec2(center.x + r * 0.42f, center.y + r * 0.58f), r * 0.10f, 0.0f, 10,
                        Color4F(0.90f, 0.92f, 0.96f, 1.0f));
}

void GearIcon(DrawNode* node, const Vec2& center, float radius, const Color4F& color) {
  if (node == nullptr || !(radius > 0.0f)) {
    return;
  }
  const int teeth = 8;
  const float inner = radius * 0.76f;
  const float outer = radius;
  const float half = 11.0f;
  for (int i = 0; i < teeth; ++i) {
    const float a = (360.0f / static_cast<float>(teeth)) * static_cast<float>(i);
    const float a0 = (a - half) * kPi / 180.0f;
    const float a1 = (a - half * 0.62f) * kPi / 180.0f;
    const float a2 = (a + half * 0.62f) * kPi / 180.0f;
    const float a3 = (a + half) * kPi / 180.0f;
    Quad(node, center + Vec2(std::cos(a0), std::sin(a0)) * inner,
         center + Vec2(std::cos(a1), std::sin(a1)) * outer,
         center + Vec2(std::cos(a2), std::sin(a2)) * outer,
         center + Vec2(std::cos(a3), std::sin(a3)) * inner, color);
  }
  node->drawSolidCircle(center, inner, 0.0f, 28, color);
  // 中心孔画成压暗的圆盘：DrawNode 没有挖洞的画法。
  node->drawSolidCircle(center, radius * 0.34f, 0.0f, 20, Shade(color, 0.55f));
}

void StationIcon(DrawNode* node, kitchen::StationType type, const Vec2& center, float size) {
  const float r = size * 0.5f;
  Ellipse(node, Vec2(center.x, center.y - r * 0.78f), r * 0.80f, r * 0.22f,
          Color4F(0.05f, 0.03f, 0.02f, 0.26f));
  switch (type) {
    case kitchen::StationType::kCrate: {
      // 深色木箱：正面 + 受光的顶沿 + 一道斜撑。
      RoundRect(node, Vec2(center.x - r * 0.78f, center.y - r * 0.64f),
                Size(r * 1.56f, r * 1.20f), r * 0.14f, Color4F(0.40f, 0.28f, 0.19f, 1.0f));
      RoundRect(node, Vec2(center.x - r * 0.78f, center.y + r * 0.34f),
                Size(r * 1.56f, r * 0.22f), r * 0.08f, Color4F(0.52f, 0.37f, 0.25f, 1.0f));
      RoundRectFrame(node, Vec2(center.x - r * 0.78f, center.y - r * 0.64f),
                     Size(r * 1.56f, r * 1.20f), r * 0.14f,
                     Color4F(0.26f, 0.18f, 0.12f, 1.0f), r * 0.07f);
      node->drawSegment(Vec2(center.x - r * 0.66f, center.y - r * 0.46f),
                        Vec2(center.x + r * 0.66f, center.y + r * 0.14f), r * 0.07f,
                        Color4F(0.30f, 0.21f, 0.14f, 1.0f));
      break;
    }
    case kitchen::StationType::kCuttingBoard: {
      RoundRect(node, Vec2(center.x - r * 0.82f, center.y - r * 0.46f),
                Size(r * 1.64f, r * 0.86f), r * 0.14f, Color4F(0.88f, 0.74f, 0.52f, 1.0f));
      RoundRectFrame(node, Vec2(center.x - r * 0.82f, center.y - r * 0.46f),
                     Size(r * 1.64f, r * 0.86f), r * 0.14f,
                     Color4F(0.62f, 0.46f, 0.28f, 1.0f), r * 0.06f);
      // 刀
      Quad(node, Vec2(center.x + r * 0.10f, center.y + r * 0.30f),
           Vec2(center.x + r * 0.78f, center.y + r * 0.02f),
           Vec2(center.x + r * 0.74f, center.y - r * 0.14f),
           Vec2(center.x + r * 0.10f, center.y + r * 0.14f),
           Color4F(0.90f, 0.92f, 0.96f, 1.0f));
      node->drawSegment(Vec2(center.x - r * 0.06f, center.y + r * 0.28f),
                        Vec2(center.x + r * 0.12f, center.y + r * 0.20f), r * 0.10f,
                        Color4F(0.34f, 0.24f, 0.18f, 1.0f));
      break;
    }
    case kitchen::StationType::kStove: {
      // 深色炉面 + 金边 + 两个炉圈
      RoundRect(node, Vec2(center.x - r * 0.84f, center.y - r * 0.60f),
                Size(r * 1.68f, r * 1.10f), r * 0.16f, Color4F(0.22f, 0.22f, 0.25f, 1.0f));
      RoundRectFrame(node, Vec2(center.x - r * 0.84f, center.y - r * 0.60f),
                     Size(r * 1.68f, r * 1.10f), r * 0.16f,
                     Color4F(0.95f, 0.78f, 0.36f, 1.0f), r * 0.09f);
      for (int i = 0; i < 2; ++i) {
        const float ox = (i == 0 ? -1.0f : 1.0f) * r * 0.40f;
        Ellipse(node, Vec2(center.x + ox, center.y + r * 0.02f), r * 0.28f, r * 0.20f,
                Color4F(0.12f, 0.12f, 0.14f, 1.0f));
        Ellipse(node, Vec2(center.x + ox, center.y + r * 0.02f), r * 0.16f, r * 0.11f,
                Color4F(0.94f, 0.48f, 0.18f, 1.0f));
      }
      // 火苗
      Tri(node, Vec2(center.x - r * 0.40f, center.y + r * 0.30f),
          Vec2(center.x - r * 0.52f, center.y + r * 0.58f),
          Vec2(center.x - r * 0.26f, center.y + r * 0.52f), Color4F(0.98f, 0.70f, 0.24f, 0.95f));
      break;
    }
    case kitchen::StationType::kPlate: {
      PlateStackIcon(node, center, size);
      break;
    }
    case kitchen::StationType::kServing: {
      // 出餐口：深色按钮 + 琥珀色播放三角
      RoundRect(node, Vec2(center.x - r * 0.76f, center.y - r * 0.52f),
                Size(r * 1.52f, r * 1.04f), r * 0.30f, Color4F(0.24f, 0.20f, 0.16f, 1.0f));
      RoundRectFrame(node, Vec2(center.x - r * 0.76f, center.y - r * 0.52f),
                     Size(r * 1.52f, r * 1.04f), r * 0.30f,
                     Color4F(0.99f, 0.88f, 0.55f, 1.0f), r * 0.09f);
      Tri(node, Vec2(center.x + r * 0.52f, center.y), Vec2(center.x + r * 0.08f, center.y + r * 0.26f),
          Vec2(center.x + r * 0.08f, center.y - r * 0.26f), Color4F(0.96f, 0.69f, 0.25f, 1.0f));
      break;
    }
    case kitchen::StationType::kTrash: {
      // 桶身梯形
      Quad(node, Vec2(center.x - r * 0.56f, center.y + r * 0.30f),
           Vec2(center.x + r * 0.56f, center.y + r * 0.30f),
           Vec2(center.x + r * 0.42f, center.y - r * 0.62f),
           Vec2(center.x - r * 0.42f, center.y - r * 0.62f),
           Color4F(0.36f, 0.36f, 0.40f, 1.0f));
      // 桶盖
      RoundRect(node, Vec2(center.x - r * 0.66f, center.y + r * 0.26f),
                Size(r * 1.32f, r * 0.24f), r * 0.08f, Color4F(0.52f, 0.53f, 0.58f, 1.0f));
      // 竖纹
      for (int i = -1; i <= 1; ++i) {
        const float ox = static_cast<float>(i) * r * 0.24f;
        node->drawSegment(Vec2(center.x + ox, center.y + r * 0.18f),
                          Vec2(center.x + ox * 0.78f, center.y - r * 0.50f), r * 0.045f,
                          Color4F(0.24f, 0.24f, 0.28f, 1.0f));
      }
      break;
    }
  }
}

Vec2 Character(DrawNode* node, const Vec2& foot, float size, kitchen::Direction facing,
               float squash, bool carrying) {
  const float s = std::max(0.7f, std::min(1.3f, squash));
  // 纵向透视：站在屏幕下方的角色离眼睛近，整体放大一点点。
  size *= DepthFactor(foot.y);
  const float body_h = size * 0.56f * s;
  // 侧身时身体压窄，配合单眼侧脸才读得成"转过去了"；
  // 宽度不跟着压，脸侧过来身体还是正面那块方围裙，会自相矛盾。
  const bool sideways = facing == kitchen::Direction::kLeft || facing == kitchen::Direction::kRight;
  const float body_w = size * (sideways ? 0.52f : 0.66f) / s;
  const float head_r = size * 0.28f;

  // 脚下投影：光从左上来，影子往右下偏。
  GroundShadow(node, Vec2(foot.x + size * 0.16f, foot.y - size * 0.07f), size * 0.40f, size * 0.17f,
               0.24f);
  GroundShadow(node, Vec2(foot.x + size * 0.03f, foot.y - size * 0.02f), size * 0.32f, size * 0.13f,
               0.52f);

  const Color4F skin(0.98f, 0.82f, 0.66f, 1.0f);
  const Color4F cloth(0.97f, 0.97f, 0.99f, 1.0f);
  const Color4F cloth_shade(0.86f, 0.87f, 0.91f, 1.0f);
  const Color4F apron(0.86f, 0.30f, 0.26f, 1.0f);
  const Color4F apron_dark(0.68f, 0.21f, 0.19f, 1.0f);
  const Color4F shoe(0.20f, 0.22f, 0.30f, 1.0f);

  // 腿与鞋
  const float leg_h = size * 0.16f;
  const float leg_dx = body_w * 0.25f;
  node->drawSegment(Vec2(foot.x - leg_dx, foot.y + leg_h * 0.9f),
                    Vec2(foot.x - leg_dx, foot.y + size * 0.012f), size * 0.055f, shoe);
  node->drawSegment(Vec2(foot.x + leg_dx, foot.y + leg_h * 0.9f),
                    Vec2(foot.x + leg_dx, foot.y + size * 0.012f), size * 0.055f, shoe);
  RoundRect(node, Vec2(foot.x - leg_dx - size * 0.056f, foot.y - size * 0.014f),
            Size(size * 0.112f, size * 0.046f), size * 0.020f, shoe);
  RoundRect(node, Vec2(foot.x + leg_dx - size * 0.056f, foot.y - size * 0.014f),
            Size(size * 0.112f, size * 0.046f), size * 0.020f, shoe);

  // 身体（厨师服）
  const float body_bottom = foot.y + leg_h;
  RoundRect(node, Vec2(foot.x - body_w * 0.5f, body_bottom), Size(body_w, body_h),
            size * 0.14f, cloth);
  // 下摆压暗一圈，衣服才有厚度
  RoundRect(node, Vec2(foot.x - body_w * 0.5f, body_bottom), Size(body_w, body_h * 0.10f),
            size * 0.05f, cloth_shade);

  // 围裙：主体 + 口袋 + 两条肩带
  const float ap_w = body_w * 0.62f;
  const float ap_h = body_h * 0.60f;
  const float ap_x = foot.x - ap_w * 0.5f;
  const float ap_y = body_bottom + body_h * 0.08f;
  RoundRect(node, Vec2(ap_x, ap_y), Size(ap_w, ap_h), size * 0.06f, apron);
  RoundRect(node, Vec2(foot.x - ap_w * 0.26f, ap_y + ap_h * 0.14f),
            Size(ap_w * 0.52f, ap_h * 0.26f), size * 0.03f, apron_dark);
  node->drawSegment(Vec2(foot.x - body_w * 0.20f, ap_y + ap_h),
                    Vec2(foot.x - body_w * 0.27f, body_bottom + body_h * 0.93f), size * 0.030f,
                    apron);
  node->drawSegment(Vec2(foot.x + body_w * 0.20f, ap_y + ap_h),
                    Vec2(foot.x + body_w * 0.27f, body_bottom + body_h * 0.93f), size * 0.030f,
                    apron);

  // 袖子与手
  const float arm_y = body_bottom + body_h * 0.60f;
  const float arm_out = body_w * 0.56f;
  node->drawSegment(Vec2(foot.x - body_w * 0.34f, arm_y), Vec2(foot.x - arm_out, arm_y),
                    size * 0.085f, cloth);
  node->drawSegment(Vec2(foot.x + body_w * 0.34f, arm_y), Vec2(foot.x + arm_out, arm_y),
                    size * 0.085f, cloth);
  node->drawSolidCircle(Vec2(foot.x - arm_out, arm_y), size * 0.088f, 0.0f, 14, skin);
  node->drawSolidCircle(Vec2(foot.x + arm_out, arm_y), size * 0.088f, 0.0f, 14, skin);

  // 头
  const float head_y = body_bottom + body_h + head_r * 0.86f;
  node->drawSolidCircle(Vec2(foot.x, head_y), head_r, 0.0f, 24, skin);

  // 厨师帽：帽箍 + 帽身 + 顶部三团
  RoundRect(node, Vec2(foot.x - head_r * 0.96f, head_y + head_r * 0.42f),
            Size(head_r * 1.92f, head_r * 0.80f), head_r * 0.26f, Color4F(1.0f, 1.0f, 1.0f, 1.0f));
  RoundRect(node, Vec2(foot.x - head_r * 0.88f, head_y + head_r * 0.40f),
            Size(head_r * 1.76f, head_r * 0.26f), head_r * 0.10f,
            Color4F(0.88f, 0.89f, 0.93f, 1.0f));
  node->drawSolidCircle(Vec2(foot.x - head_r * 0.52f, head_y + head_r * 1.20f), head_r * 0.36f,
                        0.0f, 18, Color4F(1.0f, 1.0f, 1.0f, 1.0f));
  node->drawSolidCircle(Vec2(foot.x, head_y + head_r * 1.32f), head_r * 0.40f, 0.0f, 18,
                        Color4F(1.0f, 1.0f, 1.0f, 1.0f));
  node->drawSolidCircle(Vec2(foot.x + head_r * 0.52f, head_y + head_r * 1.20f), head_r * 0.36f,
                        0.0f, 18, Color4F(1.0f, 1.0f, 1.0f, 1.0f));

  // 朝向：眼睛朝那一侧偏。
  const Vec2 look = [&]() {
    switch (facing) {
      case kitchen::Direction::kUp:
        return Vec2(0.0f, head_r * 0.30f);
      case kitchen::Direction::kDown:
        return Vec2(0.0f, -head_r * 0.28f);
      case kitchen::Direction::kLeft:
        return Vec2(-head_r * 0.34f, head_r * 0.02f);
      case kitchen::Direction::kRight:
        return Vec2(head_r * 0.34f, head_r * 0.02f);
    }
    return Vec2::ZERO;
  }();
  const Color4F eye(0.12f, 0.12f, 0.16f, 1.0f);
  const float eye_r = head_r * 0.13f;
  const bool side = facing == kitchen::Direction::kLeft || facing == kitchen::Direction::kRight;
  const float side_dir = (facing == kitchen::Direction::kRight) ? 1.0f : -1.0f;
  auto draw_eye = [&](float ex, float ey) {
    node->drawSolidCircle(Vec2(ex, ey), eye_r, 0.0f, 12, eye);
    node->drawSolidCircle(Vec2(ex - eye_r * 0.30f, ey + eye_r * 0.34f), eye_r * 0.34f, 0.0f, 8,
                          Color4F(1.0f, 1.0f, 1.0f, 0.85f));
  };
  if (facing == kitchen::Direction::kUp) {
    // 背对镜头时不画眼睛
  } else if (side) {
    // 侧身：只画靠前那一只眼，再在脸的边缘顶出一个鼻头。
    // 原来照搬正面画两只眼、只把间距压窄，读起来仍是正对镜头，
    // 于是往右走一格就像整张脸"转回来"了。单眼 + 鼻头才读得成侧脸。
    draw_eye(foot.x + side_dir * head_r * 0.30f, head_y + head_r * 0.06f);
    node->drawSolidCircle(Vec2(foot.x + side_dir * head_r * 0.86f, head_y - head_r * 0.04f),
                          head_r * 0.115f, 0.0f, 10, Color4F(0.95f, 0.77f, 0.61f, 1.0f));
  } else {
    draw_eye(foot.x - head_r * 0.32f, head_y + look.y);
    draw_eye(foot.x + head_r * 0.32f, head_y + look.y);
  }

  // 腮红
  if (facing != kitchen::Direction::kUp) {
    const Color4F blush(0.98f, 0.60f, 0.56f, 0.32f);
    node->drawSolidCircle(Vec2(foot.x - head_r * 0.60f, head_y - head_r * 0.18f), head_r * 0.16f,
                          0.0f, 12, blush);
    node->drawSolidCircle(Vec2(foot.x + head_r * 0.60f, head_y - head_r * 0.18f), head_r * 0.16f,
                          0.0f, 12, blush);
  }

  // 嘴：一道下弯的微笑弧。背对镜头时不画，侧身时跟着视线偏。
  if (facing != kitchen::Direction::kUp) {
    // 侧面时嘴跟着往鼻头那边挪，留在脸中间会像正脸。
    const float mx = side ? foot.x + side_dir * head_r * 0.56f : foot.x + look.x * 0.55f;
    const float my = side ? head_y - head_r * 0.30f : head_y + look.y - head_r * 0.34f;
    Arc(node, Vec2(mx, my), side ? head_r * 0.22f : head_r * 0.30f, 205.0f, 335.0f,
        std::max(1.2f, head_r * 0.10f), Color4F(0.45f, 0.24f, 0.20f, 0.92f), 12);
  }

  // 手上有东西时在胸前画一只红色托盘，物品图标由场景层叠在上面。
  Vec2 tray = Vec2::ZERO;
  if (carrying) {
    const float tw = size * 0.70f;
    const float th = size * 0.15f;
    const Vec2 tc(foot.x, body_bottom + body_h * 0.50f);
    // 托盘压在围裙上的影子
    RoundRect(node, Vec2(tc.x - tw * 0.5f, tc.y - th * 0.5f - size * 0.035f),
              Size(tw, th), th * 0.36f, Color4F(0.05f, 0.03f, 0.02f, 0.20f));
    RoundRect(node, Vec2(tc.x - tw * 0.5f, tc.y - th * 0.5f), Size(tw, th), th * 0.36f,
              Color4F(0.84f, 0.28f, 0.24f, 1.0f));
    // 托盘内沿：比盘面亮一档，读成"有边沿的盘子"
    RoundRect(node, Vec2(tc.x - tw * 0.44f, tc.y - th * 0.20f), Size(tw * 0.88f, th * 0.58f),
              th * 0.24f, Color4F(0.94f, 0.44f, 0.38f, 1.0f));
    tray = Vec2(tc.x, tc.y + th * 0.62f);
  }
  return tray;
}

std::string IngredientName(kitchen::IngredientType type) {
  switch (type) {
    case kitchen::IngredientType::kTomato:
      return "番茄";
    case kitchen::IngredientType::kLettuce:
      return "生菜";
    case kitchen::IngredientType::kMeat:
      return "肉";
    case kitchen::IngredientType::kBread:
      return "面包";
    case kitchen::IngredientType::kCheese:
      return "奶酪";
    default:
      return "食材";
  }
}

std::string ProcessName(kitchen::ProcessState state) {
  switch (state) {
    case kitchen::ProcessState::kRaw:
      return "生";
    case kitchen::ProcessState::kChopped:
      return "切好";
    case kitchen::ProcessState::kCooked:
      return "熟";
    case kitchen::ProcessState::kBurnt:
      return "焦";
  }
  return "";
}

std::string StationName(kitchen::StationType type) {
  switch (type) {
    case kitchen::StationType::kCrate:
      return "取料";
    case kitchen::StationType::kCuttingBoard:
      return "菜板";
    case kitchen::StationType::kStove:
      return "灶台";
    case kitchen::StationType::kPlate:
      return "盘子";
    case kitchen::StationType::kServing:
      return "出餐";
    case kitchen::StationType::kTrash:
      return "垃圾桶";
  }
  return "";
}

Color4F StationTopColor(kitchen::StationType type) {
  switch (type) {
    case kitchen::StationType::kCrate:
      return Color4F(0.42f, 0.30f, 0.20f, 1.0f);   // 深木箱
    case kitchen::StationType::kCuttingBoard:
      return Color4F(0.82f, 0.62f, 0.40f, 1.0f);   // 案板
    case kitchen::StationType::kStove:
      return Color4F(0.30f, 0.30f, 0.34f, 1.0f);   // 灶台
    case kitchen::StationType::kPlate:
      return Color4F(0.93f, 0.90f, 0.84f, 1.0f);   // 装盘
    case kitchen::StationType::kServing:
      return Color4F(0.93f, 0.74f, 0.30f, 1.0f);   // 出餐口
    case kitchen::StationType::kTrash:
      return Color4F(0.36f, 0.36f, 0.40f, 1.0f);
  }
  return Color4F::GRAY;
}

Color4F StationTrimColor(kitchen::StationType type) {
  switch (type) {
    case kitchen::StationType::kStove:
      return Color4F(0.95f, 0.78f, 0.36f, 1.0f);   // 金边
    case kitchen::StationType::kServing:
      return Color4F(0.99f, 0.88f, 0.55f, 1.0f);   // 亮金边
    default:
      return Color4F(0, 0, 0, 0);
  }
}

// ---------------------------------------------------------------------------
// 贴图层
// ---------------------------------------------------------------------------

namespace {

std::string SpritePath(const std::string& name) { return "art/" + name + ".png"; }

}  // namespace

bool SpriteAvailable(const std::string& name) {
  if (name.empty()) {
    return false;
  }
  return FileUtils::getInstance()->isFileExist(SpritePath(name));
}

Sprite* MakeSprite(const std::string& name, const Size& box) {
  if (name.empty() || box.width <= 0.0f || box.height <= 0.0f) {
    return nullptr;
  }
  const std::string path = SpritePath(name);
  if (!FileUtils::getInstance()->isFileExist(path)) {
    return nullptr;
  }
  Sprite* sprite = Sprite::create(path);
  if (sprite == nullptr) {
    return nullptr;
  }
  const Size src = sprite->getContentSize();
  if (src.width <= 0.0f || src.height <= 0.0f) {
    return nullptr;
  }
  sprite->setScale(std::min(box.width / src.width, box.height / src.height));
  return sprite;
}

Sprite* MakeStretchedSprite(const std::string& name, const Size& size) {
  if (name.empty() || size.width <= 0.0f || size.height <= 0.0f) {
    return nullptr;
  }
  const std::string path = SpritePath(name);
  if (!FileUtils::getInstance()->isFileExist(path)) {
    return nullptr;
  }
  Sprite* sprite = Sprite::create(path);
  if (sprite == nullptr) {
    return nullptr;
  }
  const Size src = sprite->getContentSize();
  if (src.width <= 0.0f || src.height <= 0.0f) {
    return nullptr;
  }
  sprite->setScaleX(size.width / src.width);
  sprite->setScaleY(size.height / src.height);
  return sprite;
}

std::string StationSpriteName(kitchen::StationType type,
                              kitchen::IngredientType ingredient) {
  switch (type) {
    case kitchen::StationType::kCrate:
      switch (ingredient) {
        case kitchen::IngredientType::kLettuce:
          return "crate_lettuce";
        case kitchen::IngredientType::kTomato:
          return "crate_tomato";
        case kitchen::IngredientType::kMeat:
          return "crate_meat";
        case kitchen::IngredientType::kBread:
          return "crate_bread";
        case kitchen::IngredientType::kCheese:
          return "crate_cheese";
        default:
          return "";
      }
    case kitchen::StationType::kCuttingBoard:
      return "station_board";
    case kitchen::StationType::kStove:
      return "station_stove";
    case kitchen::StationType::kPlate:
      return "station_plate";
    case kitchen::StationType::kServing:
      return "station_serving";
    case kitchen::StationType::kTrash:
      return "station_trash";
  }
  return "";
}

std::string IngredientSpriteName(kitchen::IngredientType type, kitchen::ProcessState state) {
  const char* base = nullptr;
  switch (type) {
    case kitchen::IngredientType::kTomato:
      base = "icon_tomato";
      break;
    case kitchen::IngredientType::kLettuce:
      base = "icon_lettuce";
      break;
    case kitchen::IngredientType::kMeat:
      base = "icon_meat";
      break;
    case kitchen::IngredientType::kBread:
      base = "icon_bread";
      break;
    case kitchen::IngredientType::kCheese:
      base = "icon_cheese";
      break;
    default:
      return "";
  }
  const char* suffix = nullptr;
  switch (state) {
    case kitchen::ProcessState::kRaw:
      suffix = "_raw";
      break;
    case kitchen::ProcessState::kChopped:
      suffix = "_chopped";
      break;
    case kitchen::ProcessState::kCooked:
      suffix = "_cooked";
      break;
    default:
      return "";  // 烤焦没有贴图，回退代码图标
  }
  return std::string(base) + suffix;
}

void PlaceIngredient(Node* parent, DrawNode* fallback, kitchen::IngredientType type,
                     kitchen::ProcessState state, const Vec2& center, float size) {
  Sprite* sprite = MakeSprite(IngredientSpriteName(type, state), Size(size, size));
  if (sprite != nullptr && parent != nullptr) {
    sprite->setPosition(center);
    parent->addChild(sprite);
    return;
  }
  if (fallback != nullptr) {
    IngredientIcon(fallback, type, state, center, size);
  }
}

Node* MakeNineSlice(const std::string& name, const Size& size, float corner, float ratio,
                    const Color3B& tint) {
  if (name.empty() || size.width <= 0.0f || size.height <= 0.0f || corner <= 0.0f) {
    return nullptr;
  }
  const std::string path = SpritePath(name);
  if (!FileUtils::getInstance()->isFileExist(path)) {
    return nullptr;
  }
  Sprite* probe = Sprite::create(path);
  if (probe == nullptr) {
    return nullptr;
  }
  const float tw = probe->getContentSize().width;
  const float th = probe->getContentSize().height;
  if (tw <= 0.0f || th <= 0.0f) {
    return nullptr;
  }
  // 圆角在贴图里占的比例固定，按贴图短边取一段；四角因此不会被拉变形。
  const float c = std::min(tw, th) * std::max(0.02f, std::min(0.48f, ratio));
  if (tw <= c * 2.0f || th <= c * 2.0f) {
    return nullptr;
  }
  const float corner_px =
      std::max(1.0f, std::min(corner, std::min(size.width, size.height) * 0.5f));
  const float mw = tw - c * 2.0f;
  const float mh = th - c * 2.0f;
  const float dw = size.width - corner_px * 2.0f;
  const float dh = size.height - corner_px * 2.0f;

  Node* root = Node::create();
  root->setContentSize(size);
  root->setAnchorPoint(Vec2(0.0f, 0.0f));

  struct Piece {
    float sx, sy, sw, sh;  // 贴图里的矩形（原点左上）
    float dx, dy, dw, dh;  // 屏幕上的矩形（原点左下）
  };
  const Piece pieces[9] = {
      {0.0f, 0.0f, c, c, 0.0f, size.height - corner_px, corner_px, corner_px},
      {c, 0.0f, mw, c, corner_px, size.height - corner_px, dw, corner_px},
      {tw - c, 0.0f, c, c, size.width - corner_px, size.height - corner_px, corner_px, corner_px},
      {0.0f, c, c, mh, 0.0f, corner_px, corner_px, dh},
      {c, c, mw, mh, corner_px, corner_px, dw, dh},
      {tw - c, c, c, mh, size.width - corner_px, corner_px, corner_px, dh},
      {0.0f, th - c, c, c, 0.0f, 0.0f, corner_px, corner_px},
      {c, th - c, mw, c, corner_px, 0.0f, dw, corner_px},
      {tw - c, th - c, c, c, size.width - corner_px, 0.0f, corner_px, corner_px},
  };
  for (const Piece& p : pieces) {
    if (p.dw <= 0.0f || p.dh <= 0.0f) {
      continue;
    }
    Sprite* piece = Sprite::create(path);
    if (piece == nullptr) {
      continue;
    }
    piece->setTextureRect(Rect(p.sx, p.sy, p.sw, p.sh));
    piece->setAnchorPoint(Vec2(0.0f, 0.0f));
    piece->setColor(tint);
    piece->setScaleX(p.dw / p.sw);
    piece->setScaleY(p.dh / p.sh);
    piece->setPosition(Vec2(p.dx, p.dy));
    root->addChild(piece);
  }
  return root;
}

}  // namespace art
