# 应用包与第三方源码一起发布

普通编译、安装和 CPack 无需下载额外源码。分发应用二进制时请使用同一次构建的应用包和第三方源码包，保留两者的对应关系。独立的头文件 SDK 沿用原有流程。

## 生成和核对

使用发布工作流指定的 Qt 6.12.1 官方套件、Git、Python 3.10 以上版本及清单指定的 vcpkg 基线。Windows 使用 Qt 配套的 MinGW 15.1.0。`VCPKG_ROOT` 应指向包含该提交的 vcpkg Git 仓库。

Windows 和 Linux 在配置时启用 `ALCOR_BUILD_INSTALLER`，CPack 会同时生成便携包和安装包。Windows 优先使用本机的 NSIS 3.03 或以上版本，找不到 `makensis` 时会下载并校验便携版 NSIS 3.13。使用仓库示例的 `windows-release` 预设时，运行 `build.cmd` 即可。Ubuntu 24.04 的 x64 和 ARM64 构建环境均需安装 `dpkg-dev`、`file` 和桌面运行库。

```sh
cmake --preset release -DALCOR_BUILD_INSTALLER=ON
cmake --build --preset release
cpack --preset release
cmake --build --preset release --target third_party_sources
```

只生成便携包时设为 `-DALCOR_BUILD_INSTALLER=OFF`（默认）。macOS 使用 `cmake --workflow --preset release` 生成 DMG，再构建 `third_party_sources`。仅构建主程序时可在配置时设置 `-DALCOR_BUILD_EXTENSIONS=OFF`。变更配置后请重新构建和打包。

推送 `v*` 标签后，GitHub Actions 会在 Linux 上验证 `.deb` 的安装、打开方式注册和卸载清理。Release 草稿共 12 个附件，包括 Windows 的 `-Setup.exe`、Linux 两种架构的 `.deb`、四个原有应用包、四份配套源码包和插件 SDK。

- `packages/` 中的应用包和 `packages/sources/` 中的 `*-sources.zip` 需要放到**同一下载页**，保留原名并提供同等、免费的下载入口。可以直接在二进制下载旁标注“对应源码与重建说明”。同时维护旧版本的对应下载，检查匿名访问和链接有效性。CI 构建产物有保留期限，不能单独代替对外发布。
- 源码包中的 `build.json` 给出应用包的文件名和 SHA-256，启用安装包时还会记录 `installer`。解压源码包后核对 `SHA256SUMS`，阅读[重建说明](REBUILD.md)。检查安装目录、解压目录或挂载的 `.app`，确认 `LICENSE`、`THIRD_PARTY.md`、`SOURCES.txt` 和 `licenses/` 均在应用内，测试同架构的兼容共享库能替换使用。
- 工具箱输入来自 `VCPKG_DOWNLOADS` 或 `$VCPKG_ROOT/downloads`。命中二进制缓存但缺少源文件时，脚本调用 vcpkg 补下载。其他下载默认缓存到构建目录的 `source-cache/`，可设置 `ALCOR_SOURCE_CACHE` 复用。脚本会比对 CPack 校验值、vcpkg 端口版本、工具文件及源码哈希，并回读源码包。校验失败时应先检查下载、基线和套件版本。
- 更换 Qt、工具链、vcpkg 基线或编解码器时，复查部署清单和 `ffmpeg -L`、`ffmpeg -buildconf`。同步更新 `cmake/package_sources.py`、`docs/licenses/`、组件说明及重建步骤。自定义套件和额外补丁需要另行核对并纳入对应源码。各平台的系统库、签名和额外插件以最终部署结果为准。

## 声明的来源

Qt 的 GPLv3、LGPLv3 和 MPL 正文来自 `qtbase/LICENSES/`。入口库和翻译的 BSD 声明依据 Qt 源文件和套件 SPDX。`Qt-third-party.txt` 汇总各桌面模块 `qt_attribution.json` 中的版权及随附条款，重复正文按编号共用，FreeType 选择 FTL。FFmpeg 的 LGPLv2.1 和说明取自 9.0.2 的 `COPYING.LGPLv2.1` 与 `LICENSE.md`，附加声明取自两个版本的源文件头。

Windows 运行库声明来自工具链的 `licenses/`。软件渲染库声明取自 [Qt Mesa](https://doc.qt.io/qt-6/qt-attribution-llvmpipe.html)、[Qt LLVM](https://doc.qt.io/qt-6/qt-attribution-llvm.html) 和 [LLVM 3.6.2](https://github.com/llvm/llvm-project/blob/llvmorg-3.6.2/llvm/LICENSE.TXT)。静态图像库和工具箱使用各自安装树中 vcpkg 的 `copyright`，OCR 使用固定哈希的上游运行库包随附声明。

Linux 套件的声明来自 [ICU 73.2](https://github.com/unicode-org/icu/blob/release-73-2/icu4c/LICENSE)、`qtwayland/src/3rdparty/protocol/ivi/` 和 [nv-codec-headers 12.0.16.1](https://github.com/FFmpeg/nv-codec-headers/tree/n12.0.16.1/include/ffnvcodec) 文件头。后者由 Qt 的 `coin/provisioning/common/linux/install-ffmpeg-linux.sh` 指定。
