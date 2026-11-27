# M3 · 验收证据

2026-11-27（UTC+08），Apple Silicon、macOS 15.6.1；CMake 4.2.3、Apple Clang 17、vendored SDL2。`cmake -S . -B build -G 'Unix Makefiles'`、`make -C build`、`ctest --test-dir build --output-on-failure` 均成功，**5/5**：M2 回放、M3 战役回放、SDL 键盘/虚拟手柄、ROM 元数据工具、只读房间样本探针。未做实体手柄、扬声器听测或干净机分发验收。

## 从新档到结局

`tests/m3_route.hpp` 仅包含冻结的**重制**输入，不含原版影片/ROM，不根据测试中坐标、HP 或随机结果选键。`build/galious_campaign_test` 同时运行两路，逐输入比较全状态及保存数据。回放 **34,075 tick、169 次硬转场、2 次换人、1 次实际死亡、2 次 Athena 存盘、1 次 Continue 从临时文件读盘、1 次错误仪式后重试、40 帧墙边钳位、2 次 Mine 破墙**，从标题到后日谈。包括 W3 取 Mine、回 W1 取 Magical Wear、绕行 W5 拿 Cross/Harp、救援，不是最短路线。另保留 M2 的 **3,585 tick / 18 次硬切**回归。房间拓扑测试遍历城堡/W1/W2/W3/W4/W5/救援 **29/38/17/15/16/15/3** 格；不等于 133 格均人工实机走查。

| Boss | 回放中有效扣血次数 | 证据 |
|---|---:|---|
| W1 骨龙 | 6 | [开战](boss-1.png) |
| W2 海葵 | 10 | [开战](boss-2.png) |
| W3 Monster | 8 | [开战](boss-3.png) |
| W4 King Dragon | 10 | [开战](boss-4.png) |
| W5 Galious | 12 | [开战](boss-5.png)、[后日谈](ending.png) |

五战各召唤一次、各取得一枚 Boss Great Key；W1–4 按门正常回城，W5 进救援。硬切局部状态重置，永久道具持久；单测覆盖 G2→G3、校验错误、Death 费用/复活、W2 拒绝 W1 咒语、Wing 递降传送、Cross 箭伤和盾反弹。上表 PNG 用 `build/galious_campaign_test <现有目录>` 产生的逻辑 PPM 转换，非 WindowServer 截图；伤害次数是重制夹具结果，不是原版数据。

## 窗口与像素

`open -n build/GaliousFC.app` 通过 LaunchServices 在实际 WindowServer 打开窗口。在临时 `HOME` 启动、F5 存 G3、退出后重开，从标题 ↓ 继续。没有写入日常账户的存档：[首次存盘](launchservices.png)、[重启续档](continued.png)。

`GaliousFC --proof-1x DIR` 和 `--proof-retina DIR` 在 Cocoa 实际 drawable 上逐 RGB 像素对比棋盘/黑边；未出现中间色，退出桌面全屏恢复窗口尺寸。

| 模式 | drawable | 视口 `(x,y) / 宽×高` | 截图 |
|---|---:|---|---|
| 1× | 321×285 | `(32,22) / 256×240` | [探针](1x.png) |
| Retina 4× | 1282×962 | `(129,1) / 1024×960` | [探针](retina.png)、[标题](title.png)、[开局](castle.png) |
| 全屏 8× | 3024×1964 | `(488,22) / 2048×1920` | [探针](fullscreen.png) |

## 包与原路径文件

开发包主程序为 Mach-O arm64，`codesign --verify --deep --strict` 通过；动态链接仅 macOS 系统库／框架。`.app` 文件清单仅主程序、Info.plist、签名和 SDL2 许可；仓库 PNG 均来自重制。只读解析工具仍仅验证原样本基础布局与图块定义摘要，`assets_written=0`，无 ROM、提取资源或原版原始输入流进入 Git/.app。

最终独立 `shasum -a 256`：`4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a`，与开工一致。
