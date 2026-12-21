# 媒体回归测试

在仓库根目录运行 `cmake -P build.cmake`。已配置编译器、Qt 和运行库路径并完成构建后，可用 `ctest --preset release --output-on-failure` 复测。Qt Test 明细在 `build/release/tests/media.log`。CTest 使用 `offscreen` 后端，运行时需要 Qt Test、GIF 和可解码 H.264 的 Qt Multimedia 后端。

`fixtures/` 提供 16 × 16 像素的合成样本，单帧为红色，两帧依次为红、蓝。样本由 FFmpeg 从纯色像素生成，测试直接读取它们，开发机无需安装 FFmpeg 命令行工具。

| 样本 | 验证内容 |
| --- | --- |
| `still.*`、`animated.*` | GIF、WebP、AVIF 的帧数、颜色、帧时长、回绕与解码上限。单帧归为静态图，多帧进入动图 |
| `once.gif`、`finite.webp` | 播放一次或两次后停在最后一帧，重新播放回到首帧 |
| `clip.mp4` | 从动图切到真实视频，再切回动图。视频与动图各使用自己的播放控件 |

`ModeProbe` 验证插件命令的可见性和当前帧读取。`StillProbe` 模拟已激活的静态图片插件，验证动图不会触发静态插件的就绪、视图或播放事件。两个模块只用于测试。测试还覆盖暂停与恢复、缩放保持、文件被移走、中文路径、错误扩展名和损坏文件。

`media/` 是可选的本地样本目录，由 Git 忽略。提供下列三个原文件时，`localSamples` 会在窗口中依次打开它们，校验尺寸、模式和 GIF 帧变化。缺少任一文件时只跳过这一项。

| 文件 | 预期结果 |
| --- | --- |
| `100million_token.avif` | 静态图片，480 × 270 |
| `angry_fish.gif` | 动图，300 × 300，101 帧 |
| `tech_stack_tower.webp` | 静态图片，1105 × 1761 |

发布前在目标系统运行 `build/portable` 中的程序，检查动图播放和暂停、缩放、复制原文件、视频声音以及插件加载。离屏测试不验证桌面剪贴板、音频输出或系统文件管理器。
