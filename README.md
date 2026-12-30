# Alcor-Viewer

Alcor-Viewer 是一款基于 Qt 6 Widgets 的桌面图片、动图和视频查看器。

## 下载与启动

选择与系统和处理器匹配的应用包。`Alcor-Viewer-SDK` 供插件开发者使用。

如需 Qt、播放用 FFmpeg 或工具箱命令行程序的对应源码，请在同一下载页选择同版本、同平台的 `Alcor-Viewer-<版本>-<平台>-sources.zip`。应用包内的 `SOURCES.txt` 列有完整文件名和获取说明。

| 平台              | 应用包                                       | 启动方式                          |
| ----------------- | -------------------------------------------- | --------------------------------- |
| Windows x64       | `windows-x86_64.zip`                         | 完整解压后运行 `Alcor-Viewer.exe` |
| Linux x64 / ARM64 | `linux-x86_64.tar.gz` / `linux-arm64.tar.gz` | 解压后运行 `Alcor-Viewer`         |

请保留完整目录结构，从 `bin/` 启动应用。Linux 需要桌面环境和系统图形库。Ubuntu 24.04 精简安装如缺少 `libOpenGL.so.0` 或 XCB 平台插件的依赖，可安装以下运行库。

```sh
sudo apt install libopengl0 libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxkbcommon-x11-0
```

## 从图片中复制文字

本插件基于百度 PaddleOCR 的 PP-OCRv6 Medium 模型。

1. 在图片上拖动或双击图片中的文字区域，蓝色高亮表示选中。
2. `Ctrl+A` 选中整张图片中的文字。
3. 按 `Ctrl+C` 复制选中的文字。

![在 WebP 图片上选中两行识别出的手写文字](docs/images/PPOCR功能演示.png)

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

2. 设置 `VCPKG_ROOT`。Windows 使用 Qt MinGW 时，按本机路径修改 `CMakeUserPresets.json.example` 并另存为 `CMakeUserPresets.json`，运行 `build.cmd`。
3. 其他平台将 `CMAKE_PREFIX_PATH` 指向 Qt 套件，使用 CMake 工作流构建项目。

```sh
cmake --workflow --preset release
```

对外分发请使用 `build.cmd --sources` 或按[发布说明](docs/RELEASING.md)生成并一同提供第三方源码包。

## 插件开发与许可

[插件 SDK](sdk/) 提供头文件和 CMake 集成。可以从[复制视频帧插件](extensions/videoframe/)入手，了解如何注册菜单命令并读取当前视频帧。

Alcor-Viewer 采用 [Apache License 2.0](LICENSE)。随附组件和模型的许可信息见[第三方组件说明](docs/THIRD_PARTY.md)和 [OCR 模型来源](extensions/ppocr/models/README.md)。
