# FC 地图第二阶段 · 原生运行路径

## 实际启用方式

macOS `GaliousFC --rom <[f1] ROM>` 和 iOS 标题页 Files 共用原导入器。图形、音频、地图来自同一个通过 SHA-256 白名单的内存缓冲，生成单个有载荷校验的 `GFMEDIA2` 缓存并原子替换。地图区段保存解码后的矩阵、图层、碰撞、对象和门服务，不保存 ROM 或原始 PRG 银行。正常包没有这个文件；只允许本机内置 iOS 版随包携带它。`GFMEDIA1` 保持可读，但不含原生地图，升级需**重新导入一次**。

有 `GFMEDIA2` 的 SDL 会话使用 `fc::Run`；没有的会话保留标题上明确标出的旧 Demo。原生路线用 `(world, row, x, y)` 和状态位选择地图，不读 `Room` 枚举，也不借用旧攻略地形。原生存档位于原 Application Support 下的 `checkpoint.fc1`，用独立版本/校验，旧 G2/G3 不迁移。F5/iOS Select 保存，标题 Down/iOS Select 继续。原生分支未提供旧密码的导入或复制。

## 已接入的路径与精度

| 项目 | 本阶段行为 | 证据和未闭合项 |
|---|---|---|
| 布局与横滚 | 6 区整套矩阵（基础 266 非空槽），开局 `$12`，普通横行按 1 px/逻辑 tick，连续拼接相邻页。 | 普通移动 `$819F/$81DF`；开局和 `$12 ⇄ $11` 已实测。HUD 不画攻略格编号。 |
| 梯路 | 用 ROM 碰撞位；匹配 B5 `$8765/$8769` 的 X±2、Y−2/Y+17 和 `$08` 分类。支持梯中移动、向下首步 `$11`、上下画面换行。 | 外部 `[f1]` 对照从 x=1416 上、下梯；向下 y=80→97→128，向上出到上一行 y=224。其余梯型、特殊地块、破坏型覆盖和不同角色的逐象限探针未逐条移植。 |
| 门、封印与交易 | Down 由解码的 `$20` 几何和服务记录派发；城堡入口按槽检查原版 Great Key 位（`B7:$FB3E–59`）；W2 `$2E`，W5 `$28`。交易价格用 `$FB8F/$FBA2` 的 BCD 数据。 | 支持世界入场/返城、门厅及部分祠和交易功能。共用临时入门室 `$FA68` 仍以交互面板表示；通用转场 20 tick 不是逐门周期。 |
| 对象 | 按行、世界 X 及相机窗口加载解码记录。宝箱剑开与接触取物；取物位、敌人 HP 种子和接触操作数按记录。 | 开局 `B6:$9254` 实测；敌人运动、接触 HP 换算、掉落与普通对象激活边界是过渡规则。道具位保持不意味着所有原版效果已实现。 |
| Boss/救援 | 走解码附加行、门厅和原版咒文；接入 192 tick 召唤计数及 217 逻辑更新后生成 Great Key，按原对象号和 HP 种子。W5 有 `$2C` 救援分支及结局钩子。 | 五战 AI、伤害、部分落地位置和救援脚本尚未同原版对齐；不能以合成夹具通过证明原生通关。 |
| 持久化 | 原生坐标、角色、HP、原版物品位、计数及结局按独立存档读写。 | 拒绝空页/不合法区域/损坏文件；不在 Boss/门厅暂态写普通检查点。 |

**0.5.0 发布门槛仍未通过。** 已移除玩法对旧 Demo 房间表的依赖，但原生五世界路线尚未录成。现有旧地图的全篇回放只算回归；不能用它给 0.5.0 三件套验收。

## 验收记录（2026-11-28）

```sh
ROM="$HOME/.hermes/cache/scratch/galious/Majou Densetsu 2 - Daimashikyou Galious (J).nes"
cmake -S . -B build -DGALIOUS_TEST_ROM="$ROM"
make -C build -j8
ctest --test-dir build --output-on-failure -V
```

- 桌面 CTest 两轮 **17/17**。梯路、锁门/返城、对象裁入裁出和持有位、Boss 召唤/奖励/救援、坐标存档、缓存分别用合成夹具；固定 ROM 的额外测试通过 `GALIOUS_TEST_ROM` 显式启用，不在 CI 散布输入。
- 固定 `[f1]` 冷启动 **384 tick**：直接导入与无 ROM 参数缓存重载后的两份状态逐 tick 一致。验证 `$12`、开箱取 `$3A`、`$12 ⇄ $11` 的两次 1 px 跨页、梯路跨行和换人。正常几何和对象更新均参与；**不是通关回放**。旧 Demo 的回放另作为回归。
- macOS/Cocoa 的 1×、Retina 4×、桌面全屏 8× 像素探针通过。iPhone 17 Pro arm64 模拟器用实际虚拟 Start 进 `$12`、按 Select 写 `checkpoint.fc1`，重启后从标题 Select 读回。开局和读档画面均为 4× 整数像素；与 `$12` 解码渲染比对，屏蔽人物和箱子的小区域后 **46,599/46,599** 背景 RGB 像素相同。不以这项证明前景、HUD 或不同 ROM 运行时刻的逐像素一致。
- 本机证据目录 `/tmp/galious-fc-stage2/`：`ctest-a.log`、`ctest-b.log`、`pixels/`、`sim-run.log`、`ios-pixels.log`、`ios-opening-landscape.png`、`ios-save-landscape.png`、`ios-resume-landscape.png`。原版素材和截图不入库。

### 打包预检与发布停点

- 常规 IPA 脚本显式清空 `GALIOUS_IOS_BUNDLED_MEDIA`，以免旧 CMake 缓存串入本机资源。内置脚本只在本机用通过白名单的 ROM 生成新版缓存；启动仅在缓存同时包含图、音和地图时选择只读内置资源。
- 常规及内置 **iPhoneOS arm64 `.app`** 均已构建：`vtool` 为 `IOS`，无签名或 `LC_RPATH`，`otool -L` 只有系统依赖。内置目录多出的唯一文件为 `BundledMedia/original-media.cache`，与本机提取器输出逐字节一致。日志 `dev-regular-audit.log`、`dev-private-audit.log`。
- 这不是发布验收。未提升版本、未向 `dist/` 写 0.5.0 或校验文件；旧包保留。待补原生五世界通关回放、验证动态地块、特殊门和真实救援段后再打 DMG / 常规 IPA / 内置 IPA。
- 原路径 [f1] 前后 SHA-256 均为 `4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a`。
