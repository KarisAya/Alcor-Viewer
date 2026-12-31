# 构建与发布

## 本地打包

使用 CMake 3.25 及以上版本、Ninja、发布工作流指定的 Qt 6.12.1 官方套件、Git 和清单指定的 vcpkg 基线。Windows 使用 Qt 配套的 MinGW 15.1.0。`VCPKG_ROOT` 应指向包含该提交的 vcpkg Git 仓库。

Windows 和 Linux 在配置时启用 `ALCOR_BUILD_INSTALLER`，CPack 会同时生成便携包和安装包。Windows 安装包需要 NSIS 3.03 或以上版本。Ubuntu 24.04 的 x64 和 ARM64 构建环境均需安装 `dpkg-dev`、`file` 和桌面运行库。

```sh
cmake --preset release -DALCOR_BUILD_INSTALLER=ON
cmake --build --preset release
cpack --preset release
```

默认只生成便携包（`ALCOR_BUILD_INSTALLER=OFF`）。macOS 使用 `cmake --workflow --preset release` 生成 DMG。仅构建主程序时可设置 `-DALCOR_BUILD_EXTENSIONS=OFF`。产物位于构建目录的 `packages/` 下。

## GitHub Release

推送 `v*` 标签后，GitHub Actions 创建含 9 个附件的草稿，包括四个应用包、Windows 安装包、两个 Linux 安装包、插件 SDK 和一份 `ThirdParty-Sources.zip`。GitHub 自动提供该标签的项目源码。

Linux x64 任务运行 `cmake -P cmake/ThirdPartySources.cmake` 收集共用源码、vcpkg 补丁及构建脚本。各平台提供 Qt 配置和 FFmpeg 构建参数，发布任务将它们合并到源码包的 `platforms/` 目录。手动运行工作流时，留空 `release_run_id` 仅构建应用和 SDK，填写成功的标签构建 ID 可复用该次构建的产物创建草稿。

发布前确认同版本 `ThirdParty-Sources.zip` 可免费下载，并保留源码包中的 `README.md`、`LICENSE`、上游源码归档、vcpkg 端口快照和平台构建参数。应用包应保留 `LICENSE`、`THIRD_PARTY.md`、`SOURCES.txt` 和 `licenses/`。升级依赖时同步更新[源码清单](../cmake/ThirdPartySources.cmake)、[第三方组件说明](THIRD_PARTY.md)和[重建步骤](REBUILD.md)。

## 声明的来源

Qt 的 GPLv3、LGPLv3 和 MPL 正文来自 `qtbase/LICENSES/`。入口库和翻译的 BSD 声明依据 Qt 源文件和套件 SPDX。`Qt-third-party.txt` 汇总各桌面模块 `qt_attribution.json` 中的版权及随附条款，重复正文按编号共用，FreeType 选择 FTL。FFmpeg 的 LGPLv2.1 和说明取自 9.0.2 的 `COPYING.LGPLv2.1` 与 `LICENSE.md`，附加声明取自两个版本的源文件头。

Windows 运行库声明来自工具链的 `licenses/`。软件渲染库声明取自 [Qt Mesa](https://doc.qt.io/qt-6/qt-attribution-llvmpipe.html)、[Qt LLVM](https://doc.qt.io/qt-6/qt-attribution-llvm.html) 和 [LLVM 3.6.2](https://github.com/llvm/llvm-project/blob/llvmorg-3.6.2/llvm/LICENSE.TXT)。静态图像库和工具箱使用各自安装树中 vcpkg 的 `copyright`，OCR 使用固定哈希的上游运行库包随附声明。

Linux 套件的声明来自 [ICU 73.2](https://github.com/unicode-org/icu/blob/release-73-2/icu4c/LICENSE)、`qtwayland/src/3rdparty/protocol/ivi/` 和 [nv-codec-headers 12.0.16.1](https://github.com/FFmpeg/nv-codec-headers/tree/n12.0.16.1/include/ffnvcodec) 文件头。后者由 Qt 的 `coin/provisioning/common/linux/install-ffmpeg-linux.sh` 指定。
