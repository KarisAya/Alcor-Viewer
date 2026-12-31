# Run once on the Linux x64 release runner after building the bundled extensions.
cmake_minimum_required(VERSION 3.25)
set(repo "${CMAKE_CURRENT_LIST_DIR}/..")
set(stage "${CMAKE_CURRENT_BINARY_DIR}/build/sources")
file(MAKE_DIRECTORY "${stage}")
file(COPY_FILE "${repo}/docs/REBUILD.md" "${stage}/README.md")
file(COPY "${repo}/LICENSE" DESTINATION "${stage}")

function(download path url sha256)
    file(DOWNLOAD "${url}" "${stage}/${path}" EXPECTED_HASH "SHA256=${sha256}"
        TLS_VERIFY ON INACTIVITY_TIMEOUT 120)
endfunction()

set(qt "$ENV{QT_VERSION}")
function(qt_source module sha256)
    set(name "${module}-everywhere-src-${qt}.tar.xz")
    download("qt/${name}" "https://download.qt.io/official_releases/qt/6.12/${qt}/submodules/${name}" "${sha256}")
endfunction()

qt_source(qtbase         cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53)
qt_source(qtimageformats 20a40732228cf0734c5b2335d4a816c1cab97dcdcc6d13073c0b1065e1c6c608)
qt_source(qtmultimedia   5a125bc2bede8c6512296e0f3204a9922741fd144fcae7d4a66b3c007bb125e3)
qt_source(qtsvg          6a7157a9a0556a129ae6582c7fbe57a0d6c0b83083cfcbd38d5d4a93b30c46e1)
qt_source(qttranslations 5d537a0b849df9a0586fb20435ce232bc3e21e95025134f6ea8f5cc19622158a)
qt_source(qtdeclarative  91853e52d7ba958bfd85ea46b5efcf4a3b28b02e7bcd0e7c97a7b797ed6d1ecc)
qt_source(qtwayland      226cafcfd3b8c009f178d157d0772f902f6ee693ee39d219aba50eef0473c143)
download("qt/qt5-${qt}.tar.gz" "https://codeload.github.com/qt/qt5/tar.gz/refs/tags/v${qt}"
    9e6189575c0763eba3b977bbc458fe04ba6ea7423def9e98194fef6a933c6909)
download(qt/public_suffix_list.dat "https://raw.githubusercontent.com/publicsuffix/list/e452c7058d6946bd76952b128c12f5ce87a5acb8/public_suffix_list.dat"
    5c75b7ea88e26f7940a888a34872345cb85c9484a4d0056c4063525d8c8aa184)
download(playback/ffmpeg-9.0.2.tar.gz "https://ffmpeg.org/releases/ffmpeg-9.0.2.tar.gz"
    84960df915059e8754fef2cd7c9afeb614062b1b5458ec471eecee619ee04e98)
download(playback/nv-codec-headers-12.0.16.1.tar.gz "https://github.com/FFmpeg/nv-codec-headers/releases/download/n12.0.16.1/nv-codec-headers-12.0.16.1.tar.gz"
    bfb3306f22c169fedcfc5489b344f414089eec796ffd528412677b0c872bc6e2)
download(windows/gcc-15.1.0.tar.xz "https://mirrors.kernel.org/gnu/gcc/gcc-15.1.0/gcc-15.1.0.tar.xz"
    e2b09ec21660f01fecffb715e0120265216943f038d0e48a9868713e54f06cea)
set(mingw 0cb18c0ae12f2753de8dfaca26b526a613bb23d0)
download("windows/mingw-builds-${mingw}.tar.gz" "https://codeload.github.com/niXman/mingw-builds/tar.gz/${mingw}"
    fc32908aaf47f5a09f9c9610b903abd04bd7f1fd87938b303c5a90ca5773d8b5)

if(DEFINED ENV{VCPKG_DOWNLOADS})
    set(downloads "$ENV{VCPKG_DOWNLOADS}")
else()
    set(downloads "$ENV{VCPKG_ROOT}/downloads")
endif()

function(collect_extension_sources plugin folder)
    set(manifest "${repo}/extensions/${plugin}")
    set(dest "${stage}/${folder}")
    file(MAKE_DIRECTORY "${dest}/rebuild" "${dest}/downloads")
    file(COPY "${manifest}/vcpkg.json" "${manifest}/CMakeLists.txt" DESTINATION "${dest}")
    file(READ "${manifest}/vcpkg.json" dependencies)
    string(JSON baseline GET "${dependencies}" builtin-baseline)
    string(JSON rebuild REMOVE "${dependencies}" builtin-baseline)
    file(WRITE "${dest}/rebuild/vcpkg.json" "${rebuild}\n")
    list(APPEND baselines "${baseline}")
    set(baselines "${baselines}" PARENT_SCOPE)

    # A binary cache hit may have skipped the source download. Let each port
    # verify its upstream archive, even when both plugins use the same baseline.
    execute_process(COMMAND "$ENV{VCPKG_ROOT}/vcpkg" install --only-downloads --binarysource=clear
        "--x-manifest-root=${manifest}" "--x-install-root=${CMAKE_CURRENT_BINARY_DIR}/build/source-deps/${plugin}"
        COMMAND_ERROR_IS_FATAL ANY)
    foreach(archive IN LISTS ARGN)
        file(COPY_FILE "${downloads}/${archive}" "${dest}/downloads/${archive}" ONLY_IF_DIFFERENT)
    endforeach()
endfunction()

set(baselines)
collect_extension_sources(ff_toolkit toolkit
    ffmpeg-ffmpeg-n9.1.tar.gz
    lame-3.100.tar.gz
    cisco-openh264-v2.7.0.tar.gz
    xiph-opus-v1.6.1.tar.gz
    aom-b141d9c45db236335351c8a4b2a14b3ade27c937.tar.gz
    videolan-x264-b35605ace3ddf7c1a5d67a2eb553f034aef41d55.tar.gz
    Multicorewareinc-x265-4.3.tar.gz)
collect_extension_sources(zxing_qrcode zxing_qrcode zxing-cpp-zxing-cpp-v3.2.2.tar.gz)

# Share the complete port recipes, patches and build helpers across manifests.
file(MAKE_DIRECTORY "${stage}/vcpkg")
list(REMOVE_DUPLICATES baselines)
foreach(baseline IN LISTS baselines)
    execute_process(COMMAND git -C "$ENV{VCPKG_ROOT}" archive --prefix=vcpkg/
        -o "${stage}/vcpkg/vcpkg-${baseline}.tar.gz" "${baseline}" COMMAND_ERROR_IS_FATAL ANY)
endforeach()
