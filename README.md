# Alcor-Viewer

Alcor-Viewer 是基于 Qt 6 Widgets 的图片、动图和视频查看器。可以拖入文件，也可以在启动时传入一个文件路径。

## 界面语言

每次启动时，程序按系统首选界面语言列表的顺序选择第一种支持的语言。当前支持英文、简体中文、繁体中文和日文，找不到匹配项时使用英文。

`--lang <locale>` 可覆盖本次启动的语言。显式指定尚未支持的语言会直接使用英文。程序不会保存选择，也没有语言设置或运行时切换。

```powershell
.\Alcor-Viewer.exe "D:\Pictures\photo.jpg"
.\Alcor-Viewer.exe --lang en "D:\Pictures\photo.jpg"
.\Alcor-Viewer.exe --lang zh-CN
```

`zh`、`zh_CN`、`zh-SG` 和 `zh-Hans` 等简体中文标记使用 `zh_CN` 译文。`zh-Hant`、`zh-TW` 和 `zh-HK` 等繁体中文标记使用 `zh_TW` 译文，日文标记使用 `ja` 译文。原生系统对话框的系统控件以及外部解码器提供的详细错误可能保留其自身语言。

## OCR

官方发行包内置 OCR 插件、PP-OCRv6 Medium 检测与识别模型，以及对应平台的推理运行库。插件默认随应用启动。可在“插件”菜单中关闭，关闭状态会全局保存；支持设置的插件右侧会显示齿轮。

打开静态图片后，OCR 会在后台识别文字框。鼠标移到识别文字上会显示文本光标，可沿文字方向拖动选择，也支持斜排文字。选中文本后，右键菜单提供“复制选中文本”和“复制所有文本”。`Ctrl+A` 全选，`Ctrl+C` 复制当前选择。动图和视频不启用 OCR。

模型放在 `extensions/ppocr/models/`，查看器统一提供深色设置面板，可更换检测模型、识别模型和检测参数。模型目录需以 `_det` 或 `_rec` 结尾，并满足 `model.bin`、`model.param` 文件要求，识别模型还需 `ppocr_keys.txt`。首次识别会在后台加载模型，期间界面仍可使用。

## FFmpeg Toolkit

播放或暂停视频时，打开右键菜单的“FFmpeg 工具”。

- **提取音频**。复制首条音轨的原编码，按音轨类型保存为 `xxx_audio.mp3`、`xxx_audio.aac` 等。
- **视频切片**。输入起止时间，支持 `HH:MM:SS` 和可选的毫秒。切片会重新编码为 MP4，以便从指定时间截取。示例文件名为 `xxx_00_00_00-119_59_59.mp4`。
- **格式转换**。默认输出 MP4，画面与音轨均使用 `copy`，例如 `xxx.mp4.mp4`。输出格式填写文件扩展名（如 `mkv`），编码器填写 FFmpeg 编码器名（如 `libx264`、`libx265` 或 `aac`）。转换失败时会显示 FFmpeg 的错误信息。

输出保存到系统下载文件夹，已有同名文件会保留。提交后的导出在后台运行，可以继续浏览其他文件。

## 构建与翻译

使用 CMake 3.25+、Ninja、C++20 编译器和 Qt 6.8+（Widgets、Concurrent、Multimedia、LinguistTools，测试另需 Qt Test）。在已配置编译器和 Qt 的终端设置 `VCPKG_ROOT` 指向 vcpkg 仓库，`CMAKE_PREFIX_PATH` 指向 Qt 套件。Windows 使用 Qt MinGW x64，Linux x86_64 需要 NASM。

配置时，vcpkg 根据 [vcpkg.json](vcpkg.json) 安装宿主所需的 WebP、AVIF 及其依赖。FFmpeg Toolkit 在插件目录提供自己的 [vcpkg 清单](extensions/ff_toolkit/vcpkg.json)，并使用独立安装目录获取 `ffmpeg` 与 `ffprobe`，再随插件部署。默认构建也会生成视频帧和 OCR 插件，CMake 通过 `FetchContent` 下载并校验 [PaddleOCR-ncnn-CPP v0.2.0](https://github.com/KarisAya/PaddleOCR-ncnn-CPP/releases/tag/v0.2.0) 对应的 Windows x86_64、Linux x86_64、Linux ARM64 或 macOS ARM64 运行库。配置时传入 `-DALCOR_BUILD_EXTENSIONS=OFF` 可跳过内置插件、FFmpeg 和 OCR 下载。

```sh
cmake --preset release -DBUILD_TESTING=OFF
cmake --build --preset release
cpack --preset release
```

发行包和 SHA-256 文件位于 `build/<系统>/release/packages/`。`cmake --workflow --preset debug` 用于调试构建，`cmake --workflow --preset release` 会依次配置、编译、测试和打包。

英文是源语言。在 `.ui` 中直接写英文，`QObject` 子类用 `tr()`，其他代码用 `QCoreApplication::translate()`。保留文件名、路径、格式名和标识符，用 `%1`、`%2` 等占位符插入动态内容。上下文和源文案共同标识译文，使用 `tr()` 的控件应声明 `Q_OBJECT`。

修改文案后，在配置好的构建目录执行以下命令。下面以 Windows 的 `release` 预设为例。

```sh
cmake --build build/Windows/release --target update_translations
linguist src/i18n/alcor_zh_CN.ts
linguist extensions/videoframe/i18n/videoframe_zh_CN.ts
cmake --build --preset release
```

提交 `.ts` 文件。常规构建用 `lrelease` 编译已完成的译文，自动将 `.qm` 嵌入宿主或插件。未翻译的条目显示英文。Qt 套件中的 `qtbase` 和 `qtmultimedia` 译文一并嵌入宿主。

插件清单中的名称和命令标题由插件作者单独维护。详见[插件开发与翻译约定](docs/PLUGINS.md)和[测试说明](tests/README.md)。
