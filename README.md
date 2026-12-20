# Alcor-Viewer

一个用 Qt 6 和 C++20 编写的本地图片与视频查看器。初版 v0.1.0 提供同目录浏览、暂停看帧、图片文件操作和可独立安装的原生插件。界面采用黑色画布、深色工具栏和右键菜单。

## 开始使用

Windows 便携包解压后运行 `bin/Alcor-Viewer.exe`，请保留整个目录结构。可从系统“打开方式”选择它，程序不会自行接管文件关联。也可以拖入一个本地文件，点击空窗口中央的“打开文件”，或在命令行执行 `Alcor-Viewer "D:\相册\照片 2.jpg"`。

图片和视频每次打开时都按 **100% 原始大小** 居中显示。大图可能只有中间部分可见。点击右下角的适应窗口按钮，会等比放大小图、缩小大图，让完整画面尽可能占满可用区域。再点一次恢复 100%。左下角显示文件格式、分辨率和文件大小。

| 操作 | 方法 |
| --- | --- |
| 打开文件 | Ctrl+O 或拖入一个文件 |
| 上一个、下一个 | ←、→，或将鼠标移到画布左右边缘后点击箭头。目录首尾隐藏无效方向的箭头 |
| 缩放、平移 | 指向画面滚轮缩放，或使用底部的比例菜单、滑杆和加减按钮。左键拖动，中键可直接平移 |
| 适应窗口、原始大小 | Ctrl+0、Ctrl+1，或双击切换。原始大小按屏幕物理像素计算 |
| 全屏 | 右下角全屏按钮或 F11 切换，Esc 退出。全屏下移到窗口底边显示底栏 |
| 视频 | 移入画布显示播放条，离开后隐藏。空格播放或暂停，点击或拖动进度条定位。悬停扬声器调节音量，点击静音或恢复 |
| 复制图片、路径 | Ctrl+C、Ctrl+Shift+C，图片按原始分辨率和校正后的方向复制 |
| 图片右键菜单 | 复制、删除、复制为路径、另存为、打开文件所在位置 |

macOS 上使用 Command 作为主修饰键。视频播放和暂停时均可缩放、平移。暂停、定位、继续播放时保留视图。另存为逐字节复制源文件，更改扩展名不会转换格式。删除需确认，仅调用系统回收站。照片过大时可能仅能显示预览，复制完整像素失败时会保留剪贴板。图片按静态首帧查看，支持的格式取决于安装的 Qt 图片插件和多媒体后端。

## 体验插件

在右上角“插件”菜单勾选要使用的插件，取消勾选即可停用。首次运行默认关闭。

- **视频截图**　播放或暂停视频时，点击左上角的相机图标，或在视频上右键选择“截图”。看到“截图已复制到剪贴板”后即可粘贴。截图保留当前帧的原始分辨率，不受缩放、平移和播放控件影响。看图片时两个入口都会隐藏。
- **图片尺寸标注**　点击工具栏或图片右键菜单中的“尺寸标注”。可拖动标注查看原图尺寸，再次点击隐藏。标注不会进入剪贴板或另存的文件。

原生插件与主程序在同一进程中运行，请只启用可信文件。更换插件文件后重启并重新确认。

[插件开发指南](docs/PLUGINS.md) 说明如何在仓库外编译插件和使用公开接口。[需求文档](docs/REQUIREMENTS.md) 中的 OCR、转码和主题留待后续版本。

## 从源码构建

需要 CMake 3.25+、Ninja、C++20 工具链和动态链接的 Qt 6.8+，包括 Widgets、Gui、Concurrent、Multimedia 和 Test。推荐使用与本次 Windows 验证一致的 Qt 6.12.1。Qt Image Formats 提供 WebP、TIFF 等可选解码器。Qt Multimedia 使用自身的运行库，基础构建和测试都无需 FFmpeg 命令行程序。配置完成后可离线构建。

**Windows x64**　用 Qt Online Installer 安装同一版本的 MinGW 64-bit、Qt Multimedia、Qt Image Formats，以及对应 MinGW、CMake、Ninja 工具。PowerShell 示例按实际安装路径调整。

```powershell
$env:CMAKE_PREFIX_PATH = 'C:\Qt\6.12.1\mingw_64'
$env:Path = "C:\Qt\Tools\mingw1510_64\bin;$env:CMAKE_PREFIX_PATH\bin;C:\Qt\Tools\Ninja;C:\Qt\Tools\CMake_64\bin;$env:Path"
cmake --workflow --preset release
.\build\release\Alcor-Viewer.exe
```

**Linux x64**　安装 GCC、Ninja、CMake、OpenGL 和平台依赖。使用 Qt Online Installer 的 GCC 64-bit、Multimedia 和 Image Formats，或使用提供 Qt 6.8 以上的发行版开发包。以下以 Ubuntu 和在线安装的 Qt 为例。

```sh
sudo apt install build-essential cmake ninja-build libgl1-mesa-dev libxkbcommon-x11-0 libxcb-cursor0 libpulse0
export CMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/gcc_64"
export PATH="$CMAKE_PREFIX_PATH/bin:$PATH"
cmake --workflow --preset release
./build/release/Alcor-Viewer
```

**macOS**　安装 Xcode Command Line Tools、CMake、Ninja 和 Qt 的 macOS 套件，包含 Multimedia 与 Image Formats。可用 Homebrew 安装 `cmake ninja`。

```sh
export CMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos"
export PATH="$CMAKE_PREFIX_PATH/bin:$PATH"
cmake --workflow --preset release
open build/release/Alcor-Viewer.app
```

`release` 依次配置、构建和运行测试。也可以分别执行下面的命令。主程序可通过 `-DALCOR_BUILD_EXAMPLE=OFF` 独立构建。`-DBUILD_TESTING=OFF` 可省去 Qt Test。用户专用的 Qt 路径可写入被 Git 忽略的 `CMakeUserPresets.json`。

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release --output-on-failure
cmake --install build/release --prefix build/portable --component Runtime
cmake --install build/release --prefix build/sdk --component SDK
```

`Runtime` 调用 Qt 部署工具收集运行库。安装目录中保留 `bin`、`plugins`、`translations` 与 `share` 的相对位置。Windows 对单独解压的 Qt Image Formats 可在配置阶段传入 `-DALCOR_IMAGEFORMATS_DIR=.../plugins/imageformats`，目录需包含与所用 Qt 兼容的 `qwebp.dll`、`qtiff.dll`。Linux 发行前还需按目标发行版核对 FFmpeg、图形、音频和系统库。macOS 分发前需另行签名、公证。

已完成 Release 构建时，Windows 可执行 `pwsh -File packaging/windows.ps1`，在 `build/dist` 下生成含运行库的便携 ZIP、独立 SDK ZIP 和 SHA-256 校验文件。SDK ZIP 内含可单独编译的示例。GitHub Actions 分别构建 Windows ZIP、Linux tar.gz 和 macOS DMG。

## 测试与贡献

[测试说明](tests/README.md) 包含视频样本生成、回归方法和平台验收边界。提交修改前请运行 `cmake --workflow --preset release`。修复媒体切换或插件生命周期问题时，请提供可重现的用例，并注明系统、Qt 版本和格式。仓库遵循现有 [Apache-2.0](LICENSE) 许可证，运行库见[第三方说明](docs/THIRD_PARTY.md)。
