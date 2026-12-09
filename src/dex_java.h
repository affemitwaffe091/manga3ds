#ifndef MANGA_DEX_JAVA_H
#define MANGA_DEX_JAVA_H
#include "dex_aot.h"
/* Exact library descriptors. Trusted adapter JS is embedded by the host;
 * no names or expressions from the APK are interpolated here. */
#define JAVA_BINDINGS \
 {DEX_HOST_NEW,"Ljava/util/ArrayList;",NULL,NULL,"()=>hostTag('list',{items:[],mutable:true})"}, \
 {DEX_HOST_DIRECT,"Ljava/util/ArrayList;","<init>","(I)V","(v,n)=>{hostData(v,'list');if(!Number.isInteger(n)||n<0||n>16384)throw Error('ArrayList capacity')}"}, \
 {DEX_HOST_DIRECT,"Ljava/util/ArrayList;","<init>","()V","v=>{hostData(v,'list')}"}, \
 {DEX_HOST_INTERFACE,"Ljava/lang/Iterable;","iterator","()Ljava/util/Iterator;","v=>hostTag('iterator',{list:hostData(v,'list'),at:0})"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Iterator;","hasNext","()Z","v=>{const it=hostData(v,'iterator');return Number(it.at<it.list.items.length)}"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Iterator;","next","()Ljava/lang/Object;","v=>{const it=hostData(v,'iterator');if(it.at>=it.list.items.length)throw Error('Iterator exhausted');return it.list.items[it.at++]}"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Collection;","add","(Ljava/lang/Object;)Z","(v,x)=>{const a=hostData(v,'list');if(!a.mutable||!ref(x)||a.items.length>=16384)throw Error('Collection add');a.items.push(x);return 1}"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/Collection;","isEmpty","()Z","v=>Number(!hostData(v,'list').items.length)"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/List;","size","()I","v=>hostData(v,'list').items.length"}, \
 {DEX_HOST_INTERFACE,"Ljava/util/List;","get","(I)Ljava/lang/Object;","(v,i)=>{const a=hostData(v,'list').items;if(!Number.isInteger(i)||i<0||i>=a.length)throw Error('List index');return a[i]}"}, \
 {DEX_HOST_CAST,"Ljava/util/List;",NULL,NULL,"v=>hostIs(v,'list')"}, \
 {DEX_HOST_CAST,"Ljava/util/Collection;",NULL,NULL,"v=>hostIs(v,'list')"}, \
 {DEX_HOST_CAST,"Ljava/lang/Iterable;",NULL,NULL,"v=>hostIs(v,'list')"}, \
 {DEX_HOST_STATIC,"Lkotlin/collections/CollectionsKt;","listOf","([Ljava/lang/Object;)Ljava/util/List;","v=>hostTag('list',{items:arrValues(v).slice(),mutable:false})"}, \
 {DEX_HOST_STATIC,"Lkotlin/collections/CollectionsKt;","collectionSizeOrDefault","(Ljava/lang/Iterable;I)I","(v,n)=>hostIs(v,'list')?v.items.length:n"}, \
 {DEX_HOST_STATIC,"Lkotlin/collections/CollectionsKt;","emptyList","()Ljava/util/List;","()=>hostConstant('emptyList','list',{items:[],mutable:false})"}, \
 {DEX_HOST_STATIC,"Lkotlin/collections/MapsKt;","emptyMap","()Ljava/util/Map;","()=>hostConstant('emptyMap','map',{entries:[]})"}, \
 {DEX_HOST_STATIC,"Lkotlin/enums/EnumEntriesKt;","enumEntries","([Ljava/lang/Enum;)Lkotlin/enums/EnumEntries;","v=>{const a=arrValues(v);if(!a.every(x=>enums.has(x)))throw Error('EnumEntries');return hostTag('list',{items:a.slice(),mutable:false})}"}, \
 {DEX_HOST_SGET,"Lkotlin/Unit;","INSTANCE","Lkotlin/Unit;","()=>hostConstant('Unit','unit',{})"}, \
 {DEX_HOST_NEW,"Lkotlin/NoWhenBranchMatchedException;",NULL,NULL,"()=>hostTag('noWhen',Error('No matching Kotlin branch'))"}, \
 {DEX_HOST_DIRECT,"Lkotlin/NoWhenBranchMatchedException;","<init>","()V","v=>{hostData(v,'noWhen')}"}, \
 {DEX_HOST_STATIC,"Lkotlin/jvm/internal/Intrinsics;","areEqual","(Ljava/lang/Object;Ljava/lang/Object;)Z","(a,b)=>Number(a===b)"}, \
 {DEX_HOST_NEW,"Lkotlinx/serialization/json/JsonObject;",NULL,NULL,"()=>hostTag('json',Object.create(null))"}, \
 {DEX_HOST_DIRECT,"Lkotlinx/serialization/json/JsonObject;","<init>","(Ljava/util/Map;)V","(v,m)=>{hostData(v,'json');const entries=hostData(m,'map').entries;if(entries.length)throw Error('Nonempty JSON map unsupported')}"}, \
 {DEX_HOST_CAST,"Lkotlinx/serialization/json/JsonObject;",NULL,NULL,"v=>hostIs(v,'json')"}
#endif
