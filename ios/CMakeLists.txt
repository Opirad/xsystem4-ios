cmake_minimum_required(VERSION 3.16)

if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.24.0")
  cmake_policy(SET CMP0135 NEW)
endif()

project(xsystem4-ios LANGUAGES C)

include(ExternalProject)

set(stagingDir ${CMAKE_CURRENT_BINARY_DIR}/stage)
set(xsystem4Dir ${CMAKE_CURRENT_LIST_DIR}/../xsystem4)

if(NOT DEFINED XSYS4_IOS_PLATFORM)
  set(XSYS4_IOS_PLATFORM "OS64")
endif()
if(NOT DEFINED IOS_DEPLOYMENT_TARGET)
  set(IOS_DEPLOYMENT_TARGET "14.0")
endif()

if(XSYS4_IOS_PLATFORM STREQUAL "SIMULATORARM64")
  set(IOS_SDK_NAME "iphonesimulator")
  set(IOS_MIN_FLAG "-mios-simulator-version-min=${IOS_DEPLOYMENT_TARGET}")
else()
  set(IOS_SDK_NAME "iphoneos")
  set(IOS_MIN_FLAG "-miphoneos-version-min=${IOS_DEPLOYMENT_TARGET}")
endif()

execute_process(
  COMMAND xcrun --sdk ${IOS_SDK_NAME} --show-sdk-path
  OUTPUT_VARIABLE IOS_SYSROOT
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
  COMMAND xcrun --sdk ${IOS_SDK_NAME} --find clang
  OUTPUT_VARIABLE IOS_CLANG
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
  COMMAND xcrun --sdk ${IOS_SDK_NAME} --find ar
  OUTPUT_VARIABLE IOS_AR
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
  COMMAND xcrun --sdk ${IOS_SDK_NAME} --find ranlib
  OUTPUT_VARIABLE IOS_RANLIB
  OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY
)

set(COMMON_CMAKE_ARGS
  -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
  -DCMAKE_TOOLCHAIN_FILE=${CMAKE_CURRENT_LIST_DIR}/ios.toolchain.cmake
  -DXSYS4_IOS_PLATFORM=${XSYS4_IOS_PLATFORM}
  -DIOS_DEPLOYMENT_TARGET=${IOS_DEPLOYMENT_TARGET}
  -DCMAKE_FIND_ROOT_PATH=${stagingDir}
  -DCMAKE_STAGING_PREFIX:PATH=${stagingDir}
  -DCMAKE_INSTALL_PREFIX:PATH=${stagingDir}
  -DBUILD_SHARED_LIBS=OFF
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5
  -DCMAKE_POLICY_DEFAULT_CMP0069=NEW
  -DCMAKE_POLICY_DEFAULT_CMP0057=NEW
)

ExternalProject_Add(
  libogg
  URL https://github.com/xiph/ogg/releases/download/v1.3.5/libogg-1.3.5.tar.xz
  URL_HASH SHA1=5a368421a636f7faa4c2f662857cb507dffd7c99
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
)

ExternalProject_Add(
  libvorbis
  URL https://github.com/xiph/vorbis/releases/download/v1.3.7/libvorbis-1.3.7.tar.xz
  URL_HASH SHA1=0a2dd71a999656b8091506839e8007a61a8fda1f
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
)
ExternalProject_Add_StepDependencies(libvorbis configure libogg)

ExternalProject_Add(
  libjpeg-turbo
  URL https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/3.1.0/libjpeg-turbo-3.1.0.tar.gz
  URL_HASH SHA1=ba3c0152f14a504018de19c9f62250d8f3351525
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DCMAKE_SYSTEM_PROCESSOR=aarch64
             -DENABLE_SHARED=OFF
             -DENABLE_STATIC=ON
             -DWITH_SIMD=ON
             -DWITH_JAVA=OFF
             -DWITH_TURBOJPEG=ON
)

ExternalProject_Add(
  libwebp
  URL https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.3.2.tar.gz
  URL_HASH SHA1=f941661a869df7347d7ca9208acb4e6d41f614de
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DWEBP_BUILD_ANIM_UTILS=OFF
             -DWEBP_BUILD_CWEBP=OFF
             -DWEBP_BUILD_DWEBP=OFF
             -DWEBP_BUILD_GIF2WEBP=OFF
             -DWEBP_BUILD_IMG2WEBP=OFF
             -DWEBP_BUILD_VWEBP=OFF
             -DWEBP_BUILD_WEBPINFO=OFF
             -DWEBP_BUILD_WEBPMUX=OFF
             -DWEBP_BUILD_EXTRAS=OFF
             -DWEBP_BUILD_WEBP_JS=OFF
)

