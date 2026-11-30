#!/usr/bin/env bash
#
# 使用 test/htools 的 htools 目标交叉编译工具，并输出到 APK assets。
#
# 通过环境变量把 Android NDK 工具链传给 htools 的嵌套 CMake 构建：
#   CMAKE_TOOLCHAIN_FILE / PKG_CONFIG_PATH / LDFLAGS / CC / CXX 等
#
# 用法：
#   build_htools_android.sh [abi1 abi2 ...]
# 不传参数时编译全部常见ABI。
#
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/../../../.." && pwd)"
REPO_ROOT="$(cd "${PROJECT_DIR}/../../.." && pwd)"
HTOOLS_DIR="${REPO_ROOT}/htools"
HTOOLS_TOOLCHAIN="${SCRIPT_DIR}/htools_build/android_toolchain.cmake"
ASSETS_DIR="${PROJECT_DIR}/app/src/main/assets/tools"
BUILD_ROOT="${PROJECT_DIR}/build/htools-android"

# ------------------------- Android NDK 环境变量 -------------------------
SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
if [ -z "${SDK_ROOT}" ] && [ -f "${PROJECT_DIR}/local.properties" ]; then
    SDK_ROOT="$(sed -n 's/^sdk\.dir=//p' "${PROJECT_DIR}/local.properties" | head -n 1)"
fi
if [ -z "${SDK_ROOT}" ]; then
    SDK_ROOT="${HOME}/Android/Sdk"
fi

# NDK路径必须与主应用一致：
# - Gradle任务会通过ANDROID_NDK_HOME传入主应用实际使用的NDK；
# - 命令行单独使用时也可自行设置ANDROID_NDK_HOME/ANDROID_NDK_ROOT/ANDROID_NDK。
NDK_ROOT="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-${ANDROID_NDK:-}}}"
if [ -z "${NDK_ROOT}" ]; then
    echo "ANDROID_NDK_HOME is not set. Use Gradle build or set it to the same NDK as the main app." >&2
    exit 1
fi
if [ ! -d "${NDK_ROOT}" ]; then
    echo "NDK not found: ${NDK_ROOT}" >&2
    exit 1
fi

TOOLCHAIN="${NDK_ROOT}/toolchains/llvm/prebuilt/linux-x86_64"
if [ ! -d "${TOOLCHAIN}" ]; then
    echo "NDK toolchain not found: ${TOOLCHAIN}" >&2
    exit 1
fi

export ANDROID_NDK_HOME="${NDK_ROOT}"
export ANDROID_NDK_ROOT="${NDK_ROOT}"
export TOOLCHAIN
export PATH="${TOOLCHAIN}/bin:${PATH}"
export AR="llvm-ar"
export AS="llvm-as"
export NM="llvm-nm"
export RANLIB="llvm-ranlib"
export STRIP="llvm-strip"
export OBJCOPY="llvm-objcopy"

# 强制嵌套CMake使用NDK工具链（通过包装工具链传递ABI/API）
export CMAKE_TOOLCHAIN_FILE="${HTOOLS_TOOLCHAIN}"
export CMAKE_GENERATOR="Ninja"

# htools的嵌套CMake通过环境变量继承以下设置：
# - Android bionic没有__socklen_t_defined，显式设置以修正hsntp等工具
# - 具体静态链接参数在ABI循环中设置
export CFLAGS="${CFLAGS:-} -D__socklen_t_defined=1"
export CXXFLAGS="${CXXFLAGS:-} -D__socklen_t_defined=1"

# 避免在宿主机上找到wxWidgets/OpenCV等桌面库
PKG_EMPTY_DIR="${PROJECT_DIR}/build/htools-pkgconfig"
rm -rf "${PKG_EMPTY_DIR}"
mkdir -p "${PKG_EMPTY_DIR}"
export PKG_CONFIG_PATH="${PKG_EMPTY_DIR}"
export PKG_CONFIG_LIBDIR="${PKG_EMPTY_DIR}"

CMAKE_BIN="${ANDROID_CMAKE:-${CMAKE:-}}"
if [ -z "${CMAKE_BIN}" ]; then
    CMAKE_BIN="$(ls -d "${SDK_ROOT}"/cmake/*/bin/cmake 2>/dev/null | sort -V | tail -n 1)"
fi
if [ -z "${CMAKE_BIN}" ] || [ ! -x "${CMAKE_BIN}" ]; then
    CMAKE_BIN="$(command -v cmake || true)"
fi
if [ -z "${CMAKE_BIN}" ]; then
    echo "cmake not found. Set ANDROID_SDK_ROOT or CMAKE." >&2
    exit 1
fi
export PATH="$(dirname "${CMAKE_BIN}"):${PATH}"

# ------------------------------- ABI列表 -------------------------------
if [ "$#" -gt 0 ]; then
    ABIS="$*"
