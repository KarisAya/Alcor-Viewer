# 验证方法

安装 Qt Test 后运行 `cmake --workflow --preset release`。测试用临时目录创建图片，不需要网络、媒体库或 OCR 模型。`viewer_tests` 覆盖原始大小居中、双向适应、极小图片和高 DPI 视图变换。`integration` 验证目录自然排序和过期结果、删除后选项、另存保护、EXIF、原图预算、缓存、拖入文件、剪贴板、错误恢复、边缘箭头、底栏信息、缩放切换、最小窗口、全屏和插件双入口、拖动、停用和损坏插件。这两组测试使用 Qt offscreen 平台，剪贴板断言仅在离屏环境执行。日志位于 `build/release/tests/*.log`。

Windows 另有 `window_frame` 原生窗口测试。它在隔离桌面上验证窗口与客户区四边对齐、首次激活和点击后的标题栏、八个缩放方向及光标、插件和窗口按钮、双击标题栏、最小化、最大化、还原和全屏。测试不会切换当前桌面。运行环境无法创建隔离桌面时，CTest 会将该组标记为跳过。可用 `ctest --preset release -R window_frame` 单独复测。

执行仓库外插件验证时，可在运行 `ctest --preset release -R integration` 前将 `ALCOR_TEST_PLUGIN` 和 `ALCOR_TEST_SCREENSHOT_PLUGIN` 分别指向使用已安装 SDK 独立编译的图片尺寸标注库和视频截图库。`screenshotPlugin` 使用合成帧验证原始像素、双入口、仅视频可用、读取失败时保留剪贴板和过期请求丢弃。将 `ALCOR_TEST_SCREENSHOTS` 设为已有文件夹可保存窗口快照。Windows 下测试会加载系统字体目录。Linux 与 macOS 的验证需在目标平台执行。

## 可选视频用例

需要 PowerShell 7 和本地 FFmpeg 命令行工具，支持 libx264、AAC、libvpx-vp9、libopus 及 libwebp。脚本只生成合成画面与低电平正弦音。默认写入 `build/media`，会替换同名测试样本。

```powershell
pwsh -File tests/generate-media.ps1
cmake --preset release "-DALCOR_TEST_MEDIA=$PWD/build/media"
cmake --build --preset release
ctest --preset release --output-on-failure
```

`video_tests` 覆盖带音轨 MP4、WebM、无音轨 MP4、静态 WebP、原始大小打开、播放中适应放大、双击、浮动播放条和音量面板显隐、拖动保护、暂停缩放和定位、音量静音、全屏、恢复视图、重播及换图。没有 WebP 解码器时该项显示跳过。恢复不依赖样本的默认配置可执行 `cmake --preset release -DALCOR_TEST_MEDIA=`。

启用示例构建时，`video_tests` 还会在播放中点击左上角相机按钮，暂停、跳转、放大后点击右键菜单中的“截图”，比较离屏剪贴板与当前解码帧的像素，检查提示、播放状态以及切换到图片后的入口显隐。

## 本地性能复测

```powershell
cmake --build --preset release --target viewer_bench
ffmpeg -nostdin -y -stream_loop 9 -i 'build/media/电影 2.mp4' -t 60 -map 0:v -map 0:a -c copy -movflags +faststart build/media/long.mp4
$env:QT_QPA_PLATFORM='offscreen'
$env:QT_QPA_FONTDIR="$env:SystemRoot/Fonts"
$env:ALCOR_BENCH_IDLE='1'
$env:ALCOR_BENCH_VIDEO="$PWD/build/media/long.mp4"
./build/release/viewer_bench.exe -o build/release/bench.log,txt
```

2026-12-20 在 Windows 10 22H2 x64、Ryzen 5 5600、Qt 6.12.1 MinGW GCC 15.1、Release、离屏 1× 下测得以下结果。它们只作工程基线。

| 项目 | 结果和范围 |
| --- | --- |
| 缓存浏览 | 两张 1920×1080 JPEG，1024×720 窗口，1,000 次方向键至强制重绘返回，中位数 2.27 ms，P95 3.12 ms |
| 工作集 | 250、500、750、1,000 次后均为 52,516 KiB，仅代表该固定样本集 |
| 静态空闲 | 59.999 秒，进程 CPU 计时无可分辨增量 |
| 视频 | Qt Multimedia FFmpeg 9.0.2，1080p H.264 + AAC，音量为零，CPU 转换，60.42 秒收到 1,436 帧，等于 ffprobe 报告的源帧数，最大时间戳间距 63.07 ms，进程 CPU 约为单核的 22.6% |

长视频 SHA-256 为 `CB5EB3DBEA350DD2E1229826F619C0E36DB3A03D77D2BFD1F5A63EFA3201B000`。帧到达统计不等于显示器呈现帧数。实际冷启动、硬件加速、音画同步和扬声器听感需在真实桌面复测。

## 桌面验收

- 在未装 Qt 套件的机器上解压并启动，测试双击关联、中文路径、透明 PNG、JPEG 方向、BMP、WebP 和视频。Windows 本次在清除 Qt 开发路径后启动便携版并核对了包内模块来源。
- 在 100% 与 150% 显示器间拖动窗口，检查 1∶1 和缩放中心。切换全屏并拖动进度，核对画面、音轨、暂停视图以及播放恢复。
- 仅用可丢弃副本检查回收站成功、取消、不可用以及文件管理器定位。验证复制后在外部应用粘贴仍保留透明度。自动用例不会把用户文件移入回收站。
- 将插件库放入用户插件目录，重启、勾选、拖动尺寸标签并停用。更换插件后重启，检查需要重新启用。
