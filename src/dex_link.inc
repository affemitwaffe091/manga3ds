/* Private linker for the method emitter. All identifiers in emitted JS are
 * numeric DEX IDs. No APK-supplied names are interpolated as JS source. */
#define METHOD_LIMIT 96
#define HIERARCHY_LIMIT 48
#define DESCRIPTOR_LIMIT 1024
typedef struct {unsigned ids[METHOD_LIMIT],count;unsigned work;const DexProperty *properties;size_t property_count;const DexSuspendPoint *suspend;} Bundle;

static const uint8_t *class_def(const Dex *d,unsigned type){
 if(type>=d->nt||!d->classes[type])return NULL;
 return d->b+d->co+32u*(d->classes[type]-1);
}

static int enqueue(Bundle *b,unsigned id){
 for(unsigned i=0;i<b->count;i++)if(b->ids[i]==id)return 1;
 if(b->count==METHOD_LIMIT)return 0;
 b->ids[b->count++]=id;return 1;
}

typedef struct {unsigned id,flags,code;} Member;
/* Return 1 for a match, 0 for no declaration, -1 for malformed metadata.
 * Field/method references can name a subclass inheriting the declaration. */
static int declared(const Dex *d,const uint8_t *cls,unsigned ref,int field,Member *out,int *initializer){
 size_t p=u32(cls+24);
 if(!p)return 0;
 unsigned count[4],found=0;
 for(unsigned i=0;i<4;i++)if(!leb(d,&p,&count[i])||count[i]>65536)return -1;
 for(unsigned group=0;group<4;group++){
  unsigned id=0;
  for(unsigned i=0;i<count[group];i++){
   unsigned delta,flags,code=0;
   if(!leb(d,&p,&delta)||delta>UINT32_MAX-id||(i&&!delta)||!leb(d,&p,&flags))return -1;
   id+=delta;
   int is_field=group<2;
   if(id>=(is_field?d->nf:d->nm)||(!is_field&&!leb(d,&p,&code)))return -1;
   const uint8_t *m=d->b+(is_field?d->fo:d->mo)+8*id;
   if(u16(m)!=u32(cls))return -1;
   if(initializer&&!is_field&&eq(d,u32(m+4),"<clinit>"))*initializer=1;
   if(!out||field!=is_field)continue;
   const uint8_t *r=d->b+(field?d->fo:d->mo)+8*ref;
   if(u32(m+4)!=u32(r+4)||u16(m+2)!=u16(r+2))continue;
   if(found++)return -1;
   *out=(Member){id,flags,code};
  }
 }
 return found;
}

static int resolve(const Dex *d,unsigned type,unsigned ref,int field,Member *out){
 for(unsigned i=0;i<HIERARCHY_LIMIT;i++){
  const uint8_t *cls=class_def(d,type);
  if(!cls)return 0;
  int status=declared(d,cls,ref,field,out,NULL);
  if(status)return status==1;
  type=u32(cls+8);
 }
 return 0;
}

static int extends_type(const Dex *d,unsigned child,unsigned parent){
 for(unsigned i=0;i<HIERARCHY_LIMIT;i++){
  if(child==parent)return 1;
  const uint8_t *cls=class_def(d,child);
  if(!cls)return 0;
  child=u32(cls+8);
 }
 return 0;
}

/* Static storage and class initializers are not yet lowered. Reject an
 * active use when initialization could have observable effects. */
static int plain_class(const Dex *d,unsigned type,Out *lineage,int coroutine){
 for(unsigned depth=0;depth<HIERARCHY_LIMIT;depth++){
  if(lineage&&!add(lineage,"%s%u",depth?",":"",type))return 0;
  if(type_eq(d,type,"Ljava/lang/Object;"))return 1;
  if(coroutine&&type_eq(d,type,"Lkotlin/coroutines/jvm/internal/ContinuationImpl;"))return 1;
  const uint8_t *cls=class_def(d,type);
  int initializer=0;
  if(!cls||u32(cls+12)||declared(d,cls,0,0,NULL,&initializer)<0||initializer)return 0;
  type=u32(cls+8);
 }
 return 0;
}

static int emit_new(const Dex *d,Bundle *b,Out *out,unsigned dest,unsigned type){
 if(b->suspend&&type_eq(d,type,"Ljava/lang/IllegalStateException;"))
  return add(out,"r[%u]=new Error();",dest);
 if(type_eq(d,type,"Ljava/lang/StringBuilder;"))
  return add(out,"r[%u]={builder:true,text:null};",dest);
 const uint8_t *cls=class_def(d,type);
 if(!cls||(u32(cls+4)&0x600))return 0;
 return add(out,"r[%u]={types:[",dest)&&plain_class(d,type,out,b->suspend!=NULL)&&add(out,"],fields:Object.create(null)};");
}

