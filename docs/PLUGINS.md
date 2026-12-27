# 编写 Alcor-Viewer 插件

宿主与插件使用 `alcor/plugin.h` 中的 `ALCOR_PLUGIN_IID` 标识接口版本。视频帧示例使用公开 SDK 和 Qt Gui，构建译文需要 Qt LinguistTools。

[`extensions/videoframe`](../extensions/videoframe) 展示一次性命令。`plugin.json` 声明相机图标和视频可见条件。用户点击后，插件调用 `host.requestImage()`，在 `imageReady()` 中复制当前帧并调用 `host.notify()` 提示结果。

[`extensions/imagesize`](../extensions/imagesize) 是随 SDK 提供的目录插件示例。它从插件目录读取 `size.txt` 和 `formats/` 下的本地化模板，在右键菜单中显示图片尺寸。独立构建时把下面命令中的 `videoframe` 换成 `imagesize` 即可。

[`extensions/ff_toolkit`](../extensions/ff_toolkit) 展示递归菜单、宿主操作表单和异步子进程。它只在视频上启用，并在插件目录维护独立的 vcpkg 清单和安装目录来获取 FFmpeg 工具。

## 独立构建

项目尚未发布，SDK 版本 `0.1.0` 是开发期占位符。公开接口可能在版本号不变的情况下调整。请使用与宿主同一份源码生成的 SDK，接口变更后重新安装 SDK 并重新构建插件。

先按主项目 README 设置 Qt 和编译器环境。以下命令从仓库根目录安装 SDK，再把示例源码复制到独立目录。请使用与宿主相同的系统、CPU、Qt 补丁版本、编译器、C++ 运行库和构建类型。本次实测组合为 Windows x64、Qt 6.12.1 MinGW、GCC 15.1.0、Release。

```powershell
cmake --install build/Windows/release --prefix build/sdk --component SDK
$sample = Join-Path $env:TEMP ('alcor-example-' + [Guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath build/sdk/examples/videoframe -Destination $sample -Recurse
cmake -S $sample -B "$sample/build" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DAlcorViewerSDK_DIR=$PWD/build/sdk/lib/cmake/AlcorViewerSDK"
cmake --build "$sample/build"
cmake --install "$sample/build" --prefix "$sample/output" --component Example
```

其他系统可将 `build/sdk/examples/videoframe` 复制到仓库外，以同样的 CMake 参数配置并构建。若 `CMAKE_INSTALL_LIBDIR` 不为 `lib`，将 `AlcorViewerSDK_DIR` 指向实际包含 `AlcorViewerSDKConfig.cmake` 的目录。也可将 SDK 安装前缀加入 `CMAKE_PREFIX_PATH`。

最小的外部 CMake 项目如下。

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyPlugin LANGUAGES CXX)
find_package(AlcorViewerSDK 0.1 CONFIG REQUIRED)
alcor_add_plugin(MyPlugin myplugin.cpp plugin.json)
```

## 安装与发现

在应用的“插件 → 打开插件目录”中放入单个插件库或整个插件文件夹，然后重启。也可以放到可执行文件旁的 `extensions/`。Qt 的 `Q_PLUGIN_METADATA` 在编译时嵌入 `plugin.json`，无需单独分发清单。若要独立安装视频帧示例，可用 `-DALCOR_BUILD_EXTENSIONS=OFF` 构建宿主，避免与随包插件重复。

```text
extensions/
├── MyPlugin.dll
└── MyPlugin2/
    ├── MyPlugin2.dll
    ├── data.bin
    ├── helper.dll
    └── others/
        └── example.dat
