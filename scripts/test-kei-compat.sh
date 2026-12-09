#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/keiyoushi
mkdir -p "$dir"
if [ ! -f "$dir/index.pb" ]; then
 curl -fLsS https://raw.githubusercontent.com/keiyoushi/extensions/repo/index.pb -o "$dir/index.pb"
fi
make build/embedded.h check-engine
"${CC:-cc}" -std=gnu11 -O2 -D_GNU_SOURCE -Ideps/quickjs -Ibuild \
 ${HOST_MBEDTLS_CFLAGS:-} ${HOST_JANSSON_CFLAGS:-} ${HOST_IMAGE_CFLAGS:-} \
 tests/kei-compat-test.c src/kei_prepare.c src/kei_catalog.c src/kei_reader.c src/kei_text_page.c src/kei_index.c src/kei_apk.c \
 src/apk_v2.c src/dex_aot.c src/runtime.c src/urlhost.c src/net.c src/image.c \
 deps/quickjs/quickjs.c deps/quickjs/libregexp.c deps/quickjs/libunicode.c deps/quickjs/dtoa.c \
 ${HOST_JANSSON_LIBS:--ljansson} ${HOST_MBEDTLS_LIBS:--lmbedcrypto} -lcurl ${HOST_IMAGE_LIBS:--ljpeg -lpng -lwebp} -lz -lm -pthread -o "$dir/kei-compat-test"
"$dir/kei-compat-test" "$dir/index.pb" "$@"
