# 第三方组件

Alcor-Viewer 的应用和示例沿用仓库中的 Apache License 2.0。此声明不改变下列组件各自的许可证。

- Qt Core、Gui、Widgets、Concurrent、Network、Multimedia 及对应的动态插件和翻译由 Qt 安装套件提供。测试另使用 Qt Test。模块和打包内容以实际构建为准。参见 [Qt 许可](https://doc.qt.io/qt-6/licensing.html) 和 [Qt 第三方声明](https://doc.qt.io/qt-6/qt-attribution.html)。
- Qt Multimedia 在本次 Windows 测试中使用动态 FFmpeg 9.0.2。参见 [Qt Multimedia 的 FFmpeg 说明](https://doc.qt.io/qt-6/qtmultimedia-index.html) 与 [FFmpeg 许可说明](https://ffmpeg.org/legal.html)。测试用的 FFmpeg 命令行工具独立安装，不随程序分发。
- Windows 版本使用 MinGW-w64 GCC 运行库，包括 libgcc、libstdc++、winpthreads。许可证和 GCC Runtime Library Exception 见工具链 `licenses/` 目录。
- 可选的 Qt Image Formats 增加 WebP、TIFF 等解码器。具体第三方组件和版本见相应 Qt 模块的软件物料清单。来源为 [Qt 下载站](https://download.qt.io/) 的对应版本预编译套件。

本地构建产物用于开发验收。对外分发前请按实际二进制清单核对适用的 Qt 授权、许可证文本、第三方声明及对应源码获取方式，并确认编解码器在目标地区的分发条件。未集成外部 OCR、转码程序或第三方查看器源码。