```

宿主先扫描程序目录，再扫描用户目录。在每个目录中，先按名称扫描根目录的动态库，再按名称检查一级子目录。每个子目录只取下表中第一个存在的同名入口，找不到就跳过。上例会发现 `MyPlugin.dll` 和 `MyPlugin2/MyPlugin2.dll`，忽略 `helper.dll`，也不会递归扫描 `others/`。

| `MyPlugin2/` 所在平台 | 入口文件名，按优先级排列                                                   |
| --------------------- | -------------------------------------------------------------------------- |
| Windows               | `MyPlugin2.dll`                                                            |
| Linux                 | `MyPlugin2.so`、`libMyPlugin2.so`                                          |
| macOS                 | `MyPlugin2.so`、`MyPlugin2.dylib`、`libMyPlugin2.so`、`libMyPlugin2.dylib` |

文件夹名用于定位入口，插件 ID 仍由清单声明。插件或命令 ID 重复时保留先发现的有效插件。冲突、不兼容或清单错误可在插件菜单查看。启用记录只关联入口库的摘要，修改外部资源不会重置启用状态。

## 打包和读取外部资源

在 `alcor_add_plugin()` 后调用 `alcor_package_plugin()` 即可生成目录插件。`RESOURCES` 接受相对于插件源码目录的文件和文件夹，保留相对路径。以下示例会把 `data.bin` 和整个 `others/` 放到入口库旁。

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyPlugin2 LANGUAGES CXX)
find_package(AlcorViewerSDK 0.1 CONFIG REQUIRED)
alcor_add_plugin(MyPlugin2 myplugin2.cpp plugin.json)
alcor_package_plugin(MyPlugin2 RESOURCES data.bin others/)
```

独立构建时，单配置生成器输出到 `<构建目录>/extensions/MyPlugin2/`，多配置生成器输出到 `<构建目录>/<配置>/extensions/MyPlugin2/`。安装后从 `<安装前缀>/extensions/` 复制整个 `MyPlugin2/` 文件夹即可。分发时建议安装到空目录，以免带上已删除的旧资源或调试文件。

插件基类和宿主接口都可使用 `Alcor::PluginContext` 提供的 `pluginDirectory()` 与 `resourcePath()`。前者返回入口库所在目录，后者将相对路径解析到该目录。无需额外继承资源接口。

```cpp
class MyPlugin2 final : public QObject, public Alcor::Plugin {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")
    Q_INTERFACES(Alcor::Plugin)

public:
    void activate(Alcor::Host &host) override
    {
        QFile data(host.resourcePath("data.bin"));
        if (!data.open(QIODevice::ReadOnly)) {
            host.notify(data.errorString());
            return;
        }
        // 按需读取 data，嵌套文件可用 resourcePath("others/example.dat")。
    }
    // 还需实现 deactivate() 和 execute()。
};
```

`pluginDirectory()` 对 `MyPlugin.dll` 返回 `…/extensions`，对 `MyPlugin2/MyPlugin2.dll` 返回 `…/extensions/MyPlugin2`。`resourcePath()` 返回拼接后的绝对路径，目录未设置、路径为空、使用绝对路径或规范化后越出目录时返回空字符串。它不检查文件是否存在，也不跟踪符号链接来限制访问。请检查打开结果，避免依赖或修改进程工作目录。

将模型、字体、模板和默认配置等随包资源视为只读。插件用户设置由 `PluginContext::setting()` 和 `setSetting()` 读写，宿主按插件 ID 隔离并持久化这些值。其他文件可放在 `QStandardPaths::AppConfigLocation` 下的 `extensions/<插件 ID>/`，缓存可放在 `QStandardPaths::CacheLocation` 下的同名子目录。插件自行创建所需目录。第三方动态库依赖仍需按目标平台配置加载路径。

## 插件声明和生命周期

插件继承 `QObject` 与 `Alcor::Plugin`，在类中声明 `Q_OBJECT`、`Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")`、`Q_INTERFACES(Alcor::Plugin)`。如果定义在 `.cpp` 内，请在末尾包含同名 `.moc`。可参考 `videoframe.cpp` 和 `plugin.json`。

