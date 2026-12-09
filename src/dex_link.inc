/* Private linker for the method emitter. All identifiers in emitted JS are
 * numeric DEX IDs. No APK-supplied names are interpolated as JS source. */
#define METHOD_LIMIT 96
#define HIERARCHY_LIMIT 48
#define DESCRIPTOR_LIMIT 1024
typedef struct {uint32_t type,parent,method;unsigned planning;} InitClass;
typedef struct {
 unsigned ids[METHOD_LIMIT],count,work;
 const DexProperty *properties;size_t property_count;const DexSuspendPoint *suspend;
 const DexHostBinding *bindings;size_t binding_count;
 InitClass inits[METHOD_LIMIT];unsigned init_count;
 unsigned trusted_profile;
 const DexHostCallback *callbacks;size_t callback_count;
 uint32_t callback_mask;
} Bundle;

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
 uint32_t count[4];unsigned found=0;
 for(unsigned i=0;i<4;i++)if(!leb(d,&p,&count[i])||count[i]>65536)return -1;
 for(unsigned group=0;group<4;group++){
  unsigned id=0;
  for(unsigned i=0;i<count[group];i++){
   uint32_t delta,flags,code=0;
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

/* Resolve the public instance entry from the actual manifest class.
 * Do not skip an overriding abstract or malformed declaration. */
static int stateless_entry(const Dex *d,const char *cls,const char *name,const char *sig,
                           uint32_t *root,uint32_t *entry,uint32_t *flags,unsigned *argc){
 unsigned type=UINT32_MAX;
 for(unsigned i=0;i<d->nt;i++)if(type_eq(d,i,cls)){
  if(type!=UINT32_MAX)return 0;type=i;
 }
 const uint8_t *start=class_def(d,type);
 if(!start||(u32(start+4)&0x600)||name[0]=='<')return 0;
 *root=type;
 for(unsigned depth=0;depth<HIERARCHY_LIMIT;depth++){
  const uint8_t *c=class_def(d,type);if(!c)return 0;
  for(unsigned i=0;i<d->nm;i++){
   const uint8_t *m=d->b+d->mo+8*i;unsigned n;
   if(u16(m)!=type||!eq(d,u32(m+4),name)||!proto(d,u16(m+2),sig,&n))continue;
   Member member;int status=declared(d,c,i,0,&member,NULL);
   if(status<0)return 0;if(!status)continue;
   if(!(member.flags&1)||(member.flags&(2|8|0x400))||!member.code)return 0;
   *entry=member.id;*flags=member.flags;*argc=n;return 1;
  }
  type=u32(c+8);
 }
 return 0;
}
static int emit_stateless_receiver(const Dex *d,Out *out,unsigned type){
 if(!add(out,"const receiver={types:["))return 0;
 unsigned seen[HIERARCHY_LIMIT],count=0;
 for(;count<HIERARCHY_LIMIT;count++){
  if(type>=d->nt)return 0;
  for(unsigned i=0;i<count;i++)if(seen[i]==type)return 0;
  seen[count]=type;
  if(!add(out,"%s%u",count?",":"",type))return 0;
  const uint8_t *cls=class_def(d,type);
  if(!cls)return add(out,"],fields:null};");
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

static const DexHostBinding *host_binding(const Dex *d,const Bundle *b,unsigned kind,unsigned owner,
                                        uint32_t member,const char *sig){
 for(size_t i=0;i<b->binding_count;i++){
  const DexHostBinding *h=b->bindings+i;
  if(h->kind==kind&&(!(kind&DEX_HOST_PROFILE)||b->trusted_profile)&&h->owner&&h->function&&type_eq(d,owner,h->owner)&&
     (member==UINT32_MAX?!h->member:h->member&&eq(d,member,h->member))&&
     (sig?h->signature&&!strcmp(sig,h->signature):!h->signature))return h;
 }
 return NULL;
}

static int external_type(const Dex *d,const Bundle *b,unsigned type){
 return !class_def(d,type)&&host_binding(d,b,DEX_HOST_TYPE,type,UINT32_MAX,NULL)!=NULL;
}
static int interfaces_supported(const Dex *d,const Bundle *b,const uint8_t *cls){
 unsigned off=u32(cls+12);if(!off)return 1;
 if(!range(d,off,4))return 0;unsigned n=u32(d->b+off);
 if(n>64||!range(d,(size_t)off+4,2*n))return 0;
 for(unsigned i=0;i<n;i++)if(!external_type(d,b,u16(d->b+off+4+2*i)))return 0;
 return 1;
}
/* Plan class initialization along the APK superclass chain. Reject encoded
 * static values and external superclass initialization unless modeled. */
static int plan_init(const Dex *d,Bundle *b,unsigned type){
 if(type_eq(d,type,"Ljava/lang/Object;")||type_eq(d,type,"Ljava/lang/Enum;")||
    (b->suspend&&type_eq(d,type,"Lkotlin/coroutines/jvm/internal/ContinuationImpl;"))||external_type(d,b,type))return 1;
 const uint8_t *cls=class_def(d,type);
 if(!cls||u32(cls+28)||!interfaces_supported(d,b,cls))return 0;
 for(unsigned i=0;i<b->init_count;i++)if(b->inits[i].type==type)return !b->inits[i].planning;
 if(b->init_count==METHOD_LIMIT)return 0;
 unsigned index=b->init_count++;
 InitClass *in=b->inits+index;
 *in=(InitClass){type,UINT32_MAX,UINT32_MAX,1};
 unsigned parent=u32(cls+8);
 if(!plan_init(d,b,parent))return 0;
 if(class_def(d,parent))in->parent=parent;
 int has=0;if(declared(d,cls,0,0,NULL,&has)<0)return 0;
 if(has){
  for(unsigned i=0;i<d->nm;i++){
   const uint8_t *m=d->b+d->mo+8*i;unsigned n;
   if(u16(m)==type&&eq(d,u32(m+4),"<clinit>")&&proto(d,u16(m+2),"()V",&n)){
    Member f;
    if(in->method!=UINT32_MAX||declared(d,cls,i,0,&f,NULL)!=1||!(f.flags&8)||!f.code||!enqueue(b,i))return 0;
    in->method=i;
   }
  }
  if(in->method==UINT32_MAX)return 0;
 }
 in->planning=0;return 1;
}
static int plain_class(const Dex *d,const Bundle *b,unsigned type,Out *lineage,int coroutine){
 for(unsigned depth=0;depth<HIERARCHY_LIMIT;depth++){
  if(lineage&&!add(lineage,"%s%u",depth?",":"",type))return 0;
  if(type_eq(d,type,"Ljava/lang/Object;")||type_eq(d,type,"Ljava/lang/Enum;")||external_type(d,b,type))return 1;
  if(coroutine&&type_eq(d,type,"Lkotlin/coroutines/jvm/internal/ContinuationImpl;"))return 1;
  const uint8_t *cls=class_def(d,type);
  if(!cls||!interfaces_supported(d,b,cls))return 0;
  type=u32(cls+8);
 }
 return 0;
}
static int emit_callback(const Dex *d,Bundle *b,Out *o,const DexHostCallback *cb);
static int plan_callbacks(const Dex *d,Bundle *b,unsigned type){
 for(size_t i=0;i<b->callback_count;i++){
  const DexHostCallback *cb=b->callbacks+i;
  if((b->callback_mask&(UINT32_C(1)<<i))||!type_eq(d,type,cb->owner))continue;
  uint32_t root,id,flags;unsigned argc;
  if(!stateless_entry(d,cb->owner,cb->method,cb->signature,&root,&id,&flags,&argc)||!enqueue(b,id))return 0;
  b->callback_mask|=UINT32_C(1)<<i;
 }
 return 1;
}
static int emit_new(const Dex *d,Bundle *b,Out *out,unsigned dest,unsigned type){
 if(type_eq(d,type,"Ljava/lang/IllegalStateException;"))
  return add(out,"r[%u]=javaError('IllegalStateException');",dest);
 if(type_eq(d,type,"Ljava/lang/StringBuilder;"))
  return add(out,"r[%u]={builder:true,text:null};",dest);
 if(!class_def(d,type)){
  const DexHostBinding *h=host_binding(d,b,DEX_HOST_NEW,type,UINT32_MAX,NULL);
  return h&&add(out,"r[%u]=(%s)();",dest,h->function);
 }
 const uint8_t *cls=class_def(d,type);
 if(!cls||(u32(cls+4)&0x600)||!plan_init(d,b,type)||!plan_callbacks(d,b,type))return 0;
 return add(out,"init(%u);r[%u]={types:[",type,dest)&&plain_class(d,b,type,out,b->suspend!=NULL)&&add(out,"],fields:Object.create(null)};");
}
/* One-dimensional int and reference arrays. The type ID and element type
 * are derived from DEX, never from JS supplied by the extension. */
static int array_type(const Dex *d,unsigned type,unsigned *kind,unsigned *component){
 size_t n;uint32_t units;
 const uint8_t *s=string(d,type_string(d,type),&n,&units);
 if(!s||n<2||s[0]!='[')return 0;
 if(n==2&&s[1]=='I'){*kind=0;*component=type;return 1;}
 if(s[1]!='L'||s[n-1]!=';')return 0;
 for(unsigned i=0;i<d->nt;i++){
  size_t len;uint32_t u;
  const uint8_t *t=string(d,type_string(d,i),&len,&u);
  if(!t||len!=n-1||memcmp(t,s+1,len))continue;
  *component=i;
  if(type_eq(d,i,"Ljava/lang/String;"))*kind=1;
  else if(type_eq(d,i,"Ljava/lang/Object;"))*kind=2;
  else if(type_eq(d,i,"Ljava/lang/Enum;"))*kind=4;
  else if(class_def(d,i))*kind=3;
  else if(type_eq(d,i,"Lkotlin/Pair;"))*kind=5;
  else if(type_eq(d,i,"Leu/kanade/tachiyomi/source/model/UpdateStrategy;"))*kind=6;
  else if(type_eq(d,i,"Ljava/lang/StackTraceElement;"))*kind=7;
  else if(type_eq(d,i,"Lkotlin/Lazy;"))*kind=8;
  else return 0;
  return 1;
 }
 return 0;
}
static int emit_array_new(const Dex *d,Out *o,unsigned a,unsigned len,unsigned type){
 unsigned kind,component;
 return array_type(d,type,&kind,&component)&&add(o,"r[%u]=makeArray(%u,%u,r[%u]|0);",a,kind,component,len);
}
static int emit_array_filled(const Dex *d,Out *o,const uint8_t *ins,unsigned regs,unsigned outs,unsigned w){
 unsigned kind,component,type=u16(ins+2),packed=u16(ins+4),ranged=ins[0]==0x25;
 unsigned count=ranged?ins[1]:ins[1]>>4;
 /* filled-new-array has its own register operands, not an invoke frame. */
 (void)outs;
 if((!ranged&&count>5)||!array_type(d,type,&kind,&component)||
    (w!=3&&w!=4)||(w==4&&(ins[6]!=0x0c||ins[7]>=regs)))return 0;
 add(o,"{const a=makeArray(%u,%u,%u);",kind,component,count);
 for(unsigned i=0;i<count;i++){
  unsigned r=ranged?packed+i:i==4?ins[1]&15:(packed>>(4*i))&15;
  if(r>=regs)return 0;
  add(o,"arrSet(a,%u,r[%u],%u);",i,r,kind!=0);
 }
 if(w==4)add(o,"r[%u]=a;",ins[7]);
 return add(o,"}");
}
static int emit_host_cast(const Dex *d,const Bundle *b,Out *o,unsigned op,unsigned a,unsigned value,unsigned type){
 unsigned kind,component;
 if(array_type(d,type,&kind,&component)){
  add(o,"{const v=r[%u];const meta=arrays.get(v);const ok=!!meta&&(meta.kind===%u&&meta.type===%u||%u===2&&meta.kind!==0);",value,kind,component,kind);
  return op==0x20?add(o,"r[%u]=Number(ok);}",a):add(o,"if(v!==0&&!ok)throw Error('DEX array cast');}");
 }
 const DexHostBinding *h=host_binding(d,b,DEX_HOST_CAST,type,UINT32_MAX,NULL);
 if(!h)return 0;
 if(op==0x20)return add(o,"r[%u]=Number((%s)(r[%u]));",a,h->function,value);
 return add(o,"if(r[%u]!==0&&!(%s)(r[%u]))throw Error('DEX host cast');",a,h->function,value);
}
static int emit_static(const Dex *d,Bundle *b,Out *o,unsigned op,unsigned reg,unsigned ref){
 if(ref>=d->nf)return 0;
 const uint8_t *f=d->b+d->fo+8*ref;unsigned owner=u16(f),type=u16(f+2),kind=(op-0x60)%7;
 size_t n;uint32_t units;
 const uint8_t *desc=string(d,type_string(d,type),&n,&units);
 static const char *const types[]={"I",NULL,NULL,"Z","B","C","S"};
 if(!desc||!n||kind==1||(kind==2?(desc[0]!='L'&&desc[0]!='['):
    (!type_eq(d,type,types[kind])&&(kind!=0||!type_eq(d,type,"F")))))return 0;
 if(!class_def(d,owner)){
  if(op>=0x67||n>=DESCRIPTOR_LIMIT)return 0;
  char sig[DESCRIPTOR_LIMIT];memcpy(sig,desc,n);sig[n]=0;
  const DexHostBinding *h=host_binding(d,b,DEX_HOST_SGET,owner,u32(f+4),sig);
  return h&&add(o,"r[%u]=(%s)()??0;",reg,h->function);
 }
 Member m;
 if(!resolve(d,owner,ref,1,&m)||!(m.flags&8)||(m.flags&0x40))return 0;
 unsigned declared_owner=u16(d->b+d->fo+8*m.id);
 if(op<0x67&&n<DESCRIPTOR_LIMIT){
  char sig[DESCRIPTOR_LIMIT];memcpy(sig,desc,n);sig[n]=0;
  const DexHostBinding *h=host_binding(d,b,DEX_HOST_PROFILE|DEX_HOST_SGET,declared_owner,u32(f+4),sig);
  if(h)return (m.flags&16)&&add(o,"r[%u]=(%s)()??0;",reg,h->function);
 }
 if(!plan_init(d,b,declared_owner))return 0;
 add(o,"init(%u);",declared_owner);
 if(op<0x67)return add(o,"r[%u]=statics[%u]??0;",reg,m.id);
 static const char *const fmt[]={"statics[%u]=r[%u]|0;",NULL,"statics[%u]=r[%u];","statics[%u]=r[%u]&1;",
   "statics[%u]=(r[%u]<<24)>>24;","statics[%u]=r[%u]&65535;","statics[%u]=(r[%u]<<16)>>16;"};
 return add(o,fmt[kind],m.id,reg);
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
 if(!desc||!len||(kind==2?(desc[0]!='L'&&desc[0]!='['):(!type_eq(d,type,types[kind])&&(kind!=0||!type_eq(d,type,"F")))))return 0;
 if(kind==1&&value+1>=regs)return 0;
 add(out,"{const f=fieldAccess(r[%u],%u,%u);",obj,owner,member.id);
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
 /* DEX strings are NUL terminated by string(). */
 if(descriptor_len((const char*)str,1)!=n)return 0;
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

static int call_arguments(Out *o,const char *sig,unsigned kind,const unsigned *args,unsigned words){
 unsigned index=0;
 if(kind!=3){add(o,"r[%u]",args[0]);index++;}
 for(const char *p=sig+1;*p!=')';p++){
  if(index>=words)return 0;
  if(index)add(o,",");
  if(*p=='J'){
   if(index+1>=words||args[index]+1!=args[index+1])return 0;
   add(o,"((BigInt(r[%u]|0)<<32n)|BigInt(r[%u]>>>0))",args[index+1],args[index]);
   index+=2;
  }else{
   add(o,*p=='F'?"float(r[%u])":"r[%u]",args[index++]);
   if(reference_kind(*p))p+=descriptor_len(p,0)-1;
  }
 }
 return index==words&&add(o,");");
}
static int call_result(Out *o,const char *sig,const uint8_t *ins,unsigned regs,unsigned w){
 if(w!=4)return 1;
 unsigned dst=ins[7];char ret=return_kind(sig);
 unsigned expected=ret=='J'?0x0b:reference_kind(ret)?0x0c:0x0a;
 if(ret=='V'||ins[6]!=expected||dst>=regs||(ret=='J'&&dst+1>=regs))return 0;
 if(ret=='J')return add(o,"r[%u]=Number(BigInt.asIntN(32,v));r[%u]=Number(BigInt.asIntN(32,v>>32n));",dst,dst+1);
 return add(o,ret=='F'?"r[%u]=bits(v);":"r[%u]=v??0;",dst);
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
  if(b->suspend->owner&&kind==4&&words==2&&type_eq(d,owner,b->suspend->owner)&&eq(d,name,b->suspend->method)&&
     !strcmp(sig,"(Lkotlin/coroutines/Continuation;)Ljava/lang/Object;")){
   if(width!=4||ins[6]!=0x0c||ins[7]>=regs)return 0;
   return add(out,"if(!endpoints.has(r[%u])||pending)throw Error('DEX suspend receiver');"
              "pending={receiver:r[%u],frame:r[%u]};r[%u]=marker;",args[0],args[0],args[1],ins[7]);
  }
  if(kind==3&&!words&&type_eq(d,owner,"Lkotlin/coroutines/intrinsics/IntrinsicsKt;")&&
     eq(d,name,"getCOROUTINE_SUSPENDED")&&!strcmp(sig,"()Ljava/lang/Object;"))
   return width==3||(width==4&&ins[6]==0x0c&&ins[7]<regs&&add(out,"r[%u]=marker;",ins[7]));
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
     return enqueue(b,i)&&add(out,"continuationFrames.add(r[%u]);r[%u].parent=r[%u];r[%u].resumeId=%u;",args[0],args[0],args[1],args[0],i);
   }
   return 0;
  }
 }
 if(type_eq(d,owner,"Ljava/lang/Enum;")){
  if(kind==2&&words==3&&width==3&&eq(d,name,"<init>")&&!strcmp(sig,"(Ljava/lang/String;I)V"))
   return add(out,"{const v=r[%u],n=r[%u],ord=r[%u];fields(v,%u);if(enums.has(v)||typeof n!=='string'||!Number.isInteger(ord)||ord<0)throw Error('DEX enum');enums.set(v,{name:n,ordinal:ord});}",args[0],args[1],args[2],owner);
  if(kind==0&&words==1&&eq(d,name,"ordinal")&&!strcmp(sig,"()I")){
   if(width==4&&(ins[6]!=0x0a||ins[7]>=regs))return 0;
   if(width==4)return add(out,"r[%u]=enumOrdinal(r[%u]);",ins[7],args[0]);
   return add(out,"enumOrdinal(r[%u]);",args[0]);
  }
 }
 /* Application-controlled exact external descriptor bindings. */
 {
  const DexHostBinding *h=host_binding(d,b,kind|DEX_HOST_PROFILE,owner,name,sig);
  if(!h&&!class_def(d,owner))h=host_binding(d,b,kind,owner,name,sig);
  if(h){
   if(!add(out,"{const v=(%s)(",h->function)||!call_arguments(out,sig,kind,args,words)||
      !call_result(out,sig,ins,regs,width))return 0;
   return add(out,"}");
  }
 }
 if(b->suspend&&kind==2&&words==3&&width==3&&type_eq(d,owner,"Lkotlin/coroutines/jvm/internal/SuspendLambda;")&&
    eq(d,name,"<init>")&&!strcmp(sig,"(ILkotlin/coroutines/Continuation;)V"))
  return add(out,"{const v=r[%u];if(r[%u]!==1&&r[%u]!==2)throw Error('SuspendLambda arity');continuationFrames.add(v);v.parent=r[%u];}",args[0],args[1],args[1],args[2]);
 if(type_eq(d,owner,"Ljava/lang/StringBuilder;")){
  if(!words)return 0;
  add(out,"{const s=r[%u];if(!s||s.builder!==true)throw Error('DEX builder');",args[0]);
  if(kind==2&&words==1&&width==3&&eq(d,name,"<init>")&&!strcmp(sig,"()V"))return add(out,"s.text='';}");
  if(kind==2&&words==2&&width==3&&eq(d,name,"<init>")&&!strcmp(sig,"(Ljava/lang/String;)V"))return add(out,"if(typeof r[%u]!=='string')throw Error('StringBuilder argument');s.text=r[%u];}",args[1],args[1]);
  if(kind!=0)return 0;
  add(out,"if(s.text===null)throw Error('Uninitialized StringBuilder');");
  int append=words==2&&eq(d,name,"append")&&!strcmp(sig,"(Ljava/lang/String;)Ljava/lang/StringBuilder;");
  if(append)add(out,"const x=r[%u];if(x!==0&&typeof x!=='string')throw Error('DEX String');s.text+=x===0?'null':x;",args[1]);
  else if(words==2&&eq(d,name,"append")&&!strcmp(sig,"(C)Ljava/lang/StringBuilder;")){
   append=1;add(out,"s.text+=String.fromCharCode(r[%u]&65535);",args[1]);
  }
  else if(words==2&&eq(d,name,"append")&&!strcmp(sig,"(I)Ljava/lang/StringBuilder;")){
   append=1;add(out,"s.text+=String(r[%u]|0);",args[1]);
  }
  else if(words==2&&eq(d,name,"append")&&!strcmp(sig,"(Ljava/lang/Object;)Ljava/lang/StringBuilder;")){
   append=1;add(out,"const x=r[%u];if(x===0)s.text+='null';else if(typeof x==='string')s.text+=x;else if(hostIs(x,'number'))s.text+=String(x.value);else throw Error('Unsupported StringBuilder object');",args[1]);
  }
  else if(words!=1||!eq(d,name,"toString")||strcmp(sig,"()Ljava/lang/String;"))return 0;
  if(width==4){
   if(ins[6]!=0x0c||ins[7]>=regs)return 0;
   add(out,"r[%u]=%s;",ins[7],append?"s":"s.text");
  }
  return add(out,"}");
 }
 if(kind==4)return words==1&&emit_property(d,b,out,owner,name,sig,args[0],ins,regs,width);
 if(kind==0&&words==1&&type_eq(d,owner,"Ljava/lang/Object;")&&eq(d,name,"clone")&&!strcmp(sig,"()Ljava/lang/Object;")){
  if(width!=4||ins[6]!=0x0c||ins[7]>=regs)return 0;
  return add(out,"{const a=arrMeta(r[%u]),v=makeArray(a.kind,a.type,a.items.length);arrValues(v).splice(0,a.items.length,...a.items);r[%u]=v;}",args[0],ins[7]);
 }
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
 if(kind==3){
  unsigned declared_owner=u16(d->b+d->mo+8*target.id);
  if(!plan_init(d,b,declared_owner)||!add(out,"init(%u);",declared_owner))return 0;
 }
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
 if(!call_arguments(out,sig,kind,args,words)||!call_result(out,sig,ins,regs,width))return 0;
 return add(out,"}");
}

static int emit_profile_seeds(const Dex *d,Bundle *b,Out *out,unsigned root_type){
 if(!b->trusted_profile)return 1;
 for(unsigned i=0;i<d->nf;i++){
  const uint8_t *f=d->b+d->fo+8*i;unsigned owner=u16(f),type=u16(f+2);
  if(!extends_type(d,root_type,owner))continue;
  size_t n;uint32_t units;const uint8_t *desc=string(d,type_string(d,type),&n,&units);
  if(!desc||n>=DESCRIPTOR_LIMIT)continue;
  char sig[DESCRIPTOR_LIMIT];memcpy(sig,desc,n);sig[n]=0;
  const DexHostBinding *h=host_binding(d,b,DEX_HOST_SEED|DEX_HOST_PROFILE,owner,u32(f+4),sig);
  if(!h)continue;
  Member field;if(!resolve(d,owner,i,1,&field)||(field.flags&8))return 0;
  if(!add(out,"if(!receiver.fields)receiver.fields=Object.create(null);receiver.fields[%u]=(%s)();",field.id,h->function))return 0;
 }
 return 1;
}
static int emit_callback(const Dex *d,Bundle *b,Out *o,const DexHostCallback *cb){
 if(!cb->key||!*cb->key||strspn(cb->key,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=strlen(cb->key))return 0;
 uint32_t type,id,flags;unsigned argc;
 if(!stateless_entry(d,cb->owner,cb->method,cb->signature,&type,&id,&flags,&argc)||!enqueue(b,id))return 0;
 return add(o,"registerCallback('%s',%u,%u);",cb->key,type,id);
}