static int emit_field(const Dex *d,Out *out,unsigned op,unsigned value,unsigned obj,unsigned ref,unsigned regs){
 if(ref>=d->nf)return 0;
 const uint8_t *f=d->b+d->fo+8*ref;
 unsigned owner=u16(f),type=u16(f+2),kind=(op-0x52)%7;
 Member member;
 if(!resolve(d,owner,ref,1,&member)||(member.flags&(8|0x40)))return 0;
 static const char *const types[]={"I","J",NULL,"Z","B","C","S"};
 size_t len;uint32_t units;
 const uint8_t *desc=string(d,type_string(d,type),&len,&units);
 if(!desc||!len||(kind==2?desc[0]!='L':(!type_eq(d,type,types[kind])&&(kind!=0||!type_eq(d,type,"F")))))return 0;
 if(kind==1&&value+1>=regs)return 0;
 add(out,"{const f=fields(r[%u],%u);",obj,owner);
 unsigned id=member.id;
 if(op<0x59){
  if(kind==1)add(out,"const v=f[%u];r[%u]=v?v[0]:0;r[%u]=v?v[1]:0;",id,value,value+1);
  else add(out,"r[%u]=f[%u]??0;",value,id);
 }else{
  static const char *const fmt[]={"f[%u]=r[%u]|0;",NULL,"f[%u]=r[%u];","f[%u]=r[%u]&1;",
   "f[%u]=(r[%u]<<24)>>24;","f[%u]=r[%u]&65535;","f[%u]=(r[%u]<<16)>>16;"};
  if(kind==1)add(out,"f[%u]=[r[%u]|0,r[%u]|0];",id,value,value+1);
  else add(out,fmt[kind],id,value);
 }
 return add(out,"}");
}

static int append_type(const Dex *d,unsigned type,char **pos,char *end){
 size_t n;uint32_t units;
 const uint8_t *str=string(d,type_string(d,type),&n,&units);
 if(!str||!n||n>=(size_t)(end-*pos))return 0;
 if(n==1){if(!strchr("IFZBCSJV",*str))return 0;}
 else if(n<3||str[0]!='L'||str[n-1]!=';'||memchr(str,';',n-1))return 0;
 memcpy(*pos,str,n);*pos+=n;return 1;
}
static int signature(const Dex *d,unsigned id,char buf[DESCRIPTOR_LIMIT],unsigned *argc){
 unsigned proto_id=u16(d->b+d->mo+8*id+2);
 if(proto_id>=d->np)return 0;
 const uint8_t *pr=d->b+d->po+12*proto_id;
 unsigned off=u32(pr+8),count=0;
 if(off){if(!range(d,off,4))return 0;count=u32(d->b+off);}
 if(count>32||(off&&!range(d,(size_t)off+4,2*count)))return 0;
 char *p=buf,*end=buf+DESCRIPTOR_LIMIT;
 *p++='(';
 for(unsigned i=0;i<count;i++){
  unsigned type=u16(d->b+off+4+2*i);
  if(type_eq(d,type,"V")||!append_type(d,type,&p,end-2))return 0;
 }
 *p++=')';
 if(!append_type(d,u32(pr+4),&p,end))return 0;
 *p=0;*argc=count;return 1;
}

