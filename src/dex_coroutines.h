#ifndef MANGA_DEX_COROUTINES_H
#define MANGA_DEX_COROUTINES_H
#include "dex_aot.h"
/* Immediate-completion subset of structured concurrency. Only computations
 * with no suspension are accepted by these adapters. The worker thread is
 * separate from the UI; general suspension/jobs/dispatchers are still open. */
#define CORO_BINDINGS \
 {DEX_HOST_TYPE,"Lkotlin/coroutines/jvm/internal/SuspendLambda;",NULL,NULL,"1"}, \
 {DEX_HOST_TYPE,"Lkotlin/jvm/functions/Function1;",NULL,NULL,"1"}, \
 {DEX_HOST_TYPE,"Lkotlin/jvm/functions/Function2;",NULL,NULL,"1"}, \
 {DEX_HOST_TYPE,"Ljava/util/Comparator;",NULL,NULL,"1"}, \
 {DEX_HOST_CAST,"Lkotlinx/coroutines/CoroutineScope;",NULL,NULL,"v=>hostIs(v,'scope')"}, \
 {DEX_HOST_CAST,"Lkotlinx/coroutines/Deferred;",NULL,NULL,"v=>hostIs(v,'deferred')"}, \
 {DEX_HOST_STATIC,"Lkotlinx/coroutines/CoroutineScopeKt;","coroutineScope","(Lkotlin/jvm/functions/Function2;Lkotlin/coroutines/Continuation;)Ljava/lang/Object;","(f,c)=>{const v=callback('invoke2',f,hostTag('scope',{}),c);if(v===marker)throw Error('Suspending coroutineScope unsupported');return v}"}, \
 {DEX_HOST_STATIC,"Lkotlinx/coroutines/BuildersKt;","async$default","(Lkotlinx/coroutines/CoroutineScope;Lkotlin/coroutines/CoroutineContext;Lkotlinx/coroutines/CoroutineStart;Lkotlin/jvm/functions/Function2;ILjava/lang/Object;)Lkotlinx/coroutines/Deferred;","(s,c,t,f,mask,x)=>{hostData(s,'scope');if(c!==0||t!==0||mask!==3||x!==0)throw Error('Unsupported async context');const v=callback('invoke2',f,s,root);if(v===marker)throw Error('Suspending async unsupported');return hostTag('deferred',{value:v})}"}, \
 {DEX_HOST_INTERFACE,"Lkotlinx/coroutines/Deferred;","await","(Lkotlin/coroutines/Continuation;)Ljava/lang/Object;","(v,c)=>hostData(v,'deferred').value"}
#endif
