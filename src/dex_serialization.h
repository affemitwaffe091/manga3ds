#ifndef MANGA_DEX_SERIALIZATION_H
#define MANGA_DEX_SERIALIZATION_H
/* Bounded kotlinx.serialization JSON decoding using original generated
 * serializer callbacks. No provider keys or DTO layouts are hardcoded. */
#define SER_DESC "Lkotlinx/serialization/descriptors/SerialDescriptor;"
#define SER_PLUGIN_DESC "Lkotlinx/serialization/internal/PluginGeneratedSerialDescriptor;"
#define SER_GENERATED "Lkotlinx/serialization/internal/GeneratedSerializer;"
#define SER_K "Lkotlinx/serialization/KSerializer;"
#define SER_STRATEGY "Lkotlinx/serialization/DeserializationStrategy;"
#define SER_DEC "Lkotlinx/serialization/encoding/Decoder;"
#define SER_COMP "Lkotlinx/serialization/encoding/CompositeDecoder;"
#define SER_LIST "Lkotlinx/serialization/internal/ArrayListSerializer;"
#define SER_JSON "Lkotlinx/serialization/json/Json;"
#define SERIALIZATION_BINDINGS \
 {DEX_HOST_TYPE,SER_GENERATED,NULL,NULL,"1"}, \
 {DEX_HOST_TYPE,"Lkotlin/jvm/functions/Function0;",NULL,NULL,"1"}, \
 {DEX_HOST_CAST,SER_STRATEGY,NULL,NULL,"v=>hasCallback('deserialize',v)||hostIs(v,'listSerializer')"}, \
 {DEX_HOST_CAST,SER_K,NULL,NULL,"v=>hasCallback('deserialize',v)||hostIs(v,'listSerializer')"}, \
 {DEX_HOST_NEW,SER_PLUGIN_DESC,NULL,NULL,"()=>hostTag('serialDescriptor',{names:[],optional:[]})"}, \
 {DEX_HOST_DIRECT,SER_PLUGIN_DESC,"<init>","(Ljava/lang/String;" SER_GENERATED "I)V","(v,n,s,c)=>{hostData(v,'serialDescriptor');if(typeof n!=='string'||c<0||c>64)throw Error('Descriptor limit');v.name=n;v.count=c}"}, \
 {DEX_HOST_VIRTUAL,SER_PLUGIN_DESC,"addElement","(Ljava/lang/String;Z)V","(v,n,o)=>{const d=hostData(v,'serialDescriptor');if(typeof n!=='string'||d.names.length>=d.count||d.names.includes(n))throw Error('Invalid serial descriptor');d.names.push(n);d.optional.push(!!o)}"}, \
 {DEX_HOST_SGET,"Lkotlin/LazyThreadSafetyMode;","PUBLICATION","Lkotlin/LazyThreadSafetyMode;","()=>hostConstant('Lazy.PUBLICATION','lazyMode',{})"}, \
 {DEX_HOST_STATIC,"Lkotlin/LazyKt;","lazy","(Lkotlin/LazyThreadSafetyMode;Lkotlin/jvm/functions/Function0;)Lkotlin/Lazy;","(m,f)=>{hostData(m,'lazyMode');return hostTag('lazy',{fn:f,done:false})}"}, \
 {DEX_HOST_STATIC,"Lkotlin/LazyKt;","lazy","(Lkotlin/jvm/functions/Function0;)Lkotlin/Lazy;","f=>hostTag('lazy',{fn:f,done:false})"}, \
 {DEX_HOST_INTERFACE,"Lkotlin/Lazy;","getValue","()Ljava/lang/Object;","v=>{const l=hostData(v,'lazy');if(!l.done){l.value=callback('invoke0',l.fn);l.done=true}return l.value}"}, \
 {DEX_HOST_NEW,SER_LIST,NULL,NULL,"()=>hostTag('listSerializer',{})"}, \
 {DEX_HOST_DIRECT,SER_LIST,"<init>","(" SER_K ")V","(v,s)=>{hostData(v,'listSerializer').element=s}"}, \
 {DEX_HOST_VIRTUAL,SER_JSON,"decodeFromString","(" SER_STRATEGY "Ljava/lang/String;)Ljava/lang/Object;","(v,s,x)=>{hostData(v,'jsonCodec');return decodeJsonTree(s,x)}"}, \
 {DEX_HOST_INTERFACE,SER_DEC,"beginStructure","(" SER_DESC ")" SER_COMP,"(v,d)=>{const x=hostData(v,'decoder').value,a=hostData(d,'serialDescriptor');if(!x||typeof x!=='object'||Array.isArray(x)||a.names.length!==a.count)throw Error('Expected JSON object');return hostTag('composite',{value:x,desc:a,at:0})}"}, \
 {DEX_HOST_INTERFACE,SER_COMP,"decodeSequentially","()Z","v=>{hostData(v,'composite');return 0}"}, \
 {DEX_HOST_INTERFACE,SER_COMP,"decodeElementIndex","(" SER_DESC ")I","(v,d)=>{const c=hostData(v,'composite');if(c.desc!==hostData(d,'serialDescriptor'))throw Error('Descriptor mismatch');while(c.at<d.names.length){const i=c.at++;if(Object.hasOwn(c.value,d.names[i]))return i}return -1}"}, \
 {DEX_HOST_INTERFACE,SER_COMP,"decodeIntElement","(" SER_DESC "I)I","(v,d,i)=>{const x=decoderField(v,d,i);if(!Number.isInteger(x)||x<-2147483648||x>2147483647)throw Error('Expected JSON int');return x}"}, \
 {DEX_HOST_INTERFACE,SER_COMP,"decodeStringElement","(" SER_DESC "I)Ljava/lang/String;","(v,d,i)=>{const x=decoderField(v,d,i);if(typeof x!=='string')throw Error('Expected JSON string');return x}"}, \
 {DEX_HOST_INTERFACE,SER_COMP,"decodeBooleanElement","(" SER_DESC "I)Z","(v,d,i)=>{const x=decoderField(v,d,i);if(typeof x!=='boolean')throw Error('Expected JSON boolean');return Number(x)}"}, \
 {DEX_HOST_INTERFACE,SER_COMP,"decodeSerializableElement","(" SER_DESC "I" SER_STRATEGY "Ljava/lang/Object;)Ljava/lang/Object;","(v,d,i,s,old)=>decodeSerialized(s,decoderField(v,d,i))"}, \
 {DEX_HOST_INTERFACE,SER_COMP,"endStructure","(" SER_DESC ")V","(v,d)=>{if(hostData(v,'composite').desc!==hostData(d,'serialDescriptor'))throw Error('Descriptor mismatch')}"}, \
 {DEX_HOST_STATIC,"Lkotlinx/serialization/internal/PluginExceptionsKt;","throwMissingFieldException","(II" SER_DESC ")V","(seen,needed,d)=>{hostData(d,'serialDescriptor');throw javaError('IllegalArgumentException','Missing required JSON fields '+((~seen)&needed))}"}, \
 {DEX_HOST_NEW,"Lkotlinx/serialization/UnknownFieldException;",NULL,NULL,"()=>javaError('IllegalArgumentException')"}, \
 {DEX_HOST_DIRECT,"Lkotlinx/serialization/UnknownFieldException;","<init>","(I)V","(v,i)=>{v.message='Unknown serialized field '+i}"}
#endif
