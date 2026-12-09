/* A bounded per-execution Java subset. These helpers are shared by all
 * generated methods; state never crosses extension contexts. */
#define DEX_RUNTIME_HELPERS \
 "const statics=Object.create(null),initState=Object.create(null),parents=Object.create(null),initializers=Object.create(null);" \
 "function init(t){if(initState[t]===2||initState[t]===1)return;if(initState[t]===3)throw Error('DEX failed class initialization');" \
 "if(--fuel<0)throw Error('DEX initialization budget');initState[t]=1;try{if(parents[t]!==undefined)init(parents[t]);" \
 "if(initializers[t]!==undefined)m[initializers[t]]();initState[t]=2;}catch(e){initState[t]=3;throw e;}}" \
 "const javaExceptions=new WeakMap(),classTokens=new Map();" \
 "function classToken(t){if(!classTokens.has(t))classTokens.set(t,Object.freeze({type:t}));return classTokens.get(t);}" \
 "const javaKinds={Throwable:1,Exception:2,RuntimeException:3,ArithmeticException:4,IllegalStateException:5,IllegalArgumentException:6,NullPointerException:7,IndexOutOfBoundsException:8,ArrayIndexOutOfBoundsException:9,NumberFormatException:10,IOException:11,Error:12,LinkageError:13,NoSuchFieldError:14,DateTimeException:15,DateTimeParseException:16,ClassCastException:17,UnsupportedOperationException:18,URISyntaxException:19};" \
 "const javaParents=[0,0,1,2,3,3,3,3,3,8,6,2,1,12,13,3,15,3,3,2];" \
 "function javaError(n,msg){const k=javaKinds[n];if(!k)throw Error('Unsupported Java exception');const e=Error(msg||n);javaExceptions.set(e,k);return e;}" \
 "function javaMatches(e,t){let k=javaExceptions.get(e);if(!k)return false;if(!t)return true;while(k){if(k===t)return true;k=javaParents[k];}return false;}" \
 "function javaThrown(e){if(e===0||e===null)return javaError('NullPointerException');if(javaExceptions.has(e))return e;throw Error('Unsupported Java throw');}" \
 "const callbacks=new Map();" \
 "function registerCallback(k,t,id){let a=callbacks.get(k);if(!a){a=new Map();callbacks.set(k,a);}if(a.has(t))throw Error('Duplicate callback');a.set(t,id);}" \
 "function hasCallback(k,v){return callbacks.get(k)?.has(v?.types?.[0])===true;}" \
 "function callback(k,v,...args){const id=callbacks.get(k)?.get(v?.types?.[0]);if(id===undefined||!m[id])throw Error('Unsupported callback '+k);return m[id](v,...args);}" \
 "function jsoupSelector(s){if(typeof s!=='string'||s.length>8192)throw Error('DOM selector limit');let o='',q=0,br=0;for(let i=0;i<s.length;i++){let c=s[i];if(c==='\\\\'){o+=c;if(i+1<s.length)o+=s[++i];continue}if(q){o+=c;if(c===q)q=0;continue}if(c.charCodeAt(0)===34||c.charCodeAt(0)===39){q=c;o+=c;continue}if(c==='[')br++;if(c===']')br--;if(!br&&c===':'){const m=/^:eq\\((\\d+)\\)/.exec(s.slice(i));if(m){const n=Number(m[1]);if(n>16384)throw Error('DOM positional limit');o+=':nth-child('+(n+1)+')';i+=m[0].length-1;continue}}o+=c}return o;}" \
 "function jsoupAttr(e,k){const abs=k.startsWith('abs:'),a=e.q(e.n).attr(abs?k.slice(4):k);if(a===undefined)return '';if(!abs)return a;if(!a)return '';try{return new URL(a,e.base).href}catch{return ''}}" \
 "const arrays=new WeakMap(),enums=new WeakMap(),hostTypes=new WeakMap(),constants=new Map();let arraySlots=0;" \
 "function hostTag(t,o){if(o===null||typeof o!=='object')throw Error('DEX host object');hostTypes.set(o,t);return o;}" \
 "function hostIs(o,t){return hostTypes.get(o)===t;}" \
 "function hostData(o,t){if(!hostIs(o,t))throw Error('DEX host receiver '+t);return o;}" \
 "function hostConstant(k,t,o){if(!constants.has(k))constants.set(k,hostTag(t,o));return constants.get(k);}" \
 "function ref(v){return v===0||typeof v==='string'||(v!==null&&typeof v==='object');}" \
 "function arrMeta(a){const v=arrays.get(a);if(!v)throw Error('DEX array receiver');return v;}" \
 "function arrValues(a){return arrMeta(a).items;}" \
 "function makeArray(k,t,n){if(!Number.isInteger(n)||n<0||n>16384||arraySlots+n>32768)throw Error('DEX array limit');" \
 "arraySlots+=n;const a={};arrays.set(a,{kind:k,type:t,items:Array(n).fill(0)});return a;}" \
 "function arrIndex(a,i,r){const v=arrMeta(a);if(!Number.isInteger(i)||i<0||i>=v.items.length||(v.kind!==0)!==!!r)throw Error('DEX array access');return v;}" \
 "function arrGet(a,i,r){return arrIndex(a,i,r).items[i];}" \
 "function arrSet(a,i,x,r){const v=arrIndex(a,i,r);if(r){if(!ref(x)||(x!==0&&((v.kind===1&&typeof x!=='string')||(v.kind===3&&!isa(x,v.type))||(v.kind===4&&!enums.has(x))||(v.kind===5&&!hostIs(x,'pair'))||(v.kind===6&&!hostIs(x,'updateStrategy'))||(v.kind===7&&!hostIs(x,'stackTrace'))||(v.kind===8&&!hostIs(x,'lazy')))))throw Error('DEX array store');}" \
 "else{if(!Number.isInteger(x))throw Error('DEX int array value');x|=0;}v.items[i]=x;}" \
 "function decodeSerialized(s,x){if(--fuel<0)throw Error('Serialization budget');if(hostIs(s,'listSerializer')){if(!Array.isArray(x)||x.length>16384)throw Error('Expected JSON array');return hostTag('list',{items:x.map(v=>decodeSerialized(s.element,v)),mutable:true})}if(!hasCallback('deserialize',s))throw Error('Unsupported serializer');return callback('deserialize',s,hostTag('decoder',{value:x}));}" \
 "function decoderField(v,d,i){const c=hostData(v,'composite'),desc=hostData(d,'serialDescriptor');if(c.desc!==desc||!Number.isInteger(i)||i<0||i>=desc.names.length||!Object.hasOwn(c.value,desc.names[i]))throw Error('Missing JSON element');return c.value[desc.names[i]];}" \
 "function decodeJsonTree(s,x){if(typeof x!=='string'||x.length>2097152)throw Error('JSON input limit');const v=JSON.parse(x);let count=0;function check(o,depth){if(++count>65536||depth>48)throw Error('JSON tree limit');if(o&&typeof o==='object')for(const k of Object.keys(o))check(o[k],depth+1)}check(v,0);return decodeSerialized(s,v);}" \
 "function enumOrdinal(v){const e=enums.get(v);if(!e)throw Error('DEX enum receiver');return e.ordinal;}"
