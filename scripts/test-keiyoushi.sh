#!/bin/sh
# Host-only developer verification. No APK or upstream index is committed.
set -eu
cd "$(dirname "$0")/.."
: "${D8_JAR:?Set D8_JAR to an Android D8/R8 jar}"
CC=${CC:-cc}
dir=build/keiyoushi
mkdir -p "$dir/fixture"
if [ ! -f "$dir/index.pb" ]; then
 curl -fLsS https://raw.githubusercontent.com/keiyoushi/extensions/repo/index.pb -o "$dir/index.pb"
fi
if [ ! -f "$dir/peppercarrot.apk" ]; then
 curl -fLsS https://github.com/keiyoushi/extensions/releases/download/c838d42-0/tachiyomi-all.peppercarrot-v1.6.1.apk -o "$dir/peppercarrot.apk"
fi
printf '%s  %s\n' 6c56a1d8d0ce201f5faa261de59ce35dacba5503be31a9bbdf8decc8a46ce21c "$dir/peppercarrot.apk" | sha256sum -c -
if [ ! -f "$dir/xkcd.apk" ]; then
 curl -fLsS https://github.com/keiyoushi/extensions/releases/download/c838d42-0/tachiyomi-all.xkcd-v1.6.2.apk -o "$dir/xkcd.apk"
fi
printf '%s  %s\n' cfbc19c156d0f1200d6fa13be55c759798551471eb38a23ef78fdce2a14f0d77 "$dir/xkcd.apk" | sha256sum -c -
javac --release 8 -encoding UTF-8 -d "$dir/fixture" tests/Calc.java
java -cp "$D8_JAR" com.android.tools.r8.D8 --min-api 26 --output "$dir/fixture" "$dir/fixture"/Calc*.class
$CC -std=c11 -O2 ${HOST_MBEDTLS_CFLAGS:-} tests/dex-aot-test.c src/dex_aot.c src/kei_apk.c src/apk_v2.c ${HOST_MBEDTLS_LIBS:--lmbedcrypto} -lz -o "$dir/dex-aot-test"
"$dir/dex-aot-test" "$dir/peppercarrot.apk" "$dir/fixture/classes.dex" "$dir/xkcd.apk" > "$dir/test.js"
node "$dir/test.js"
# The caller may supply a private host Jansson installation.
$CC -std=gnu11 -O2 ${HOST_JANSSON_CFLAGS:-} tests/kei-index-test.c src/kei_index.c src/net.c ${HOST_JANSSON_LIBS:--ljansson} -lcurl -lz -o "$dir/kei-index-test"
"$dir/kei-index-test" "$dir/index.pb"
