# M3 · 五世界实现与规则表

本构建能从新档完成五战并救出 Pampers。房间名可与 [FC 结构索引](world-spec.md) 互查；**下表是重制的玩法合同**。133 个带标号房间是依据关键节点独立编排的可玩拓扑，不是逐格复制。标号间的入口、平台、路线、敌人配置和数值可能与 FC 不同。[采样与仍未证实的细节](m3-sampling.md) 单列。

## 走法与 Boss

| 区域 | 房间数 | 主通路与战斗 |
|---|---:|---|
| 城堡 | 29 | E-5 起步，F-5 下层取 Great Key。F-7 左路至 H-7，右路经 H-2 通 I-4，F-7 下门附近另有通 Athena 的捷径。Athena 右侧可通 C-5/C-4/A-4 支路；北道经 H-2 通 F-1/E-1。 |
| W1 森 | 38 | `城:F-7 ⇄ W1:A-5`。C-6 买蒙古剑，从 D-4 破墙，E-3 用 `A A A B B B` 召骨龙。剑或普通 Arrow 打龙首；骨弹可裂成两个。可在 W3 拿 Mine 后回 D-7 炸墙，取 E-7 的 Wear。 |
| W2 火山 | 17 | `城:A-4 ⇄ W2:H-2`。E-3 买 Balloon Bomber；E-4 去 G-4 需 Aphrodite 或 Necklace；经 G-6/H-6 到 I-6，取 Onion，`← ↑ → ↓ → ↑` 召海葵。朝其下方打气球；敌人从上方下弹、变更位置。 |
| W3 墓场 | 15 | `城:I-4 ⇄ W3:D-9`。B-8 取 Mine，E-5 取 Oar 后可走 D-2 水面。F-4 去 D-2 需 Popolon 或 Bracelet。C-1 用 `A → B ← B B B B B` 召 Monster；剑或 Rolling Fire。 |
| W4 冰 | 16 | `城:E-1 ⇄ W4:E-11`。Wear 解除左右反向；Candle 照亮 C-6/C-7。先去 A-11 拿 Puppet，再到 E-1 用 `A B A A B B A ↓ B ↑` 召 King Dragon；龙首推进、留下龙身，剑、Mine、Balloon 或 Fire。 |
| W5 遗迹 | 15 | 在城 H-7 祭台按上用 Puppet，过 I-7 到 H-8。`城:H-8 ⇄ W5:F-5`。Bible 恢复横移速度，A-5 的 Cross 让普通箭可击 Galious，K-6 购 Harp，在 F-3 打开到 F-1 的梯路。`→ A B ← A B ↑ ↑ ↓ B A A` 召 Galious；突进位置变化并放焰弹。取最终钥匙后向右进救援。 |
| 救援 | 3 | 从 W5:F-1 脱出，沿砖道两段下门到 A-3；触及摇篮进入团聚画面，转后日谈，随后 Enter 回标题。 |

房间名区分城堡与世界。到印记处按 **↑** 开启重制的仪式输入，再按表中逻辑键：**A=Z（手柄 A），B=X（手柄 B）**；每个方向、A/B 都要释放后再按。同拍多键或错误键清空序列；最后一键进入 192 个重制 tick 的彩印，Boss 随后出现。击败后先拾钥匙再退场；不取钥匙就离开，战斗重置。武器具体伤害、碰撞区与运动为重制数值，不作 FC 帧承诺。

## 门、钥匙、祭台

| 门／服务 | 条件与结果 |
|---|---|
| F-7→W1 / A-4→W2 / I-4→W3 / E-1→W4 / H-8→W5 | 依次查城堡初始、骨龙、海葵、Monster、King Dragon 的各自 Great Key，钥匙永久且不可互换；I-4 另查 Balloon Bomber。W5→救援另查 Galious 的钥匙。 |
| W1:D-4→E-4；W1:D-7→E-7 | 前者要蒙古剑且实体墙须打通；后者必须用 Mine 引爆。硬切重进砖墙重装，永久道具不重生。 |
| W2:E-4→G-4；W3:F-4→D-2 | 分别为女子、男子外门，Necklace／Bracelet 通融。门是入场条件，不向原版外推房内切换规则。 |
| W2:H-6→I-6；W2 印记 | Balloon Bomber 入场；I-6 取 Onion 后可启召唤，返 H-6 时熔岩隔断消失。Boots 对付蒸汽，不由 Onion 替代。 |
| W3:D-2→C-1 | Oar 填通水面，并开放近 Boss 出口。 |
| 城:H-7→I-7；W5:F-3→F-1 | 分别用 Puppet 在 H-7 激活桥（持久），持 Harp 显露梯口。 |
| 城:D-6／C-7／C-5 和 J-6 | Athena 保存；Death 复活需 Salt，且付 100 币/100 箭、同伴确实倒下；妖精等待约 1 秒恢复当前英雄。 |
| 城:F-1／K-4 | F-1 禁跳；K-4 有降岩判定，Sabre 免疫。 |

