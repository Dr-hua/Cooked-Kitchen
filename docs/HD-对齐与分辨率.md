# 砖缝对齐 + 分辨率提升

日期：2026-12-08

> 历史记录。部分数值后来改过，现行做法见文末「四、产物」后的说明；以 `Classes/AppDelegate.cpp`、`Classes/GameScene.cpp` 为准。

## 一、砖缝对齐（`Classes/GameScene.cpp`）

**改前**：墙面砖层循环以每一格自己的 `bottom` 为起点算层号与竖缝起点，
相邻两格各画各的，砖缝必然在格边断开，右边还留碎砖。

**改后**：全部改成整面墙的绝对坐标：

- 横缝（层号）：`course = tile_size_ * 0.30f`，起点 `first_row = floor(bottom / course)`，
  逐层 `+course`，只在 `max(ya, y0)` 处画一条 —— 左右两半的层号算出来是同一个整数序列。
- 竖缝：`wall_left = board_origin_.x`、`wall_right = wall_left + board_w`、
  `brick_w = tile_size_ / 3`，奇数层偏移 `brick_w * 0.5`，从 `wall_left` 递增到 `wall_right`，
  再与当前格的 `left/right` 求交才落笔。

**验证**（`hd_v2.png`，逐像素扫色差 >5 的边界）：

```
左墙 x=60   横缝 y: 159 203 247 290 334 ...
右墙 x=1880 横缝 y: 159 203 247 290 334 ...
```

两列完全一致，层高 43~44 px 等距；竖缝左墙 `36 85 133 203 255 294`、
右墙 `1786 1835 1884`，间距同为 48~49 px。

## 二、分辨率（`Classes/AppDelegate.cpp`）

1. **窗口开满屏幕**：新增 `MaxWindowSize()`，`SystemParametersInfoW(SPI_GETWORKAREA)`
   取工作区，横减 48 / 纵减 96 留给标题栏和边框，按 16:9 收缩，上限 1920x1080。
   本机屏幕 1707x1067（150% 缩放），实开 client 1920x1080。
2. **字纹理跟倍率**：原来写死 `setContentScaleFactor(1.0f)`，Label 纹理按
   `fontSize × 1.0` 生成，放大 1.5 倍显示就是糊的。改成
   `win_scale = 窗口宽 / 1280`，夹在 `[1.0, 2.0]` 之间喂给 contentScaleFactor。
3. **MSAA**：`GLContextAttrs` 末位 `0 → 4`，斜边锯齿变细。

**验证**：同区域（订单面板「香煎肉排」四个字）FIND_EDGES 标准差
`60.46 → 71.85`，锐度 +19%。

## 三、编译注意

改完代码**必须先关掉正在运行的 `HelloCpp.exe` 再编译**，
否则 MSBuild 往 `Release.win32\` 复制 freetype / glfw / curl 等 prebuilt 时
目标文件被占用，报一串 `error MSB3073`（xcopy 失败），但 vcxproj 本身是好的。

```bash
powershell -NoProfile -Command "Get-Process HelloCpp -EA SilentlyContinue | Stop-Process -Force"
cd proj.win32 && MSBuild.exe HelloCpp.sln -p:Configuration=Release -p:Platform=Win32
```

## 四、产物

- `hd_v2.png` — 1920x1080 全屏截图（本次）
- `hd_v1.png` — 分辨率提升前（对照）
- `deliver_hd.png` — 缩略图 + 墙面放大对照
- `cmp_text.png` — 字纹理前后对比

以上几张图留在本地工程根目录做调试对照，根目录 `*.png` 被 `.gitignore` 排除，不在仓库里。

## 五、现行参数（与上文不同之处）

- `MaxWindowSize()`（`Classes/AppDelegate.cpp:70-92`）按工作区留 48/96 后取最大 16:9，**上限 2560x1600 比例即 2560 宽**（原文写的 1920 上限已改）。
- `contentScaleFactor`（`Classes/AppDelegate.cpp:182-183`）为 `std::min(4.0f, std::max(3.0f, win_scale * 1.5f))`，下限 3.0、上限 4.0（原文 `[1.0, 2.0]` 已改）。
- `GLContextAttrs`（`Classes/AppDelegate.cpp:111`）为 `{8, 8, 8, 8, 24, 8, 4}`，MSAA 4 不变。
