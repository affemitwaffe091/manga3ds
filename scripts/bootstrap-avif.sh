#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
: "${DEVKITPRO:=/opt/devkitpro}"
root="$PWD"
prefix="$root/deps/3ds/avif"
mkdir -p deps/src build "$prefix"
fetch(){
 dir="$1"; url="$2"; tag="$3"; rev="$4"
 if [ ! -d "$dir/.git" ]; then git clone --depth 1 --branch "$tag" "$url" "$dir"; fi
 test "$(git -C "$dir" rev-parse HEAD)" = "$rev"
}
fetch deps/src/dav1d-1.5.1 https://github.com/videolan/dav1d.git 1.5.1 42b2b24fb8819f1ed3643aa9cf2a62f03868e3aa
fetch deps/src/libavif-1.3.0 https://github.com/AOMediaCodec/libavif.git v1.3.0 1aadfad932c98c069a1204261b1856f81f3bc199
# devkitARM newlib defines uint32_t as unsigned long, not unsigned int.
sed -i 's/unsigned int itemID;/uint32_t itemID;/' deps/src/libavif-1.3.0/src/read.c
cat > build/dav1d-3ds.cross <<EOF
[binaries]
c = '$DEVKITPRO/devkitARM/bin/arm-none-eabi-gcc'
ar = '$DEVKITPRO/devkitARM/bin/arm-none-eabi-ar'
strip = '$DEVKITPRO/devkitARM/bin/arm-none-eabi-strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'nintendo3ds'
cpu_family = 'arm'
cpu = 'armv6k'
endian = 'little'
[properties]
needs_exe_wrapper = true
[built-in options]
c_args = ['-march=armv6k','-mtune=mpcore','-mfloat-abi=hard','-mtp=soft','-D__3DS__','-I$DEVKITPRO/libctru/include']
c_link_args = ['-march=armv6k','-mfloat-abi=hard','-specs=3dsx.specs','-L$DEVKITPRO/libctru/lib','-lctru']
EOF
if [ ! -f build/dav1d-3ds/build.ninja ]; then
 meson setup build/dav1d-3ds deps/src/dav1d-1.5.1 --cross-file build/dav1d-3ds.cross --default-library static -Dbuildtype=release -Denable_asm=false -Denable_tools=false -Denable_tests=false -Dbitdepths=8,16 --prefix="$prefix"
fi
ninja -C build/dav1d-3ds -j4
ninja -C build/dav1d-3ds install
PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" cmake -S deps/src/libavif-1.3.0 -B build/libavif-3ds -G Ninja -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_SYSTEM_PROCESSOR=armv6k -DCMAKE_C_COMPILER="$DEVKITPRO/devkitARM/bin/arm-none-eabi-gcc" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_C_FLAGS='-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -D__3DS__' -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" -DBUILD_SHARED_LIBS=OFF -DAVIF_CODEC_DAV1D=SYSTEM -DAVIF_LIBYUV=OFF -DAVIF_CODEC_AOM=OFF -DAVIF_BUILD_APPS=OFF -DAVIF_BUILD_TESTS=OFF -DCMAKE_PREFIX_PATH="$prefix"
cmake --build build/libavif-3ds -j4
cmake --install build/libavif-3ds
touch "$prefix/.complete"
