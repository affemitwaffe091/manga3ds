#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
make build/web-embedded.h
: "${HOST_JANSSON_CFLAGS:=-Ibuild/host-jansson/usr/include}"
: "${HOST_JANSSON_LIBS:=build/host-jansson/usr/lib/aarch64-linux-gnu/libjansson.a}"
: "${HOST_IMAGE_CFLAGS:=-Ibuild/host-image/usr/include -Ibuild/host-image/usr/include/aarch64-linux-gnu}"
: "${HOST_IMAGE_LIBS:=build/host-image/usr/lib/aarch64-linux-gnu/libjpeg.a build/host-image/usr/lib/aarch64-linux-gnu/libpng.a build/host-image/usr/lib/aarch64-linux-gnu/libwebp.a}"
cc -std=gnu11 -O2 -UNDEBUG $HOST_JANSSON_CFLAGS tests/web-source-loader-test.c src/web_sources.c src/net.c $HOST_JANSSON_LIBS -lcurl -o build/web-source-loader-test
mkdir -p build/web-loader-fixture build/web-loader-invalid
cat > build/web-loader-fixture/sources.json <<'JSON'
[
{"abi":1,"id":"mangadex","name":"MD override","baseUrl":"https://api.mangadex.org","lang":"de","enabled":true},
{"abi":1,"id":"other","name":"Other","baseUrl":"https://example.org","enabled":true},
{"abi":1,"id":"../unsafe","name":"Invalid","baseUrl":"https://example.org","enabled":true},
{"abi":1,"id":"other","name":"Duplicate","baseUrl":"https://example.org","enabled":true},
{"abi":1,"id":"atsu","name":"Disabled","baseUrl":"https://atsu.moe","enabled":false},
{"abi":1,"id":"toonily","name":"Toonily","baseUrl":"https://toonily.com","enabled":true,"adult":false}
]
JSON
printf '// replacement\n' >build/web-loader-fixture/mangadex.js
printf 'invalid JSON\n' >build/web-loader-invalid/sources.json
build/web-source-loader-test
node tests/mangadot-pagination-test.js
node tests/public-source-resilience-test.js
if [ "${1:-}" = "--live" ] || [ "${1:-}" = "--fixture" ]; then
 for test in web-source-test web-source-matrix-test; do
  cc -std=gnu11 -O2 -D_GNU_SOURCE -DMANGA_WEB_ONLY -Ideps/quickjs -Ibuild $HOST_JANSSON_CFLAGS $HOST_IMAGE_CFLAGS "tests/$test.c" src/web_sources.c src/runtime.c src/urlhost.c src/net.c src/image.c deps/quickjs/quickjs.c deps/quickjs/libregexp.c deps/quickjs/libunicode.c deps/quickjs/dtoa.c $HOST_JANSSON_LIBS $HOST_IMAGE_LIBS -lcurl -lz -lm -pthread -o "build/$test"
 done
 if [ "$1" = "--fixture" ]; then
  mkdir -p build/web-source-fixture
  cat tests/web-source-fixture.js web-sources/mangadex.js > build/web-source-fixture/mangadex.js
  build/web-source-test --fixture
  for id in nhentai toonily; do
   cat tests/web-source-fixture.js "web-sources/$id.js" > "build/web-source-fixture/$id.js"
   build/web-source-matrix-test "$id" --fixture
  done
  # The second Toonily run still uses entirely synthetic, non-adult responses.
  cat >> build/web-source-fixture/toonily.js <<'JS'
const originalCreate = globalThis.__tsuyoushi.create;
globalThis.__tsuyoushi.create = (host, meta) => {
  toonilyExpectedMature = true;
  return originalCreate(host, {...meta, showMature:true});
};
JS
  build/web-source-matrix-test toonily --fixture
  echo "Toonily preference on/off and cross-origin isolation PASS"
 else
  shift
  [ "$#" -gt 0 ] || set -- mangadex atsu mangadot comix nhentai mgeko toonily mangafire
  for id do
   case "$id" in
    mangadex) build/web-source-test ;;
    *) build/web-source-matrix-test "$id" ;;
   esac
  done
 fi
fi
