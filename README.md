# Alcor-Viewer

一个用 Qt 6 和 C++20 编写的本地静态图片、动图和视频查看器。初版 v0.1.0 提供同目录浏览、暂停看帧、图片文件操作和可独立安装的原生插件。界面采用黑色画布、深色工具栏和右键菜单。

## 开始使用

Windows 便携包解压后运行 `bin/Alcor-Viewer.exe`，请保留整个目录结构。可从系统“打开方式”选择它，程序不会自行接管文件关联。也可以拖入一个本地文件，点击空窗口中央的“打开文件”，或在命令行执行 `Alcor-Viewer "D:\相册\照片 2.jpg"`。

三种媒体每次打开时都按 **100% 原始大小** 居中显示。大图可能只有中间部分可见。点击右下角的适应窗口按钮，会等比放大小图、缩小大图，让完整画面尽可能占满可用区域。再点一次恢复 100%。左下角显示文件格式、分辨率和文件大小。

| 操作 | 方法 |
| --- | --- |
| 打开文件 | Ctrl+O 或拖入一个文件 |
| 上一个、下一个 | ←、→，或将鼠标移到画布左右边缘后点击箭头。目录首尾隐藏无效方向的箭头 |
| 缩放、平移 | 指向画面滚轮缩放，或使用底部的比例菜单、滑杆和加减按钮。左键拖动，中键可直接平移 |
| 适应窗口、原始大小 | Ctrl+0、Ctrl+1，或双击切换。原始大小按屏幕物理像素计算 |
| 全屏 | 右下角全屏按钮或 F11 切换，Esc 退出。全屏下移到窗口底边显示底栏 |
| 动图 | 自动播放。空格、左上角的播放按钮或右键菜单可暂停和继续。有限循环结束后再次播放会从头开始 |
| 视频 | 移入画布显示播放条，离开后隐藏。空格播放或暂停，点击或拖动进度条定位。悬停扬声器调节音量，点击静音或恢复 |
| 复制、复制路径 | Ctrl+C 复制静态图片的完整像素和文件，动图和视频只复制原文件。Ctrl+Shift+C 复制路径 |
| 通用右键菜单 | 复制、删除、复制为路径、另存为、打开文件所在位置 |

macOS 上使用 Command 作为主修饰键。视频播放和暂停时均可缩放、平移。暂停、定位、继续播放时保留视图。另存为逐字节复制源文件，更改扩展名不会转换格式。删除需确认，仅调用系统回收站。照片过大时可能仅能显示预览，复制完整像素失败时会保留剪贴板。

**如何识别动图**　打开 GIF、WebP、AVIF 或 AVIFS 时，查看器读取实际帧数。单帧文件进入静态图片模式，多帧文件显示“动图”标识，按帧时长播放，暂停或换帧时保留缩放和平移。动图有独立的播放按钮，进度条、音量和视频截图属于视频模式。其他图片格式和视频编解码能力取决于 Qt 套件及多媒体后端。

## 体验插件

在右上角“插件”菜单勾选要使用的插件，取消勾选即可停用。首次运行默认关闭。

**视频截图**　播放或暂停视频时，点击左上角的相机图标，或在视频上右键选择“截图”。看到“截图已复制到剪贴板”后即可粘贴。截图保留当前帧的原始分辨率，不受缩放、平移和播放控件影响。看图片时两个入口都会隐藏。

原生插件与主程序在同一进程中运行，请只启用可信文件。更换插件文件后重启并重新确认。

[插件开发指南](docs/PLUGINS.md) 说明如何在仓库外编译插件和使用公开接口。[需求文档](docs/REQUIREMENTS.md) 中的 OCR、转码和主题留待后续版本。

## 一键构建

在目标系统安装下表中的开发工具后，从仓库根目录执行同一条命令。Windows 也可以直接双击 `build.cmd`。

```sh
cmake -P build.cmake
```

脚本自动选择 Qt 套件，下载并校验缺少的图片解码器源码，运行 `release` 预设完成配置、编译和测试，再部署运行库并检查平台、GIF 和多媒体插件。成功时最后一行 `Ready` 给出启动路径。请保留 `build/portable` 的目录结构。

| 系统 | 本机工具和 Qt 套件 | 运行程序 |
| --- | --- | --- |
| Windows x64 | Qt Online Installer 的 MinGW 64-bit、匹配的 MinGW、CMake 和 Ninja。Git for Windows 自带的 Perl 可用 | `build\portable\bin\Alcor-Viewer.exe` |
| Linux x64 | GCC、CMake、Ninja、Perl、桌面依赖和 Qt GCC 64-bit | `./build/portable/bin/Alcor-Viewer` |
| macOS | Xcode Command Line Tools、CMake、Ninja、Perl 和 Qt macOS 套件 | `open build/portable/Alcor-Viewer.app` |

需要 CMake 3.25+、支持 C++20 的工具链和动态链接的 Qt 6.8+，包括 Widgets、Concurrent、Multimedia、Test 和 GIF 插件。CI 使用 Qt 6.12.1。可选的 Qt Image Formats 提供 TIFF 等格式。WebP 和 AVIF 解码器静态链接到程序，构建及测试无需额外的 FFmpeg 命令行工具。

默认查找 `C:\Qt\6.*\mingw_64`、`~/Qt/6.*/gcc_64`、`/opt/Qt/6.*/gcc_64` 或 `~/Qt/6.*/macos`。使用其他位置时，在当前终端设置 `QT_ROOT_DIR` 指向套件目录，也可使用 `CMAKE_PREFIX_PATH`。例如在 PowerShell 中执行 `$env:QT_ROOT_DIR = 'D:\Qt\6.12.1\mingw_64'`。非默认安装的 CMake、Ninja 和编译器需可在终端中调用。更换工具链时使用新的构建目录。

Ubuntu 24.04 使用 Qt 在线安装套件时，可先安装下列依赖。运行 Linux 包时仍需目标系统提供图形、音频和 XCB 等系统库。

```sh
sudo apt install build-essential cmake ninja-build perl libgl1-mesa-dev libxkbcommon-x11-0 libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libpulse0
```

**首次下载和离线构建**　`cmake/ImageCodecs.cmake` 固定了 libwebp、libavif 和 libaom 的版本、下载地址和 SHA-256。下载失败会尝试备用地址，成功的压缩包存入 `build/downloads/`。把这三个压缩包复制到新源码目录的同一位置即可离线运行一键构建。若需禁止联网，在已配置编译器和 Qt 的终端中用 `cmake --preset release -DALCOR_OFFLINE=ON` 配置，缺少或损坏的压缩包会触发错误。

## 开发和测试

在已配置工具链的终端中也可以分步构建。`-DALCOR_BUILD_EXTENSIONS=OFF` 可省去随附的视频截图插件，`-DBUILD_TESTING=OFF` 可省去测试。安装 SDK 只需最后一条命令。

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
cmake --install build/release --prefix build/portable --component Runtime
cmake --install build/release --prefix build/sdk --component SDK
```

GitHub Actions 可手动触发，按平台生成 Windows ZIP、Linux tar.gz、macOS DMG 和 SDK。macOS 对外发布前还需签名和公证。详见[测试说明](tests/README.md)、[插件开发指南](docs/PLUGINS.md)和[第三方说明](docs/THIRD_PARTY.md)。仓库采用 [Apache-2.0](LICENSE) 许可证。
