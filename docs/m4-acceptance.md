# M4 · macOS 自用安装候选验收

- 环境：2026-11-27（UTC+08:00），Apple Silicon，macOS 15.6.1（24G90），真实 WindowServer。使用互相隔离的临时 `HOME` 和系统工具 `PATH`，未使用日常存档。这不是另一台机器、全新系统或新的登录账户。
- 被测文件：`/Users/chennan/galious-fc/dist/GaliousFC-0.3.0-arm64.dmg`，**734,244 字节**，SHA-256 `a00925d52f790043031c382d8eaa0ba76af5e30e2c5167a01ea3894a782285ba`。同目录 `SHA-256SUMS`；`hdiutil verify` 和 `shasum -a 256 -c SHA-256SUMS` 均通过。0.3.0 / build 4 / `local.galiousfc.macos`。
- 打包源码：`8bda26cf12c0a45f2c28ec3036c578c1a01ced0d`；`tools/package_dmg.sh` 从独立 Release 目录构建。以下运行截图和读回探针均来自该 DMG 内的应用或它的安装拷贝，不是旧开发构建。[构建与运行输出摘录](m4-evidence/checks.txt)。

## 逐项结果

| 检查 | 结果 | 证据 |
|---|---|---|
| CMake / make / CTest | 通过，**6/6** | W1 的 3,585 tick、战役的 34,075 tick，以及 SDL 输入、音频队列、ROM 元数据、只读房间样本。战役回放含 169 次硬转场、2 次换人、死亡、存读档、错误召唤重试、墙边和 Mine 回访，抵达结局。 |
| 自包含 / 原生执行 | 通过 | `lipo` 只有 `arm64`，`file` 为 thin Mach-O arm64，`vtool` 显示最低 macOS 15.0；在本机按原生架构运行，无 Rosetta。实际链接行含 `sdl2/libSDL2.a`；`otool -L` 全在 `/usr/lib` 或 `/System/Library`，无 `LC_RPATH`，禁读 Homebrew 时仍能启动。 |
| 只读挂载 / 拖拽布局 | 通过 | `hdiutil attach -readonly` + `mount` 显示 `read-only`；卷根只有 `GaliousFC.app` 和 `Applications -> /Applications`。用 `ditto` 模拟拖拽复制到临时 `Applications`，弹出映像后从该拷贝启动，未写 `/Applications`。[拷贝启动](m4-evidence/08-copied-title.png) |
| Bundle 资源与 ROM 边界 | 通过 | `.app` 文件白名单：可执行文件、`Info.plist`、`CodeResources` 和三份经过 `cmp` 复核的[第三方许可](third-party-notices.md)。美术和声音程序生成；DMG 无 ROM、提取资源或研究工具。 |
| 签名完整性 | 通过 | 挂载及拷贝上的 `codesign --verify --deep --strict` 均通过；`Signature=adhoc`、`TeamIdentifier=not set`。 |
| Gatekeeper 分发评估 | 预期拒绝；**未通过公开发行检查** | `spctl --status` 为 `assessments enabled`；`.app` 执行评估 `rejected`（3），映像打开评估 `rejected` / `source=no usable signature`（3）；`syspolicy_check distribution` 报 `Notary Ticket Missing`（70）。本地生成的文件可经 LaunchServices 启动，未改 Gatekeeper 设置，也未模拟浏览器下载带隔离标记的首次打开。 |
| 标题、新档、存档、续档 | 通过 | `open -n --env HOME=…` 从挂载路径启动；`lsof` 确认运行的是卷上的主程序。空 HOME 先无存档；Enter 进 E-5，切换 Aphrodite，F5 写入 `~/Library/Application Support/local.galiousfc.macos/checkpoint.g3`（32 字符加换行）；Esc 退出、换新进程、标题 ↓ 恢复 Aphrodite，存档哈希未被读档改写。[标题](m4-evidence/01-title.png) · [新档](m4-evidence/02-new-game.png) · [存盘](m4-evidence/03-saved-aphrodite.png) · [续档](m4-evidence/04-restored-aphrodite.png) |
| 无网与退出 | 通过 | 使用独立空 HOME、`env -i`、系统 PATH 和进程级 `(deny network*)`，并禁读 Homebrew 及原 ROM 目录。IPv4/IPv6 回环连接对照：无规则可连，同规则下均 `EPERM`；文件读取对照也被拒。同一挂载程序仍能到标题、开新档、写 G3、重开恢复；两进程按 Esc 正常退出且 `wait` 返回 0。[禁网标题](m4-evidence/05-offline-title.png) · [禁网存档](m4-evidence/06-offline-new-and-save.png) · [禁网续档](m4-evidence/07-offline-continued.png) |
| 键盘 / 手柄 | 通过自动复核 | 挂载版 `--verify-input` 通过键盘和 SDL 虚拟手柄 Start、D-pad、A、RB、摇杆、断开清零；未做实体手柄复测。 |
| 音频 | 通过设备级复核 | `--verify-audio` 在实际 CoreAudio 驱动下（同禁网条件）打开设备、把原创存档提示音排队并消费完毕；CTest dummy 驱动复核同一路径。未做人耳/扬声器听测。 |
| ROM 哈希复验 | 通过 | 原路径 FC 日本版 `[f1]` 开工及收尾整文件 SHA-256 均为 `4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a`。只读探针仍验证样本、报告 `assets_written: 0`。 |

