#ifndef MANGA_DEX_HTTP_H
#define MANGA_DEX_HTTP_H
#include "dex_aot.h"
/* Exact library ABI, deliberately limited to public HTTPS GET operations.
 * All network I/O uses the existing native worker and security budgets.
 * No generated code can create arbitrary host-native functions. */
#define HTTP_URL "Lokhttp3/HttpUrl;"
#define HTTP_URL_COMP "Lokhttp3/HttpUrl$Companion;"
#define HTTP_HEADERS "Lokhttp3/Headers;"
#define HTTP_HEADERS_BUILDER "Lokhttp3/Headers$Builder;"
#define HTTP_REQUEST "Lokhttp3/Request;"
#define HTTP_REQUEST_BUILDER "Lokhttp3/Request$Builder;"
#define HTTP_RESPONSE "Lokhttp3/Response;"
#define HTTP_BODY "Lokhttp3/ResponseBody;"
#define HTTP_CLIENT "Lokhttp3/OkHttpClient;"
#define HTTP_CACHE "Lokhttp3/CacheControl;"
#define HTTP_CACHE_BUILDER "Lokhttp3/CacheControl$Builder;"
#define DOM_DOC "Lorg/jsoup/nodes/Document;"
#define DOM_EL "Lorg/jsoup/nodes/Element;"
#define DOM_ELS "Lorg/jsoup/select/Elements;"
#define HTTP_BINDINGS \
 {DEX_HOST_SGET,HTTP_URL,"Companion",HTTP_URL_COMP,"()=>hostConstant('HttpUrl.Companion','httpUrlCompanion',{})"}, \
 {DEX_HOST_VIRTUAL,HTTP_URL_COMP,"get","(Ljava/lang/String;)" HTTP_URL,"(v,s)=>{hostData(v,'httpUrlCompanion');const u=new URL(s);if(u.protocol!=='https:'||u.port)throw Error('Unsupported HTTP URL');return hostTag('httpUrl',{url:u.href})}"}, \
 {DEX_HOST_VIRTUAL,HTTP_URL,"toString","()Ljava/lang/String;","v=>hostData(v,'httpUrl').url"}, \
 {DEX_HOST_CAST,HTTP_URL,NULL,NULL,"v=>hostIs(v,'httpUrl')"}, \
 {DEX_HOST_NEW,HTTP_HEADERS_BUILDER,NULL,NULL,"()=>hostTag('headersBuilder',{headers:Object.create(null)})"}, \
 {DEX_HOST_DIRECT,HTTP_HEADERS_BUILDER,"<init>","()V","v=>{hostData(v,'headersBuilder')}"}, \
 {DEX_HOST_VIRTUAL,HTTP_HEADERS_BUILDER,"set","(Ljava/lang/String;Ljava/lang/String;)" HTTP_HEADERS_BUILDER,"(v,k,x)=>{const h=hostData(v,'headersBuilder').headers;if(typeof k!=='string'||typeof x!=='string'||!/^[A-Za-z0-9-]+$/.test(k)||/[\\r\\n]/.test(x)||x.length>4096)throw Error('Invalid header');h[k.toLowerCase()]=x;return v}"}, \
 {DEX_HOST_VIRTUAL,HTTP_HEADERS_BUILDER,"build","()" HTTP_HEADERS,"v=>hostTag('headers',{headers:{...hostData(v,'headersBuilder').headers}})"}, \
 {DEX_HOST_NEW,HTTP_REQUEST_BUILDER,NULL,NULL,"()=>hostTag('requestBuilder',{url:null,headers:{},tags:new Map()})"}, \
 {DEX_HOST_DIRECT,HTTP_REQUEST_BUILDER,"<init>","()V","v=>{hostData(v,'requestBuilder')}"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST_BUILDER,"url","(" HTTP_URL ")" HTTP_REQUEST_BUILDER,"(v,u)=>{hostData(v,'requestBuilder').url=hostData(u,'httpUrl').url;return v}"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST_BUILDER,"url","(Ljava/lang/String;)" HTTP_REQUEST_BUILDER,"(v,s)=>{const u=new URL(s);if(u.protocol!=='https:'||u.port)throw Error('Unsupported HTTP URL');hostData(v,'requestBuilder').url=u.href;return v}"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST_BUILDER,"headers","(" HTTP_HEADERS ")" HTTP_REQUEST_BUILDER,"(v,h)=>{hostData(v,'requestBuilder').headers={...hostData(h,'headers').headers};return v}"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST_BUILDER,"cacheControl","(" HTTP_CACHE ")" HTTP_REQUEST_BUILDER,"(v,h)=>{hostData(v,'requestBuilder').cache=hostData(h,'cache');return v}"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST_BUILDER,"tag","(Ljava/lang/Class;Ljava/lang/Object;)" HTTP_REQUEST_BUILDER,"(v,k,x)=>{const b=hostData(v,'requestBuilder');if(!k||!Number.isInteger(k.type))throw Error('Class token');if(x===0)b.tags.delete(k);else b.tags.set(k,x);return v}"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST_BUILDER,"build","()" HTTP_REQUEST,"v=>{const b=hostData(v,'requestBuilder');if(!b.url)throw Error('Request URL missing');return hostTag('request',{url:b.url,headers:{...b.headers},tags:new Map(b.tags),method:'GET'})}"}, \
 {DEX_HOST_CAST,HTTP_REQUEST,NULL,NULL,"v=>hostIs(v,'request')"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST,"url","()" HTTP_URL,"v=>hostTag('httpUrl',{url:hostData(v,'request').url})"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST,"tag","(Ljava/lang/Class;)Ljava/lang/Object;","(v,k)=>hostData(v,'request').tags.get(k)??0"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST,"newBuilder","()" HTTP_REQUEST_BUILDER,"v=>{const r=hostData(v,'request');return hostTag('requestBuilder',{url:r.url,headers:{...r.headers},tags:new Map(r.tags)})}"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST,"method","()Ljava/lang/String;","v=>hostData(v,'request').method"}, \
 {DEX_HOST_NEW,HTTP_CACHE_BUILDER,NULL,NULL,"()=>hostTag('cacheBuilder',{})"}, \
 {DEX_HOST_DIRECT,HTTP_CACHE_BUILDER,"<init>","()V","v=>{hostData(v,'cacheBuilder')}"}, \
 {DEX_HOST_VIRTUAL,HTTP_CACHE_BUILDER,"maxAge-LRDsOJo","(J)" HTTP_CACHE_BUILDER,"(v,x)=>{hostData(v,'cacheBuilder').duration=x;return v}"}, \
 {DEX_HOST_VIRTUAL,HTTP_CACHE_BUILDER,"build","()" HTTP_CACHE,"v=>hostTag('cache',{duration:hostData(v,'cacheBuilder').duration})"}, \
 {DEX_HOST_CAST,HTTP_CLIENT,NULL,NULL,"v=>hostIs(v,'client')"}, \
 {DEX_HOST_CAST,HTTP_RESPONSE,NULL,NULL,"v=>hostIs(v,'response')"}, \
 {DEX_HOST_VIRTUAL,HTTP_RESPONSE,"code","()I","v=>hostData(v,'response').status"}, \
 {DEX_HOST_VIRTUAL,HTTP_RESPONSE,"isSuccessful","()Z","v=>{const n=hostData(v,'response').status;return Number(n>=200&&n<300)}"}, \
 {DEX_HOST_VIRTUAL,HTTP_RESPONSE,"body","()" HTTP_BODY,"v=>{const r=hostData(v,'response');if(r.closed)throw Error('Closed response');return hostTag('body',{text:r.text,closed:false})}"}, \
 {DEX_HOST_VIRTUAL,HTTP_RESPONSE,"request","()" HTTP_REQUEST,"v=>hostTag('request',{url:hostData(v,'response').url,method:'GET',headers:{},tags:new Map()})"}, \
 {DEX_HOST_VIRTUAL,HTTP_RESPONSE,"close","()V","v=>{hostData(v,'response').closed=true}"}, \
 {DEX_HOST_VIRTUAL,HTTP_BODY,"byteStream","()Ljava/io/InputStream;","v=>{const b=hostData(v,'body');if(b.closed)throw Error('Closed body');return hostTag('stream',{text:b.text,closed:false})}"}, \
 {DEX_HOST_STATIC,"Lkotlin/io/CloseableKt;","closeFinally","(Ljava/io/Closeable;Ljava/lang/Throwable;)V","(v,e)=>{if(v===0)return;if(!hostIs(v,'stream')&&!hostIs(v,'body')&&!hostIs(v,'response'))throw Error('Unsupported closeable');v.closed=true;v.text=''}"}, \
 {DEX_HOST_STATIC,"Lorg/jsoup/Jsoup;","parse","(Ljava/io/InputStream;Ljava/lang/String;Ljava/lang/String;)" DOM_DOC,"(v,charset,url)=>{const s=hostData(v,'stream');if(s.closed||charset!==0&&String(charset).toLowerCase()!=='utf-8')throw Error('Unsupported input encoding');const q=mangaLoad(s.text);let base=url;const b=q('base[href]').first().attr('href');if(b){try{base=new URL(b,url).href}catch{}}return hostTag('document',{q,base})}"}, \
 {DEX_HOST_VIRTUAL,DOM_DOC,"select","(Ljava/lang/String;)" DOM_ELS,"(v,s)=>{const d=hostData(v,'document'),a=d.q(jsoupSelector(s)).toArray();if(a.length>16384)throw Error('DOM selection limit');return hostTag('list',{items:a.map(n=>hostTag('element',{q:d.q,n,base:d.base})),mutable:false})}"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"select","(Ljava/lang/String;)" DOM_ELS,"(v,s)=>{const e=hostData(v,'element'),a=e.q(e.n).find(jsoupSelector(s)).toArray();if(a.length>16384)throw Error('DOM selection limit');return hostTag('list',{items:a.map(n=>hostTag('element',{q:e.q,n,base:e.base})),mutable:false})}"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"selectFirst","(Ljava/lang/String;)" DOM_EL,"(v,s)=>{const e=hostData(v,'element'),n=e.q(e.n).find(jsoupSelector(s)).first().get(0);return n?hostTag('element',{q:e.q,n,base:e.base}):0}"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"text","()Ljava/lang/String;","v=>{const e=hostData(v,'element');return e.q(e.n).text().replace(/\\s+/g,' ').trim()}"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"ownText","()Ljava/lang/String;","v=>{const e=hostData(v,'element');return e.q(e.n).contents().toArray().filter(n=>n.type==='text').map(n=>n.data).join('').replace(/\\s+/g,' ').trim()}"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"absUrl","(Ljava/lang/String;)Ljava/lang/String;","(v,k)=>{const e=hostData(v,'element'),s=e.q(e.n).attr(k);if(!s)return '';try{return new URL(s,e.base).href}catch{return ''}}"}, \
 {DEX_HOST_VIRTUAL,DOM_ELS,"text","()Ljava/lang/String;","v=>hostData(v,'list').items.map(e=>{hostData(e,'element');return e.q(e.n).text().replace(/\\s+/g,' ').trim()}).join(' ').trim()"}, \
 {DEX_HOST_CAST,DOM_EL,NULL,NULL,"v=>hostIs(v,'element')"}, \
 {DEX_HOST_VIRTUAL,DOM_DOC,"selectFirst","(Ljava/lang/String;)" DOM_EL,"(v,s)=>{const d=hostData(v,'document'),n=d.q(jsoupSelector(s)).first().get(0);return n?hostTag('element',{q:d.q,n,base:d.base}):0}"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"attr","(Ljava/lang/String;)Ljava/lang/String;","(v,k)=>{return jsoupAttr(hostData(v,'element'),k)}"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"hasAttr","(Ljava/lang/String;)Z","(v,k)=>{const e=hostData(v,'element');return Number(e.q(e.n).attr(k)!==undefined)}"}, \
 {DEX_HOST_VIRTUAL,DOM_ELS,"hasAttr","(Ljava/lang/String;)Z","(v,k)=>Number(hostData(v,'list').items.some(e=>e.q(e.n).attr(k)!==undefined))"}, \
 {DEX_HOST_VIRTUAL,DOM_ELS,"attr","(Ljava/lang/String;)Ljava/lang/String;","(v,k)=>{for(const e of hostData(v,'list').items){if(e.q(e.n).attr(k.startsWith('abs:')?k.slice(4):k)!==undefined)return jsoupAttr(e,k)}return ''}"}, \
 {DEX_HOST_VIRTUAL,HTTP_URL,"queryParameter","(Ljava/lang/String;)Ljava/lang/String;","(v,k)=>new URL(hostData(v,'httpUrl').url).searchParams.get(k)??0"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"closest","(Ljava/lang/String;)" DOM_EL,"(v,k)=>{const e=hostData(v,'element'),n=e.q(e.n).closest(jsoupSelector(k)).get(0);return n?hostTag('element',{q:e.q,n,base:e.base}):0}"}, \
 {DEX_HOST_VIRTUAL,DOM_ELS,"last","()" DOM_EL,"v=>hostData(v,'list').items.slice(-1)[0]??0"}, \
 {DEX_HOST_VIRTUAL,DOM_ELS,"first","()" DOM_EL,"v=>hostData(v,'list').items[0]??0"}, \
 {DEX_HOST_STATIC,"Landroid/net/Uri;","encode","(Ljava/lang/String;)Ljava/lang/String;","s=>{if(s===0)return 0;if(typeof s!=='string')throw Error('URI encode type');return encodeURIComponent(s)}"}, \
 {DEX_HOST_NEW,"Ljava/net/URI;",NULL,NULL,"()=>hostTag('uri',{})"}, \
 {DEX_HOST_DIRECT,"Ljava/net/URI;","<init>","(Ljava/lang/String;)V","(v,s)=>{hostData(v,'uri');if(typeof s!=='string'||/[\\x00-\\x20<>\\x22{}|^]/.test(s)||/%(?![0-9a-fA-F]{2})/.test(s))throw javaError('URISyntaxException');const m=/^(?:[a-zA-Z][a-zA-Z0-9+.-]*:)?(?:\\/\\/[^/?#]*)?([^?#]*)(?:\\?([^#]*))?(?:#(.*))?$/.exec(s);if(!m)throw javaError('URISyntaxException');try{v.path=decodeURIComponent(m[1]);v.query=m[2]===undefined?0:decodeURIComponent(m[2]);v.fragment=m[3]===undefined?0:decodeURIComponent(m[3])}catch(e){throw javaError('URISyntaxException')}}"}, \
 {DEX_HOST_VIRTUAL,"Ljava/net/URI;","getPath","()Ljava/lang/String;","v=>hostData(v,'uri').path"}, \
 {DEX_HOST_VIRTUAL,"Ljava/net/URI;","getQuery","()Ljava/lang/String;","v=>hostData(v,'uri').query"}, \
 {DEX_HOST_VIRTUAL,"Ljava/net/URI;","getFragment","()Ljava/lang/String;","v=>hostData(v,'uri').fragment"}, \
 {DEX_HOST_VIRTUAL,DOM_EL,"previousElementSiblings","()" DOM_ELS,"(v)=>{const e=hostData(v,'element');return hostTag('list',{items:e.q(e.n).prevAll().toArray().map(n=>hostTag('element',{q:e.q,n,base:e.base})),mutable:false})}"}, \
 {DEX_HOST_VIRTUAL,DOM_ELS,"select","(Ljava/lang/String;)" DOM_ELS,"(v,s)=>{const a=[],seen=new Set();for(const e of hostData(v,'list').items)for(const n of e.q(e.n).find(jsoupSelector(s)).toArray()){if(seen.has(n))continue;seen.add(n);a.push(hostTag('element',{q:e.q,n,base:e.base}));if(a.length>16384)throw Error('DOM selection limit')}return hostTag('list',{items:a,mutable:false})}"}, \
 {DEX_HOST_NEW,"Leu/kanade/tachiyomi/network/HttpException;",NULL,NULL,"()=>javaError('IOException')"}, \
 {DEX_HOST_DIRECT,"Leu/kanade/tachiyomi/network/HttpException;","<init>","(I)V","(e,c)=>{e.message='HTTP '+c}" }, \
 {DEX_HOST_VIRTUAL,HTTP_URL,"pathSegments","()Ljava/util/List;","v=>{const p=new URL(hostData(v,'httpUrl').url).pathname;return hostTag('list',{items:p.slice(1).split('/').map(s=>decodeURIComponent(s)),mutable:false})}"}, \
 {DEX_HOST_VIRTUAL,HTTP_URL,"host","()Ljava/lang/String;","v=>new URL(hostData(v,'httpUrl').url).hostname"}, \
 {DEX_HOST_VIRTUAL,HTTP_REQUEST_BUILDER,"header","(Ljava/lang/String;Ljava/lang/String;)" HTTP_REQUEST_BUILDER,"(v,k,x)=>{const h=hostData(v,'requestBuilder').headers;if(typeof k!=='string'||typeof x!=='string'||!/^[A-Za-z0-9-]+$/.test(k)||/[\\r\\n\\x00]/.test(x)||x.length>4096)throw Error('Invalid header');h[k.toLowerCase()]=x;return v}"}, \
 {DEX_HOST_NEW,"Ljava/lang/Exception;",NULL,NULL,"()=>javaError('Exception')"}, \
 {DEX_HOST_DIRECT,"Ljava/lang/Exception;","<init>","(Ljava/lang/String;)V"," (e,s)=>{if(!javaMatches(e,2)||typeof s!=='string')throw Error('Invalid exception');e.message=s}"}
#endif
