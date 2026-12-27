# Cooked-Kitchen

合作烹饪主题小游戏，程序设计范式课程期末项目（第二题：限时餐厅）。C++17 + Cocos2d-x 3.17.2，Win32 桌面程序。

玩家扮演厨师，在限定时间内从料筐取食材，送去切配台、灶台加工，装盘后送到出餐口完成订单。规则层 `Classes/core/` 与引擎完全解耦，`CK_SELFTEST=1` 可脱离窗口跑 161 条断言。

## 玩法与规则

- **工位**：料筐（生菜、番茄、肉、面包、奶酪）、切配台、灶台、装盘台、出餐口、垃圾桶。
- **加工**：生食材可切（1.5 秒，番茄/生菜/面包切碎）或煎（2.5 秒，肉/奶酪煎熟）；切碎后的食材可再下锅；加热后继续放在灶上 3 秒会烧焦，烧焦的菜只能丢弃，也可按空格清理灶台。
- **单持**：同一时间只能拿一件东西，手上已有物品时再取会被拒绝并提示。
- **菜谱（5 道）**：蔬菜沙拉 120 分、香煎肉排 80 分、芝士面包 150 分、番茄肉汤 160 分、芝士番茄吐司 210 分（需合并两种以上食材）。盘子里放的东西按菜谱内容判定，不要求摆放顺序。
- **订单**：多张订单同时在场，各自倒计时；正确出餐只结算对应那张，同菜多单按订单顺序；错单、超时不得分，超时会提示“订单超时：<菜名>”并计入过期数。
- **关卡（2 张）**：第一关·街角小店（13×8，目标 300 分，180 秒）；第二关·十字厨房（13×8，目标 480 分，210 秒），布局与订单池不同。选关页选择关卡，开局前可拖动工位在同排内重排；ESC 暂停（订单与加工计时一并暂停），可继续或重开。
- **结算**：显示得分、是否达标与过期订单数，可返回选关或重新开始。

## 目录结构

```
Classes/                游戏逻辑（core/ 规则层、*Scene 场景、art 绘制、self_test 自测）
Resources/              图片、字体、音效、关卡配置（res/kitchen.json）
docs/                   文档（代码讲解、成员分工、AI 对话记录、素材来源、UI 截图）
proj.win32/             Visual Studio 工程与预编译好的可执行程序（Release.win32/）
proj.android/           Android 工程（未配置构建环境）
proj.linux/             Linux 入口
CMakeLists.txt          CMake 构建脚本
cocos-project-template.json
```

## 直接运行

无需编译，直接双击 `proj.win32/Release.win32/HelloCpp.exe`，或命令行：

```bash
cd proj.win32/Release.win32
./HelloCpp.exe
```

同目录的 `*.dll` 是运行所需依赖，`Resources/` 是运行时资源，都要与该 exe 放在一起。

## 环境要求

| 项 | 版本 |
|---|---|
| Visual Studio | 2026 Community（18.x） |
| MSVC 工具集 | v145 |
| Windows SDK | 10.0.26100.0 |
| cocos2d-x | 3.17.2 |
| Python | 3.x（仅脚本工具需要） |

工程已重定目标到 v145。原版 cocos2d-x 3.17.2 只带 v120、v140、v141 配置，直接打开会报 MSB8020。仓库里的 `HelloCpp.vcxproj` 已经改过，不需要再跑 `tools/cocos2d/retarget-vs2026.py`。

## 编译前准备

工程通过相对路径引用引擎，路径是 `..\..\cocos2d-x-3.17.2\`。克隆下来的目录必须和引擎平级，两者都放在同一个父目录下：

```
<任意父目录>/
├── Cooked-Kitchen/         本仓库
└── cocos2d-x-3.17.2/       引擎
```

引擎不随仓库提供，需要自己获取：

```bash
git clone --depth 1 --branch cocos2d-x-3.17.2 --single-branch \
  https://github.com/cocos2d/cocos2d-x.git cocos2d-x-3.17.2

git clone --depth 1 --branch v3-deps-158 --single-branch \
  https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin.git

