# 第三方组件

Alcor-Viewer 的应用和示例沿用仓库中的 Apache License 2.0。此声明不改变下列组件各自的许可证。

- Qt Core、Gui、Widgets、Concurrent、Network、Multimedia 及对应的动态插件和翻译由 Qt 安装套件提供。测试另使用 Qt Test。模块和打包内容以实际构建为准。参见 [Qt 许可](https://doc.qt.io/qt-6/licensing.html) 和 [Qt 第三方声明](https://doc.qt.io/qt-6/qt-attribution.html)。
- Qt Multimedia 在本次 Windows 构建中使用 Qt 套件附带的 FFmpeg 动态库。FFmpeg Toolkit 另从 vcpkg 构建启用 x264、x265 和 GPL 的 FFmpeg 9.1 命令行工具，并将 `ffmpeg` 与 `ffprobe` 放在 `extensions/ff_toolkit/tools/` 随插件分发。两套 FFmpeg 的用途和构建配置各自独立。
- OCR 运行库由 PaddleOCR-ncnn-CPP 构建，封装项目采用 MIT 许可证，NCNN、OpenCV、Clipper2 和 zlib 的版权声明随运行库放在 `share/Alcor-Viewer/licenses/ppocr/`。检测和识别模型来自 PaddlePaddle 的 PP-OCRv6 Medium 模型，采用 Apache-2.0 许可证；模型来源说明随插件模型目录分发，Apache-2.0 全文也放在同一许可证目录。OCR 插件仅通过 `ppocr_ncnn` 导出的 C 接口调用运行库。
- Windows 版本使用 MinGW-w64 GCC 运行库，包括 libgcc、libstdc++、winpthreads。许可证和 GCC Runtime Library Exception 见工具链 `licenses/` 目录。
- GIF 使用 Qt GIF 插件。Qt Image Formats 可增加 TIFF 等解码器。具体第三方组件和版本见相应 Qt 模块的软件物料清单。来源为 [Qt 下载站](https://download.qt.io/) 的对应版本预编译套件。

### 随程序静态链接的解码器

| 组件                | 用途                                                    | 运行包中的声明文件（相对于 `share/Alcor-Viewer/licenses/`） |
| ------------------- | ------------------------------------------------------- | ----------------------------------------------------------- |
| libwebp 1.6.0       | WebP 静态解码、动图拆帧和合成                           | `libwebp.txt`                                               |
| libavif 1.4.2       | AVIF 静态图片和序列解析、色彩转换                       | `libavif.txt`                                               |
| libaom 3.15.3       | AVIF 的 AV1 解码                                        | `aom.txt`                                                   |
| libyuv 1989         | 像素格式和色彩转换                                      | `libyuv.txt`                                                |
| libjpeg-turbo 3.2.1 | libyuv 的 JPEG 支持                                     | `libjpeg-turbo.txt`                                         |
| FFmpeg 9.1          | FFmpeg Toolkit 的媒体探测、音频提取、视频切片和格式转换 | `ff_toolkit/ffmpeg.txt`                                     |
| LAME                | FFmpeg Toolkit 的 MP3 编码支持                          | `ff_toolkit/mp3lame.txt`                                    |
| OpenH264 2.7.0      | FFmpeg Toolkit 的 H.264 编码支持                        | `ff_toolkit/openh264.txt`                                   |
| x264                | FFmpeg Toolkit 的 H.264 编码支持                        | `ff_toolkit/x264.txt`                                       |
| x265                | FFmpeg Toolkit 的 H.265 编码支持                        | `ff_toolkit/x265.txt`                                       |
| Opus 1.6.1          | FFmpeg Toolkit 的 Opus 编码支持                         | `ff_toolkit/opus.txt`                                       |
| libaom 3.15.3       | FFmpeg Toolkit 的 AV1 编码支持                          | `ff_toolkit/aom.txt`                                        |
