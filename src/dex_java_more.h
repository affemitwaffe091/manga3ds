#ifndef MANGA_DEX_JAVA_MORE_H
#define MANGA_DEX_JAVA_MORE_H
#include "dex_java.h"
#define LIST "Ljava/util/List;"
#define ALIST "Ljava/util/ArrayList;"
#define MAP "Ljava/util/Map;"
#define COLL "Lkotlin/collections/CollectionsKt;"
#define BOX "Lkotlin/coroutines/jvm/internal/Boxing;"
#define KRESULT "Lkotlin/Result;"
#define KRESULT_COMP "Lkotlin/Result$Companion;"
#define SPILL "Lkotlin/coroutines/jvm/internal/SpillingKt;"
#define DATE_FMT "Ljava/time/format/DateTimeFormatter;"
#define DATE_LOCAL "Ljava/time/LocalDate;"
#define DATE_ZONE "Ljava/time/ZoneId;"
#define DATE_ZONED "Ljava/time/ZonedDateTime;"
#define DATE_INSTANT "Ljava/time/Instant;"
#define JAVA_MORE_BINDINGS \
 {DEX_HOST_VIRTUAL,ALIST,"size","()I","v=>hostData(v,'list').items.length"}, \
 {DEX_HOST_VIRTUAL,ALIST,"get","(I)Ljava/lang/Object;","(v,i)=>{const a=hostData(v,'list').items;if(!Number.isInteger(i)||i<0||i>=a.length)throw javaError('IndexOutOfBoundsException');return a[i]}"}, \
 {DEX_HOST_VIRTUAL,ALIST,"add","(Ljava/lang/Object;)Z","(v,x)=>{const a=hostData(v,'list');if(!a.mutable||!ref(x)||a.items.length>=16384)throw Error('ArrayList add');a.items.push(x);return 1}"}, \
 {DEX_HOST_CAST,ALIST,NULL,NULL,"v=>hostIs(v,'list')"}, \
 {DEX_HOST_INTERFACE,LIST,"iterator","()Ljava/util/Iterator;","v=>hostTag('iterator',{list:hostData(v,'list'),at:0})"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Set;","iterator","()Ljava/util/Iterator;","v=>hostTag('iterator',{list:hostData(v,'list'),at:0})"}, \
 {DEX_HOST_STATIC,COLL,"asReversed","(" LIST ")" LIST,"v=>hostTag('list',{items:hostData(v,'list').items.slice().reverse(),mutable:false})"}, \
 {DEX_HOST_STATIC,COLL,"throwIndexOverflow","()V","()=>{throw javaError('ArithmeticException','Index overflow')}"}, \
 {DEX_HOST_STATIC,COLL,"listOfNotNull","(Ljava/lang/Object;)" LIST,"v=>hostTag('list',{items:v===0?[]:[v],mutable:false})"}, \
 {DEX_HOST_STATIC,COLL,"sortedWith","(Ljava/lang/Iterable;Ljava/util/Comparator;)" LIST,"(v,c)=>hostTag('list',{items:hostData(v,'list').items.slice().sort((a,b)=>callback('compare',c,a,b)),mutable:false})"}, \
 {DEX_HOST_NEW,"Ljava/util/HashSet;",NULL,NULL,"()=>hostTag('set',{items:new Set()})"}, \
 {DEX_HOST_DIRECT,"Ljava/util/HashSet;","<init>","()V","v=>{hostData(v,'set')}"}, \
 {DEX_HOST_VIRTUAL,"Ljava/util/HashSet;","add","(Ljava/lang/Object;)Z","(v,x)=>{const s=hostData(v,'set').items;if(s.has(x))return 0;if(s.size>=16384)throw Error('Set limit');s.add(x);return 1}"}, \
 {DEX_HOST_STATIC,"Ljava/lang/Integer;","valueOf","(I)Ljava/lang/Integer;","v=>hostTag('number',{kind:'int',value:v|0})"}, \
 {DEX_HOST_STATIC,"Ljava/lang/Long;","valueOf","(J)Ljava/lang/Long;","v=>hostTag('number',{kind:'long',value:v})"}, \
 {DEX_HOST_STATIC,"Ljava/lang/Float;","valueOf","(F)Ljava/lang/Float;","v=>hostTag('number',{kind:'float',value:Math.fround(v)})"}, \
 {DEX_HOST_STATIC,"Ljava/lang/Float;","parseFloat","(Ljava/lang/String;)F","v=>{if(typeof v!=='string'||!v.trim()||!/^[+-]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?[fFdD]?$/.test(v.trim()))throw javaError('NumberFormatException');return Math.fround(Number(v.trim().replace(/[fFdD]$/,'')))}"}, \
 {DEX_HOST_CAST,"Ljava/lang/Number;",NULL,NULL,"v=>hostIs(v,'number')"}, \
 {DEX_HOST_VIRTUAL,"Ljava/lang/Number;","longValue","()J","v=>{const n=hostData(v,'number');if(n.kind==='long')return n.value;return BigInt(Math.trunc(n.value))}"}, \
 {DEX_HOST_VIRTUAL,"Ljava/lang/Number;","intValue","()I","v=>Number(BigInt.asIntN(32,BigInt(Math.trunc(Number(hostData(v,'number').value)))))"}, \
 {DEX_HOST_STATIC,BOX,"boxBoolean","(Z)Ljava/lang/Boolean;","v=>hostConstant(v?'true':'false','boolean',{value:!!v})"}, \
 {DEX_HOST_STATIC,"Lkotlin/TuplesKt;","to","(Ljava/lang/Object;Ljava/lang/Object;)Lkotlin/Pair;","(a,b)=>hostTag('pair',{first:a,second:b})"}, \
 {DEX_HOST_STATIC,"Lkotlin/collections/MapsKt;","mapOf","([Lkotlin/Pair;)" MAP,"v=>{const entries=[];for(const p of arrValues(v)){hostData(p,'pair');const k=p.first,x=p.second;const i=entries.findIndex(e=>e.key===k||hostIs(k,'number')&&hostIs(e.key,'number')&&e.key.kind===k.kind&&e.key.value===k.value);if(i<0)entries.push({key:k,value:x});else entries[i].value=x}return hostTag('map',{entries})}"}, \
 {DEX_HOST_INTERFACE,MAP,"size","()I","v=>hostData(v,'map').entries.length"}, \
 {DEX_HOST_INTERFACE,MAP,"entrySet","()Ljava/util/Set;","v=>hostTag('list',{items:hostData(v,'map').entries.map(e=>hostTag('entry',e)),mutable:false})"}, \
 {DEX_HOST_CAST,"Ljava/util/Map$Entry;",NULL,NULL,"v=>hostIs(v,'entry')"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Map$Entry;","getKey","()Ljava/lang/Object;","v=>hostData(v,'entry').key"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Map$Entry;","getValue","()Ljava/lang/Object;","v=>hostData(v,'entry').value"}, \
 {DEX_HOST_VIRTUAL,"Ljava/util/concurrent/ConcurrentHashMap;","putIfAbsent","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","(v,k,x)=>{const m=hostData(v,'concurrentMap').map;if(m.has(k))return m.get(k);if(m.size>=128)throw Error('Map limit');m.set(k,x);return 0}"}, \
 {DEX_HOST_VIRTUAL,"Ljava/util/concurrent/ConcurrentHashMap;","remove","(Ljava/lang/Object;)Ljava/lang/Object;","(v,k)=>{const m=hostData(v,'concurrentMap').map,x=m.get(k)??0;m.delete(k);return x}"}, \
 {DEX_HOST_STATIC,"Lkotlin/comparisons/ComparisonsKt;","compareValues","(Ljava/lang/Comparable;Ljava/lang/Comparable;)I","(a,b)=>{if(a===b)return 0;if(a===0)return -1;if(b===0)return 1;const x=hostData(a,'number').value,y=hostData(b,'number').value;return x<y?-1:x>y?1:Number.isNaN(x)?(Number.isNaN(y)?0:1):Number.isNaN(y)?-1:Object.is(x,-0)&&Object.is(y,0)?-1:Object.is(x,0)&&Object.is(y,-0)?1:0}"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","replace$default","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ZILjava/lang/Object;)Ljava/lang/String;","(s,a,b,ignore,mask,markerArg)=>{if(mask&4)ignore=0;if(ignore||typeof s!=='string'||typeof a!=='string'||typeof b!=='string'||!a)throw Error('Unsupported replace');return s.split(a).join(b)}"}, \
 {DEX_HOST_STATIC,SPILL,"nullOutSpilledVariable","(Ljava/lang/Object;)Ljava/lang/Object;","v=>0"}, \
 {DEX_HOST_SGET,KRESULT,"Companion",KRESULT_COMP,"()=>hostConstant('Result.Companion','resultCompanion',{})"}, \
 {DEX_HOST_STATIC,KRESULT,"constructor-impl","(Ljava/lang/Object;)Ljava/lang/Object;","v=>v"}, \
 {DEX_HOST_STATIC,KRESULT,"isFailure-impl","(Ljava/lang/Object;)Z","v=>Number(!!v?.[failure])"}, \
 {DEX_HOST_STATIC,"Lkotlin/ResultKt;","createFailure","(Ljava/lang/Throwable;)Ljava/lang/Object;","v=>({[failure]:true,error:v})"}, \
 {DEX_HOST_SGET,"Ljava/util/Locale;","ENGLISH","Ljava/util/Locale;","()=>hostConstant('Locale.ENGLISH','locale',{name:'en'})"}, \
 {DEX_HOST_STATIC,DATE_FMT,"ofPattern","(Ljava/lang/String;Ljava/util/Locale;)" DATE_FMT,"(p,l)=>{hostData(l,'locale');if(p!=='[MMMM][MMM] d, yyyy'&&p!=='yyyy-MM-dd'&&p!=='dd MMM yyyy'&&p!=='MMMM d, yyyy')throw Error('Unsupported date format');return hostTag('dateFmt',{pattern:p})}"}, \
 {DEX_HOST_VIRTUAL,DATE_FMT,"getZone","()" DATE_ZONE,"v=>{hostData(v,'dateFmt');return 0}"}, \
 {DEX_HOST_STATIC,DATE_LOCAL,"parse","(Ljava/lang/CharSequence;" DATE_FMT ")" DATE_LOCAL,"(s,f)=>{const p=hostData(f,'dateFmt').pattern;let y,m,d;if(p==='yyyy-MM-dd'){const a=/^(\\d{4})-(\\d{2})-(\\d{2})$/.exec(s);if(a){y=+a[1];m=+a[2]-1;d=+a[3]}}else if(p==='MMMM yyyy d'){const a=/^([A-Za-z]+) (\\d{4}) (\\d{1,2})$/.exec(s);if(a){m=['jan','feb','mar','apr','may','jun','jul','aug','sep','oct','nov','dec'].indexOf(a[1].slice(0,3).toLowerCase());y=+a[2];d=+a[3]}}else if(p==='dd MMM yyyy'){const a=/^(\\d{1,2}) ([A-Za-z]{3}) (\\d{4})$/.exec(s);if(a){d=+a[1];m=['jan','feb','mar','apr','may','jun','jul','aug','sep','oct','nov','dec'].indexOf(a[2].toLowerCase());y=+a[3]}}else{const a=/^([A-Za-z]+) (\\d{1,2}), (\\d{4})$/.exec(s);if(a){m=['jan','feb','mar','apr','may','jun','jul','aug','sep','oct','nov','dec'].indexOf(a[1].slice(0,3).toLowerCase());d=+a[2];y=+a[3]}}const t=Date.UTC(y,m,d),dt=new Date(t);if(!Number.isFinite(t)||dt.getUTCFullYear()!==y||dt.getUTCMonth()!==m||dt.getUTCDate()!==d)throw javaError('DateTimeParseException','Invalid date');return hostTag('date',{time:t})}"}, \
 {DEX_HOST_STATIC,DATE_ZONE,"systemDefault","()" DATE_ZONE,"()=>hostConstant('UTC','zone',{name:'UTC'})"}, \
 {DEX_HOST_VIRTUAL,DATE_LOCAL,"atStartOfDay","(" DATE_ZONE ")" DATE_ZONED,"(v,z)=>{hostData(z,'zone');return hostTag('zoned',{time:hostData(v,'date').time})}"}, \
 {DEX_HOST_INTERFACE,"Ljava/time/chrono/ChronoZonedDateTime;","toInstant","()" DATE_INSTANT,"v=>hostTag('instant',{time:hostData(v,'zoned').time})"}, \
 {DEX_HOST_VIRTUAL,DATE_INSTANT,"toEpochMilli","()J","v=>BigInt(hostData(v,'instant').time)"}, \
 {DEX_HOST_SGET,"Lkotlin/time/Duration;","Companion","Lkotlin/time/Duration$Companion;","()=>hostConstant('Duration.Companion','durationCompanion',{})"}, \
 {DEX_HOST_SGET,"Lkotlin/time/DurationUnit;","MINUTES","Lkotlin/time/DurationUnit;","()=>hostConstant('Minutes','durationUnit',{name:'minutes'})"}, \
 {DEX_HOST_STATIC,"Lkotlin/time/DurationKt;","toDuration","(ILkotlin/time/DurationUnit;)J","(v,u)=>{hostData(u,'durationUnit');return BigInt(v)*120000000000n}"}, \
 {DEX_HOST_STATIC,COLL,"listOf","(Ljava/lang/Object;)" LIST,"v=>hostTag('list',{items:[v],mutable:false})"}, \
 {DEX_HOST_STATIC,COLL,"reversed","(Ljava/lang/Iterable;)" LIST,"v=>hostTag('list',{items:hostData(v,'list').items.slice().reverse(),mutable:false})"}, \
 {DEX_HOST_CAST,MAP,NULL,NULL,"v=>hostIs(v,'map')"}, \
 {DEX_HOST_CAST,"Ljava/util/Set;",NULL,NULL,"v=>hostIs(v,'set')||hostIs(v,'list')"}, \
 {DEX_HOST_INTERFACE,MAP,"keySet","()Ljava/util/Set;","v=>hostTag('list',{items:hostData(v,'map').entries.map(e=>e.key),mutable:false})"}, \
 {DEX_HOST_INTERFACE,MAP,"get","(Ljava/lang/Object;)Ljava/lang/Object;","(v,k)=>hostData(v,'map').entries.find(e=>e.key===k)?.value??0"}, \
 {DEX_HOST_CAST,"Lkotlin/Pair;",NULL,NULL,"v=>hostIs(v,'pair')"}, \
 {DEX_HOST_VIRTUAL,"Lkotlin/Pair;","component1","()Ljava/lang/Object;","v=>hostData(v,'pair').first"}, \
 {DEX_HOST_VIRTUAL,"Lkotlin/Pair;","component2","()Ljava/lang/Object;","v=>hostData(v,'pair').second"}, \
 {DEX_HOST_CAST,"Ljava/lang/Integer;",NULL,NULL,"v=>hostIs(v,'number')&&v.kind==='int'"}, \
 {DEX_HOST_CAST,"Ljava/lang/Long;",NULL,NULL,"v=>hostIs(v,'number')&&v.kind==='long'"}, \
 {DEX_HOST_CAST,"Ljava/lang/Float;",NULL,NULL,"v=>hostIs(v,'number')&&v.kind==='float'"}, \
 {DEX_HOST_CAST,"Ljava/lang/CharSequence;",NULL,NULL,"v=>typeof v==='string'"}, \
 {DEX_HOST_CAST,"Ljava/lang/String;",NULL,NULL,"v=>typeof v==='string'"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","substringAfter$default","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ILjava/lang/Object;)Ljava/lang/String;","(s,d,m,mask,x)=>{if(typeof s!=='string'||typeof d!=='string')throw Error('String substringAfter');if(mask&2)m=s;const i=s.indexOf(d);return i<0?m:s.slice(i+d.length)}"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","substringAfterLast$default","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ILjava/lang/Object;)Ljava/lang/String;","(s,d,m,mask,x)=>{if(typeof s!=='string'||typeof d!=='string')throw Error('String substringAfterLast');if(mask&2)m=s;const i=s.lastIndexOf(d);return i<0?m:s.slice(i+d.length)}"}, \
 {DEX_HOST_STATIC,BOX,"boxLong","(J)Ljava/lang/Long;","v=>hostTag('number',{kind:'long',value:v})"}, \
 {DEX_HOST_STATIC,BOX,"boxInt","(I)Ljava/lang/Integer;","v=>hostTag('number',{kind:'int',value:v|0})"}, \
 {DEX_HOST_STATIC,BOX,"boxFloat","(F)Ljava/lang/Float;","v=>hostTag('number',{kind:'float',value:Math.fround(v)})"}, \
 {DEX_HOST_STATIC,COLL,"addAll","(Ljava/util/Collection;Ljava/lang/Iterable;)Z","(a,b)=>{const l=hostData(a,'list'),x=hostData(b,'list').items;if(!l.mutable||l.items.length+x.length>16384)throw Error('Collection addAll');for(const v of x)l.items.push(v);return Number(x.length>0)}"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","toFloatOrNull","(Ljava/lang/String;)Ljava/lang/Float;","v=>{if(typeof v!=='string'||!v.trim()||!/^[+-]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?[fFdD]?$/.test(v.trim()))return 0;return hostTag('number',{kind:'float',value:Math.fround(Number(v.trim().replace(/[fFdD]$/,'')))})}"}, \
 {DEX_HOST_VIRTUAL,"Ljava/lang/Float;","floatValue","()F","v=>hostData(v,'number').value"}, \
 {DEX_HOST_VIRTUAL,"Ljava/lang/Long;","longValue","()J","v=>hostData(v,'number').value"}, \
 {DEX_HOST_VIRTUAL,"Ljava/lang/Integer;","intValue","()I","v=>hostData(v,'number').value|0"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","replaceAfterLast$default","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ILjava/lang/Object;)Ljava/lang/String;","(s,d,r,m,mask,x)=>{if(mask&4)m=s;const i=s.lastIndexOf(d);return i<0?m:s.slice(0,i+d.length)+r}"}, \
 {DEX_HOST_INTERFACE,MAP,"values","()Ljava/util/Collection;","v=>hostTag('list',{items:hostData(v,'map').entries.map(e=>e.value),mutable:false})"}, \
 {DEX_HOST_STATIC,DATE_LOCAL,"now","()" DATE_LOCAL,"()=>{const d=new Date();return hostTag('date',{time:Date.UTC(d.getFullYear(),d.getMonth(),d.getDate())})}"}, \
 {DEX_HOST_VIRTUAL,DATE_LOCAL,"getYear","()I","v=>new Date(hostData(v,'date').time).getUTCFullYear()"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","startsWith$default","(Ljava/lang/String;Ljava/lang/String;ZILjava/lang/Object;)Z","(s,p,i,m,x)=>Number((m&2||!i)?s.startsWith(p):s.toLowerCase().startsWith(p.toLowerCase()))"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","trim","(Ljava/lang/CharSequence;)Ljava/lang/CharSequence;","s=>s.trim()"}, \
 {DEX_HOST_STATIC,"Ljava/time/LocalDateTime;","parse","(Ljava/lang/CharSequence;" DATE_FMT ")Ljava/time/LocalDateTime;","(s,f)=>{if(hostData(f,'dateFmt').pattern!=='yyyy-MM-dd HH:mm:ss')throw Error('Unsupported date-time pattern');const m=/^(\\d{4})-(\\d{2})-(\\d{2}) (\\d{2}):(\\d{2}):(\\d{2})$/.exec(s);if(!m)throw javaError('DateTimeParseException');const [y,mo,d,h,mi,se]=m.slice(1).map(Number),t=Date.UTC(y,mo-1,d,h,mi,se),v=new Date(t);if(v.getUTCFullYear()!==y||v.getUTCMonth()!==mo-1||v.getUTCDate()!==d||v.getUTCHours()!==h||v.getUTCMinutes()!==mi||v.getUTCSeconds()!==se)throw javaError('DateTimeParseException');return hostTag('dateTime',{time:t})}"}, \
 {DEX_HOST_VIRTUAL,"Ljava/time/LocalDateTime;","atZone","(" DATE_ZONE ")" DATE_ZONED,"(v,z)=>{hostData(z,'zone');return hostTag('zoned',{time:hostData(v,'dateTime').time})}"}, \
 {DEX_HOST_STATIC,DATE_INSTANT,"ofEpochMilli","(J)" DATE_INSTANT,"v=>hostTag('instant',{time:Number(v)})"}, \
 {DEX_HOST_VIRTUAL,DATE_INSTANT,"atZone","(" DATE_ZONE ")" DATE_ZONED,"(v,z)=>{hostData(z,'zone');return hostTag('zoned',{time:hostData(v,'instant').time})}"}, \
 {DEX_HOST_VIRTUAL,DATE_FMT,"format","(Ljava/time/temporal/TemporalAccessor;)Ljava/lang/String;"," (v,z)=>{if(hostData(v,'dateFmt').pattern!=='EEEE, MMM dd, yyyy')throw Error('Unsupported date formatting');const d=new Date(hostData(z,'zoned').time);return ['Sunday','Monday','Tuesday','Wednesday','Thursday','Friday','Saturday'][d.getUTCDay()]+', '+['Jan','Feb','Mar','Apr','May','Jun','Jul','Aug','Sep','Oct','Nov','Dec'][d.getUTCMonth()]+' '+String(d.getUTCDate()).padStart(2,'0')+', '+d.getUTCFullYear()}"}, \
 {DEX_HOST_STATIC,"Lkotlin/ranges/RangesKt;","downTo","(II)Lkotlin/ranges/IntProgression;","(a,b)=>{if(a-b>16383)throw Error('Range limit');const items=[];for(let i=a;i>=b;i--)items.push(hostTag('number',{kind:'int',value:i}));return hostTag('list',{items,mutable:false})}"}, \
 {DEX_HOST_VIRTUAL,"Ljava/lang/Object;","toString","()Ljava/lang/String;","v=>{if(typeof v==='string')return v;if(hostIs(v,'number'))return String(v.value);throw Error('Unsupported Object.toString')}"}, \
 {DEX_HOST_STATIC,COLL,"take","(Ljava/lang/Iterable;I)" LIST,"(v,n)=>{if(n<0)throw javaError('IllegalArgumentException');return hostTag('list',{items:hostData(v,'list').items.slice(0,n),mutable:false})}"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","split$default","(Ljava/lang/CharSequence;[Ljava/lang/String;ZIILjava/lang/Object;)" LIST,"(s,ds,ignore,limit,mask,x)=>{if(mask&2)ignore=0;if(mask&4)limit=0;const a=arrValues(ds);if(ignore||a.length!==1||!a[0]||limit<0||typeof s!=='string')throw Error('Unsupported split');const d=a[0],items=[];let start=0;while(!limit||items.length+1<limit){const i=s.indexOf(d,start);if(i<0)break;if(items.length>=16383)throw Error('Split limit');items.push(s.slice(start,i));start=i+d.length}items.push(s.slice(start));return hostTag('list',{items,mutable:false})}"}, \
 {DEX_HOST_STATIC,"Lkotlin/text/StringsKt;","substringBefore$default","(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ILjava/lang/Object;)Ljava/lang/String;","(s,d,m,mask,x)=>{if(typeof s!=='string'||typeof d!=='string')throw Error('String substringBefore');if(mask&2)m=s;const i=s.indexOf(d);return i<0?m:s.slice(0,i)}"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Set;","contains","(Ljava/lang/Object;)Z"," (v,x)=>Number(hostIs(v,'set')?hostData(v,'set').items.has(x):hostData(v,'list').items.includes(x))"}, \
 {DEX_HOST_STATIC,COLL,"joinToString$default","(Ljava/lang/Iterable;Ljava/lang/CharSequence;Ljava/lang/CharSequence;Ljava/lang/CharSequence;ILjava/lang/CharSequence;Lkotlin/jvm/functions/Function1;ILjava/lang/Object;)Ljava/lang/String;","(v,sep,pre,post,limit,trunc,f,mask,x)=>{const a=hostData(v,'list').items;if(mask&1)sep=', ';if(mask&2)pre='';if(mask&4)post='';if(mask&8)limit=-1;if(mask&16)trunc='...';if(mask&32)f=0;if(![sep,pre,post,trunc].every(s=>typeof s==='string'))throw Error('joinToString arguments');const n=limit<0?a.length:Math.min(a.length,limit),parts=[];for(let i=0;i<n;i++){let t=f?callback('invoke1',f,a[i]):a[i];if(t===0)t='null';else if(hostIs(t,'number'))t=String(t.value);if(typeof t!=='string')throw Error('joinToString element');parts.push(t)}if(n<a.length)parts.push(trunc);const out=pre+parts.join(sep)+post;if(out.length>1048576)throw Error('String limit');return out}"}, \
 {DEX_HOST_STATIC,COLL,"toMutableList","(Ljava/util/Collection;)" LIST,"v=>hostTag('list',{items:hostData(v,'list').items.slice(),mutable:true})"}, \
 {DEX_HOST_VIRTUAL,"Ljava/util/ArrayList;","isEmpty","()Z","v=>Number(!hostData(v,'list').items.length)"}, \
 {DEX_HOST_INTERFACE,LIST,"addAll","(Ljava/util/Collection;)Z","(a,b)=>{const l=hostData(a,'list'),x=hostData(b,'list').items.slice();if(!l.mutable||l.items.length+x.length>16384)throw Error('Collection addAll');for(const v of x)l.items.push(v);return Number(x.length>0)}"}, \
 /* Read-only subset of reversed view. Mutation remains fail-closed. */ \
 {DEX_HOST_STATIC,COLL,"asReversedMutable","(" LIST ")" LIST,"v=>{const a=hostData(v,'list');return hostTag('list',{get items(){return a.items.slice().reverse()},mutable:false})}"}
#endif
