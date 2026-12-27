# AI 对话记录

项目开发过程中使用了 AI 辅助编程（DeepSeek 对话）。按课程要求，下面摘录与 AI 的关键对话，并注明对应生成/修改的文件与模块。

> 本文摘自开发期间的会话记录，下文 `seq` 为对话中的事件序号。

## 1. 项目骨架与核心规则

- **背景**：王钰玺完成初步框架搭建（cocos2d-x 工程骨架、主场景与基本界面）。
- **用户（seq 1115）**：发来框架问「你觉得这个框架怎么样」，确认思路后由 AI 接着完成 `Classes/core/` 规则层与场景接入。
- **AI 工作**：搭建 `Classes/core/` 规则层（`game_types`、`item`、`character`、`station`、`recipe`、`order`、`game_world`、`level_data`、`level_loader`），并接入 `Classes/GameScene.cpp` 渲染与输入。
- **对应文件/模块**：`Classes/core/*`、`Classes/GameScene.cpp`、`Classes/art.cpp`、`Classes/self_test.cpp`、`Resources/res/kitchen.json`。

## 2. 界面重排与工位视觉优化

- **用户（seq 2835）**：改，界面再调一下，可以参考同类游戏的 UI 结构和交互方式
- **用户（seq 7016）**：……bread、cheese 两个 crate 加进去，还有砧板，验证好，然后再全面检查有没有 bug？……
- **AI 工作**：重排 HUD 三行、调整地砖与台面高度、图标缩小、去掉朝向三角、工位整排左移；给第一关补面包/芝士料箱与砧板；全面回归自测。
- **对应文件/模块**：`Classes/GameScene.cpp`（`DrawStation`、`DrawTiles`、`BuildHud`、`RefreshHud`）、`Classes/art.cpp`、`Resources/res/kitchen.json`。

## 3. WASD 移动弹出输入法候选框的修复

- **用户（seq 6923）**：解决 awsd 移动时会有打字的情况，而且此时是能移动的
- **AI 回复（seq 7007 摘要）**：根因是 GLFW 创建的 Win32 窗口默认关联系统输入法上下文；移动用 `GetAsyncKeyState` 读硬件状态，所以“打字”和“能移动”同时发生。改动 `Classes/AppDelegate.cpp`：`:28-29` 引入 `<imm.h>`、链接 `imm32.lib`，`:112-119` 通过 `ImmAssociateContext(hwnd, nullptr)` 去掉窗口的 IME 上下文。验证：`ImmGetContext=0`，模拟按 a/d/w/a/d/s 画面无候选框。
- **对应文件/模块**：`Classes/AppDelegate.cpp`。

## 4. 白底与微软雅黑字体

- **用户（seq 8305）**：要白底。后面那页也是，字体要雅黑
- **AI 回复（seq 8784 摘要）**：根因在字体加载：`FontFreeType` 用 `FT_New_Face` 无法指定 face index，读不了 `.ttc` 字体集合，静默回退默认字体。把 `C:/Windows/Fonts/msyh.ttc` 拆成单体 `Resources/res/fonts/msyh.ttf` 与 `msyhbd.ttf`（各约 19 MB）放进工程；`MenuScene.cpp:24` 背景改为米白 `Color4F(1.0, 0.976, 0.949, 1.0)`；主按钮加 224×64 橙色圆角底、文字改深棕；`LevelSelectScene.cpp` 关卡卡片宽 420→520、起始 y 改为 `height*0.60`、间距 96；返回按钮改灰色。
- **对应文件/模块**：`Classes/ui_helper.cpp`（字体候选列表）、`Resources/res/fonts/*.ttf`、`Classes/MenuScene.cpp`、`Classes/LevelSelectScene.cpp`。

## 5. 开局前工位拖动摆位

- **用户（seq 9219）**：开始游戏前能不能提供给玩家改变食材和各种东西的位置？就是可调的那种，比如拖动肉到面包奶酪中间，面包自动往左移动到原来肉的位置
- **AI 回复（seq 9241 摘要）**：可做，按格子对齐的插入重排，不写回 `kitchen.json`，只在内存副本生效；只允许同排重排，跨排拒绝。落点：`Classes/core/game_world.h:78` 的 `ReorderStationRow(int y, int from_index, int to_index)`（实现在 `Classes/core/game_world.cpp:293`），`Classes/GameScene.cpp:2104` 的 `SetupMouseInput()` 注册鼠标事件，`OnMouseDown`/`OnMouseMove`/`OnMouseUp` 负责拖拽与落点判定。
- **对应文件/模块**：`Classes/GameScene.cpp`（`SetupMouseInput`、`OnMouseDown`、`OnMouseMove`、`OnMouseUp`、`DrawDragOverlay`）、`Classes/core/game_world.h`/`.cpp`。

## 6. 界面贴图与表现升级

- **用户（seq 13875）**：界面再丰富一些，把贴图补上
- **AI 回复（seq 13943 摘要）**：在原有矢量绘制的基础上补充 PNG 贴图（矢量色块保留作后备）：`art.cpp` 扩充到 1189 行，`GameScene.cpp` 扩充到 2001 行，新增 `DrawRecipeNote`，`Resources/art/` 共 43 张 PNG。
- **用户（seq 13954）**：合入并且继续优化
- **AI 工作**：把贴图与界面代码合入本工程。
- **对应文件/模块**：`Classes/art.cpp/.h`、`Classes/GameScene.cpp`、`Resources/art/*.png`、`docs/ui/*`。

## 7. 单持改造与订单超时反馈（本轮文档与功能收尾）

- **AI 工作**：按课程要求把“双持”改回“单持”（取消 Q 换手），新增订单超时提示与截图；同步更新 `README.md`、`docs/代码讲解.md`、`docs/ui/README.md`；自测更新到 161 条全部通过。
- **对应文件/模块**：`Classes/core/character.*`、`Classes/core/station.*`、`Classes/core/game_world.*`、`Classes/core/order.*`、`Classes/GameScene.cpp`、`Classes/key_edge.h`、`Classes/self_test.cpp`、`docs/ui/single-hold.png`、`docs/ui/order-timeout.png`。

## 使用声明

AI 生成的代码用于辅助开发与修改，项目成员已理解相关代码逻辑，并能说明其执行流程、模块交互与边界处理；答辩时可结合代码解释。
