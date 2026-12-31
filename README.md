# Alcor-Viewer

Alcor-Viewer 是一款基于 Qt 6 Widgets 的桌面图片、动图和视频查看器。

## 下载与启动

在 [Releases](https://github.com/KarisAya/Alcor-Viewer/releases) 选择与系统和处理器匹配的安装包或便携包。下表列出文件名的结尾。`Alcor-Viewer-SDK` 供插件开发者使用。

| 平台               | 安装包                     | 便携包                |
| ------------------ | -------------------------- | --------------------- |
| Windows x64        | `windows-x86_64-Setup.exe` | `windows-x86_64.zip`  |
| Ubuntu 24.04 x64   | `linux-x86_64.deb`         | `linux-x86_64.tar.gz` |
| Ubuntu 24.04 ARM64 | `linux-arm64.deb`          | `linux-arm64.tar.gz`  |

**Windows** 双击 `Setup.exe` 完成安装，之后可从开始菜单启动。在「设置 → 应用 → 已安装的应用」中卸载。

**Ubuntu** 在下载目录中用 APT 安装或升级。以 x64 的 0.1.0 版为例，按实际下载的版本和架构替换文件名。

```sh
sudo apt install ./Alcor-Viewer-0.1.0-linux-x86_64.deb
```

**便携版** 完整解压后，从 `bin/` 启动 `Alcor-Viewer.exe` 或 `Alcor-Viewer`。Linux 需要桌面环境和系统图形库。Ubuntu 24.04 精简安装如缺少 `libOpenGL.so.0` 或 XCB 平台插件的依赖，可安装以下运行库。

```sh
sudo apt install libopengl0 libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxkbcommon-x11-0
```

## 从图片中复制文字

本插件基于百度 PaddleOCR 的 PP-OCRv6 Medium 模型。

1. 在图片上拖动或双击图片中的文字区域，蓝色高亮表示选中。
2. `Ctrl+A` 选中整张图片中的文字。
3. 按 `Ctrl+C` 复制选中的文字。

![在 WebP 图片上选中两行识别出的手写文字](docs/images/PPOCR功能演示.png)

## 识别图片中的二维码

将鼠标移到静态图片中已识别的二维码上，指针会变成手形。双击二维码后，默认浏览器会打开有效的 `http://` 或 `https://` 网页链接，其他内容会原样复制到剪贴板。

## FFmpeg 工具箱

![视频右键菜单中的复制当前帧和 FFmpeg 工具子菜单](docs/images/FFmpeg%20工具箱菜单栏.png)

| 操作     | 用法                                                                                           |
| -------- | ---------------------------------------------------------------------------------------------- |
| 提取音频 | 从带有音轨的视频中单独导出音频。                                                               |
| 视频切片 | 输入起止时间，例如 `00:01:10` 到 `00:01:25`，截取 15 秒。需要毫秒精度时可填写 `00:01:10.500`。 |
| 格式转换 | 填写输出扩展名，如 `mp4`，按需调整分辨率、帧率、音视频编码器和码率，点击 **确定**。            |

![FFmpeg 格式转换窗口，展示输出格式、编码器、码率和其他选项](docs/images/FFmpeg%20工具箱功能演示.png)

如果没有看到以上功能，点击窗口右上角的拼图图标，在 **管理插件** 中检查对应插件是否已启用。OCR 插件的设置中还可以选择检测模型、识别模型并调整检测置信度阈值。

## 从源码构建

1. 克隆本仓库到本地。

```bash
git clone https://github.com/Alcor-Viewer/Alcor-Viewer.git
cd Alcor-Viewer
```

2. 设置 `VCPKG_ROOT`。Windows 使用 Qt MinGW 时，按本机路径修改 `CMakeUserPresets.json.example` 并另存为 `CMakeUserPresets.json`。`build.cmd` 会同时生成便携包和安装包 [NSIS](docs/RELEASING.md#本地打包)。
3. 其他平台将 `CMAKE_PREFIX_PATH` 指向 Qt 套件，使用 CMake 工作流构建项目。

```sh
cmake --workflow --preset release
```

## 插件开发与许可

[插件 SDK](sdk/) 提供头文件和 CMake 集成。可以从[复制视频帧插件](extensions/videoframe/)入手，了解如何注册菜单命令并读取当前视频帧。

Alcor-Viewer 采用 [Apache License 2.0](LICENSE)。随附组件和模型的许可信息见[第三方组件说明](docs/THIRD_PARTY.md)和 [OCR 模型来源](extensions/ppocr/models/README.md)。
