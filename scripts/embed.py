from pathlib import Path
import json
files={'polyfills':Path('src/polyfills.js').read_bytes(),'dependencies':Path('build/deps.js').read_bytes(),'extension':Path('fixtures/extension.js').read_bytes(),'metadata':('globalThis.fixtureMeta='+json.dumps(json.loads(Path('fixtures/meta.json').read_text()))+';').encode(),'flow':Path('fixtures/flow.js').read_bytes()}
files['nativeurl']=Path('src/native-url.js').read_bytes()
files['hostjs']=Path('src/host.js').read_bytes()
files['rawmeta']=Path('fixtures/meta.json').read_bytes()
with open('build/embedded.h','w') as f:
 for name,data in files.items():
  f.write('static const char '+name+'[] = {\n')
  for i in range(0,len(data),32):f.write(','.join(str(x) for x in data[i:i+32])+',\n')
  f.write('0};\nstatic const size_t '+name+'_len = '+str(len(data))+';\n')
