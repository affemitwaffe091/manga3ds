/* DEX encoded_catch_handler_list. No Java handler can swallow a native
 * resource limit, validation failure or arbitrary JavaScript exception. */
#define TRY_LIMIT 128
#define CATCH_LIMIT 16
typedef struct {uint32_t type,pc;} Handler;
typedef struct {uint32_t start,end,n;Handler h[CATCH_LIMIT];} TryItem;
typedef struct {TryItem *items;unsigned count;} TryTable;
static int sleb(const Dex *d,size_t *p,int32_t *v){
 uint32_t x=0;
 for(unsigned i=0;i<5;i++){
  if(!range(d,*p,1))return 0;unsigned c=d->b[(*p)++];
  if(i==4&&(c&0xf0)!=0&&(c&0xf0)!=0x70)return 0;
  x|=(uint32_t)(c&127)<<(7*i);
  if(!(c&128)){unsigned bits=7*(i+1);if(bits<32&&(c&64))x|=~0u<<bits;*v=(int32_t)x;return 1;}
 }
 return 0;
}
static int exception_kind(const Dex *d,unsigned type){
 const char *names[]={"Ljava/lang/Throwable;","Ljava/lang/Exception;","Ljava/lang/RuntimeException;",
  "Ljava/lang/ArithmeticException;","Ljava/lang/IllegalStateException;","Ljava/lang/IllegalArgumentException;",
  "Ljava/lang/NullPointerException;","Ljava/lang/IndexOutOfBoundsException;","Ljava/lang/ArrayIndexOutOfBoundsException;",
  "Ljava/lang/NumberFormatException;","Ljava/io/IOException;","Ljava/lang/Error;",
  "Ljava/lang/LinkageError;","Ljava/lang/NoSuchFieldError;","Ljava/time/DateTimeException;","Ljava/time/format/DateTimeParseException;",
  "Ljava/lang/ClassCastException;","Ljava/lang/UnsupportedOperationException;","Ljava/net/URISyntaxException;"};
 for(unsigned i=0;i<sizeof(names)/sizeof(*names);i++)if(type_eq(d,type,names[i]))return i+1;
 return 0;
}
static int parse_tries(const Dex *d,const uint8_t *c,size_t off,uint32_t count,
                      const uint8_t *starts,TryTable *t){
 unsigned n=u16(c+6);if(!n)return 1;
 if(n>TRY_LIMIT)return 0;
 size_t pos=off+16+2*(size_t)count+(count&1?2:0);
 if(!range(d,pos,8*n))return 0;
 size_t handlers=pos+8*n,header=handlers;uint32_t number;
 if(!leb(d,&header,&number)||!number||number>TRY_LIMIT)return 0;
 /* Decode the whole handler list first, so offsets must identify true starts. */
 size_t offsets[TRY_LIMIT];TryItem *decoded=calloc(number,sizeof(*decoded));
 if(!decoded)return 0;
 int ok=0;
 for(unsigned i=0;i<number;i++){
  offsets[i]=header-handlers;int32_t sz;
  if(!sleb(d,&header,&sz)||sz<-(CATCH_LIMIT-1)||sz>CATCH_LIMIT)goto done;
  unsigned typed=sz<0?(unsigned)-sz:(unsigned)sz;
  for(unsigned j=0;j<typed;j++){
   uint32_t type,pc;
   if(!leb(d,&header,&type)||type>=d->nt||!exception_kind(d,type)||!leb(d,&header,&pc)||
      pc>=count||starts[pc]!=INSTRUCTION)goto done;
   decoded[i].h[decoded[i].n++]=(Handler){type,pc};
  }
  if(sz<=0){
   uint32_t pc;if(!leb(d,&header,&pc)||pc>=count||starts[pc]!=INSTRUCTION)goto done;
   decoded[i].h[decoded[i].n++]=(Handler){UINT32_MAX,pc};
  }
 }
 t->items=calloc(n,sizeof(*t->items));if(!t->items)goto done;
 t->count=n;uint32_t prev=0;
 for(unsigned i=0;i<n;i++){
  const uint8_t *item=d->b+pos+8*i;
  uint32_t start=u32(item),len=u16(item+4),h=u16(item+6);unsigned j=0;
  if(!len||start<prev||start>=count||len>count-start||starts[start]!=INSTRUCTION||
     (start+len<count&&starts[start+len]!=INSTRUCTION&&starts[start+len]!=PADDING))goto done;
  for(;j<number&&offsets[j]!=h;j++);if(j==number)goto done;
  t->items[i]=decoded[j];t->items[i].start=start;t->items[i].end=start+len;prev=start+len;
 }
 ok=1;
done:free(decoded);return ok;
}
static int is_handler(const TryTable *t,int64_t pc){
 for(unsigned i=0;i<t->count;i++)for(unsigned j=0;j<t->items[i].n;j++)if(t->items[i].h[j].pc==pc)return 1;
 return 0;
}
static int emit_handlers(const Dex *d,Out *o,const TryTable *t){
 if(!add(o,"}catch(e){if(!javaExceptions.has(e))throw e;"))return 0;
 for(unsigned i=0;i<t->count;i++){
  const TryItem *q=t->items+i;
  if(!add(o,"if(pc>=%u&&pc<%u){",q->start,q->end))return 0;
  for(unsigned j=0;j<q->n;j++){
   Handler h=q->h[j];int kind=h.type==UINT32_MAX?0:exception_kind(d,h.type);
   if(!add(o,"if(javaMatches(e,%d)){caught=e;pc=%u;continue;}",kind,h.pc))return 0;
  }
  if(!add(o,"}"))return 0;
 }
 return add(o,"throw e;}");
}
