# M0 版本锁定：FC 日本版 `[f1]`

**唯一基线是完整 `.nes` 的 SHA-256，不是文件名。** 指定文件留在项目之外，不补丁、不去头改写、不换版本。以下指纹于 2026-11-27（UTC+08）以 `shasum` 和本项目的只读工具复核。

| 项目 | 本机 `[f1]` |
|---|---|
| 文件名 | `Majou Densetsu 2 - Daimashikyou Galious (J).nes` |
| 容器 | iNES 1.0；131,088 字节；16 字节头 `4e45531a080021000000000000000000` |
| 硬件描述 | mapper 2；8 × 16 KiB PRG；0 字节 CHR ROM；无 trainer；垂直镜像。Mesen 两条记录均标注 8 KiB CHR RAM。 |
| 全文件 SHA-256 | `4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a` |
| 全文件 SHA-1 | `f0a48f51ef3e23c26a8cdd9df3b0ea71534154f5` |
| 全文件 MD5 | `63a6c9cb1cd16834dfa7ff882f7325e9` |
| 去头 PRG（131,072 字节） | CRC32 `78B09986`；SHA-1 `9ff5514c5b7d5b2d98696faa068aae5edccbc5d6`；MD5 `64e9493b942394168042645834a7f3fb` |

```sh
ROM='/Users/chennan/.hermes/cache/scratch/galious/Majou Densetsu 2 - Daimashikyou Galious (J).nes'
shasum -a 256 "$ROM"
shasum -a 1 "$ROM"
python3 tools/inspect_rom.py "$ROM"
```

## 对照清单

| ID | 来源/指纹范围 | M0 判定 |
|---|---|---|
| `fc-j-f1` | [TASVideos 1349G 游戏页](https://tasvideos.org/1349G)标为 `[f1]`/`Bad`，全文件 SHA-1 与本机相同；[2192M](https://tasvideos.org/2192M)明确关联该版本，其 `.fcm` 头的 ROM MD5 与本机去头 PRG 一致。 | 项目唯一允许的 ROM；录像来源可关联到基线，不等于已经回放同步。 |
| `fc-j-nointro` | [No-Intro 数据（libretro 镜像）](https://raw.githubusercontent.com/libretro/libretro-database/master/metadat/no-intro/Nintendo%20-%20Nintendo%20Entertainment%20System.dat)列有去头 `.unh` CRC32 `4536FE1C`、SHA-1 `5fb00544164daba035d09da075a2ae20c8294372`；带头 `.nes` CRC32 `E1F8F2F4`、SHA-1 `254d8f105fbc6c851ba7c64a0e9601fed8fa4ed4`（同为 131,088 字节）。[Mesen2 数据库](https://raw.githubusercontent.com/SourMesen/Mesen2/master/UI/Dependencies/MesenNesDB.txt)分别收录 `4536FE1C` 与 `78B09986`，前者另标 `Famicom` / `HVC-UNROM` / `HVC-UNROM-03`。 | 不在白名单；本轮未获取或读取标准 dump 实体。 |
| `fc-j-guide-unidentified` | [日文 FC 攻略](https://arl.sakura.ne.jp/game/garious/)未注明 ROM 哈希。 | 用于房间、物品、路线索引；不作 `[f1]` 的帧级证明。 |
| `msx` / `braingames-msx` | [Brain Games 重制](https://mog.jorito.net/)基于 MSX；五世界结构不适用。 | 不填补 FC 资料空缺；代码与素材不引入。 |

**能确认的版本差异**：两条记录的去头长度相同但 CRC32、SHA-1 均不同，差异不止 iNES 头。`[f1]` 和 `Bad` 是来源标签，不证明本机文件损坏，不说明哪些 PRG 地址改动，也不能据此认定地图、密码、玩法或时序发生变化。将来如有用户自备标准卡带 dump 或实机，另建版本 ID 和对照集，不与 `[f1]` 截图、输入、密码或存档夹具混用。版本签名复核不依赖数据库实时状态。
