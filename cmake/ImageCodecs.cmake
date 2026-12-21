include(FetchContent)
option(ALCOR_OFFLINE "Only use cached image codec archives" OFF)
option(ALCOR_USE_SYSTEM_AOM "Use an installed libaom for AVIF decoding" OFF)
set(ALCOR_DOWNLOAD_DIR "${PROJECT_BINARY_DIR}/downloads" CACHE PATH "Image codec source archives")

function(alcor_declare_codec name archive hash)
    set(urls ${ARGN})
    if(ALCOR_OFFLINE)
        set(urls "${ALCOR_DOWNLOAD_DIR}/${archive}")
    endif()
    FetchContent_Declare(${name}
        URL ${urls}
        URL_HASH "SHA256=${hash}"
        TLS_VERIFY ON
        DOWNLOAD_DIR "${ALCOR_DOWNLOAD_DIR}"
        DOWNLOAD_NAME "${archive}"
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    )
endfunction()

function(alcor_configure_aom)
    # Declare the archive before libavif requests its local libaom dependency.
    alcor_declare_codec(libaom libaom-3.14.1.tar.gz 44bf90dbd23e734d50e70a8c41c285193922938bd0d3bc2ee56764d181d55ef5
        https://aom-releases.storage.googleapis.com/libaom-3.14.1.tar.gz
        https://storage.googleapis.com/aom-releases/libaom-3.14.1.tar.gz)

    # Git for Windows also distributes a Perl suitable for libaom.
    find_program(PERL_EXECUTABLE perl HINTS "$ENV{ProgramFiles}/Git/usr/bin")
    find_package(Perl REQUIRED)
    find_program(ALCOR_ASSEMBLER NAMES nasm yasm)
    if(NOT ALCOR_ASSEMBLER AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64|x86|i.86)$")
        set(AOM_TARGET_CPU generic CACHE STRING "Build portable AV1 decoder when no assembler is installed")
    endif()
endfunction()

function(alcor_image_codecs)
    # Scope upstream build options to the codecs.
    set(CMAKE_AUTOMOC OFF)
    set(CMAKE_AUTOUIC OFF)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_TESTING OFF)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    foreach(tool ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO LIBWEBPMUX WEBPMUX EXTRAS)
        set(WEBP_BUILD_${tool} OFF)
    endforeach()
    alcor_declare_codec(libwebp libwebp-1.6.0.tar.gz e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564
        https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz
        https://deb.debian.org/debian/pool/main/libw/libwebp/libwebp_1.6.0.orig.tar.gz)
    alcor_declare_codec(libavif libavif-1.4.2.tar.gz 2b645287340ba5a631d268b551dc2d72bd73ac33335962dd36dcdb6d8366921d
        https://codeload.github.com/AOMediaCodec/libavif/tar.gz/refs/tags/v1.4.2
        https://deb.debian.org/debian/pool/main/liba/libavif/libavif_1.4.2.orig.tar.gz)

    if(ALCOR_USE_SYSTEM_AOM)
        set(AVIF_CODEC_AOM SYSTEM)
    else()
        alcor_configure_aom()
        set(AVIF_CODEC_AOM LOCAL)
    endif()
    set(AVIF_CODEC_AOM_ENCODE OFF)
    set(AVIF_LIBYUV OFF)
    FetchContent_MakeAvailable(libwebp libavif)
    set_property(DIRECTORY "${libwebp_SOURCE_DIR}" PROPERTY EXCLUDE_FROM_ALL TRUE)
    set_property(DIRECTORY "${libavif_SOURCE_DIR}" PROPERTY EXCLUDE_FROM_ALL TRUE)

    set(licenses "${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}/licenses")
    install(FILES "${libwebp_SOURCE_DIR}/COPYING" "${libwebp_SOURCE_DIR}/PATENTS" DESTINATION ${licenses}/libwebp COMPONENT Runtime)
    install(FILES "${libavif_SOURCE_DIR}/LICENSE" DESTINATION ${licenses}/libavif COMPONENT Runtime)
    if(NOT ALCOR_USE_SYSTEM_AOM)
        FetchContent_GetProperties(libaom)
        set_property(DIRECTORY "${libaom_SOURCE_DIR}" PROPERTY EXCLUDE_FROM_ALL TRUE)
        install(FILES "${libaom_SOURCE_DIR}/third_party/libyuv/LICENSE" DESTINATION ${licenses}/libyuv COMPONENT Runtime)
        install(FILES "${libaom_SOURCE_DIR}/LICENSE" "${libaom_SOURCE_DIR}/PATENTS" DESTINATION ${licenses}/libaom COMPONENT Runtime)
    endif()
endfunction()
alcor_image_codecs()
