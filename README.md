# Cooked-Kitchen

程序设计范式课程期末项目。基于 cocos2d-x 3.17.2 的 Win32 桌面工程骨架，当前是可运行的 HelloCpp 模板。

## 目录结构

```
Classes/                游戏逻辑（AppDelegate、HelloWorldScene）
Resources/              图片、字体、音效等运行时资源
proj.win32/             Visual Studio 工程
proj.android/           Android 工程（未配置构建环境）
proj.linux/             Linux 入口
CMakeLists.txt          CMake 构建脚本
cocos-project-template.json
```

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

`.gitignore` 已排除以下内容，提交前不需要手动清理：

- `Release.win32/`、`Debug.win32/` 整个构建输出目录
- MSVC 中间文件（`.obj`、`.pdb`、`.ilk`、`.exp`、`.iobj`、`.ipdb`、`.tlog`）
- VS 用户配置（`.user`、`.suo`、`.sdf`、`.vs/`）

`*.vcxproj.filters` 是工程文件的一部分，用于在 VS 里显示文件树，需要提交。
