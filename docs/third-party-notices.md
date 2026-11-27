# 第三方告知

M4 包用仓库里的 SDL2 2.32.10 静态归档；源码及随 SDL2 附带的告知保存在 `third_party/SDL2/`。可核对[上游 SDL2 2.32.10](https://github.com/libsdl-org/SDL/releases/tag/release-2.32.10)。`.app` 中的许可位于 `Contents/Resources/Notices/SDL2/`，打包时与源码逐字节比较，签名封存。

| 组件 | 许可及归属 | `.app` 内相对路径（在上述目录下） |
|---|---|---|
| SDL2 | zlib；Sam Lantinga 与 SDL 贡献者；见[上游原文](../third_party/SDL2/LICENSE.txt)。 | `LICENSE.txt` |
| SDL2 内嵌 HIDAPI | 采用 BSD 3-Clause 许可选项；Alan Ott、Signal 11 Software，见[许可原文](../third_party/SDL2/src/hidapi/LICENSE-bsd.txt)。 | `HIDAPI/LICENSE-bsd.txt` |
| SDL2 内嵌 yuv2rgb | BSD 3-Clause；Adrien Descamps，见[许可原文](../third_party/SDL2/src/video/yuv2rgb/LICENSE)。 | `yuv2rgb/LICENSE` |

Apple 系统库和框架由 macOS 提供，未复制入镜像。构建和核验用的 CMake、Python、SDK 与回放测试不随包。没有使用 Brain Games 的 MSX 代码或资源；正文、原创美术和合成音效不从 FC ROM 导出。Konami 原作名称和内容来源仅作识别和研究说明；不表示得到原作权利人授权或背书。素材进仓与发行的分界见[资产政策](asset-policy.md)。