static int emit_property(const Dex *d,const Bundle *b,Out *out,unsigned owner,unsigned name,
                         const char *sig,unsigned receiver,const uint8_t *ins,unsigned regs,unsigned width){
 for(size_t i=0;i<b->property_count;i++){
  const DexProperty *p=b->properties+i;
  if(strncmp(sig,"()",2)||strcmp(sig+2,p->result)||!type_eq(d,owner,p->owner)||!eq(d,name,p->method))continue;
  if(!*p->property||strspn(p->property,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=strlen(p->property))return 0;
  add(out,"{const obj=r[%u];const prop=obj&&Object.getOwnPropertyDescriptor(obj,'%s');"
          "if(!prop||!('value' in prop))throw Error('Missing model property');const v=prop.value;",receiver,p->property);
  char t=p->result[0];
  const char *check=t=='J'?"typeof v==='bigint'":t=='F'?"typeof v==='number'":
   !strcmp(p->result,"Ljava/lang/String;")?"v===null||typeof v==='string'":
   t=='L'?"v===null||typeof v==='object'":NULL;
  if(!check)return 0;
  add(out,"if(!(%s))throw Error('Model property type');",check);
  if(width==4){
   unsigned dst=ins[7];
   if(dst>=regs||ins[6]!=(t=='J'?0x0b:t=='L'?0x0c:0x0a))return 0;
   if(t=='J'){
    if(dst+1>=regs)return 0;
    add(out,"r[%u]=Number(BigInt.asIntN(32,v));r[%u]=Number(BigInt.asIntN(32,v>>32n));",dst,dst+1);
   }else add(out,t=='F'?"r[%u]=bits(v);":"r[%u]=v??0;",dst);
  }
  return add(out,"}");
 }
 return 0;
}

static int emit_call(const Dex *d,Bundle *b,Out *out,unsigned caller,const uint8_t *ins,
                     unsigned regs,unsigned outs,unsigned width){
 unsigned ref=u16(ins+2),packed=u16(ins+4);
 if(ref>=d->nm)return 0;
 int ranged=ins[0]>=0x74;
 unsigned kind=ranged?ins[0]-0x74:ins[0]-0x6e;
 unsigned words=ranged?ins[1]:ins[1]>>4;
 if(words>outs||words>65||(!ranged&&words>5)||(!words&&kind!=3))return 0;
 unsigned args[65];
 for(unsigned i=0;i<words;i++){
  args[i]=ranged?packed+i:i==4?ins[1]&15:(packed>>(4*i))&15;
  if(args[i]>=regs)return 0;
 }
 char sig[DESCRIPTOR_LIMIT];unsigned argc;
 if(!signature(d,ref,sig,&argc))return 0;
 const uint8_t *m=d->b+d->mo+8*ref;
 unsigned owner=u16(m),name=u32(m+4);
 if(b->suspend){
  if(kind==4&&words==2&&type_eq(d,owner,b->suspend->owner)&&eq(d,name,b->suspend->method)&&
     !strcmp(sig,"(Lkotlin/coroutines/Continuation;)Ljava/lang/Object;")){
   if(width!=4||ins[6]!=0x0c||ins[7]>=regs)return 0;
   return add(out,"if(!endpoints.has(r[%u])||pending)throw Error('DEX suspend receiver');"
              "pending={receiver:r[%u],frame:r[%u]};r[%u]=marker;",args[0],args[0],args[1],ins[7]);
  }
  if(kind==3&&!words&&type_eq(d,owner,"Lkotlin/coroutines/intrinsics/IntrinsicsKt;")&&
     eq(d,name,"getCOROUTINE_SUSPENDED")&&!strcmp(sig,"()Ljava/lang/Object;"))
   return width==4&&ins[6]==0x0c&&ins[7]<regs&&add(out,"r[%u]=marker;",ins[7]);
  if(kind==3&&words==1&&width==3&&type_eq(d,owner,"Lkotlin/ResultKt;")&&eq(d,name,"throwOnFailure")&&
     !strcmp(sig,"(Ljava/lang/Object;)V"))return add(out,"if(r[%u]?.[failure])throw r[%u].error;",args[0],args[0]);
  if(kind==2&&words==2&&width==3&&type_eq(d,owner,"Ljava/lang/IllegalStateException;")&&
     eq(d,name,"<init>")&&!strcmp(sig,"(Ljava/lang/String;)V"))return add(out,"r[%u].message=r[%u];",args[0],args[1]);
  if(kind==2&&words==2&&width==3&&type_eq(d,owner,"Lkotlin/coroutines/jvm/internal/ContinuationImpl;")&&
     eq(d,name,"<init>")&&!strcmp(sig,"(Lkotlin/coroutines/Continuation;)V")){
   unsigned type=u16(d->b+d->mo+8*caller);const uint8_t *cls=class_def(d,type);
   if(!cls||u32(cls+8)!=owner)return 0;
   for(unsigned i=0;i<d->nm;i++){
    const uint8_t *m=d->b+d->mo+8*i;unsigned n;
    if(u16(m)==type&&eq(d,u32(m+4),"invokeSuspend")&&proto(d,u16(m+2),"(Ljava/lang/Object;)Ljava/lang/Object;",&n))
     return enqueue(b,i)&&add(out,"r[%u].parent=r[%u];r[%u].resumeId=%u;",args[0],args[1],args[0],i);
   }
   return 0;
  }
 }
 if(type_eq(d,owner,"Ljava/lang/StringBuilder;")){
  if(!words)return 0;
  add(out,"{const s=r[%u];if(!s||s.builder!==true)throw Error('DEX builder');",args[0]);
  if(kind==2&&words==1&&width==3&&eq(d,name,"<init>")&&!strcmp(sig,"()V"))return add(out,"s.text='';}");
  if(kind!=0)return 0;
  add(out,"if(s.text===null)throw Error('Uninitialized StringBuilder');");
  int append=words==2&&eq(d,name,"append")&&!strcmp(sig,"(Ljava/lang/String;)Ljava/lang/StringBuilder;");
  if(append)add(out,"const x=r[%u];if(x!==0&&typeof x!=='string')throw Error('DEX String');s.text+=x===0?'null':x;",args[1]);
  else if(words!=1||!eq(d,name,"toString")||strcmp(sig,"()Ljava/lang/String;"))return 0;
  if(width==4){
   if(ins[6]!=0x0c||ins[7]>=regs)return 0;
   add(out,"r[%u]=%s;",ins[7],append?"s":"s.text");
  }
  return add(out,"}");
 }
 if(kind==4)return words==1&&emit_property(d,b,out,owner,name,sig,args[0],ins,regs,width);
 /* Kotlin emits getClass() with an unused result as a null check. */
 if(kind==0&&words==1&&width==3&&type_eq(d,owner,"Ljava/lang/Object;")&&eq(d,name,"getClass")&&!strcmp(sig,"()Ljava/lang/Class;"))
  return add(out,"if(r[%u]===0)throw Error('DEX null receiver');",args[0]);
 if(type_eq(d,owner,"Ljava/lang/Object;")&&eq(d,name,"<init>")&&!strcmp(sig,"()V"))
  return kind==2&&words==1&&width==3&&add(out,"fields(r[%u],%u);",args[0],owner);
 unsigned caller_type=u16(d->b+d->mo+8*caller),start=owner;
 const uint8_t *cls=class_def(d,caller_type);
 if(kind==1){
  if(!cls||caller_type==owner||!extends_type(d,caller_type,owner))return 0;
  start=u32(cls+8);
 }
 Member target={0};
 /* An Android base class can be absent while the APK supplies every concrete
  * implementation. Only allow virtual dispatch in that case. The emitted
  * switch lists known receiver types and has a throwing default. */
 if(class_def(d,start)||kind!=0){
  if(!resolve(d,start,ref,0,&target)||!!(target.flags&8)!=(kind==3))return 0;
 }
 if(kind==2&&target.id!=ref)return 0;
 if(kind==3&&owner!=caller_type&&!plain_class(d,owner,NULL,b->suspend!=NULL))return 0;
 if((kind==0||kind==1)&&(target.flags&(2|0x10000)))return 0;
 if(kind==2&&!(target.flags&(2|0x10000)))return 0;
 if(kind==3&&eq(d,name,"<clinit>"))return 0;
 add(out,"{");
 if(kind!=3)add(out,"fields(r[%u],%u);",args[0],owner);
 if(kind==0){
  /* Closed-world virtual dispatch over concrete subclasses in this DEX. */
  add(out,"let fn;switch(r[%u].types[0]){",args[0]);
  unsigned cases=0;
  for(unsigned i=0;i<d->nc;i++){
   if(++b->work>65536)return 0;
   const uint8_t *sub=d->b+d->co+32*i;
   unsigned type=u32(sub);
   if((u32(sub+4)&0x600)||!extends_type(d,type,owner))continue;
   Member impl;
   if(!resolve(d,type,ref,0,&impl)||(impl.flags&(8|2))||!impl.code||!enqueue(b,impl.id))return 0;
   add(out,"case %u:fn=m[%u];break;",type,impl.id);cases++;
  }
  if(!cases)return 0;
  add(out,"default:throw Error('DEX virtual receiver');}");
 }else{
  if(!target.code||!enqueue(b,target.id))return 0;
  add(out,"const fn=m[%u];",target.id);
 }
 add(out,"const v=fn(");
 unsigned index=0;
 if(kind!=3){add(out,"r[%u]",args[0]);index++;}
 const char *p=sig+1;
 while(*p!=')'){
  if(index>=words)return 0;
  if(index)add(out,",");
  if(*p=='J'){
   if(index+1>=words||args[index]+1!=args[index+1])return 0;
   add(out,"((BigInt(r[%u]|0)<<32n)|BigInt(r[%u]>>>0))",args[index+1],args[index]);
   index+=2;
  }else{
   add(out,*p=='F'?"float(r[%u])":"r[%u]",args[index++]);if(*p=='L')p=strchr(p,';');
  }
  p++;
 }
 if(index!=words)return 0;
 add(out,");");
 if(width==4){
  unsigned dst=ins[7];char ret=p[1];
  unsigned expected=ret=='J'?0x0b:ret=='L'?0x0c:0x0a;
  if(ret=='V'||ins[6]!=expected||dst>=regs||(ret=='J'&&dst+1>=regs))return 0;
  if(ret=='J')add(out,"r[%u]=Number(BigInt.asIntN(32,v));r[%u]=Number(BigInt.asIntN(32,v>>32n));",dst,dst+1);
  else add(out,ret=='F'?"r[%u]=bits(v);":"r[%u]=v??0;",dst);
 }
 return add(out,"}");
}
