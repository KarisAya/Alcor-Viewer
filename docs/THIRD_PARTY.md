# 第三方组件与源码

Alcor-Viewer 自有代码、插件 SDK 和示例采用 Apache License 2.0。第三方组件各自适用下列许可。Windows 和 Linux 的声明目录为 `share/Alcor-Viewer/`，macOS 为 `Alcor-Viewer.app/Contents/Resources/`。下文路径均相对于声明目录。

**获取源码**　请在本版本发布页免费下载 `ThirdParty-Sources.zip`。同一标签的项目源码包含插件和 SDK。
重建步骤见包内的 `README.md`，各平台的构建参数见 `platforms/`。
随应用提供的 `SOURCES.txt` 列出实际 Qt 版本、编译器、vcpkg 目标和插件开关。
以下版本对应采用官方 Qt 6.12.1 套件的发布配置，可选组件随平台和插件开关变化。

## Qt 与媒体播放

- 应用动态使用 [Qt](https://doc.qt.io/qt-6/licensing.html)（Copyright © The Qt Company Ltd. and other contributors），涉及 Core、Gui、Widgets、Concurrent、Network、PrintSupport、Multimedia、Svg 和平台、图片格式、多媒体等插件。采用 LGPL-3.0-only，随附 [LGPLv3](licenses/LGPL-3.0-only.txt) 和 [GPLv3](licenses/GPL-3.0-only.txt)。Windows 入口库 QtEntryPoint 和内嵌的 Qt 翻译另采用 [BSD-3-Clause](licenses/Qt-BSD-3-Clause.txt)。
- Qt Multimedia 播放后端使用套件提供的 [FFmpeg 9.0.2](https://doc.qt.io/qt-6/qtmultimedia-attribution-ffmpeg.html) 共享库（Copyright © the FFmpeg developers），适用 [LGPL-2.1-or-later](licenses/LGPL-2.1-or-later.txt)。详见 [FFmpeg 许可说明](licenses/FFmpeg-9.0.2.md)和[附加声明](licenses/FFmpeg-notices.txt)。
- 部分平台的媒体插件还依赖 Qt OpenGL、Quick 和 QML。Quick 和 QML 的源码在 `qtdeclarative` 中，QML 使用的 [JavaScriptCore Macro Assembler](licenses/Qt-QML.txt) 采用 BSD-2-Clause。
- [Qt 内含组件的声明](licenses/Qt-third-party.txt)涵盖 FreeType、HarfBuzz、Signalsmith Stretch、TLSF、libpsl 等，也包括部分可选组件。参阅 [Qt 第三方清单](https://doc.qt.io/qt-6/licenses-used-in-qt.html)。受 [MPL-2.0](licenses/MPL-2.0.txt) 约束的文件可在源码包的 `qt/` 和 `playback/` 中获取，包括 `qtbase` 的 `src/3rdparty/libpsl/`。

用户可以修改这些 LGPL 库，以接口兼容的版本替换随附共享库，并为调试这些修改而对应用进行逆向工程。请退出应用，在副本中替换相应的动态库并保留原有文件名、目录结构和架构。Windows 查看程序旁的 DLL 和 `plugins/`，Linux 查看 `lib/` 和 `plugins/`，macOS 查看 `Contents/Frameworks/` 和 `Contents/PlugIns/`。macOS 修改后可能需要为本地副本重新签名。

This software is based in part on the work of the Independent JPEG Group.

Portions of this software are copyright © 2026 The FreeType Project (www.freetype.org). All rights reserved.

## 主程序静态链接的图像库

| 组件                | 用途                      | 随包声明                     |
| ------------------- | ------------------------- | ---------------------------- |
| libwebp 1.6.0       | WebP 解码、动图拆帧与合成 | `licenses/libwebp.txt`       |
| libavif 1.4.2       | AVIF 解析与色彩转换       | `licenses/libavif.txt`       |
| libaom 3.15.3       | AV1 解码                  | `licenses/aom.txt`           |
| libyuv 1989         | 像素格式与色彩转换        | `licenses/libyuv.txt`        |
| libjpeg-turbo 3.2.1 | libyuv 的 JPEG 支持       | `licenses/libjpeg-turbo.txt` |

## 随内置插件分发的组件

**FFmpeg Toolkit** 通过命令行和独立进程调用 `extensions/ff_toolkit/tools/` 中的 `ffmpeg`、`ffprobe`。两个工具由 vcpkg 的 FFmpeg 9.1 端口启用 GPL、x264 和 x265 构建，采用 GPL-2.0-or-later。可运行 `ffmpeg -L` 和 `ffprobe -L` 查看授权信息，用 `-buildconf` 查看配置。两者的源码、所含编解码库、补丁和构建脚本在源码包 `toolkit/` 中。播放器使用上节所述的另一套 FFmpeg。

| 工具及所含库                | `licenses/ff_toolkit/` 下的声明 |
| --------------------------- | ------------------------------- |
| FFmpeg 9.1（含 GPLv2 正文） | `ffmpeg.txt`                    |
| LAME 3.100                  | `mp3lame.txt`                   |
| OpenH264 2.7.0              | `openh264.txt`                  |
| x264 0.165.3222、x265 4.3   | `x264.txt`、`x265.txt`          |
| Opus 1.6.1、libaom 3.15.3   | `opus.txt`、`aom.txt`           |

**OCR** 通过 C 接口使用 [PaddleOCR-ncnn-CPP v0.2.0](https://github.com/KarisAya/PaddleOCR-ncnn-CPP/releases/tag/v0.2.0)。封装采用 MIT。ncnn、OpenCV、Clipper2、zlib 以及 macOS 版随附的 libomp 声明位于 `licenses/ppocr/`。PaddlePaddle 的 PP-OCRv6 Medium 模型及字典采用 Apache-2.0，详见 `licenses/ppocr/ppocr-models-apache-2.0.txt` 和插件 `models/README.md`。

**二维码识别** 静态链接 [ZXing-C++ 3.2.2](https://github.com/zxing-cpp/zxing-cpp/tree/v3.2.2)，采用 Apache-2.0、BSD-3-Clause 和 Hoehrmann UTF-8 解码器许可。`licenses/zxing_qrcode/nu-book-zxing-cpp.txt` 是 vcpkg 根据上游 `LICENSE` 和相关源文件生成的完整声明。原始源码在 `zxing_qrcode/downloads/`。

源码包中的 `toolkit/` 和 `zxing_qrcode/` 保留插件的 CMake 文件、依赖清单和上游源码归档。对应的 vcpkg 端口快照统一放在 `vcpkg/vcpkg-*.tar.gz` 中。

## 平台运行库

**Windows** 的 MinGW-w64 构建随附 libgcc、libstdc++ 和 winpthreads。GCC 15.1 运行库涉及 GPLv3 和 GCC Runtime Library Exception 3.1。`licenses/windows/` 收录了 `GCC-exception-3.1.txt`、MinGW-w64 运行时、winpthreads，以及软件渲染库 `opengl32sw.dll` 所用 Mesa llvmpipe 和 LLVM 的声明。GCC 源码和构建脚本位于源码包 `windows/`。

**Linux** 的 Qt 套件还提供 D-Bus、XCB、Wayland 支持和 ICU。`licenses/linux/` 收录 ICU 73.2、Wayland IVI 协议及 Qt 构建播放库使用的 nv-codec-headers 的声明。Qt Wayland 的源码位于源码包 `qt/`。播放后端的 `libQt6FFmpegStub-*` 辅助库按 LGPLv3 使用，其源码在 `qtmultimedia/src/plugins/multimedia/ffmpeg/symbolstubs/`。