else
    ABIS="armeabi-v7a arm64-v8a x86 x86_64"
fi

API_LEVEL="${ANDROID_PLATFORM_LEVEL:-26}"
rm -rf "${ASSETS_DIR}"
mkdir -p "${ASSETS_DIR}"

echo "NDK:      ${NDK_ROOT}"
echo "CMake:    ${CMAKE_BIN}"
echo "Toolchain:${CMAKE_TOOLCHAIN_FILE}"
echo "ABIs:     ${ABIS}"
echo "Assets:   ${ASSETS_DIR}"

for ABI in ${ABIS}; do
    case "${ABI}" in
        armeabi-v7a) TRIPLE="armv7a-linux-androideabi${API_LEVEL}" ;;
        arm64-v8a)   TRIPLE="aarch64-linux-android${API_LEVEL}" ;;
        x86)         TRIPLE="i686-linux-android${API_LEVEL}" ;;
        x86_64)      TRIPLE="x86_64-linux-android${API_LEVEL}" ;;
        *)
            echo "Unsupported ABI: ${ABI}" >&2
            exit 1
            ;;
    esac
    export CC="${TOOLCHAIN}/bin/${TRIPLE}-clang"
    export CXX="${TOOLCHAIN}/bin/${TRIPLE}-clang++"
    export HTOOLS_ANDROID_ABI="${ABI}"
    export HTOOLS_ANDROID_PLATFORM="android-${API_LEVEL}"

    BUILD_DIR="${BUILD_ROOT}/${ABI}"
    STAGE_DIR="${PROJECT_DIR}/build/htools-stage/${ABI}"

    case "${ABI}" in
        arm64-v8a|armeabi-v7a)
            # NDK bionic在arm64下的libc++.a/libunwind.a无法稳定完成全静态链接，
            # 这两个ABI使用动态链接；x86/x86_64仍然使用静态链接。
            HTOOLS_LINK_FLAG=""
            export HTOOLS_ANDROID_LINK_FLAGS=""
            export HTOOLS_ANDROID_SKIP_3RDPARTY=1
            echo "== ${ABI}: static bionic C++ unsupported, using dynamic linking" >&2
            ;;
        *)
            HTOOLS_LINK_FLAG="-static"
            export HTOOLS_ANDROID_LINK_FLAGS="-static"
            unset HTOOLS_ANDROID_SKIP_3RDPARTY 2>/dev/null || true
            ;;
    esac
    export LDFLAGS="${HTOOLS_LINK_FLAG}"

    build_once() {
        rm -rf "${STAGE_DIR}" "${BUILD_DIR}"
        mkdir -p "${STAGE_DIR}/bin"
        "${CMAKE_BIN}" \
            -S "${SCRIPT_DIR}/htools_build" \
            -B "${BUILD_DIR}" \
            -G Ninja \
            -DCMAKE_TOOLCHAIN_FILE="${CMAKE_TOOLCHAIN_FILE}" \
            -DANDROID_ABI="${ABI}" \
            -DANDROID_PLATFORM="android-${API_LEVEL}" \
            -DCMAKE_BUILD_TYPE=Release \
            -DHTOOLS_DIR="${HTOOLS_DIR}" \
            -DHTOOLS_INSTALL_DIR="${STAGE_DIR}"
        "${CMAKE_BIN}" --build "${BUILD_DIR}" --target htools --parallel "$(nproc)"
    }

    echo "== Building htools for ${ABI}"
    if ! build_once; then
        if [ -n "${HTOOLS_LINK_FLAG}" ]; then
            echo "== ${ABI}: static link failed, retrying dynamic" >&2
            HTOOLS_LINK_FLAG=""
            export HTOOLS_ANDROID_LINK_FLAGS=""
            export LDFLAGS=""
            if ! build_once; then
                echo "Failed to build htools for ${ABI}" >&2
                exit 1
            fi
        else
            echo "Failed to build htools for ${ABI}" >&2
            exit 1
        fi
    fi

    mkdir -p "${ASSETS_DIR}/${ABI}"
    FOUND=0
    for TOOL in "${STAGE_DIR}/bin"/*; do
        if [ -f "${TOOL}" ]; then
            NAME="$(basename "${TOOL}")"
            "${TOOLCHAIN}/bin/llvm-strip" --strip-all "${TOOL}" 2>/dev/null || true
            cp "${TOOL}" "${ASSETS_DIR}/${ABI}/${NAME}"
            chmod 755 "${ASSETS_DIR}/${ABI}/${NAME}"
            FOUND=$((FOUND + 1))
        fi
    done
    if [ "${FOUND}" -eq 0 ]; then
        echo "No tool binaries were installed for ${ABI}" >&2
        exit 1
    fi
    echo "== ${ABI}: ${FOUND} tool(s)"
done

echo "htools assets generated successfully."
