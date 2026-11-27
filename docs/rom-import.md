# ROM 导入说明：当前只有只读验证工具

**0.3.0 不需要 ROM，也不会查找、下载、加载或执行 ROM。** DMG 不含 ROM、模拟器、提取素材或这些研究工具；不能在 `.app` 内导入。若只想玩，跳过本页。

在源码目录使用 Python 3.9+，手动传入自己保存在项目外的 FC 日本版 `[f1]` 文件。唯一支持的完整文件 SHA-256 是 `4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a`（含 iNES 头；mapper 2、128 KiB PRG、无 CHR ROM）。文件名不是判断依据，标准 dump/改头版本不会自动替换基线。

```sh
ROM='/absolute/path/to/your-pinned-f1.nes'
shasum -a 256 "$ROM"
python3 tools/inspect_rom.py "$ROM"
python3 tools/probe_room.py "$ROM"
shasum -a 256 "$ROM"
```

- `inspect_rom.py`：只读获取完整指纹、容器/银行元数据和候选分布；工具返回非零表示读取、指纹或结构不匹配。
- `probe_room.py`：只读校验一个已验证的基础布局与图块定义摘要；正常输出 `assets_written: 0`，不输出地图、图像、音频或可由游戏加载的数据。样本对碰撞与出口未验证。
- 若以后实现个人导入，仍需显式文件路径、整文件 SHA-256 白名单、在同一只读缓冲上验证边界；私有输出放项目和 `.app` 之外。不将 ROM 或导入结果提交或打包。当前版本没有此输出路径。

详见[指纹精确值和版本区别](versions.md)、[样本范围](m2-import-probe.md)、[资产政策](asset-policy.md)。
