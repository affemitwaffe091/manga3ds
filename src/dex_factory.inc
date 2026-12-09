/* Narrow, fail-closed discovery of straight-line R8 factory lists.
 * Tracks direct allocation, aliases, byte selectors or no-argument
 * constructors, and bounded reference arrays returned by listOf.
 * Full constructor state is NOT initialized. This is metadata discovery
 * only; the compiler still emits the original getter bytecode. */
typedef struct {unsigned type,field;int value;} FactoryObject;
static int factory_copy(const Dex *d,unsigned string_id,char *out,size_t cap){
 size_t n;uint32_t units;const uint8_t *s=string(d,string_id,&n,&units);
 if(!s||!n||n>=cap||units!=n)return 0;
 for(size_t i=0;i<n;i++)if(s[i]<33||s[i]>126)return 0;
 memcpy(out,s,n);out[n]=0;return 1;
}
static int factory_constructor(const Dex *d,unsigned type,unsigned method,int has_byte,unsigned *field){
 if(method>=d->nm)return 0;
 const uint8_t *m=d->b+d->mo+8*method;unsigned args,owner=u16(m);
 if(!extends_type(d,type,owner)||!eq(d,u32(m+4),"<init>")||
    !proto(d,u16(m+2),has_byte?"(B)V":"()V",&args))return 0;
 const uint8_t *cls=class_def(d,owner);Member ctor;
 if(!cls||declared(d,cls,method,0,&ctor,NULL)!=1||ctor.id!=method||
    (ctor.flags&(8|0x100|0x400))||!range(d,ctor.code,16))return 0;
 *field=UINT32_MAX;
 if(!has_byte)return 1;
 if(type!=owner)return 0;
 const uint8_t *c=d->b+ctor.code;unsigned regs=u16(c),ins=u16(c+2),n=u32(c+12);
 if(regs<2||regs>REG_CAP||ins!=2||n<2||n>CODE_CAP||!range(d,(size_t)ctor.code+16,2u*n))return 0;
 unsigned origins[REG_CAP]={0};origins[regs-2]=1;origins[regs-1]=2;
 /* R8 sometimes copies high incoming registers into low registers
  * before the final byte assignment. Track only these pure moves. */
 const uint8_t *p=c+16;unsigned pc=0;
 while(pc<n&&pc<16){
  unsigned op=p[2*pc],a=p[2*pc+1],b,w=width(op);
  if(!w||w>n-pc)return 0;
  if(op==0x5d){
   if(origins[a>>4]!=1||origins[a&15]!=2)return 0;
   unsigned id=u16(p+2*pc+2);
   if(id>=d->nf)return 0;
   const uint8_t *f=d->b+d->fo+8*id;Member fd;
   if(u16(f)!=owner||!type_eq(d,u16(f+2),"B")||
      declared(d,cls,id,1,&fd,NULL)!=1||fd.id!=id||(fd.flags&8)||!(fd.flags&16))return 0;
   *field=id;return 1;
  }
  if(op==0x01||op==0x07){b=a>>4;a&=15;}
  else if(op==0x02||op==0x08)b=u16(p+2*pc+2);
  else if(op==0x03||op==0x09){a=u16(p+2*pc+2);b=u16(p+2*pc+4);}
  else return 0;
  if(a>=regs||b>=regs||!origins[b])return 0;
  origins[a]=origins[b];pc+=w;
 }
 return 0;
}
static int factory_result(const Dex *d,const FactoryObject *objects,
    const unsigned *slots,unsigned k,DexFactoryVariant *variants){
 DexFactoryVariant found[DEX_FACTORY_MAX]={0};
 for(unsigned i=0;i<k;i++){
  unsigned id=slots[i];if(!id||id>DEX_FACTORY_MAX)return 0;
  const FactoryObject *o=objects+id-1;
  if(!factory_copy(d,type_string(d,o->type),found[i].source,sizeof found[i].source))return 0;
  if(o->field!=UINT32_MAX){
   const uint8_t *f=d->b+d->fo+8*o->field;
   if(!factory_copy(d,u32(f+4),found[i].field,sizeof found[i].field))return 0;
  }
  found[i].value=o->value;
  for(unsigned j=0;j<i;j++)if(!strcmp(found[j].source,found[i].source)&&
     !strcmp(found[j].field,found[i].field)&&found[j].value==found[i].value)return 0;
 }
 memcpy(variants,found,k*sizeof *found);return 1;
}
static int factory_list_tail(const Dex *d,const uint8_t *p,unsigned n,unsigned regs,unsigned array_reg){
 if(n!=5||p[0]!=0x71||p[1]!=0x10||u16(p+4)!=array_reg||
    p[6]!=0x0c||p[7]>=regs||p[8]!=0x11||p[9]!=p[7])return 0;
 unsigned mid=u16(p+2),params;if(mid>=d->nm)return 0;
 const uint8_t *m=d->b+d->mo+8*mid;
 return type_eq(d,u16(m),"Lkotlin/collections/CollectionsKt;")&&
   eq(d,u32(m+4),"listOf")&&proto(d,u16(m+2),"([Ljava/lang/Object;)Ljava/util/List;",&params);
}
int dex_aot_factory_variants(const void *image,size_t size,const char *factory,
    DexFactoryVariant variants[DEX_FACTORY_MAX],size_t *count,char err[256]){
 if(!count||!variants||!err)return -1;
 *count=0;
 Dex d={0};uint32_t code,flags,entry;unsigned args;
 if(!factory||!open_dex(&d,image,size)||d.nt>65536||d.nc>65535||
    d.nm>65536||!locate(&d,factory,"createSources","()Ljava/util/List;",
                        &code,&flags,&args,&entry)||
    !(flags&1)||(flags&(8|0x100|0x400))||!range(&d,code,16)){
  snprintf(err,256,"No concrete factory entry");return -1;
 }
 d.classes=calloc(d.nt,sizeof(*d.classes));if(!d.classes){snprintf(err,256,"Factory allocation");return -1;}
 for(unsigned i=0;i<d.nc;i++){unsigned t=u32(d.b+d.co+32*i);
  if(t>=d.nt||d.classes[t])goto fail;d.classes[t]=i+1;}
 const uint8_t *header=d.b+code,*c=header+16;
 unsigned regs=u16(header),n=u32(header+12);
 if(!regs||regs>REG_CAP||u16(header+2)!=1||u16(header+6)||!n||n>CODE_CAP||
    !range(&d,(size_t)code+16,2u*n))goto fail;
 /* References use object IDs so aliases made before constructor calls
  * see the same initialized object afterwards. */
 unsigned kind[REG_CAP]={0},refs[REG_CAP]={0};int values[REG_CAP]={0};
 FactoryObject objects[DEX_FACTORY_MAX]={0};unsigned initialized[DEX_FACTORY_MAX]={0};
 unsigned slots[DEX_FACTORY_MAX]={0},allocated=0,arr_len=0,arr_type=0;
 unsigned pc=0;
 for(;pc<n;){
  const uint8_t *p=c+2*pc;unsigned op=p[0],a=p[1],w=width(op);
  if(!w||w>n-pc)goto fail;
  if(op==0x22){
   unsigned t=u16(p+2);if(a>=regs||!class_def(&d,t)||allocated==DEX_FACTORY_MAX)goto fail;
   objects[allocated]=(FactoryObject){t,UINT32_MAX,0};refs[a]=++allocated;kind[a]=2;
  }else if(op==0x12||op==0x13||op==0x14){
   int v;
   if(op==0x12){v=(int)(a>>4);if(v&8)v-=16;a&=15;}
   else if(op==0x13)v=(int16_t)u16(p+2);
   else v=(int32_t)u32(p+2);
   if(a>=regs||v<-128||v>127)goto fail;kind[a]=1;values[a]=v;
  }else if(op>=0x07&&op<=0x09){
   unsigned b;
   if(op==0x07){b=a>>4;a&=15;}else if(op==0x08)b=u16(p+2);
   else{a=u16(p+2);b=u16(p+4);}
   if(a>=regs||b>=regs||kind[b]!=2)goto fail;
   kind[a]=2;refs[a]=refs[b];
  }else if(op==0x70){
   unsigned packed=u16(p+4),r=packed&15,v=(packed>>4)&15,field;
   int has_byte=a==0x20;
   if((!has_byte&&a!=0x10)||r>=regs||kind[r]!=2||!refs[r]||
      (has_byte&&(v>=regs||kind[v]!=1)))goto fail;
   unsigned id=refs[r]-1;FactoryObject *o=objects+id;
   if(initialized[id]||!factory_constructor(&d,o->type,u16(p+2),has_byte,&field))goto fail;
   initialized[id]=1;o->field=field;o->value=has_byte?values[v]:0;
  }else if(op==0x23){
   unsigned b=a>>4;a&=15;unsigned ak;
   if(arr_len||a>=regs||b>=regs||kind[b]!=1||values[b]<=0||values[b]>DEX_FACTORY_MAX||
      !array_type(&d,u16(p+2),&ak,&arr_type)||ak!=3)goto fail;
   arr_len=values[b];kind[a]=3;
  }else if(op==0x4d){
   unsigned b=p[2],i=p[3];
   if(a>=regs||b>=regs||i>=regs||kind[a]!=2||kind[b]!=3||kind[i]!=1||
      values[i]<0||(unsigned)values[i]>=arr_len||slots[values[i]]||
      !initialized[refs[a]-1]||!extends_type(&d,objects[refs[a]-1].type,arr_type))goto fail;
   slots[values[i]]=refs[a];
  }else if(op==0x24||op==0x25){
   unsigned k=op==0x25?a:a>>4,packed=u16(p+4),ak,component;
   if(arr_len||!k||k>DEX_FACTORY_MAX||(op==0x24&&k>5)||
      !array_type(&d,u16(p+2),&ak,&component)||ak!=3||
      n-pc!=9||p[6]!=0x0c||p[7]>=regs||
      !factory_list_tail(&d,p+8,n-pc-4,regs,p[7]))goto fail;
   for(unsigned i=0;i<k;i++){
    unsigned r=op==0x25?packed+i:i==4?a&15:(packed>>(4*i))&15;
    if(r>=regs||kind[r]!=2||!initialized[refs[r]-1]||
       !extends_type(&d,objects[refs[r]-1].type,component))goto fail;
    slots[i]=refs[r];
   }
   if(!factory_result(&d,objects,slots,k,variants))goto fail;
   *count=k;free(d.classes);err[0]=0;return 0;
  }else if(op==0x71){
   unsigned r=u16(p+4);
   if(!arr_len||r>=regs||kind[r]!=3||!factory_list_tail(&d,p,n-pc,regs,r)||
      !factory_result(&d,objects,slots,arr_len,variants))goto fail;
   *count=arr_len;free(d.classes);err[0]=0;return 0;
  }else goto fail;
  pc+=w;
 }
fail:
 free(d.classes);snprintf(err,256,"Unsupported factory or constructor selector");return -1;
}
int dex_aot_factory_getter(const void *image,size_t size,const char *factory,
    size_t index,const char *getter,char **js,char err[256]){
 if(!js||!err)return -1;*js=NULL;
 DexFactoryVariant *variants=calloc(DEX_FACTORY_MAX,sizeof *variants);size_t n=0;int rc=-1;
 const char *sig=NULL;
 if(getter&&(!strcmp(getter,"getName")||!strcmp(getter,"getLang")||!strcmp(getter,"getBaseUrl")))sig="()Ljava/lang/String;";
 else if(getter&&!strcmp(getter,"getSupportsLatest"))sig="()Z";
 if(!variants||!sig){snprintf(err,256,"Invalid factory metadata getter");goto done;}
 if(dex_aot_factory_variants(image,size,factory,variants,&n,err))goto done;
 if(index>=n){snprintf(err,256,"Factory variant index");goto done;}
 const DexFactoryVariant *v=variants+index;
 char seed[32];snprintf(seed,sizeof seed,"()=>%d",v->value);
 DexHostBinding binding={DEX_HOST_PROFILE|DEX_HOST_SEED,v->source,v->field,"B",seed};
 DexAotOptions opts={.bindings=&binding,.binding_count=v->field[0]?1:0,.stateless_receiver=1,.trusted_profile=1};
 rc=dex_aot_compile_ex(image,size,v->source,getter,sig,&opts,js,err);
done:free(variants);return rc;
}
