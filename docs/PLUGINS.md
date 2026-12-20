# 编写 Alcor-Viewer 插件

v0.1.0 的插件 API 为 1。示例在 `examples/hello-plugin`，仅依赖公开头文件 `alcor/plugin.h` 和 Qt Gui。示例新增“尺寸标注”命令，方向校正后的原图尺寸绘制在画布上，标签可以拖动。主程序无需链接插件，也无需为某个插件增加分支。

## 独立构建

先按主项目 README 设置 Qt 和编译器环境。以下命令从仓库根目录安装 SDK，再把示例源码复制到独立目录。请使用与宿主相同的系统、CPU、Qt 补丁版本、编译器、C++ 运行库和构建类型。本次实测组合为 Windows x64、Qt 6.12.1 MinGW、GCC 15.1.0、Release。

```powershell
cmake --install build/release --prefix build/sdk --component SDK
$sample = Join-Path $env:TEMP ('alcor-example-' + [Guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath examples/hello-plugin -Destination $sample -Recurse
cmake -S $sample -B "$sample/build" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DAlcorViewerSDK_DIR=$PWD/build/sdk/lib/cmake/AlcorViewerSDK"
cmake --build "$sample/build"
cmake --install "$sample/build" --prefix "$sample/output" --component Example
```

在其他系统可将 `examples/hello-plugin` 复制到任意仓库外路径，以同样的 CMake 参数配置并构建。若 `CMAKE_INSTALL_LIBDIR` 不为 `lib`，将 `AlcorViewerSDK_DIR` 指向实际包含 `AlcorViewerSDKConfig.cmake` 的目录。也可将 SDK 安装前缀加入 `CMAKE_PREFIX_PATH`。

最小的外部 CMake 项目如下。

```cmake
cmake_minimum_required(VERSION 3.25)
project(MyPlugin LANGUAGES CXX)
find_package(AlcorViewerSDK 1 CONFIG REQUIRED)
alcor_add_plugin(MyPlugin myplugin.cpp plugin.json)
```

在应用的“插件 → 打开插件目录”中放入生成的 `.dll` 或 `.so` 模块并重启。也可放到可执行文件旁的 `extensions/`。Qt 的 `Q_PLUGIN_METADATA` 在编译时嵌入 `plugin.json`，安装时只需动态库。若要验证同名示例，请用 `-DALCOR_BUILD_EXAMPLE=OFF` 构建宿主，避免和随包样例重复。发现顺序为程序目录、用户目录，各目录只扫描一层。重复 ID 保留先发现的有效插件，冲突和不兼容项可在插件菜单查看。

## 插件声明和生命周期

插件继承 `QObject` 与 `Alcor::Plugin`，在类中声明 `Q_OBJECT`、`Q_PLUGIN_METADATA(IID ALCOR_PLUGIN_IID FILE "plugin.json")`、`Q_INTERFACES(Alcor::Plugin)`。如果定义在 `.cpp` 内，请在末尾包含同名 `.moc`。直接参考示例的 `dimensions.cpp` 和 `plugin.json`。

| 字段 | 约定 |
| --- | --- |
| `id`、`name`、`version`、`apiVersion` | 插件 ID 采用反向域名，名称和版本为非空字符串，API 为整数 1 |
| `commands[].id`、`title` | ID 必须以插件 ID 加点号开头，在所有命令中唯一。标题显示在各入口 |
| `checkable`、`order` | 复选开关，顺序默认 100。同一命令在多个位置共享 QAction |
| `when` | `media.isImage`、`media.isVideo` 或 `media.ready`，只在媒体就绪后生效 |
| `locations` | 可包含 `toolbar.topLeft`、`viewer.context` |

启动时读取元数据。用户勾选插件后，宿主显示满足条件的入口。第一次触发命令时加载库、调用 `activate(Host&)`，再调用一次 `execute(id, checked)`。在 `activate` 里可用 `host.media()` 读取当前状态。后续事件由 `onEvent` 提供。`Changed` 使上一份媒体状态失效，`Ready` 提供原图尺寸，`View` 包含新变换，`Playback` 通知播放状态。宿主按二进制摘要记住启用决定。停用时释放捕获、停止分发、调用 `deactivate()`、重置开关并移除图层。再次启用后按需重新激活。更新已加载的原生库需要重启应用。

## 图层、输入和图片数据

`paint()` 收到的 `QPainter` 已变换到媒体坐标并裁剪到画面。原点为方向校正后的左上角，单位为原始像素。`media.mediaToView.map()` 和 `media.toMedia()` 可在媒体与视口逻辑坐标间转换。`host.invalidate()` 请求刷新全部或指定媒体区域。`cursor` 返回可选光标，`press` 返回真表示捕获左键，后续接收 `drag` 和 `release(cancelled)`。中键优先平移，失焦、换图、停用会取消捕获。绘制和命中仅分发给当前至少有一个可用命令的插件。

`host.requestImage(tag)` 请求完整且已校正方向的图片，不含叠加层。缓存命中时 `imageReady(tag, image, error)` 可能在调用返回前发生。读取失败时返回空图和原因。媒体切换和停用会丢弃过期结果。插件自建的异步工作需要自行取消，并在主线程检查媒体 `serial` 和激活状态。所有宿主接口都在 GUI 线程调用，避免阻塞、跨边界抛异常或长期持有画笔、回调参数引用、停用后的宿主指针。

原生插件具有进程权限。Qt 负责二进制装载检查，SDK 配置检查 Qt 版本、编译器系列和系统。请自行核对完整工具链与架构。初版不提供进程隔离或跨编译器 ABI 保证。
