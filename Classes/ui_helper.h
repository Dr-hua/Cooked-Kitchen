#ifndef COOKED_KITCHEN_UI_HELPER_H_
#define COOKED_KITCHEN_UI_HELPER_H_

#include <string>

#include "cocos2d.h"

namespace uikit {

// 返回可用的中文字体路径。cocos2d-x 自带字体不含中文字形，
// 这里按顺序探测系统字体，全部缺失时退回引擎默认字体。
std::string ChineseFontPath();

// 用中文字体创建标签。失败时退回 Label::createWithSystemFont。
cocos2d::Label* MakeLabel(const std::string& text, int size,
                          const cocos2d::Color4B& color = cocos2d::Color4B::WHITE);

// 粗体标签。系统中没有粗体字体时退回常规字体。
cocos2d::Label* MakeLabelBold(const std::string& text, int size,
                              const cocos2d::Color4B& color = cocos2d::Color4B::WHITE);

// 展示字体标签（站酷快乐体）：标题、按钮、铭牌用。缺字体时退回粗体。
cocos2d::Label* MakeDisplayLabel(const std::string& text, int size,
                                 const cocos2d::Color4B& color = cocos2d::Color4B::WHITE);

// 贴纸式标题：字身用 fill，外面一圈 edge 描边，再往下错一层 edge 做厚度。
// 原点在文字中心。标题用这个才像游戏，不像 PPT。
cocos2d::Node* MakeStickerTitle(
    const std::string& text, int size,
    const cocos2d::Color4B& fill = cocos2d::Color4B(255, 250, 235, 255),
    const cocos2d::Color4B& edge = cocos2d::Color4B(74, 51, 33, 255));

// 给按钮用的菜单项文字。
cocos2d::MenuItemLabel* MakeMenuItem(const std::string& text, int size,
                                     const cocos2d::ccMenuCallback& callback,
                                     const cocos2d::Color4B& color = cocos2d::Color4B::WHITE);

// 画一块实心矩形，坐标为左下角与尺寸。
cocos2d::DrawNode* MakeRect(const cocos2d::Vec2& origin, const cocos2d::Size& size,
                            const cocos2d::Color4F& fill,
                            const cocos2d::Color4F& border = cocos2d::Color4F(0, 0, 0, 0),
                            float border_width = 0.0f);

}  // namespace uikit

#endif  // COOKED_KITCHEN_UI_HELPER_H_
