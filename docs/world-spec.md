# 旧版城堡与五世界攻略索引（历史）

> 不再作为实现依据。旧重制的手搭平台和连边不是原版。FC [f1] 的原生区号、尺寸、入口和验证证据见 [ROM 地图解码](fc-map-decoded.md)。下文的字母数字只保留作历史引用，不是原生 ID。

范围：城堡、五个迷宫及最终救援。`城:E-5`、`W1:E-3` 使用日文攻略的图格坐标，不是 ROM room ID，也不隐含每格都有可达房间或每过一格就切屏。2192M 开头能看到城堡画面随角色移动滚动，**不得按格线实现瞬切**。本页整理关键格与连接，不抄全图、不复刻地图数据。

- **图证**：在攻略图上可见标记、平台口或梯子；碰撞、滚动和转场条件仍需 `[f1]` 实测。
- **文证**：攻略流程/物品表或 TAS 作者文字支持，攻略使用的 dump 未标定。不表示逐帧确认。
- **待核**：来源冲突、同版本未复核、具体帧或边未锁定。表中 Boss 名为攻略称呼。

## 城堡及进出世界

| 格/连接 | 结构、门槛与道具 | 证据 |
|---|---|---|
| `D-5 ⇄ E-5（起点，地图） ⇄ F-5（Great Key）` | 城堡大图把起点标在 E-5 上层梯旁；D/E、E/F 跨格上层平台相接，F-5 的钥匙箱在下层。初期可用这三格作切片，保留可退回的通路。 | 图证 [G0] 大图；[G1]；[T2] 开头画面；钥匙箱实际拾取路径待核。 |
| `F-5 ⇄ F-6` | F-5 下缘和 F-6 上缘之间可见同列梯子。F-6 有 Devil Wing；建议把这里当后续梯子/摄像机样本，而非硬塞进 3 格切片。 | 图证 [G0]；[G2]。 |
| `D-2 / E-3 / F-4` | Lamp、矢筒、Arrow；同城前期探索节点。 | [G1] 文证。 |
| `D-6 / C-7 / D-7 / B-7` | Athena 密码祠；Death 复活祠；Angel Ring；Salt（攻略称解锁复活祠）。 | [G1–2]、[GI] 文证，费用与状态重置待实测。 |
| `C-4 / C-5 / A-9 / K-4 / J-6 / J-7` | Ceramic Arrow；妖精点；Boots；Sabre（攻略用 Mine 抵达）；妖精点；Bottle。 | [G2]、[G7]、[G9] 文证。 |
| `城:F-7 → W1`；`W1:A-5 → 城` | 初始 Great Key 路线通向 W1，攻略建议先去 W1 买蒙古剑再回城。 | [G1] 图证/文证；返城落点待核。 |
| `城:A-4 → W2`；`W2:H-2 → 城` | W1 Boss 掉钥匙后继续。城堡图 A-4 有祠、A-7 无同类标记，[G2] 表也指 A-4，但 [G3] 末尾写 A-7。 | **采用 A-4**，见 [M3 锚点/录像证据](m3-sampling.md#冲突结论)；[G0 G2–4 T3]。 |
| `城:I-4 → W3`；`W3:D-9 → 城` | I-4 上部入口；攻略用 W2 的 Balloon Bomber 上去。 | [G5 G6] 图证/文证；是不是唯一进入方式待核。 |
| `城:E-1 → W4`；`W4:E-11 → 城` | 攻略从 F-1 侧接近，F-1 有禁跳地砖；正常操作对照建议先用 Mine 回 W1:E-7 取 Magical Wear。 | [G2 G7–8] 图证/文证。 |
| `城:H-7 → I-7（用 Puppet 架路）`；`城:H-8 → W5`；`W5:F-5 → 城` | [G9] 将入口写成 E-8，但城堡大图显示 H-8 深色房格有祠，E-8 对应 [G2] 矢筒点。 | **采用 H-8**，见 [M3 锚点/录像证据](m3-sampling.md#冲突结论)；不把 H-7/I-7 至 H-8 的中间边或返城落点视为已证实。[G0 G2 G9–10]。 |

[T3] 支持整体进程「城堡初始钥匙 → W1 → W2 → W3 → W4 → W5」，后续钥匙由 Boss 守卫。这只说明进程依赖，不证明每段城堡路径唯一或每把钥匙怎样消耗。

## 迷宫关键房间、Boss 与门槛

召唤序列是攻略的 **NES 逻辑键名**，不是 Mac 键位或已测帧表；方向使用箭头。未验证允许间隔、重置、输入边沿/保持规则或失败状态。

| 区域 | 关键格、物品和可追溯连接 | Boss 格、召唤、结果 | 来源/不确定项 |
|---|---|---|---|
| **W1 森之迷宫** `森の迷宮` | `A-5` 返城；`C-3` 地图；`C-6` Mongolian Sword（20）；`D-1` 圣水；`D-2/F-2` 水边提示/生成块区；`E-5` Magical Rod；`G-5` Astro Shield；`I-5` Mantle；`B-6` 召唤提示；`H-6` Necklace；`E-7` Magical Wear（后带 Mine 回拿）。攻略给盾铺支路 `H-3 ↓ H-4 ↓ H-5 → G-5`，下落时有落点要求。 | `E-3` ボニードラゴン（骨龙）；`A A A B B B`；攻略称脸受剑/普通 Arrow 伤害，Ceramic Arrow 无效；掉 Great Key。 | [G1 G3 G7 GI]。G3 表指 `F-2` 生块而正文写 `D-2`；分开标注提示点和实际触发点，待核。首 Boss 的骨头相位、受击区、掉落帧未证实；参见 M3 录像事件窗。 |
| **W2 火山之迷宫** `火山の迷宮` | `H-2` 返城；`I-1` 地图；`B-2` Magical Rod；`E-3` Balloon Bomber（20），攻略从 `E-1` 以跳跃坠落接 `E-4` 落脚；`D-5` Bracelet；`D-6` 圣水；`I-6` Black Onion，攻略称下层岩浆变砖以通往 Boss。女子区门槛可用 W1 Necklace 绕开。 | `I-6` シーアネモネ（海葵）；攻略 Boss 段写 `A A A B B B`，但 `G-4` 提示写 `← ↑ → ↓ → ↑`；用 Balloon Bomber，掉 Great Key。 | [G3–4 GI]。**采用 `← ↑ → ↓ → ↑`**；[f1] 召唤表见 [M3](m3-sampling.md#冲突结论)；Candle 为 `D-2`（G4）或 `B-5`（GI），不锁定坐标。岩浆转换范围和性别门的具体状态待测。 |
| **W3 墓场之迷宫** `墓場の迷宮` | `D-9` 返城；`D-8` 地图；`B-8` Mine；`C-3` Pendant；`C-5` Earring；`F-4` Rolling Fire；`D-5 → E-5` 隐道取 Oar；`D-2` 水面通过点（Oar）；`F-6` 召唤提示。男子区可用 W2 Bracelet 改变可用角色。 | `C-1` モンスター（Monster）；`A → B ← B B B B B`；攻略称剑和 Rolling Fire 有效；掉 Great Key。 | [G5–6 GI]。G6 页内标题另写「洞窟」，以导航和地图目录的「墓場」作索引名。G6 正文有一处把 C-5 的 Earring 写成 Pendant，以表和 GI 区分两物。 |
| **W4 冰之迷宫** `氷の迷宮` | `E-11` 返城；`C-9` 地图；`C-6/C-7` 黑暗区（可用 W2 Candle）；`D-3` Great Shield；`C-8` Muramasa；`A-11` Puppet（用于 `城:H-7`）；`D-10` 召唤提示。攻略称未带 W1 Magical Wear 则左右反转。 | `E-1` キングドラゴン（King Dragon）；`A B A A B B A ↓ B ↑`；随龙首铺满房间；掉 Great Key。 | [G7–9 GI]。反转作用范围、龙首/身体碰撞和参数待核。 |
| **W5 遗迹之迷宫** `遺跡の迷宮` | `F-5` 返城 / Bible（攻略用于恢复移动速度）；`I-4` 地图；`A-5` Cross（让 Arrow 能打终 Boss）；`D-5` Magical Rod/提示；`K-6` Harp（380），用于打开 `F-1` 梯路。攻略给 Bible 路线 `F-5 → G-5 → G-4 → G-3 → G-4 → F-4 → F-3 → E-3 → E-4 → E-5 → F-5`。 | `F-1` ガリウス（Galious）；`→ A B ← A B ↑ ↑ ↓ B A A`；攻略称火焰环和重新现身，胸口可受剑伤；掉 Great Key。脱出后进入 Pampers 救援区，触及幼子后结局。 | [G9–11 GI]。救援区不另计第六世界；其入口触发及摄影机切换未锁定。文中速度倍率、Boss 选择现身位置的算法均待核。 |

## M1 先核的机制

- [GC] 与 [T3] 都描述 Popolon 按住跳键时长影响跳跃、Aphrodite 跳跃较固定；二者还在水中掉血、可同时发射的副武器和破坏块上不同。本轮只把这些当重放假设，不填初速、顶点帧、落地帧或数值。
- 用 `[f1]` 确认起点地形、角色切换入口及 commit 帧、平台跨格滚动、剑命中及转场先后。攻略的门、梯、不可跳区、下落控制均需单独复现 [GM]。房间 ID、完整邻接表、事件重进持久化和任一 Boss 的具体参数尚未从 PRG 解析。

## 资料索引

- [G0：日文 FC 攻略目录](https://arl.sakura.ne.jp/game/garious/)；[城堡全图](https://arl.sakura.ne.jp/game/garious/img/castle.gif)；[W1 森](https://arl.sakura.ne.jp/game/garious/img/world1.gif)、[W2 火山](https://arl.sakura.ne.jp/game/garious/img/world2.gif)、[W3 墓场](https://arl.sakura.ne.jp/game/garious/img/world3.gif)、[W4 冰](https://arl.sakura.ne.jp/game/garious/img/world4.gif)、[W5 遗迹](https://arl.sakura.ne.jp/game/garious/img/world5.gif)。
- [GM：地图符号](https://arl.sakura.ne.jp/game/garious/map.htm)、[GI：物品表](https://arl.sakura.ne.jp/game/garious/item.htm)、[GC：人物性能](https://arl.sakura.ne.jp/game/garious/chara.htm)。
- [G1：开局/蒙古剑](https://arl.sakura.ne.jp/game/garious/chart1.htm)、[G2：城堡探索](https://arl.sakura.ne.jp/game/garious/chart2.htm)、[G3：W1](https://arl.sakura.ne.jp/game/garious/chart3.htm)、[G4：W2](https://arl.sakura.ne.jp/game/garious/chart4.htm)、[G5：去 W3](https://arl.sakura.ne.jp/game/garious/chart5.htm)、[G6：W3](https://arl.sakura.ne.jp/game/garious/chart6.htm)。
- [G7：去 W4 前](https://arl.sakura.ne.jp/game/garious/chart7.htm)、[G8：W4](https://arl.sakura.ne.jp/game/garious/chart8.htm)、[G9：去 W5](https://arl.sakura.ne.jp/game/garious/chart9.htm)、[G10：W5](https://arl.sakura.ne.jp/game/garious/chart10.htm)、[G11：救援](https://arl.sakura.ne.jp/game/garious/chart11.htm)。
- [T1：TASVideos 1349G](https://tasvideos.org/1349G)、[T2：2192M 录像/回放](https://tasvideos.org/2192M)、[T3：1554S 作者说明](https://tasvideos.org/1554S)。
