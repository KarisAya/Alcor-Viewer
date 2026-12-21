# 编写 Alcor-Viewer 插件

宿主与插件使用 `alcor/plugin.h` 中的 `ALCOR_PLUGIN_IID` 标识接口版本。视频视频帧示例使用公开 SDK 和 Qt Gui，构建译文需要 Qt LinguistTools。

[`extensions/videoframe`](../extensions/videoframe) 展示一次性命令。`plugin.json` 声明相机图标和视频可见条件。用户点击后，插件调用 `host.requestImage()`，在 `imageReady()` 中复制当前帧并调用 `host.notify()` 提示结果。

## 独立构建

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

在应用的“插件 → 打开插件目录”中放入生成的 `.dll` 或 `.so` 模块并重启。也可放到可执行文件旁的 `extensions/`。Qt 的 `Q_PLUGIN_METADATA` 在编译时嵌入 `plugin.json`，安装时只需动态库。若要验证同名示例，请用 `-DALCOR_BUILD_EXTENSIONS=OFF` 构建宿主，避免和随包样例重复。发现顺序为程序目录、用户目录，各目录只扫描一层。重复 ID 保留先发现的有效插件，冲突和不兼容项可在插件菜单查看。

## 插件声明和生命周期

插件继承 `QObject` 与 `Alcor::Plugin`，在类中声明 `Q_OBJECT`、`Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")`、`Q_INTERFACES(Alcor::Plugin)`。如果定义在 `.cpp` 内，请在末尾包含同名 `.moc`。可参考 `videoframe.cpp` 和 `plugin.json`。

| 字段 | 约定 |
| --- | --- |
| `id`、`name`、`version` | 插件 ID 采用反向域名，英文名称和版本为非空字符串 |
| `commands[].id`、`title` | ID 必须以插件 ID 加点号开头，在所有命令中唯一。英文标题用作菜单文字和工具提示 |
| `translations` | 可选。以宿主的界面语言代码为键，分别提供名称和命令标题译文 |
| `icon` | 可选，使用区分大小写的内置图标名，如 `Camera`、`Copy`、`Save`、`Image`、`Animation`、`Video`。工具栏显示图标，菜单同时显示图标和标题。省略或名称未知时显示文字 |
| `checkable`、`order` | 复选开关，顺序默认 100。同一命令在多个位置共享 QAction |
| `modes` | 非空数组，可包含 `still`、`animation`、`video`，不能重复。只在媒体就绪后生效 |
| `locations` | 可包含 `toolbar.topLeft`、`viewer.context` |

启动时读取元数据。用户勾选插件后，宿主显示满足条件的入口。第一次触发命令时加载库、调用 `activate(Host&)`，再调用一次 `execute(id, checked)`。在 `activate` 里可用 `host.media()` 读取当前状态。后续事件由 `onEvent` 提供。`Changed` 使上一份媒体状态失效，`Ready` 提供原图尺寸，`View` 包含新变换，`Playback` 通知播放状态。宿主按二进制摘要记住启用决定。停用时释放捕获、停止分发、调用 `deactivate()`、重置开关并移除图层。再次启用后按需重新激活。更新已加载的原生库需要重启应用。

## 界面语言和译文

宿主在扫描插件前确定界面语言，一次运行中保持不变。`plugin.json` 的 `name` 和 `commands[].title` 始终填写英文。可选的 `translations` 按语言分组，`commands` 内以完整命令 ID 为键，顺序与命令数组无关。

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

| `modes` 条目 | C++ 判断 | `host.requestImage()` 返回 |
| --- | --- | --- |
| `still` | `media.isStillImage()` | 静态图片的完整像素，包括单帧 GIF、WebP 和 AVIF |
| `animation` | `media.isAnimation()` | 动图当前已显示的合成帧，暂停时仍属于动图 |
| `video` | `media.isVideo()` | 当前视频帧 |

宿主以实际帧数区分静态图片和动图。在 `Ready` 后判断类型。暂停只改变 `playing`。动图播放时每次换帧沿用同一 `serial`，不会重复发送 `Ready`。

已激活的插件在切换文件或加载失败时收到 `Changed`，可据此取消工作、清空选区。只有至少一条命令匹配当前模式时，宿主才会分发 `Ready`、`View`、`Playback` 和画布交互，或接受像素请求。若插件还提供跨模式命令，在 OCR 入口及事件处理函数中也要检查 `media.isStillImage()`。异步结果提交前再次核对 `serial`。

## 图层、输入和原始像素

`paint()` 收到的 `QPainter` 已变换到媒体坐标并裁剪到画面。原点为方向校正后的左上角，单位为原始像素。`media.mediaToView.map()` 和 `media.toMedia()` 可在媒体与视口逻辑坐标间转换。`host.invalidate()` 请求刷新全部或指定媒体区域。`cursor` 返回可选光标，`press` 返回真表示捕获左键，后续接收 `drag` 和 `release(cancelled)`。中键优先平移，失焦、换图、停用会取消捕获。绘制和命中仅分发给当前至少有一个可用命令的插件。

`host.requestImage(tag)` 请求就绪媒体的原始像素。`tag` 默认为 `0`，可用于区分多个请求。`media.isStillImage()` 时返回完整且已校正方向的图片。`media.isAnimation()` 或 `media.isVideo()` 时直接读取请求当下的解码帧，播放和暂停时均可用，不会改变播放位置或状态。返回的 `QImage` 保留原始分辨率，不含视图缩放、平移、播放控件或插件图层。

读取动图帧、视频帧或命中图片缓存时，`imageReady(tag, image, error)` 可能在 `requestImage()` 返回前发生。读取失败时返回空图和原因。媒体切换和停用会丢弃过期结果。插件自建的异步工作需要自行取消，并在主线程检查媒体 `serial` 和激活状态。所有宿主接口都在 GUI 线程调用，避免阻塞、跨边界抛异常或长期持有画笔、回调参数引用、停用后的宿主指针。

原生插件具有进程权限。Qt 负责二进制装载检查，SDK 配置检查 Qt 版本、编译器系列和系统。请自行核对完整工具链与架构。初版不提供进程隔离或跨编译器 ABI 保证。