| 字段                     | 约定                                                                                                                                                           |
| ------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `id`、`name`、`version`  | 插件 ID 采用反向域名，英文名称和版本为非空字符串                                                                                                               |
| `commands[].id`、`title` | ID 必须以插件 ID 加点号开头，在所有命令中唯一。英文标题用作菜单文字和工具提示                                                                                  |
| `translations`           | 可选。以宿主的界面语言代码为键，分别提供名称和命令标题译文                                                                                                     |
| `icon`                   | 可选，使用区分大小写的内置图标名，如 `Camera`、`Copy`、`Save`、`Image`、`Animation`、`Video`。工具栏显示图标，菜单同时显示图标和标题。省略或名称未知时显示文字 |
| `checkable`、`order`     | 复选开关，顺序默认 100。同一命令在多个位置共享 QAction                                                                                                         |
| `modes`                  | 非空数组，可包含 `still`、`animation`、`video`，不能重复。只在媒体就绪后生效                                                                                   |
| `locations`              | 可包含 `toolbar.topLeft`、`viewer.context`                                                                                                                     |
| `contextMenu`            | 可选的递归右键菜单布局。命令通过 ID 引用 `commands` 中的命令                                                                                                   |
| `settings`               | 可选布尔值。为 `true` 时插件菜单项右侧显示齿轮，并允许插件提供设置窗口                                                                                         |

启动时读取元数据并加载插件。默认启用所有插件，插件菜单中的单独开关可停用插件，宿主按插件 ID 持久化此决定。命令和事件只分发给已启用且匹配当前媒体的插件。命令触发时调用 `execute(id, checked)`。在 `activate(Host&)` 里可用 `host.media()` 读取当前状态。后续事件由 `onEvent` 提供。`Changed` 使上一份媒体状态失效，`Ready` 提供原图尺寸，`View` 包含新变换，`Playback` 通知播放状态。停用时释放捕获、停止分发、调用 `deactivate()`、重置开关并移除图层。再次启用时调用 `activate()`。更新已加载的原生库需要重启应用。

声明 `"settings": true` 后，插件菜单会显示设置按钮。插件在 `settings(const PluginContext&)` 中返回 `SettingsSchema`，宿主统一生成深色模态设置面板。设置界面可以在插件停用时打开，当前值从宿主按插件 ID 隔离的持久化配置读取。

每个设置项有稳定的 `key`、显示用 `label`、可选 `description` 和 `defaultValue`。可用类型包括 `Boolean`、`Integer`、`Number`、`Choice`、`String`、`File`、`Directory` 和 `Color`。用 `Group` 插入分组标题和说明。数值项可设置 `minimum`、`maximum`、`step`、`suffix` 和 `decimals`，也可设置 `slider = true` 生成与输入框同步的滑条。下拉框使用 `SettingOption` 提供稳定值和本地化标签。文件类型可以通过 `fileFilter` 指定过滤器。

`validateSettings()` 在提交前接收完整候选值。返回非空文字会留在设置面板中显示，用户可以继续修改。验证成功后，宿主只写入发生变化的键，再调用 `settingsChanged()`。插件应在此回调中更新运行状态；重复保存相同值时也会收到回调，因此应只在配置确实需要更新时重新执行工作。恢复默认值只改动面板中的草稿，取消不会写入配置。设置完成不会启用已停用的插件。

```cpp
Alcor::SettingsSchema settings(const Alcor::PluginContext &) override
{
    Alcor::Setting enabled;
    enabled.type = Alcor::Setting::Type::Boolean;
    enabled.key = "enabled";
    enabled.label = tr("Enable feature");
    enabled.defaultValue = true;
    return {enabled};
}

QString validateSettings(const Alcor::PluginContext &,
                         const Alcor::SettingsValues &values) const override
{
    return values.value("enabled").isValid() ? QString{} : tr("Choose a value.");
}
```

插件可在 `settings()` 中根据资源发现结果动态构造选项。若已保存的下拉值不在新选项中，宿主仍会显示该值并标记为不可用，直到用户选中有效选项。插件的设置标签和说明由插件自行按 `PluginContext::uiLanguage()` 翻译。