ExternalProject_Add(
  libpng
  URL https://download.sourceforge.net/libpng/libpng-1.6.47.tar.xz
  URL_HASH SHA256=b213cb381fbb1175327bd708a77aab708a05adde7b471bc267bd15ac99893631
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DPNG_SHARED=OFF
             -DPNG_FRAMEWORK=OFF
             -DPNG_STATIC=ON
             -DPNG_TESTS=OFF
             -DPNG_ARM_NEON=on
)

set(LIBFFI_CC "${IOS_CLANG} -arch arm64 -isysroot ${IOS_SYSROOT} ${IOS_MIN_FLAG}")

ExternalProject_Add(
  libffi
  URL https://github.com/libffi/libffi/releases/download/v3.4.6/libffi-3.4.6.tar.gz
  URL_HASH SHA1=19251dfee520dff42acefe36bfe76d7168071e01
  CONFIGURE_COMMAND <SOURCE_DIR>/configure
    --host=aarch64-apple-darwin
    --prefix=${stagingDir}
    --disable-shared
    --enable-static
    --disable-dependency-tracking
    --disable-builddir
    --disable-multi-os-directory
    --disable-structs
    --disable-raw-api
    --disable-docs
    --disable-exec-static-tramp
    --disable-closures
    "CC=${LIBFFI_CC}"
    "CXX=${LIBFFI_CC}"
    "AS=${LIBFFI_CC}"
    "CCAS=${LIBFFI_CC}"
    "AR=${IOS_AR}"
    "RANLIB=${IOS_RANLIB}"
    "CFLAGS=-arch arm64 -isysroot ${IOS_SYSROOT} ${IOS_MIN_FLAG} -O2"
    "CCASFLAGS=-arch arm64 -isysroot ${IOS_SYSROOT} ${IOS_MIN_FLAG}"
    "LDFLAGS=-arch arm64 -isysroot ${IOS_SYSROOT} ${IOS_MIN_FLAG}"
  BUILD_COMMAND sh -c "sed -i '' 's/#define HAVE_AS_CFI_PSEUDO_OP 1/#undef HAVE_AS_CFI_PSEUDO_OP/' fficonfig.h && make -j4"
  INSTALL_COMMAND make install
)

ExternalProject_Add(
  libsndfile
  GIT_REPOSITORY https://github.com/kichikuou/libsndfile.git
  GIT_TAG be82f4be73c77f1e759bda9dfe1625204441465a
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DBUILD_SHARED_LIBS=OFF
             -DBUILD_PROGRAMS=OFF
             -DBUILD_EXAMPLES=OFF
             -DBUILD_TESTING=OFF
             -DENABLE_CPACK=OFF
)
ExternalProject_Add_StepDependencies(libsndfile configure libvorbis)

ExternalProject_Add(
  libdeflate
  URL https://github.com/ebiggers/libdeflate/releases/download/v1.25/libdeflate-1.25.tar.gz
  URL_HASH SHA1=7e70557d094b54c3ee16f6c012976dc8d685b22a
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DLIBDEFLATE_BUILD_SHARED_LIB=OFF
             -DLIBDEFLATE_BUILD_STATIC_LIB=ON
             -DLIBDEFLATE_GZIP_SUPPORT=OFF
             -DLIBDEFLATE_BUILD_GZIP=OFF
)

ExternalProject_Add(
  freetype
  GIT_REPOSITORY https://github.com/freetype/freetype.git
  GIT_TAG VER-2-13-3
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DFT_DISABLE_HARFBUZZ=ON
             -DFT_DISABLE_BROTLI=ON
             -DFT_DISABLE_BZIP2=ON
             -DFT_DISABLE_PNG=ON
             -DFT_DISABLE_ZLIB=OFF
)

ExternalProject_Add(
  sdl2
  URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz
  URL_HASH SHA1=9403df0573d47f62f2de074b582b87576bb4abbc
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DSDL_SHARED=OFF
             -DSDL_STATIC=ON
             -DSDL_TEST=OFF
             -DSDL_HIDAPI=OFF
             -DSDL_OPENGLES=ON
)

set(XSYS4_EXTRA_ARGS "")
if(DEFINED BISON_EXECUTABLE)
  list(APPEND XSYS4_EXTRA_ARGS -DBISON_EXECUTABLE=${BISON_EXECUTABLE})
endif()

ExternalProject_Add(
  xsystem4
  SOURCE_DIR ${xsystem4Dir}
  CMAKE_ARGS ${COMMON_CMAKE_ARGS}
             -DCMAKE_MODULE_PATH=${CMAKE_CURRENT_LIST_DIR}/cmake
             ${XSYS4_EXTRA_ARGS}
  BUILD_ALWAYS YES
)
ExternalProject_Add_StepDependencies(xsystem4 configure
  libjpeg-turbo libwebp libpng libffi libsndfile libdeflate freetype sdl2)
