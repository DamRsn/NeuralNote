#!/usr/bin/env bash
# Sets up the Linux toolchain for configure_and_build.py in an ubuntu:22.04 container, as root,
# through GITHUB_ENV and GITHUB_PATH.
#
# - JUCE's build dependencies, Python, Ninja and ccache from Ubuntu.
# - Clang, lld and the LLVM binary tools from apt.llvm.org. The CPU variants need llvm-objcopy,
#   llvm-nm, llvm-objdump and llvm-ar, and LTO objects are LLVM bitcode, which only lld and
#   llvm-ar read. The C++ library is GCC 12's libstdc++, the oldest with <expected>.
# - CMake in /opt/cmake: Ubuntu 22.04's is older than the 3.24 the build needs.
# - The Vulkan SDK in /opt/vulkansdk/<version>, unless it is already there (restored from the
#   cache). Ubuntu 22.04's Vulkan headers are older than ggml-vulkan's.
#
# Versions and digests come from LLVM_VERSION, CMAKE_VERSION, CMAKE_SHA256, VULKAN_SDK_VERSION
# and VULKAN_SDK_SHA256.
set -euo pipefail

: "${LLVM_VERSION:?}" "${CMAKE_VERSION:?}" "${CMAKE_SHA256:?}" "${VULKAN_SDK_VERSION:?}" "${VULKAN_SDK_SHA256:?}"
: "${GITHUB_ENV:?}" "${GITHUB_PATH:?}"

export DEBIAN_FRONTEND=noninteractive

download() {
    local url="$1" sha256="$2" destination="$3"
    echo "Downloading $url"
    # sdk.lunarg.com answers 403 to clients without a User-Agent of their own.
    curl -fsSL --retry 3 -A NeuralNote-CI -o "$destination" "$url"
    echo "$sha256  $destination" | sha256sum --check --strict
}

apt-get update
apt-get install -y --no-install-recommends \
    ca-certificates curl gnupg xz-utils git file python3 ninja-build ccache pkg-config \
    g++-12 libstdc++-12-dev \
    libasound2-dev libjack-jackd2-dev libcurl4-openssl-dev libfreetype-dev libfontconfig1-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev

install -d -m 0755 /etc/apt/keyrings
curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor -o /etc/apt/keyrings/llvm.gpg
echo "deb [signed-by=/etc/apt/keyrings/llvm.gpg] http://apt.llvm.org/jammy/ llvm-toolchain-jammy-$LLVM_VERSION main" \
    > /etc/apt/sources.list.d/llvm.list
apt-get update
apt-get install -y --no-install-recommends "clang-$LLVM_VERSION" "lld-$LLVM_VERSION" "llvm-$LLVM_VERSION"

download "https://github.com/Kitware/CMake/releases/download/v$CMAKE_VERSION/cmake-$CMAKE_VERSION-linux-x86_64.tar.gz" \
    "$CMAKE_SHA256" /tmp/cmake.tar.gz
mkdir -p /opt/cmake
tar -xzf /tmp/cmake.tar.gz -C /opt/cmake --strip-components=1

vulkan_root="/opt/vulkansdk/$VULKAN_SDK_VERSION"

if [[ -x "$vulkan_root/x86_64/bin/glslc" ]]; then
    echo "Vulkan SDK $VULKAN_SDK_VERSION already in $vulkan_root"
else
    download "https://sdk.lunarg.com/sdk/download/$VULKAN_SDK_VERSION/linux/vulkansdk-linux-x86_64-$VULKAN_SDK_VERSION.tar.xz" \
        "$VULKAN_SDK_SHA256" /tmp/vulkansdk.tar.xz
    mkdir -p /opt/vulkansdk
    # The headers, glslc and the loader FindVulkan looks for: 50 MB of the SDK's 1.9 GB.
    tar -xJf /tmp/vulkansdk.tar.xz -C /opt/vulkansdk "$VULKAN_SDK_VERSION/x86_64/bin/glslc" \
        "$VULKAN_SDK_VERSION/x86_64/include" "$VULKAN_SDK_VERSION/x86_64/lib/VulkanLoader" \
        "$VULKAN_SDK_VERSION/x86_64/share/cmake"
    test -x "$vulkan_root/x86_64/bin/glslc" || { echo "glslc not found in $vulkan_root after extracting"; exit 1; }
fi

llvm_bin="/usr/lib/llvm-$LLVM_VERSION/bin"

{
    echo "CC=$llvm_bin/clang"
    echo "CXX=$llvm_bin/clang++"
    echo "CMAKE_AR=$llvm_bin/llvm-ar"
    echo "CMAKE_RANLIB=$llvm_bin/llvm-ranlib"
    echo "LLVM_BIN=$llvm_bin"
    echo "VULKAN_SDK=$vulkan_root/x86_64"
    # As the SDK's setup-env.sh sets it: the loader is in lib/VulkanLoader.
    echo "CMAKE_PREFIX_PATH=$vulkan_root/x86_64:$vulkan_root/x86_64/lib/VulkanLoader"
} >> "$GITHUB_ENV"

{
    echo /opt/cmake/bin
    echo "$vulkan_root/x86_64/bin"
} >> "$GITHUB_PATH"

"$llvm_bin/clang++" --version
/opt/cmake/bin/cmake --version
