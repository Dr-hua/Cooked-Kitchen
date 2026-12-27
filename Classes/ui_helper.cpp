#include "ui_helper.h"

#include <io.h>

#include <algorithm>
#include <cstdio>
#include <vector>

USING_NS_CC;

namespace uikit {
namespace {

// 系统里常见的中文字体，按优先级探测。
// FileUtils::isFileExist 只查资源搜索路径，绝对路径（C:/Windows/Fonts/...）
// 一律判为不存在，所以这里对带盘符的路径直接查磁盘。
static bool FileExistsOnDisk(const std::string& path) {
  if (path.size() > 2 && path[1] == ':') {
    return _access(path.c_str(), 0) == 0;
  }
  return FileUtils::getInstance()->isFileExist(path);
}

const char* kFontCandidates[] = {
    // 微软雅黑在 Windows 只有 .ttc 集合，cocos2d-x 3.17 的 FontFreeType 读不了，
    // 这里用 TTC 拆出来的单体 msyh.ttf（由 Resources/res/fonts 打包进资源）。
    "res/fonts/msyh.ttf",            // 微软雅黑（项目内单体版）
    "C:/Windows/Fonts/Deng.ttf",     // 等线
    "C:/Windows/Fonts/simhei.ttf",   // 黑体
    "C:/Windows/Fonts/msyh.ttc",     // 系统原始 TTC（多数情况读不了）
};

// 粗体优先取雅黑 Bold，缺失时按同样顺序退回常规。
const char* kBoldCandidates[] = {
    "res/fonts/msyhbd.ttf",          // 微软雅黑 Bold（项目内单体版）
    "C:/Windows/Fonts/Deng.ttf",
    "C:/Windows/Fonts/simhei.ttf",
    "C:/Windows/Fonts/msyhbd.ttc",
};

// 展示字体：圆润粗体，标题和按钮用。缺字体时退回雅黑粗体。
const char* kDisplayCandidates[] = {
    "res/fonts/zcool_kuaile.ttf",    // 站酷快乐体（项目内）
};

}  // namespace

std::string ChineseFontPath() {
  static std::string cached;
  static bool resolved = false;
  if (resolved) {
    return cached;
  }
  resolved = true;
  for (const char* candidate : kFontCandidates) {
    if (FileExistsOnDisk(candidate)) {
      cached = candidate;
      fprintf(stderr, "[CKFONT] hit %s\n", candidate);
      break;
    }
    fprintf(stderr, "[CKFONT] miss %s\n", candidate);
  }
  CCLOG("ui font: [%s] (empty means fallback)", cached.c_str());
  return cached;
}

static std::string BoldFontPath() {
  static std::string cached;
  static bool resolved = false;
  if (resolved) {
    return cached;
  }
  resolved = true;
  for (const char* candidate : kBoldCandidates) {
    if (FileExistsOnDisk(candidate)) {
      cached = candidate;
      break;
    }
  }
  return cached;
}

static std::string DisplayFontPath() {
  static std::string cached;
  static bool resolved = false;
  if (resolved) {
    return cached;
  }
  resolved = true;
  for (const char* candidate : kDisplayCandidates) {
    if (FileExistsOnDisk(candidate)) {
      cached = candidate;
      fprintf(stderr, "[CKFONT] display hit %s\n", candidate);
      break;
    }
  }
  return cached;
}

Label* MakeLabelBold(const std::string& text, int size, const Color4B& color) {
  const std::string font = BoldFontPath();
  Label* label = nullptr;
  if (!font.empty()) {
    label = Label::createWithTTF(text, font, size);
  }
  if (label == nullptr) {
    label = Label::createWithSystemFont(text, "Microsoft YaHei", size);
  }
  label->setTextColor(color);
  return label;
}

Label* MakeLabel(const std::string& text, int size, const Color4B& color) {
  const std::string font = ChineseFontPath();
  Label* label = nullptr;
  if (!font.empty()) {
    label = Label::createWithTTF(text, font, size);
  }
  if (label == nullptr) {
    label = Label::createWithSystemFont(text, "Microsoft YaHei", size);
  }
  label->setTextColor(color);
  return label;
}

MenuItemLabel* MakeMenuItem(const std::string& text, int size, const ccMenuCallback& callback,
                           const Color4B& color) {
  Label* label = MakeLabel(text, size, color);
  return MenuItemLabel::create(label, callback);
}

Label* MakeDisplayLabel(const std::string& text, int size, const Color4B& color) {
  const std::string font = DisplayFontPath();
  Label* label = nullptr;
  if (!font.empty()) {
    label = Label::createWithTTF(text, font, size);
  }
  if (label == nullptr) {
    return MakeLabelBold(text, size, color);
  }
  label->setTextColor(color);
  return label;
}

Node* MakeStickerTitle(const std::string& text, int size, const Color4B& fill,
                       const Color4B& edge) {
  Node* node = Node::create();
  // 下层：同字号的深色字往下错开一点，看着像字有厚度。
  Label* back = MakeDisplayLabel(text, size, edge);
  if (back != nullptr) {
    back->setPosition(Vec2(0.0f, -static_cast<float>(size) * 0.07f));
    node->addChild(back);
  }
  // 上层：浅色字身 + 深色描边。
  Label* front = MakeDisplayLabel(text, size, fill);
  if (front != nullptr) {
    front->enableOutline(edge, std::max(2, size / 10));
    node->addChild(front);
  }
  return node;
}

DrawNode* MakeRect(const Vec2& origin, const Size& size, const Color4F& fill,
                   const Color4F& border, float border_width) {
  DrawNode* node = DrawNode::create();
  const Vec2 bottom_left(origin.x, origin.y);
  const Vec2 bottom_right(origin.x + size.width, origin.y);
  const Vec2 top_right(origin.x + size.width, origin.y + size.height);
  const Vec2 top_left(origin.x, origin.y + size.height);
  node->drawSolidRect(bottom_left, top_right, fill);
  if (border_width > 0.0f) {
    node->drawRect(bottom_left, top_right, border);
    node->setLineWidth(border_width);
  }
  return node;
}

}  // namespace uikit