### 插件右键菜单和操作表单

静态右键菜单布局写在 `contextMenu` 中。子菜单用稳定的 `id`、`title` 和非空 `children` 表示，叶子通过 `command` 引用 `commands[].id`。引用的命令需要声明 `viewer.context`。不在树中引用的右键命令仍会作为根菜单项显示，原来的平铺清单继续有效。

```json
{
  "contextMenu": [
    {
      "id": "org.example.tool.export",
      "title": "Export",
      "children": [
        { "command": "org.example.tool.save" },
        {
          "id": "org.example.tool.image",
          "title": "Image",
          "children": [{ "command": "org.example.tool.png" }, { "command": "org.example.tool.jpeg" }]
        }
      ]
    }
  ],
  "translations": {
    "zh_CN": {
      "menuItems": {
        "org.example.tool.export": "导出",
        "org.example.tool.image": "图像"
      }
    }
  }
}
```

需要在插件运行时决定菜单内容时，可从 `contextMenu()` 返回 `Alcor::MenuItem::command()` 与 `Alcor::MenuItem::submenu()` 构成的树。宿主递归创建 Qt `QMenu`，没有可见命令的子菜单会隐藏。带标题的命令叶子调用 `execute(id, false)`。省略标题可引用清单里已有的命令，复用它的标题、图标和选中状态。

插件可用 `Host::openForm()` 请求宿主显示字段表单，无需链接 Qt Widgets。`FormRequest` 包含标题、确认按钮文字、字段列表和可选的初始值。该窗口复用设置面板的输入控件和样式，提交值由插件回调接收。宿主仅在插件设置窗口保存配置。

```cpp
void execute(const QString &, bool) override
{
    Alcor::FormRequest request;
    request.title = tr("Export");
    request.mediaBound = true;
    Alcor::Setting name;
    name.key = "name";
    name.label = tr("Name");
    request.fields.append(name);
    const auto input = m_host->media().filePath;
    m_host->openForm(request,
        [](const Alcor::SettingsValues &values) {
            return values.value("name").toString().trimmed().isEmpty()
                ? tr("Enter a name.") : QString{};
        },
        [this, input](std::optional<Alcor::SettingsValues> values) {
            if (values)
                startExport(input, values->value("name").toString());
        });
}
```

校验回调返回错误文字时，表单保持打开。用户取消或关闭窗口时，完成回调收到 `std::nullopt`。设置 `mediaBound = true` 会在媒体切换时取消表单。停用插件会关闭其操作表单并释放回调。`openForm()` 返回用于 `Host::closeForm(id)` 的表单 ID，打开失败时返回 `0`。表单回调与其他宿主调用一样都在 GUI 线程执行，耗时工作应在后台运行。

## 界面语言和译文

宿主在扫描插件前确定界面语言，一次运行中保持不变。`plugin.json` 的 `name` 和 `commands[].title` 始终填写英文。可选的 `translations` 按语言分组，`commands` 内以完整命令 ID 为键，`menuItems` 内以子菜单 ID 为键，顺序与菜单树无关。

下面的清单提供一个仅用于静态图片的命令。

```json
{
  "id": "org.example.ocr",
  "name": "Text Recognition",
  "version": "0.1.0",
  "commands": [
    {
      "id": "org.example.ocr.recognize",
      "title": "Recognize Text",
      "modes": ["still"],
      "locations": ["toolbar.topLeft", "viewer.context"]
    }
  ],
  "translations": {
    "zh_CN": {
      "name": "文字识别",
      "commands": {
        "org.example.ocr.recognize": "识别文字"
      }
    }
  }
}
```

宿主读取 Qt 元数据时即可生成插件开关和命令的显示文本，无需启用插件。英文界面直接使用源字段。简体中文界面读取 `translations.zh_CN`，逐字段忽略缺失、空白和非字符串的译文，回退到原字段。没有 `translations` 的旧清单继续使用原名称和标题。译文不能代替必填字段，插件 ID、命令 ID 和图标名不参与翻译。

