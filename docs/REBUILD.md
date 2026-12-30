# Rebuilding the distributed libraries and tools

`build.json` gives the matching binary package name and SHA-256, compiler,
Qt version, vcpkg target triplet and bundled-extension setting. When an
installer is included, `installer` gives its name and SHA-256. Check this
source archive after unpacking with `sha256sum -c SHA256SUMS` or
`shasum -a 256 -c SHA256SUMS`. Each upstream archive retains its own license
and notices. `LICENSE` covers Alcor-Viewer's own packaging files.

## Playback FFmpeg and Qt

1. Unpack `playback/ffmpeg-9.0.2.tar.gz` and `qt/qt5-6.12.1.tar.gz`. The latter
   supplies the Qt build scripts. Look under `coin/provisioning/common/` for
   `shared/ffmpeg_config_options.txt`, `windows/install-ffmpeg-mingw.ps1` and
   `windows/install-ffmpeg-common.ps1`, `linux/install-ffmpeg-linux.sh` or
   `macos/install-ffmpeg-macos.sh` and `unix/ffmpeg-installation-utils.sh`.
   Use the local source tree in place of the provisioning download. These
   scripts describe Qt's build machines and can install system packages.
   Review them before adapting them to a local prefix.
2. On Linux install the OpenSSL 3 development package. Set `COMMON` to the
   absolute path of the above `common` directory and `PREFIX` to a writable
   installation prefix. Unpack `playback/nv-codec-headers-12.0.16.1.tar.gz`
   and run `make install PREFIX="$PREFIX"` from its source tree. From the FFmpeg
   source tree run the following commands. On Windows and macOS use the
   platform scripts' options instead.

   ```sh
   export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$PKG_CONFIG_PATH"
   ./configure --prefix="$PREFIX" --enable-shared --disable-static --enable-openssl \
       $(cat "$COMMON/shared/ffmpeg_config_options.txt")
   make -j4
   make install
   bash "$COMMON/shared/fix_ffmpeg_dependencies.sh" "$PREFIX"
   ```

   The final Linux step uses `patchelf` to refer to the Qt multimedia stubs
   for OpenSSL and VA-API. Run it on a dedicated FFmpeg prefix only.

3. Unpack the individual Qt archives. Build shared `qtbase` with CMake and
   Ninja using the same compiler, architecture and ABI as the application.
   Build the other modules using the installed `qt-configure-module` and
   `cmake --build` / `cmake --install`. Use the kit's `config_*.opt` files
   where present as references, replacing the Qt build farm paths, tools and
   optional dependencies with your own. Set `FFMPEG_DIR` for `qtmultimedia`
   to the shared FFmpeg installation. Where Quick is used, build
   `qtdeclarative` before `qtmultimedia`. Use the matching Qt Linguist tools for
   translations. The viewer applies no private Qt or playback FFmpeg patches.
   The Public Suffix List input is `qt/public_suffix_list.dat`. Regeneration
   instructions are in `qtbase` under `src/3rdparty/libpsl/README.txt`.
4. With the viewer closed, replace the shared libraries in a copy of the
   installed application. Keep the original filenames and plugin layout.
   See `THIRD_PARTY.md` in the binary package for locations and permissions.

## Standalone FFmpeg Toolkit (when `toolkit/` is present)

The tools use FFmpeg 9.1 with GPL features. `toolkit/downloads/` holds the
source archives for FFmpeg, LAME, OpenH264, Opus, libaom, x264 and x265.
`toolkit/spdx/` records each installed port's source, version, build metadata
date and patch file checksums. `toolkit/patches.txt` indexes the patch files
by port. `toolkit/ffmpeg.txt` and `toolkit/ffprobe.txt` record the feature
flags reported by the two executables.

Unpack `toolkit/vcpkg-*.tar.gz`. The snapshot is the `builtin-baseline` in
`toolkit/vcpkg.json`. Each `ports/<name>/portfile.cmake` specifies the edits,
patches, order, platform conditions and build commands, including the FFmpeg
fixes for configuration, platform headers, naming, dependencies, bin2c and
compiler checks. Apply them through vcpkg exactly once. The viewer adds no
further source edits. `toolkit/CMakeLists.txt` shows the install and copy steps.

Use a short path without spaces. From `toolkit/`, bootstrap the unpacked
snapshot. Use `bootstrap-vcpkg.bat` and `vcpkg.exe` on Windows. Install the
matching compiler, CMake, Ninja, Git and the platform build prerequisites
including NASM on x86. On Linux these include Make, pkg-config, zip, unzip,
curl and the Autotools build tools. Bootstrap and build tools may require
network access.
Set `TRIPLET` to the value in `build.json`. A Git-less snapshot already
contains the pinned ports, so omit the Git lookup in a working manifest.

```sh
./vcpkg/bootstrap-vcpkg.sh -disableMetrics
export VCPKG_DOWNLOADS="$PWD/downloads"
mkdir -p rebuild
python3 -c 'import json; m=json.load(open("vcpkg.json")); m.pop("builtin-baseline"); json.dump(m,open("rebuild/vcpkg.json","w"))'
./vcpkg/vcpkg install --x-manifest-root="$PWD/rebuild" --binarysource=clear \
    --triplet="$TRIPLET" --host-triplet="$TRIPLET" --x-install-root="$PWD/installed"
```

Find `ffmpeg` and `ffprobe` under `installed/<triplet>/tools/ffmpeg/`. Check
`-L` and `-buildconf` and copy both to the plugin's `ff_toolkit/tools/`.

## MinGW runtime (when `windows/` is present)

Unpack GCC 15.1.0 and the MinGW-Builds scripts. The reference scripts include
the GCC patches named in the Qt MinGW 15.1.0 kit's `build-info.txt`. Use the
GCC archive as the local input and the upstream build prerequisites. The
kit's build arguments, with a local build root, are

```sh
./build --mode=gcc-15.1.0 --buildroot=/c/buildroot --jobs=4 --rev=0 \
    --with-default-msvcrt=msvcrt --rt-version=v12 --threads=posix \
    --exceptions=seh --arch=x86_64 --bin-compress --enable-languages=c,c++,fortran
```

These recipes describe the supplied source and build settings. Toolchain
paths, timestamps and signing can differ from the original binaries.
