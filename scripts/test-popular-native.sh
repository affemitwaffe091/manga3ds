#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/keiyoushi/popular
make build/embedded.h check-engine
"${CC:-cc}" -std=gnu11 -O2 -D_GNU_SOURCE -Ideps/quickjs -Ibuild \
 ${HOST_MBEDTLS_CFLAGS:-} ${HOST_JANSSON_CFLAGS:-} ${HOST_IMAGE_CFLAGS:-} \
 tests/kei-popular-native-test.c src/kei_prepare.c src/kei_catalog.c src/kei_reader.c src/kei_text_page.c src/kei_index.c src/kei_apk.c \
 src/apk_v2.c src/dex_aot.c src/runtime.c src/urlhost.c src/net.c \
 deps/quickjs/quickjs.c deps/quickjs/libregexp.c deps/quickjs/libunicode.c deps/quickjs/dtoa.c \
 ${HOST_JANSSON_LIBS:--ljansson} ${HOST_MBEDTLS_LIBS:--lmbedcrypto} -lcurl ${HOST_PNG_LIBS:--lpng} -lz -lm -pthread -o "$dir/native-probe"
python3 - <<'PY'
import json,pathlib,subprocess
d=pathlib.Path("build/keiyoushi/popular")
rows=json.loads((d/"matrix.json").read_text())
ok=0
for row in rows:
 r=subprocess.run([str(d/"native-probe"),str(d/"index.pb"),row["package"],str(d/(row["slug"]+".apk"))],capture_output=True,text=True,timeout=120)
 print((r.stdout+r.stderr).strip(),flush=True)
 ok+=r.returncode==0
print(f"Production metadata: {ok}/{len(rows)} APKs")
if ok!=len(rows):raise SystemExit(1)
PY