# 第三方库整体放进引擎的 external 目录
cp -r cocos2d-x-3rd-party-libs-bin/* cocos2d-x-3.17.2/external/
rm -rf cocos2d-x-3.17.2/external/.git
```

`tools/cocos2d-console` 是空子模块，如果要用 `cocos` 命令行工具需要单独克隆：

```bash
git clone --depth 1 https://github.com/cocos2d/cocos2d-console.git \
  cocos2d-x-3.17.2/tools/cocos2d-console
```

## 编译

命令行方式，在 `proj.win32` 目录下：

```bash
MSBuild HelloCpp.sln -p:Configuration=Release -p:Platform=Win32 -v:m -nologo -m
```

Git Bash 里执行要先设 `export MSYS2_ARG_CONV_EXCL="*"`，否则 `-p:` 会被路径转换搞坏。参数必须写 `-p:` 而不是 `//p:`。

产物在 `proj.win32/Release.win32/`：

- `HelloCpp.exe`
- `libcocos2d.dll`

运行前确认 dll 和 exe 在同一目录，否则报找不到 libcocos2d.dll。

Visual Studio 里直接打开 `proj.win32/HelloCpp.sln` 也可以，选 Release / Win32 编译。

## 操作

| 键 | 作用 |
|---|---|
| WASD / 方向键 | 移动（长按连续走） |
| 空格 | 交互：取料、放料、切配、加热、装盘、出餐、丢弃 |
| ESC | 暂停 |

角色同一时间只持有一件物品（单持）。手上已经拿着东西时，再取料或取成品会被拒绝，
提示“手上已经拿着东西，先放下再取”；要换手里的东西，先把它放回料筐、放上台面或丢进垃圾桶。

订单倒计时归零时，订单卡从面板消失，底部消息条立即显示“订单超时：<菜名>”（多张同时超时用“、”分隔，显示约 2 秒），
该订单计入本局过期数并在结算页展示；过期订单不得分。

## 已知问题

单独编译 `libcocos2d` 项目时需要显式指定 SolutionDir，否则链接阶段找不到 libSpine.lib：

```bash
MSBuild ..\..\cocos2d-x-3.17.2\cocos\2d\libcocos2d.vcxproj \
  -p:Configuration=Release -p:Platform=Win32 \
  -p:SolutionDir=<引擎绝对路径>/cocos/2d/
```

正常从 `HelloCpp.sln` 整体编译不会有这个问题。

`cocos new` 命令在 Python 3 下不可用，`tools/cocos2d-console/bin/cocos.py` 第 346 行用了 `raw_input`，会抛 NameError。本工程是手动复制模板得到的，不依赖该命令。

## 版本控制约定

`.gitignore` 排除以下内容，提交前不需要手动清理：

- `Release.win32/`、`Debug.win32/` 中的构建中间产物（`.obj`、`.pdb`、`.ilk`、`.exp`、`.iobj`、`.ipdb`、`.tlog` 等）
- 除课程交付所需文件外的构建输出：`Release.win32/` 只放行 `HelloCpp.exe`、运行所需 `*.dll` 与 `Resources/`
- MSVC 中间文件与 VS 用户配置（`.user`、`.suo`、`.sdf`、`.vs/`）
- 根目录调试截图 `*.png`、自测输出目录 `tests/obj/`

`*.vcxproj.filters` 是工程文件的一部分，用于在 VS 里显示文件树，需要提交。

## 文档索引

| 文档 | 内容 |
|---|---|
| [docs/代码讲解.md](docs/代码讲解.md) | 架构、主要类职责、规则状态、C++ 特性使用说明 |
| [docs/成员分工.md](docs/成员分工.md) | 成员分工与提交记录 |
| [docs/AI对话记录.md](docs/AI对话记录.md) | AI 生成代码对应的对话记录与文件模块 |
| [docs/第三方素材来源.md](docs/第三方素材来源.md) | 第三方库与素材来源、用途、许可 |
| [docs/ui/README.md](docs/ui/README.md) | 界面截图与复现命令 |

## 中文字体

界面统一用微软雅黑。cocos2d-x 3.17 的 `FontFreeType` 无法加载 `.ttc` 字体集合（`FT_New_Face` 的 face index 无处指定），所以 `Resources/res/fonts/` 下放的是从系统 `C:/Windows/Fonts/msyh.ttc` 拆出来的单体 TTF：

- `Resources/res/fonts/msyh.ttf`（常规，约 19 MB）
- `Resources/res/fonts/msyhbd.ttf`（粗体，约 19 MB）

`Classes/ui_helper.cpp` 的候选列表按此顺序回退：

1. `res/fonts/msyh.ttf` / `res/fonts/msyhbd.ttf`（工程自带，优先）
2. `C:/Windows/Fonts/Deng.ttf`（等线，系统兜底）
3. `C:/Windows/Fonts/simhei.ttf`（黑体，系统兜底）
4. `C:/Windows/Fonts/msyh.ttc`（保留但实际读不了）

启动时会在 stderr 打印 `[CKFONT] hit <路径>`，可据此确认实际用的是哪个字体。删掉工程内的两个 TTF 会自动回退到系统等线，字体外观会变。

## 配色

整套颜色定义在 `Classes/art.cpp` 的 `art::Theme` 里（暖棕做底、奶油做面、琥珀做强调，绿色只留给进度正常）：

- 菜单 / 选关 / 结算页：底色为 `Resources/art/menu_bg.png` 厨房实拍贴图，上盖一层暖白薄纱 `Color4F(1.0f, 0.972f, 0.925f, 0.34f)`；设 `CK_VEIL=0~1` 可临时调薄纱浓度。没有贴图时退回纯色底 `Color4F(0.914f, 0.875f, 0.808f, 1.0f)`，可用 `CK_BG=#RRGGBB` 临时换色
- 游戏内底色：`art::AddBackdrop` 用 `kBackdropTop` `#1C140F` → `kBackdropBottom` `#342419` 的 32 条带渐变
- 卡片与文字：奶油面 `kCream` `Color4F(0.965, 0.925, 0.845)`、卡片 `kCreamCard` `Color4F(0.992, 0.975, 0.930)`、深棕文字 `kInk` `Color4F(0.290, 0.200, 0.130)`、次要文字 `kInkSoft` `Color4F(0.560, 0.450, 0.340)`
- 强调色：琥珀 `kAmber` `Color4F(0.960, 0.690, 0.250)`，压暗 `kAmberDeep` `Color4F(0.850, 0.560, 0.160)`
- 配色主题的历次调整见 [docs/主题与投影.md](docs/主题与投影.md)