## 道具目录

`src/world.cpp` 是位置、价格、门规则的执行表，回归检查每个永久标记恰有一个取得点。部分经攻略确认用途、未测具体倍率的效果，在本重制中以原创新数值落实。

| 道具 | 重制行为 |
|---|---|
| 城堡与五张迷宫地图、Lamp | 菜单持 ↑ 看本区域图；Lamp 使 Boss 格闪烁。 |
| 六枚 Great Key | 开相应世界门或救援口；Boss 已拾奖励后不重召。 |
| Arrow、Ceramic Arrow、五处 Quiver | 选为副武器后按 C 花 1 支；陶箭不打骨龙，箭袋加 30/50，最多 255；初次普通箭提供 20 发。 |
| 蒙古剑、Muramasa、Belt | 破普通墙；Muramasa 剑伤加倍；Belt 让 Aphrodite 一击破普通墙。 |
| Astro Shield、Great Shield | 正面对特定弹有效；Great Shield 额外减伤。 |
| Angel Ring、Devil Wing | 换人菜单 ↓ 回所在世界入口／城堡 Athena；↑+C 递降选择已去过世界的城堡门；召唤或战斗中不传送。 |
| Salt、Parasol、Puppet、Candle、Cross | 开放 Death 服务；菜单 ←+C 清本房蝙蝠；架桥；暗室照明；开放普通箭对 Galious 的伤害。 |
| Boots、Sabre、Bottle、Belt、Earring | 蒸汽免疫；落岩免疫；双倍经验；破墙能力；Popolon 同时三发副武器。经验每 8 点回 1 HP 是重制约定。 |
| Balloon Bomber、Mine、Rolling Fire、Fire | 上升投弹／延时定点爆炸／横向火弹。拾取时会装备，菜单 C 循环已持武器，C 实战发射。 |
| Black Onion、Necklace、Bracelet、Pendant、Oar | 火山区开道；两种性别门通融；减轻 Popolon 水伤；通水面。 |
| Magical Wear、Bible、Harp | 解除冰区反向、解除遗迹减速、开放 W5 梯口。 |
| 各世界 Holy Water、Magical Rod、Mantle；城堡两处钱箱 | 圣水恢复两人；Rod 拾取时给当前英雄最多 +3 HP；Mantle 降本世界伤害；钱箱给 80/150 币。用途的具体数值为重制约定。 |

## G3 保存与重试

- Athena 上键、F5 均可保存；F6 复制当前可保存进度对应的密码。标题/死亡界面：↓ 继续、F9 输入密码，Enter 开新档／回标题。队友还活着时，死亡界面 → 可由队友带当前进度回 Athena，再到 Death 复活。结局页 F5/F6 可保存/复制结局标记。
- `~/Library/Application Support/local.galiousfc.macos/checkpoint.g3`；临时文件后 rename，用户目录写入。新格式 `G3-` 加 29 个字符，持久记录道具位、已到访世界、英雄及双方 HP、金币/箭量、当前副武器、经验、Puppet 桥、结局与锚点，含校验字节。城堡按已解锁锚点恢复，世界内回该世界入口，救援内回遗迹入口；已完成的结局档回结局。不保存弹、当前 Boss 血量、敌人、坐标和可破砖。
- 老 `checkpoint.g2` 可回读，F9 接受 G2，下一次明确保存才生成 G3。不是 FC 密码编码；坏校验、异常锚点、不合法数值或钥匙链直接拒绝。

## 资产清单

`src/art.cpp` 以内建图形指令绘制 256×240 画布、像素字、人物、场景、五战与结局；`src/sound.cpp` 合成跳跃、剑、伤害、门、存档等提示音。只有 SDL2 许可随包；无原版或 MSX 音图、字节布局、可执行 ROM、模拟器。截图只使用本开发包的输出。发行审查仍按 [资产政策](asset-policy.md) 执行。