在 `activate(Alcor::Host &host)` 中读取 `host.uiLanguage()`。当前返回 `en` 或 `zh_CN`，与清单中的语言键一致。插件窗口、提示和内置内容使用这个语言代码，避免自行读取系统语言或保存语言偏好。`host.notify()` 显示插件传入的最终文本，`imageReady()` 的 `error` 已由宿主生成，可作为 `%1` 参数传入。

视频帧示例通过 `qt_add_translations()` 把自己的 `.qm` 嵌入以插件 ID 命名的资源目录。`QT_TR_NOOP()` 标记英文源文案供 `lupdate` 提取，插件私有的 `QTranslator` 按类名和源文案查找译文，缺失时显示英文。这样启用或停用插件不会改变宿主和其他插件的翻译。独立构建时也可使用 `cmake --build <构建目录> --target update_translations` 更新 `.ts`。清单译文直接编辑 JSON 后重新构建。

## 按媒体模式限制功能

| `modes` 条目 | C++ 判断               | `host.requestImage()` 返回                     |
| ------------ | ---------------------- | ---------------------------------------------- |
| `still`      | `media.isStillImage()` | 静态图片的完整像素，包括单帧 GIF、WebP 和 AVIF |
| `animation`  | `media.isAnimation()`  | 动图当前已显示的合成帧，暂停时仍属于动图       |
| `video`      | `media.isVideo()`      | 当前视频帧                                     |

宿主以实际帧数区分静态图片和动图。在 `Ready` 后判断类型。暂停只改变 `playing`。动图播放时每次换帧沿用同一 `serial`，不会重复发送 `Ready`。

已激活的插件在切换文件或加载失败时收到 `Changed`，可据此取消工作、清空选区。只有至少一条命令匹配当前模式时，宿主才会分发 `Ready`、`View`、`Playback` 和画布交互，或接受像素请求。若插件还提供跨模式命令，在 OCR 入口及事件处理函数中也要检查 `media.isStillImage()`。异步结果提交前再次核对 `serial`。

## 图层、输入和原始像素

`paint()` 收到的 `QPainter` 已变换到媒体坐标并裁剪到画面。原点为方向校正后的左上角，单位为原始像素。`media.mediaToView.map()` 和 `media.toMedia()` 可在媒体与视口逻辑坐标间转换。`host.invalidate()` 请求刷新全部或指定媒体区域。`cursor` 返回可选光标，`press` 返回真表示捕获左键，后续接收 `drag` 和 `release(cancelled)`。中键优先平移，失焦、换图、停用会取消捕获。绘制和命中仅分发给当前至少有一个可用命令的插件。

`host.requestImage(tag)` 请求就绪媒体的原始像素。`tag` 默认为 `0`，可用于区分多个请求。`media.isStillImage()` 时返回完整且已校正方向的图片。`media.isAnimation()` 或 `media.isVideo()` 时直接读取请求当下的解码帧，播放和暂停时均可用，不会改变播放位置或状态。返回的 `QImage` 保留原始分辨率，不含视图缩放、平移、播放控件或插件图层。

读取动图帧、视频帧或命中图片缓存时，`imageReady(tag, image, error)` 可能在 `requestImage()` 返回前发生。读取失败时返回空图和原因。媒体切换和停用会丢弃过期结果。插件自建的异步工作需要自行取消，并在主线程检查媒体 `serial` 和激活状态。所有宿主接口都在 GUI 线程调用，避免阻塞、跨边界抛异常或长期持有画笔、回调参数引用、停用后的宿主指针。

原生插件具有进程权限。Qt 负责二进制装载检查，SDK 配置检查 Qt 版本、编译器系列和系统。请自行核对完整工具链与架构。初版不提供进程隔离或跨编译器 ABI 保证。
