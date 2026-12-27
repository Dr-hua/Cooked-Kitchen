# UI 截图目录

## 单持与订单超时（2026-12-27，第二题要求验收截图）

| 文件 | 说明 |
|---|---|
| `single-hold.png` | 单持：顶栏“手上：生面包”，拿面包时再按空格取面包被拒，底部提示“手上已经拿着东西，先放下再取面包”；操作提示已无 Q 换手 |
| `order-timeout.png` | 订单超时：第一张订单（香煎肉排 32 秒）到期后从面板消失，底部消息条显示“订单超时：香煎肉排”，右上角过期计数随之增加 |

复现：

```
CK_LEVEL=0 CK_SCRIPT="u,u,s,x,x" CK_SHOT=<abs.png> CK_SHOT_FRAME=120 ./HelloCpp.exe
CK_LEVEL=0 CK_SCRIPT="<600 个 x>" CK_SHOT=<abs.png> CK_SHOT_FRAME=4496 ./HelloCpp.exe
```

`CK_SCRIPT` 字母：`u/d/l/r` 移动，`s` 交互，`x` 空等一步（约 12 帧 = 1 秒）。订单超时提示只显示 2 秒，截图帧要落在到期后 0–2 秒内。

## dual-*.png（2026-12-15，双持旧版截图，已被单持取代，仅留作历史）

`dual-hold.png` 两只手各拿一个面包；`dual-swap.png` 按 Q 换手。现行版本已取消双持与 Q 键。

## after-fix-*.png（2026-12-15，三处代码修复后的验收截图）

| 文件 | 页面 | 说明 |
|---|---|---|
| `after-fix-menu.png` | 主菜单 | 5 个图标居中排列，`开始游戏` 按钮正常，背景为 `menu_bg.png` 实拍厨房 + 暖白薄纱 |
| `after-fix-select.png` | 选关 | 两关卡片，时长为 180s / 210s，目标分 300 / 480 |
| `after-fix-game.png` | 第一关游戏内 | **重点验收**：顶部料筐依次为 生菜 / 番茄 / 肉 / 面包 / 奶酪，文字由 `CrateStation::ingredient()` 直读 |

游戏内截图要看的点：
- 料筐文字与筐内食材图一致（修复前靠 `ParseIngredientType(StatusText())` 反解，一旦 StatusText 格式变动就全部静默退回“番茄”）
- 灶台、菜板、盘子、出餐口、垃圾桶图标与文字齐全
- 左下订单卡两条订单带倒计时与进度条
- 右上“空手”状态、顶部计时条

## B/（历史对照截图，2026-12-15 上午）

`B/B-menu.png` `B/B-select.png` `B/B-game.png` `B/B-result.png` `B/B-play.png`（`B/` 与 `cream/`、`_tmp/` 同被 .gitignore 排除，只存在于本地工作目录）
用于与旧版逐页对比。该版包含实拍背景、工位金色呼吸高亮、灶台进度条贴台面、手绘感叹号警示、厨师背面贴图、移动插值。

## 其他

`0-*.png` `01-*.png` `02-*.png` `03-*.png` `03b-*.png` `04-*.png` 是更早版本的截图，`_crop_q*.png` 是四角裁切排查用。
`cream/` 是已废弃的奶油主题（`CK_THEME=cream`）配色截图，`_tmp/` 是三栏对照图，二者均不在仓库内。

## 复现截图

```
cd projects/Cooked-Kitchen/proj.win32/Release.win32
CK_SCENE=menu   CK_SHOT=<abs.png> CK_SHOT_FRAME=60 ./HelloCpp.exe
CK_SCENE=select CK_SHOT=<abs.png> CK_SHOT_FRAME=60 ./HelloCpp.exe
CK_LEVEL=0      CK_SHOT=<abs.png> CK_SHOT_FRAME=90 ./HelloCpp.exe
```

结果写在当前目录 `ck_shot_result.txt`，`ok=1` 为成功。截图走 RenderTexture，窗口被遮挡也能拿到真实画面。
