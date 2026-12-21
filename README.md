# Alcor-Viewer

Alcor-Viewer 是基于 Qt 6 Widgets 的图片、动图和视频查看器。可以拖入文件，也可以在启动时传入一个文件路径。

## 界面语言

每次启动时，程序按系统首选界面语言列表的顺序选择第一种支持的语言。当前支持英文和简体中文，找不到匹配项时使用英文。

`--lang <locale>` 可覆盖本次启动的语言。显式指定尚未支持的语言会直接使用英文。程序不会保存选择，也没有语言设置或运行时切换。

```powershell
.\Alcor-Viewer.exe "D:\Pictures\photo.jpg"
.\Alcor-Viewer.exe --lang en "D:\Pictures\photo.jpg"
.\Alcor-Viewer.exe --lang zh-CN
```

`zh`、`zh_CN`、`zh-SG` 和 `zh-Hans` 等简体中文标记使用 `zh_CN` 译文。`zh-Hant`、`zh-TW`、`zh-HK` 和 `zh-MO` 不会自动套用简体中文。原生系统对话框的系统控件以及外部解码器提供的详细错误可能保留其自身语言。

## 构建与翻译

使用 CMake 3.25 或更高版本、Ninja、C++20 编译器、Perl 和 Qt 6.8 或更高版本。Qt 需要 Widgets、Concurrent、Multimedia 和 LinguistTools，测试还需要 Qt Test。以下命令在已配置 Qt 和编译器的终端中运行。

```sh
qt-cmake --preset release
cmake --build --preset release
ctest --preset release
```

英文是源语言。在 `.ui` 中直接写英文，`QObject` 子类用 `tr()`，其他代码用 `QCoreApplication::translate()`。保留文件名、路径、格式名和标识符，用 `%1`、`%2` 等占位符插入动态内容。上下文和源文案共同标识译文，使用 `tr()` 的控件应声明 `Q_OBJECT`。

修改文案后，在配置好的构建目录执行以下命令。下面以 Windows 的 `release` 预设为例。

```sh
cmake --build build/Windows/release --target update_translations
linguist src/i18n/alcor_zh_CN.ts
linguist extensions/screenshot/i18n/screenshot_zh_CN.ts
cmake --build --preset release
```

提交 `.ts` 文件。常规构建用 `lrelease` 编译已完成的译文，自动将 `.qm` 嵌入宿主或插件。未翻译的条目显示英文。构建时可用的 `qtbase` 和 `qtmultimedia` 译文一并嵌入宿主。

插件清单中的名称和命令标题由插件作者单独维护。详见[插件开发与翻译约定](docs/PLUGINS.md)和[测试说明](tests/README.md)。
