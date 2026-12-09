#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dir=build/keiyoushi/popular
"${CC:-cc}" -std=gnu11 -O2 ${HOST_MBEDTLS_CFLAGS:-} ${HOST_JANSSON_CFLAGS:-} \
 tests/kei-popular-probe.c src/dex_aot.c src/kei_apk.c src/apk_v2.c src/kei_index.c src/net.c \
 ${HOST_MBEDTLS_LIBS:--lmbedcrypto} ${HOST_JANSSON_LIBS:--ljansson} -lcurl -lz -o "$dir/probe"
python3 - <<'PY'
import json,pathlib,subprocess
d=pathlib.Path("build/keiyoushi/popular")
rows=json.loads((d/"matrix.json").read_text())
for row in rows:
 slug=row["slug"];p=d/(slug+".apk")
 row["metadata"]=[]
 if row["download"]=="ok":
  r=subprocess.run([str(d/"probe"),str(d/"index.pb"),row["package"],str(p)],capture_output=True,text=True,timeout=60)
  row["diagnostics"]=r.stderr.splitlines()
  if not r.returncode:
   f=d/(slug+".js");f.write_text(r.stdout)
   q=subprocess.run(["node",str(f)],capture_output=True,text=True,timeout=30)
   if q.returncode:row["diagnostics"].append(q.stderr[-400:])
   else:row["metadata"]=[json.loads(line) for line in q.stdout.splitlines()]
 complete=sum(all(k in x["values"] for k in ("getName","getLang","getBaseUrl","getSupportsLatest")) for x in row["metadata"])
 print(slug,"HTTP",row.get("homepage_status","?"),"metadata",complete,"/",len(row["metadata"]),flush=True)
(d/"results.json").write_text(json.dumps(rows,indent=2)+"\n")
PY