## 像素复核

真实 Cocoa drawable 上，用包内 `--proof-1x` / `--proof-retina` 校验 **每个 RGB 像素**：256×240 逻辑像素 nearest 整数映射，剩余区域是黑色，未出现中间色。1× 是本机主动关闭 HiDPI 的窗口测试，不是外接屏验收。Retina 探针同时逐像素对照了标题及城堡帧；全屏之后恢复原窗口尺寸。下列 PNG 来自 drawable 的 BMP 读回，未缩放；上表窗口截图则来自 WindowServer。

| 模式 | drawable | 居中视口 `(x,y) / 宽×高` | 证据 |
|---|---:|---|---|
| 1× | 321×285 | `(32,22) / 256×240` | [图](m4-evidence/pixels-1x.png) |
| Retina 4× | 1282×962 | `(129,1) / 1024×960` | [图](m4-evidence/pixels-retina.png) |
| 桌面全屏 8× | 3024×1964 | `(488,22) / 2048×1920` | [图](m4-evidence/pixels-fullscreen.png) |

## 复验命令

在源码根目录运行。挂载成功后可从标题操作，关闭所有该应用窗口再卸载。

```sh
(cd dist && shasum -a 256 -c SHA-256SUMS)
DMG="$PWD/dist/GaliousFC-0.3.0-arm64.dmg"
hdiutil verify "$DMG"
T=$(mktemp -d)
mkdir "$T/mount" "$T/home" "$T/pixels"
hdiutil attach -readonly -nobrowse -mountpoint "$T/mount" "$DMG"
APP="$T/mount/GaliousFC.app"
BIN="$APP/Contents/MacOS/GaliousFC"
file "$BIN"
otool -L "$BIN"
codesign --verify --deep --strict "$APP"
spctl --assess --type execute -vv "$APP"  # 本地 ad-hoc 候选预期被拒
open -n --env "HOME=$T/home" --env 'PATH=/usr/bin:/bin:/usr/sbin:/sbin' "$APP"
# Enter → F5 → Esc；再次执行上一条 open，再按 ↓ → Esc。
SDL_VIDEODRIVER=dummy "$BIN" --verify-input
SDL_AUDIODRIVER=coreaudio "$BIN" --verify-audio
"$BIN" --proof-1x "$T/pixels"
"$BIN" --proof-retina "$T/pixels"
hdiutil detach "$T/mount"
```

不修改系统网络或系统安全设置。此候选的覆盖范围不包括外接屏/跨屏、实体手柄、人工听测、带隔离标记下载后的安装界面或另一台 Mac 的干净账户；FC 原版保真度的未证实项仍见 [M3 采样](m3-sampling.md)。
