#!/bin/sh
# Build the app-local TLS 1.3 stack. Ported from AnimeTail3DS commit 2e86954.
set -eu
cd "$(dirname "$0")/.."
project=$PWD
: "${DEVKITPRO:=/opt/devkitpro}"
: "${DEVKITARM:=$DEVKITPRO/devkitARM}"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
out=$project/deps/3ds/tls
downloads=$project/deps/downloads
src=$project/deps/src/tls3ds-build
jobs=${JOBS:-4}
mkdir -p "$downloads" "$src" "$out/lib" "$out/include"
patch_sum=$(sha256sum scripts/bootstrap-tls.sh scripts/tls/mbedtls-3.6.5-3ds.patch scripts/tls/curl-8.18.0-3ds.patch | sha256sum | cut -d' ' -f1)
compiler=$(arm-none-eabi-gcc -dumpfullversion)
stamp="$patch_sum $compiler"
if [ -f "$out/.complete" ] && [ "$(cat "$out/.complete")" = "$stamp" ] && [ -f "$out/include/curl/curl.h" ] && [ -f "$out/lib/libcurl.a" ] && [ -f "$out/lib/libmbedtls.a" ] && [ -f "$out/lib/libmbedx509.a" ] && [ -f "$out/lib/libmbedcrypto.a" ]; then exit 0; fi
fetch() {
    filename=$1; url=$2; sha=$3
    if ! printf '%s  %s\n' "$sha" "$downloads/$filename" | sha256sum --status -c -; then
        curl --fail --silent --show-error --location --proto '=https' --retry 2 --max-time 120 "$url" -o "$downloads/$filename.tmp"
        printf '%s  %s\n' "$sha" "$downloads/$filename.tmp" | sha256sum -c -
        mv "$downloads/$filename.tmp" "$downloads/$filename"
    fi
}
fetch mbedtls-3.6.5.tar.bz2 https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.5/mbedtls-3.6.5.tar.bz2 4a11f1777bb95bf4ad96721cac945a26e04bf19f57d905f241fe77ebeddf46d8
fetch curl-8.18.0.tar.xz https://curl.se/download/curl-8.18.0.tar.xz 40df79166e74aa20149365e11ee4c798a46ad57c34e4f68fd13100e2c9a91946
# Use a fresh private build directory each time the configuration changes.
work=$(mktemp -d "$src/build.XXXXXX")
rm -f "$out/.complete"
tar -xjf "$downloads/mbedtls-3.6.5.tar.bz2" -C "$work"
tar -xJf "$downloads/curl-8.18.0.tar.xz" -C "$work"
flags='-O2 -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -ffunction-sections -fdata-sections'
(
    cd "$work/mbedtls-3.6.5"
    patch -p1 < "$project/scripts/tls/mbedtls-3.6.5-3ds.patch"
    make -j "$jobs" lib CC=arm-none-eabi-gcc AR=arm-none-eabi-ar CFLAGS="$flags -D__3DS__ -I$DEVKITPRO/libctru/include"
    cp -R include/mbedtls include/psa "$out/include/"
    cp library/libmbed*.a "$out/lib/"
)
(
    cd "$work/curl-8.18.0"
    patch -p1 < "$project/scripts/tls/curl-8.18.0-3ds.patch"
    CC=arm-none-eabi-gcc AR=arm-none-eabi-ar RANLIB=arm-none-eabi-ranlib CFLAGS="$flags" \
      CPPFLAGS="-D__3DS__ -I$out/include -I$DEVKITPRO/portlibs/3ds/include -I$DEVKITPRO/libctru/include" \
      LDFLAGS="-specs=3dsx.specs -mfloat-abi=hard -mtp=soft -L$out/lib -L$DEVKITPRO/portlibs/3ds/lib -L$DEVKITPRO/libctru/lib" LIBS='-lctru -lm' \
      ./configure --host=arm-none-eabi --build="$(gcc -dumpmachine)" --prefix="$out" \
       --disable-shared --enable-static --disable-ipv6 --disable-unix-sockets --disable-threaded-resolver \
       --disable-pthreads --disable-socketpair --disable-manual --disable-docs --disable-ntlm-wb \
       --with-mbedtls="$out" --with-zlib="$DEVKITPRO/portlibs/3ds" \
       --without-brotli --without-zstd --without-libpsl --without-libidn2 --without-libssh2 --without-nghttp2 \
       --disable-ldap --disable-ldaps --disable-ftp --disable-dict --disable-gopher --disable-imap --disable-mqtt \
       --disable-pop3 --disable-smb --disable-smtp --disable-telnet --disable-tftp --disable-rtsp \
       --with-ca-bundle=sdmc:/config/ssl/cacert.pem
    make -C lib -j "$jobs"
    make -C lib install
    make -C include install
)
printf '%s\n' "$stamp" > "$out/.complete"
