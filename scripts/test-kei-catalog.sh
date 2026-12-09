#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/keiyoushi
mkdir -p "$dir"
if [ ! -f "$dir/index.pb" ]; then
 curl -fLsS https://raw.githubusercontent.com/keiyoushi/extensions/repo/index.pb -o "$dir/index.pb"
fi
if [ ! -f "$dir/darklegacy.apk" ]; then
 curl -fLsS https://github.com/keiyoushi/extensions/releases/download/c838d42-0/tachiyomi-en.darklegacycomics-v1.6.1.apk -o "$dir/darklegacy.apk"
fi
printf '%s  %s\n' dfa1bc0e33951cc623be6957d0056bef270079e4fbaddf4953c4f47a927cb58f "$dir/darklegacy.apk" | sha256sum -c -
make build/embedded.h check-engine
"${CC:-cc}" -std=gnu11 -O2 -D_GNU_SOURCE -Ideps/quickjs -Ibuild \
 ${HOST_MBEDTLS_CFLAGS:-} ${HOST_JANSSON_CFLAGS:-} ${HOST_IMAGE_CFLAGS:-} \
 tests/kei-catalog-test.c src/kei_prepare.c src/kei_catalog.c src/kei_reader.c src/kei_text_page.c src/kei_index.c src/kei_apk.c \
 src/apk_v2.c src/dex_aot.c src/runtime.c src/urlhost.c src/net.c \
 deps/quickjs/quickjs.c deps/quickjs/libregexp.c deps/quickjs/libunicode.c deps/quickjs/dtoa.c \
 ${HOST_JANSSON_LIBS:--ljansson} ${HOST_MBEDTLS_LIBS:--lmbedcrypto} -lcurl ${HOST_PNG_LIBS:--lpng} -lz -lm -pthread -o "$dir/kei-catalog-test"
if [ -f "$dir/peppercarrot.apk" ]; then
 "$dir/kei-catalog-test" "$dir/index.pb" "$dir/darklegacy.apk" "$dir/peppercarrot.apk"
else
 "$dir/kei-catalog-test" "$dir/index.pb" "$dir/darklegacy.apk"
fi
