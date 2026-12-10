from pathlib import Path
import json
import sys

web_only = sys.argv[1:] == ["--web"]
files = {
 "polyfills": Path("src/polyfills.js").read_bytes(),
 "dependencies": Path("build/deps.js").read_bytes(),
 "nativeurl": Path("src/native-url.js").read_bytes(),
 "hostjs": Path("src/host.js").read_bytes(),
}
if not web_only:
 metadata = Path("fixtures/meta.json").read_bytes()
 files.update(
  extension=Path("fixtures/extension.js").read_bytes(),
  metadata=("globalThis.fixtureMeta=" + json.dumps(json.loads(metadata)) + ";").encode(),
  flow=Path("fixtures/flow.js").read_bytes(),
  rawmeta=metadata,
 )
output = "build/web-embedded.h" if web_only else "build/embedded.h"
with open(output, "w") as f:
 for name, data in files.items():
  f.write("static const char " + name + "[] = {\n")
  for i in range(0, len(data), 32):
   f.write(",".join(str(x) for x in data[i:i+32]) + ",\n")
  f.write("0};\nstatic const size_t " + name + "_len = " + str(len(data)) + ";\n")
