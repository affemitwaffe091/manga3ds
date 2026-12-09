#include "dex_aot.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#define DEX_CAP (4u*1024u*1024u)
#define JS_CAP (256u*1024u)
#define CODE_CAP 4096u
#define REG_CAP 256u
typedef struct {const uint8_t *b;size_t n;uint32_t ns,so,nt,to,np,po,nm,mo,nc,co,nf,fo;uint16_t *classes;} Dex;
typedef struct {char *p;size_t n,cap;int bad;} Out;
static uint16_t u16(const uint8_t *p){return (uint16_t)p[0]|(uint16_t)p[1]<<8;}
static uint32_t u32(const uint8_t *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
static int range(const Dex *d,size_t o,size_t n){return o<=d->n&&n<=d->n-o;}
static int table(const Dex *d,uint32_t o,uint32_t n,unsigned width){return n<=d->n/width&&(!n||o>=112)&&range(d,o,(size_t)n*width);}
static int leb(const Dex *d,size_t *p,uint32_t *v){
 *v=0;for(unsigned i=0;i<5;i++){
  if(!range(d,*p,1))return 0;unsigned c=d->b[(*p)++];
  if(i==4&&(c&0xf0))return 0;*v|=(uint32_t)(c&127)<<(7*i);
  if(!(c&128))return 1;
 }return 0;
}
static int open_dex(Dex *d,const void *b,size_t n){
 if(!b||n<112||n>DEX_CAP)return 0;*d=(Dex){.b=b,.n=n};
 const uint8_t *p=b;
 if(memcmp(p,"dex\n",4)||p[4]!='0'||p[5]!='3'||p[6]<'5'||p[6]>'9'||p[7]||u32(p+32)!=n||u32(p+36)!=112||u32(p+40)!=0x12345678)return 0;
 d->ns=u32(p+56);d->so=u32(p+60);d->nt=u32(p+64);d->to=u32(p+68);
 d->np=u32(p+72);d->po=u32(p+76);d->nm=u32(p+88);d->mo=u32(p+92);
 d->nf=u32(p+80);d->fo=u32(p+84);
 d->nc=u32(p+96);d->co=u32(p+100);
 return table(d,d->fo,d->nf,8)&&table(d,d->so,d->ns,4)&&table(d,d->to,d->nt,4)&&table(d,d->po,d->np,12)&&table(d,d->mo,d->nm,8)&&table(d,d->co,d->nc,32);
}
static const uint8_t *string(const Dex *d,uint32_t ix,size_t *len,uint32_t *units){
 if(ix>=d->ns)return NULL;size_t p=u32(d->b+d->so+4*ix);
 if(!leb(d,&p,units))return NULL;const uint8_t *s=d->b+p,*end=memchr(s,0,d->n-p);
 if(!end||end-s>32768)return NULL;*len=(size_t)(end-s);return s;
}
static int eq(const Dex *d,uint32_t ix,const char *s){
 size_t n;uint32_t u;const uint8_t *p=string(d,ix,&n,&u);
 return p&&n==strlen(s)&&!memcmp(p,s,n);
}
static uint32_t type_string(const Dex *d,uint32_t t){return t<d->nt?u32(d->b+d->to+4*t):UINT32_MAX;}
static int type_eq(const Dex *d,uint32_t t,const char *s){return eq(d,type_string(d,t),s);}
static int add(Out *o,const char *fmt,...){
 if(o->bad)return 0;va_list ap;va_start(ap,fmt);va_list cp;va_copy(cp,ap);
 int n=vsnprintf(NULL,0,fmt,cp);va_end(cp);
 if(n<0||(size_t)n>=JS_CAP-o->n){o->bad=1;va_end(ap);return 0;}
 size_t needed=o->n+n+1;
 if(needed>o->cap){size_t cap=o->cap?o->cap:512;while(cap<needed)cap*=2;
  char *p=realloc(o->p,cap);if(!p){o->bad=1;va_end(ap);return 0;}o->p=p;o->cap=cap;}
 vsnprintf(o->p+o->n,o->cap-o->n,fmt,ap);va_end(ap);o->n+=n;return 1;
}
/* Convert DEX MUTF-8 to escaped UTF-16 code units, not executable source text. */
static int literal(const Dex *d,uint32_t ix,Out *o){
 size_t n;uint32_t expected;const uint8_t *s=string(d,ix,&n,&expected);if(!s)return 0;
 uint32_t count=0;if(!add(o,"\""))return 0;
 for(size_t p=0;p<n;){
  unsigned a=s[p++],c=a;
  if(a<0x80){if(!a)return 0;}
  else if((a&0xe0)==0xc0){if(p>=n||(s[p]&0xc0)!=0x80)return 0;c=(a&31)<<6|(s[p++]&63);if(c&&c<128)return 0;}
  else if((a&0xf0)==0xe0){if(n-p<2||(s[p]&0xc0)!=0x80||(s[p+1]&0xc0)!=0x80)return 0;c=(a&15)<<12|(s[p]&63)<<6|(s[p+1]&63);p+=2;if(c<2048)return 0;}
  else return 0;
  count++;if(!add(o,"\\u%04x",c))return 0;
 }return count==expected&&add(o,"\"");
}
/* Validate a single supported descriptor, including one-dimensional arrays
 * of references or int. No embedded punctuation can become JS source. */
static size_t descriptor_len(const char *p,int result){
 const char *start=p;
 if(*p=='['){p++;if(*p=='I')return 2;if(*p!='L')return 0;}
 if(*p=='L'){
  const char *end=strchr(p,';');
  if(!end||end==p+1)return 0;
  for(const char *q=p+1;q<end;q++)if(*q=='['||*q=='('||*q==')'||*q=='.')return 0;
  return (size_t)(end-start+1);
 }
 if(p==start&&*p&&(strchr("JFIZBCS",*p)||(result&&*p=='V')))return 1;
 return 0;
}
static char return_kind(const char *sig){const char *p=strchr(sig,')');return p?p[1]:0;}
static int reference_kind(char t){return t=='L'||t=='[';}
static int type_sig(const Dex *d,uint32_t t,const char **s,int result){
 size_t n;uint32_t units;
 const uint8_t *desc=string(d,type_string(d,t),&n,&units);
 size_t len=descriptor_len(*s,result);
 if(!desc||!len||n!=len||memcmp(*s,desc,n))return 0;
 *s+=n;return 1;
}
static int proto(const Dex *d,uint32_t p,const char *sig,unsigned *argc){
 if(p>=d->np||!*sig||*sig++!='(')return 0;
 const uint8_t *a=d->b+d->po+12*p;uint32_t off=u32(a+8),n=0;
 if(off){if(!range(d,off,4))return 0;n=u32(d->b+off);if(n>32||!range(d,(size_t)off+4,2*n))return 0;}
 for(uint32_t i=0;i<n;i++)if(!type_sig(d,u16(d->b+off+4+2*i),&sig,0))return 0;
 if(*sig++!=')'||!type_sig(d,u32(a+4),&sig,1)||*sig)return 0;
 *argc=n;return 1;
}
static int locate(const Dex *d,const char *cls,const char *name,const char *sig,uint32_t *code,uint32_t *flags,unsigned *argc,uint32_t *entry){
 uint32_t classid=UINT32_MAX;size_t p=0;
 for(uint32_t i=0;i<d->nc;i++){
  const uint8_t *c=d->b+d->co+32*i;uint32_t t=u32(c);
  if(type_eq(d,t,cls)){if(classid!=UINT32_MAX)return 0;classid=t;p=u32(c+24);}
 }
 if(classid==UINT32_MAX||!p)return 0;
 uint32_t counts[4];for(unsigned i=0;i<4;i++)if(!leb(d,&p,&counts[i])||counts[i]>65536)return 0;
 for(unsigned l=0;l<2;l++)for(uint32_t i=0;i<counts[l];i++){uint32_t x,y;if(!leb(d,&p,&x)||!leb(d,&p,&y))return 0;}
 int found=0;
 for(unsigned l=2;l<4;l++){
  uint32_t mid=0;for(uint32_t i=0;i<counts[l];i++){
   uint32_t delta,f,c;if(!leb(d,&p,&delta)||!leb(d,&p,&f)||!leb(d,&p,&c)||delta>UINT32_MAX-mid)return 0;mid+=delta;
   if(mid>=d->nm)return 0;const uint8_t *m=d->b+d->mo+8*mid;unsigned a;
   if(u16(m)==classid&&eq(d,u32(m+4),name)&&proto(d,u16(m+2),sig,&a)){
    if(found++||!c)return 0;*code=c;*flags=f;*argc=a;*entry=mid;
   }
  }
 }return found==1;
}
static unsigned width(unsigned op){
 if((op>=0xbb&&op<=0xca)||op==0x7d||op==0x7e||op==0x04||op==0x10||op==0x81||op==0x84||(op>=0x8d&&op<=0x8f))return 1;
 if((op>=0x9b&&op<=0xaa)||op==0x05||op==0x16||op==0x19||op==0x31)return 2;
 if(op==0x22||op==0x23||op==0x1f||op==0x20||(op>=0x44&&op<=0x51)||(op>=0x52&&op<=0x6d))return 2;
 if(op==0x21||op==0x0d||op==0x82)return 1;
 if(op==0x1c)return 2;
 if(op==0x24||op==0x25)return 3;
 if((op>=0x6e&&op<=0x72)||(op>=0x74&&op<=0x78)||op==0x2b||op==0x2c||op==0x06||op==0x17)return 3;
 if(op==0x18)return 5;
 if(op==0x27||op==0x00||op==0x01||op==0x07||op==0x0e||op==0x0f||op==0x11||op==0x12||op==0x28||op==0x7b||op==0x7c|| (op>=0xb0&&op<=0xba))return 1;
 if(op==0x02||op==0x08||op==0x13||op==0x15||op==0x1a||op==0x29||(op>=0x32&&op<=0x3d)||(op>=0x90&&op<=0x9a)||(op>=0xd0&&op<=0xd7)||(op>=0xd8&&op<=0xe2))return 2;
 if(op==0x03||op==0x09||op==0x14||op==0x1b||op==0x2a)return 3;
 return 0;
}
/* A move-result belongs exclusively to its preceding invoke. Folding it into
 * that instruction also prevents branches into the middle of the pair. */
static unsigned instruction_width(const uint8_t *code,unsigned pc,unsigned count){
 unsigned op=code[2*pc],w=width(op);
 if(((op>=0x6e&&op<=0x72)||(op>=0x74&&op<=0x78)||op==0x24||op==0x25)&&count-pc>w){
  unsigned result=code[2*(pc+w)];
  if(result>=0x0a&&result<=0x0c)return w+1;
 }
 return w;
}
static int emit_string_call(const Dex *d,Out *out,const uint8_t *code,unsigned regs,unsigned outs,unsigned w){
 unsigned op=code[0],args=op>=0x74?code[1]:code[1]>>4;
 unsigned method=u16(code+2),packed=u16(code+4);
 if(method>=d->nm||!args||args>2||args>outs)return 0;
 const uint8_t *m=d->b+d->mo+8*method;
 if(!type_eq(d,u16(m),"Ljava/lang/String;")&&!type_eq(d,u16(m),"Ljava/lang/CharSequence;"))return 0;
 unsigned receiver=op>=0x74?packed:packed&15;
 unsigned arg=op>=0x74?receiver+1:(packed>>4)&15;
 if(receiver>=regs||(args==2&&arg>=regs))return 0;
 unsigned params=0;
 uint32_t name=u32(m+4),proto_id=u16(m+2);
 int length=eq(d,name,"length")&&proto(d,proto_id,"()I",&params);
 int empty=eq(d,name,"isEmpty")&&proto(d,proto_id,"()Z",&params);
 int char_at=eq(d,name,"charAt")&&proto(d,proto_id,"(I)C",&params);
 if(eq(d,name,"hashCode")&&proto(d,proto_id,"()I",&params)&&args==1){
  if(w==4){if(code[6]!=0x0a||code[7]>=regs)return 0;return add(out,"{const s=r[%u];if(typeof s!=='string')throw Error('String receiver');let h=0;for(let i=0;i<s.length;i++)h=(Math.imul(h,31)+s.charCodeAt(i))|0;r[%u]=h;}",receiver,code[7]);}return 1;
 }
 if(eq(d,name,"equals")&&proto(d,proto_id,"(Ljava/lang/Object;)Z",&params)&&args==2){
  if(w==4){if(code[6]!=0x0a||code[7]>=regs)return 0;return add(out,"{if(typeof r[%u]!=='string')throw Error('String receiver');r[%u]=Number(r[%u]===r[%u]);}",receiver,code[7],receiver,arg);}return 1;
 }
 int concat=eq(d,name,"concat")&&proto(d,proto_id,"(Ljava/lang/String;)Ljava/lang/String;",&params);
 if(concat){
  if(args!=2)return 0;
  add(out,"{const s=r[%u],t=r[%u];if(typeof s!=='string'||typeof t!=='string')throw Error('DEX String concat');",receiver,arg);
  if(w==4){if(code[6]!=0x0c||code[7]>=regs)return 0;add(out,"r[%u]=s+t;",code[7]);}
  return add(out,"}");
 }
 if((!length&&!empty&&!char_at)||args!=params+1)return 0;
 add(out,"{const s=r[%u];if(typeof s!=='string')throw Error('DEX String receiver');",receiver);
 if(char_at)add(out,"const i=r[%u]|0;if(i<0||i>=s.length)throw Error('DEX String index');",arg);
 if(w==4){
  unsigned dst=code[7];
  if(dst>=regs||code[6]!=0x0a)return 0;
  add(out,"r[%u]=%s;",dst,char_at?"s.charCodeAt(i)":empty?"Number(!s.length)":"s.length");
 }
 return add(out,"}");
}
/* Mark payload starts separately so no emitted branch can execute table data. */
enum { INSTRUCTION=1, PACKED_TABLE, SPARSE_TABLE, PADDING };
static unsigned payload_width(const uint8_t *code,unsigned pc,unsigned count,unsigned ident){
 if((pc&1)||count-pc<2)return 0;
 unsigned entries=u16(code+2*(pc+1));
 unsigned width=ident==0x0100?4+2*entries:2+4*entries;
 return width<=count-pc?width:0;
}
static int jump(Out *o,const uint8_t *starts,uint32_t count,int64_t t){
 return t>=0&&(uint64_t)t<count&&starts[t]==INSTRUCTION&&add(o,"pc=%u;break;",(unsigned)t);
}
static int emit_switch(Out *o,const uint8_t *code,const uint8_t *starts,unsigned count,
                       unsigned pc,unsigned reg,int sparse){
 int64_t target=(int64_t)pc+(int32_t)u32(code+2*(pc+1));
 if(target<0||(uint64_t)target>=count||starts[target]!=(sparse?SPARSE_TABLE:PACKED_TABLE))return 0;
 const uint8_t *payload=code+2*(size_t)target;
 unsigned entries=u16(payload+2);
 const uint8_t *keys=payload+4,*offsets=sparse?keys+4*entries:keys+4;
 int64_t first=sparse?0:(int32_t)u32(keys),previous=0;
 add(o,"switch(r[%u]|0){",reg);
 for(unsigned i=0;i<entries;i++){
  int64_t key=sparse?(int32_t)u32(keys+4*i):first+i;
  if((i&&key<=previous)||key>INT32_MAX)return 0;
  previous=key;
  if(!add(o,"case %d:",(int)key)||!jump(o,starts,count,(int64_t)pc+(int32_t)u32(offsets+4*i)))return 0;
 }
 if(!add(o,"default:")||!jump(o,starts,count,pc+3))return 0;
 return add(o,"}break;");
}
static int binary(Out *o,unsigned op,unsigned a,unsigned b,const char *rhs,unsigned c,int literal_rhs){
 if(op>10)return 0;
 char l[32],r[32];snprintf(l,sizeof l,"(r[%u]|0)",b);
 if(literal_rhs)snprintf(r,sizeof r,"(%s|0)",rhs);else snprintf(r,sizeof r,"(r[%u]|0)",c);
 switch(op){
 case 0:return add(o,"r[%u]=(%s+%s)|0;",a,l,r);
 case 1:return add(o,"r[%u]=(%s-%s)|0;",a,l,r);
 case 2:return add(o,"r[%u]=Math.imul(%s,%s);",a,l,r);
 case 3:case 4:return add(o,"if(%s===0)throw javaError('ArithmeticException','divide by zero');r[%u]=(%s%s%s)|0;",r,a,l,op==3?"/":"%",r);
 case 5:case 6:case 7:return add(o,"r[%u]=%s%s%s;",a,l,op==5?"&":op==6?"|":"^",r);
 case 8:case 9:case 10:return add(o,"r[%u]=(%s%s%s)|0;",a,l,op==8?"<<":op==9?">>":">>>",r);
 }return 0;
}
/* Java long parameters and results cross the JavaScript boundary as BigInt.
 * Inside a method they occupy two 32-bit words, including overlapping moves. */
static int emit_arguments(Out *o,const char *sig,unsigned argc,unsigned flags,unsigned regs,unsigned ins){
 unsigned args=argc+!(flags&8),slot=regs-ins,index=0;
 if(!add(o,"(function(...args){if(args.length!==%u)throw Error('DEX arity');const r=Array(%u).fill(0);",args,regs))return 0;
 if(!(flags&8)){if(slot>=regs||!add(o,"r[%u]=args[0];",slot++))return 0;index++;}
 for(const char *p=sig+1;*p!=')';p++,index++){
  if(slot>=regs)return 0;
  if(*p=='J'){
   if(slot+1>=regs||!add(o,"{const v=args[%u];if(typeof v!=='bigint')throw Error('DEX long');r[%u]=Number(BigInt.asIntN(32,v));r[%u]=Number(BigInt.asIntN(32,v>>32n));}",index,slot,slot+1))return 0;
   slot+=2;
  }else if(*p=='F'){
   if(!add(o,"r[%u]=bits(args[%u]);",slot++,index))return 0;
  }else{
   if(!add(o,reference_kind(*p)?"r[%u]=args[%u]??0;":"r[%u]=args[%u];",slot++,index))return 0;
   if(reference_kind(*p))p+=descriptor_len(p,0)-1;
  }
 }
 return slot==regs&&index==args;
}
static int wide_binary(Out *o,unsigned op,unsigned dst,unsigned left,unsigned right,unsigned regs){
 static const char *const operators[]={"+","-","*","/","%","&","|","^","<<",">>",">>"};
 if(dst+1>=regs||left+1>=regs||right>=regs||(op<8&&right+1>=regs))return 0;
 add(o,"{let a=(BigInt(r[%u]|0)<<32n)|BigInt(r[%u]>>>0);",left+1,left);
 if(op<8)add(o,"let b=(BigInt(r[%u]|0)<<32n)|BigInt(r[%u]>>>0);",right+1,right);
 else add(o,"let b=BigInt(r[%u]&63);",right);
 if(op==10)add(o,"a=BigInt.asUintN(64,a);");
 if(op==3||op==4)add(o,"if(b===0n)throw javaError('ArithmeticException','divide by zero');");
 return add(o,"let v=a%sb;r[%u]=Number(BigInt.asIntN(32,v));r[%u]=Number(BigInt.asIntN(32,v>>32n));}",operators[op],dst,dst+1);
}
#include "dex_runtime.inc"
#include "dex_link.inc"
#include "dex_try.inc"

static int emit_method(const Dex d,Bundle *bundle,Out *out,unsigned method,unsigned off,unsigned flags,
                       unsigned argc,const char *sig,char err[256]){
 Out o=*out;uint8_t *starts=NULL;TryTable tries={0};const char *why;unsigned at=UINT32_MAX,opcode=0;
 why="Invalid code item";
 if(off%4||!range(&d,off,16))goto fail;const uint8_t *c=d.b+off;
 unsigned regs=u16(c),ins=u16(c+2);uint32_t count=u32(c+12);
 if(regs>REG_CAP||ins>regs||!count||count>CODE_CAP||!range(&d,(size_t)off+16,2*count))goto fail;
 const uint8_t *code=c+16;starts=calloc(count,1);if(!starts){why="Conversion memory limit";goto fail;}
 for(unsigned pc=0;pc<count;){
  unsigned x=u16(code+2*pc),op=x&255,w=instruction_width(code,pc,count);
  if(x==0x0100||x==0x0200){
   w=payload_width(code,pc,count,x);
   if(!w){why="Invalid switch payload";goto fail;}
   starts[pc]=x==0x0100?PACKED_TABLE:SPARSE_TABLE;pc+=w;continue;
  }
  if(!x&&(pc&1)&&pc+1<count){
   unsigned next=u16(code+2*(pc+1));
   if(next==0x0100||next==0x0200){starts[pc++]=PADDING;continue;}
  }
  if(!w||w>count-pc||(op==0&&x)){snprintf(err,256,"Unsupported DEX opcode 0x%02x at %u",op,pc);goto failmsg;}
  starts[pc]=INSTRUCTION;pc+=w;
 }
 if(starts[0]!=INSTRUCTION){why="Invalid method entry";goto fail;}
 why="Invalid or unsupported exception table";
 if(!parse_tries(&d,c,off,count,starts,&tries))goto fail;
 why="Invalid argument register layout or output limit";
 if(!emit_arguments(&o,sig,argc,flags,regs,ins)||
    !add(&o,tries.count?"let pc=0,caught;while(--fuel>=0){try{switch(pc){":"let pc=0;while(--fuel>=0){switch(pc){"))goto fail;
 for(unsigned pc=0;pc<count;){
  unsigned x=u16(code+2*pc),op=x&255,w=instruction_width(code,pc,count),a=x>>8,b=0,k=0;int32_t lit=0;char rhs[32];
  if(starts[pc]==PADDING){pc++;continue;}
  if(starts[pc]!=INSTRUCTION){pc+=payload_width(code,pc,count,x);continue;}
  unsigned y=w>=2?u16(code+2*(pc+1)):0,z=w>=3?u16(code+2*(pc+2)):0;
  at=pc;opcode=op;int terminal=0;why="Invalid register, branch, literal, or return";
  if(!add(&o,"case %u:",pc))goto fail;
#define REG(i) do{if((i)>=regs)goto fail;}while(0)
  switch(op){
   case 0x00:break;
   case 0x0d:
    REG(a);if(!is_handler(&tries,pc))goto fail;
    add(&o,"r[%u]=caught;caught=undefined;",a);break;
   case 0x1c:
    REG(a);if(y>=d.nt)goto fail;add(&o,"r[%u]=classToken(%u);",a,y);break;
   case 0x82:
    b=a>>4;a&=15;REG(a);REG(b);add(&o,"r[%u]=bits(r[%u]|0);",a,b);break;
   case 0x01:case 0x07:b=a>>4;a&=15;REG(a);REG(b);add(&o,"r[%u]=r[%u];",a,b);break;
   case 0x02:case 0x08:b=y;REG(a);REG(b);add(&o,"r[%u]=r[%u];",a,b);break;
   case 0x03:case 0x09:a=y;b=z;REG(a);REG(b);add(&o,"r[%u]=r[%u];",a,b);break;
   case 0x04:case 0x05:case 0x06:
    if(op==0x04){b=a>>4;a&=15;}else if(op==0x05){b=y;}else{a=y;b=z;}
    REG(a+1);REG(b+1);
    /* Copy the upper word first for an overlapping move to a higher pair. */
    if(a==b+1)add(&o,"r[%u]=r[%u];r[%u]=r[%u];",a+1,b+1,a,b);
    else add(&o,"r[%u]=r[%u];r[%u]=r[%u];",a,b,a+1,b+1);
    break;
   case 0x10:
    if(return_kind(sig)!='J')goto fail;
    REG(a+1);add(&o,"return (BigInt(r[%u]|0)<<32n)|BigInt(r[%u]>>>0);",a+1,a);terminal=1;break;
   case 0x16:case 0x17:case 0x18:case 0x19:{
    REG(a+1);int32_t lo=0,hi=0;
    if(op==0x19)hi=(int32_t)((uint32_t)y<<16);
    else{
     lo=op==0x16?(int16_t)y:(int32_t)((uint32_t)y|((uint32_t)z<<16));
     hi=op==0x18?(int32_t)u32(code+2*(pc+3)):-(lo<0);
    }
    add(&o,"r[%u]=%d;r[%u]=%d;",a,lo,a+1,hi);break;
   }
   case 0x22:
    REG(a);why="Unsupported allocation or class initializer";
    if(!emit_new(&d,bundle,&o,a,y))goto fail;break;
   case 0x21:
    b=a>>4;a&=15;REG(a);REG(b);add(&o,"r[%u]=arrValues(r[%u]).length;",a,b);break;
   case 0x23:
    b=a>>4;a&=15;REG(a);REG(b);why="Unsupported array type";
    if(!emit_array_new(&d,&o,a,b,y))goto fail;break;
   case 0x24:case 0x25:
    why="Invalid filled array";
    if(!emit_array_filled(&d,&o,code+2*pc,regs,u16(c+4),w))goto fail;break;
   case 0x44:case 0x46:case 0x4b:case 0x4d:
    b=y&255;k=y>>8;REG(a);REG(b);REG(k);
    if(op<0x4b)add(&o,"r[%u]=arrGet(r[%u],r[%u],%u);",a,b,k,op==0x46);
    else add(&o,"arrSet(r[%u],r[%u],r[%u],%u);",b,k,a,op==0x4d);
    break;
   case 0x60:case 0x62:case 0x63:case 0x64:case 0x65:case 0x66:
   case 0x67:case 0x69:case 0x6a:case 0x6b:case 0x6c:case 0x6d:
    REG(a);why="Unresolved static field or unsupported initialization";
    if(!emit_static(&d,bundle,&o,op,a,y))goto fail;break;
   case 0x1f:case 0x20:
    b=op==0x20?a>>4:a;if(op==0x20)a&=15;REG(a);REG(b);
    if(type_eq(&d,y,"Ljava/lang/String;")||type_eq(&d,y,"Ljava/lang/CharSequence;")){
     if(op==0x20)add(&o,"r[%u]=Number(typeof r[%u]==='string');",a,b);
     else add(&o,"if(r[%u]!==0&&typeof r[%u]!=='string')throw Error('DEX String cast');",a,a);
     break;
    }
    if(bundle->suspend&&(type_eq(&d,y,"Lkotlin/coroutines/Continuation;")||(bundle->suspend->owner&&type_eq(&d,y,bundle->suspend->owner)))){
     const char *test=bundle->suspend->owner&&type_eq(&d,y,bundle->suspend->owner)?"endpoints.has(v)":"v===root||continuationFrames.has(v)";
     add(&o,"{const v=r[%u];",b);
     if(op==0x20)add(&o,"r[%u]=Number(%s);}",a,test);
     else add(&o,"if(v!==0&&!(%s))throw Error('DEX cast');}",test);
     break;
    }
    if(type_eq(&d,y,"Ljava/lang/Object;")){
     if(op==0x20)add(&o,"r[%u]=Number(r[%u]!==0);",a,b);
     break;
    }
    if(emit_host_cast(&d,bundle,&o,op,a,b,y))break;
    if(!class_def(&d,y)&&!external_type(&d,bundle,y))goto fail;
    if(op==0x20)add(&o,"r[%u]=Number(isa(r[%u],%u));",a,b,y);
    else add(&o,"if(r[%u]!==0&&!isa(r[%u],%u))throw Error('DEX cast');",a,b,y);
    break;
   case 0x52:case 0x53:case 0x54:case 0x55:case 0x56:case 0x57:case 0x58:
   case 0x59:case 0x5a:case 0x5b:case 0x5c:case 0x5d:case 0x5e:case 0x5f:
    b=a>>4;a&=15;REG(a);REG(b);why="Unresolved instance field or invalid field access";
    if(!emit_field(&d,&o,op,a,b,y,regs))goto fail;break;
   case 0x6e:case 0x6f:case 0x70:case 0x71:case 0x72:case 0x78:case 0x74:case 0x75:case 0x76:case 0x77:
    why="Unresolved invoke or incompatible method signature";
    if(y<d.nm&&(((op==0x6e||op==0x74)&&type_eq(&d,u16(d.b+d.mo+8*y),"Ljava/lang/String;"))||
                  ((op==0x72||op==0x78)&&type_eq(&d,u16(d.b+d.mo+8*y),"Ljava/lang/CharSequence;")))){
     if(!emit_string_call(&d,&o,code+2*pc,regs,u16(c+4),w))goto fail;
    }else if(!emit_call(&d,bundle,&o,method,code+2*pc,regs,u16(c+4),w)){
     if(y<d.nm){
      char callee[DESCRIPTOR_LIMIT];unsigned n;size_t l1,l2;uint32_t units;
      const uint8_t *m=d.b+d.mo+8*y,*owner=string(&d,type_string(&d,u16(m)),&l1,&units),*name=string(&d,u32(m+4),&l2,&units);
      if(owner&&name&&signature(&d,y,callee,&n)){snprintf(err,256,"method %u pc %u invoke %.*s->%.*s%.100s",method,pc,(int)(l1<70?l1:70),owner,(int)(l2<40?l2:40),name,callee);goto failmsg;}
     }goto fail;
    }
    break;
   case 0x7d:case 0x7e:
    b=a>>4;a&=15;REG(a+1);REG(b+1);
    add(&o,"{let v=%s((BigInt(r[%u]|0)<<32n)|BigInt(r[%u]>>>0));r[%u]=Number(BigInt.asIntN(32,v));r[%u]=Number(BigInt.asIntN(32,v>>32n));}",op==0x7d?"-":"~",b+1,b,a,a+1);break;
   case 0x31:
    b=y&255;k=y>>8;REG(a);REG(b+1);REG(k+1);
    add(&o,"{let h=(r[%u]|0)-(r[%u]|0),l=(r[%u]>>>0)-(r[%u]>>>0);r[%u]=Math.sign(h||l);}",b+1,k+1,b,k,a);
    break;
   case 0x81:case 0x84:case 0x8d:case 0x8e:case 0x8f:
    b=a>>4;a&=15;REG(a);REG(b);
    if(op==0x81){
     REG(a+1);add(&o,"{let v=r[%u]|0;r[%u]=v;r[%u]=v>>31;}",b,a,a+1);
    }else if(op==0x84){
     REG(b+1);add(&o,"r[%u]=r[%u]|0;",a,b);
    }else if(op==0x8e)add(&o,"r[%u]=r[%u]&65535;",a,b);
    else{unsigned shift=op==0x8d?24:16;add(&o,"r[%u]=(r[%u]<<%u)>>%u;",a,b,shift,shift);}
    break;
   case 0x0e:if(return_kind(sig)!='V')goto fail;add(&o,"return undefined;");terminal=1;break;
   case 0x0f:if(return_kind(sig)=='F'){REG(a);add(&o,"return float(r[%u]);",a);terminal=1;break;}if(!strchr("IZBCS",return_kind(sig)))goto fail;REG(a);add(&o,"return r[%u]|0;",a);terminal=1;break;
   case 0x11:if(!reference_kind(return_kind(sig)))goto fail;REG(a);add(&o,"return r[%u]===0?null:r[%u];",a,a);terminal=1;break;
   case 0x12:lit=(int32_t)(a>>4);if(lit>=8)lit-=16;a&=15;REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x13:lit=(int16_t)y;REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x14:lit=(int32_t)((uint32_t)y|((uint32_t)z<<16));REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x15:lit=(int32_t)((uint32_t)y<<16);REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x1a:case 0x1b:REG(a);add(&o,"r[%u]=",a);if(!literal(&d,(uint32_t)y|((uint32_t)z<<16),&o))goto fail;add(&o,";");break;
   case 0x2b:case 0x2c:
    REG(a);if(!emit_switch(&o,code,starts,count,pc,a,op==0x2c))goto fail;terminal=1;break;
   case 0x27:REG(a);add(&o,"throw javaThrown(r[%u]);",a);terminal=1;break;
   case 0x28:case 0x29:case 0x2a:
    lit=op==0x28?(int8_t)a:op==0x29?(int16_t)y:(int32_t)((uint32_t)y|((uint32_t)z<<16));
    if(is_handler(&tries,(int64_t)pc+lit)||!jump(&o,starts,count,(int64_t)pc+lit))goto fail;terminal=1;break;
   case 0x7b:case 0x7c:b=a>>4;a&=15;REG(a);REG(b);add(&o,"r[%u]=(%sr[%u])|0;",a,op==0x7b?"-":"~",b);break;
   default:
    if(op>=0x32&&op<=0x3d){
     const char *cmp[]={"===","!==","<",">=","<=",">"};unsigned q=op>=0x38?op-0x38:op-0x32;
     if(op<0x38){b=a>>4;a&=15;REG(a);REG(b);add(&o,"if(r[%u]%sr[%u]){",a,cmp[q],b);}
     else {REG(a);add(&o,"if(r[%u]%s0){",a,cmp[q]);}
     if(!jump(&o,starts,count,(int64_t)pc+(int16_t)y))goto fail;add(&o,"}");
    }else if(op>=0x9b&&op<=0xa5){if(!wide_binary(&o,op-0x9b,a,y&255,y>>8,regs))goto fail;}
    else if(op>=0xbb&&op<=0xc5){b=a>>4;a&=15;if(!wide_binary(&o,op-0xbb,a,a,b,regs))goto fail;}
    else if(op>=0xa6&&op<=0xaa){b=y&255;k=y>>8;REG(a);REG(b);REG(k);add(&o,"r[%u]=bits(float(r[%u])%sfloat(r[%u]));",a,b,(const char*[]){"+","-","*","/","%"}[op-0xa6],k);}
    else if(op>=0xc6&&op<=0xca){b=a>>4;a&=15;REG(a);REG(b);add(&o,"r[%u]=bits(float(r[%u])%sfloat(r[%u]));",a,a,(const char*[]){"+","-","*","/","%"}[op-0xc6],b);}
    else if(op>=0x90&&op<=0x9a){b=y&255;k=y>>8;REG(a);REG(b);REG(k);if(!binary(&o,op-0x90,a,b,NULL,k,0))goto fail;}
    else if(op>=0xb0&&op<=0xba){b=a>>4;a&=15;REG(a);REG(b);if(!binary(&o,op-0xb0,a,a,NULL,b,0))goto fail;}
    else if(op>=0xd0&&op<=0xd7){b=a>>4;a&=15;REG(a);REG(b);lit=(int16_t)y;snprintf(rhs,sizeof rhs,"%d",lit);if(op==0xd1)add(&o,"r[%u]=(%d-r[%u])|0;",a,lit,b);else if(!binary(&o,op-0xd0,a,b,rhs,0,1))goto fail;}
    else if(op>=0xd8&&op<=0xe2){b=y&255;REG(a);REG(b);lit=(int8_t)(y>>8);snprintf(rhs,sizeof rhs,"%d",lit);if(op==0xd9)add(&o,"r[%u]=(%d-r[%u])|0;",a,lit,b);else if(!binary(&o,op-0xd8,a,b,rhs,0,1))goto fail;}
    else goto fail;
  }
#undef REG
  if(!terminal&&!jump(&o,starts,count,(int64_t)pc+w))goto fail;
  if(o.bad){why="Generated JavaScript size limit";goto fail;}pc+=w;
 }
 if(!add(&o,"default:throw Error('DEX PC');}"))goto fail;
 if(tries.count&&!emit_handlers(&d,&o,&tries))goto fail;
 if(!add(&o,"}throw Error('DEX instruction limit');})"))goto fail;
 free(tries.items);free(starts);*out=o;return 1;
fail:if(at!=UINT32_MAX)snprintf(err,256,"method %u pc %u (0x%02x): %s",method,at,opcode,why);else snprintf(err,256,"%s",why);
failmsg:free(tries.items);free(starts);*out=o;return 0;
}

static int compile_bundle(const void *image,size_t size,const char *cls,const char *name,const char *sig,
                          const DexProperty *properties,size_t property_count,const DexSuspendPoint *point,
                          const DexHostBinding *bindings,size_t binding_count,unsigned stateless,
                          unsigned profile,unsigned fuel,const DexHostCallback *callbacks,size_t callback_count,const char *input_adapter,
                          char **js,char err[256]){
 Dex d={0};Bundle bundle={.properties=properties,.property_count=property_count,.suspend=point,.bindings=bindings,.binding_count=binding_count,.trusted_profile=profile};Out out={0};*js=NULL;
 uint32_t entry=0,off=0,flags=0,root_type=0;unsigned argc=0;
 const char *why="Invalid DEX or unsupported entry method";
 if(binding_count>512||(binding_count&&!bindings)||callback_count>32||(callback_count&&!callbacks)||fuel>5000000||!open_dex(&d,image,size)||d.nt>65536||d.nc>65535||d.nm>65536||!cls||!name||!sig)goto fail;
 d.classes=calloc(d.nt,sizeof(*d.classes));
 if(!d.classes)goto fail;
 for(unsigned i=0;i<d.nc;i++){
  unsigned type=u32(d.b+d.co+32*i);
  if(type>=d.nt||d.classes[type])goto fail;
  d.classes[type]=i+1;
 }
 if(stateless){
  if(!stateless_entry(&d,cls,name,sig,&root_type,&entry,&flags,&argc))goto fail;
 }else if(!locate(&d,cls,name,sig,&off,&flags,&argc,&entry))goto fail;
 add(&out,"(function(...input){let fuel=%u;const m=Object.create(null);"
     "let scratch;function bits(v){if(!scratch)scratch=new DataView(new ArrayBuffer(4));scratch.setFloat32(0,v);return scratch.getInt32(0);}"
     "function float(v){if(!scratch)scratch=new DataView(new ArrayBuffer(4));scratch.setInt32(0,v);return scratch.getFloat32(0);}"
     "const isa=(v,t)=>!!(v&&Array.isArray(v.types)&&v.types.includes(t));"
     "function fields(v,t){if(!isa(v,t))throw Error('DEX receiver');return v.fields;}"
     "function fieldAccess(v,t,id){const f=fields(v,t);if(!f||(v===sourceReceiver&&!Object.hasOwn(f,id)))throw Error('DEX source requires initialization');return f;}"
     "let sourceReceiver=null;",fuel?fuel:100000);
 add(&out,"%s",DEX_RUNTIME_HELPERS);
 if(stateless&&(!emit_stateless_receiver(&d,&out,root_type)||!add(&out,"sourceReceiver=receiver;")||!emit_profile_seeds(&d,&bundle,&out,root_type)))goto fail;
 if(input_adapter&&!add(&out,"input=(%s)(input);",input_adapter))goto fail;
 if(point){
  const char *suffix="Lkotlin/coroutines/Continuation;)Ljava/lang/Object;";
  size_t len=strlen(sig),tail=strlen(suffix);
  if(!!point->owner!=!!point->method||len<tail||strcmp(sig+len-tail,suffix))goto fail;
  add(&out,"const root={},marker={},failure=Symbol(),endpoints=new Set(),continuationFrames=new WeakSet();let pending;");
  unsigned index=!(flags&8)&&!stateless;
  for(const char *p=sig+1;*p!=')';p++,index++){
   if(reference_kind(*p)){
    const char *last=p+descriptor_len(p,0)-1;
    if(point->owner&&(size_t)(last-p+1)==strlen(point->owner)&&!memcmp(p,point->owner,last-p+1))
     add(&out,"if(input[%u]!=null)endpoints.add(input[%u]);",index,index);
    p=last;
   }
  }
 }
 unsigned entry_type=u16(d.b+d.mo+8*entry),entry_flags=flags;
 if((entry_flags&8)&&!plan_init(&d,&bundle,entry_type)){why="Unsupported entry class initialization";goto fail;}
 if(!enqueue(&bundle,entry))goto fail;
 bundle.callbacks=callbacks;bundle.callback_count=callback_count;
 if(stateless&&!plan_callbacks(&d,&bundle,root_type)){why="Unsupported root callback";goto fail;}
 if(!stateless)for(size_t i=0;i<callback_count;i++){uint32_t t,id,f;unsigned n;
  if(!stateless_entry(&d,callbacks[i].owner,callbacks[i].method,callbacks[i].signature,&t,&id,&f,&n)||!plan_callbacks(&d,&bundle,t)){why="Unsupported registered callback";goto fail;}
 }
 /* The entry need not be first if its class initializer was queued. */
 const char *entry_sig=sig;

 for(unsigned i=0;i<bundle.count;i++){
  unsigned id=bundle.ids[i];char descriptor[DESCRIPTOR_LIMIT];
  const uint8_t *m=d.b+d.mo+8*id;Member method;
  if(!resolve(&d,u16(m),id,0,&method)||method.id!=id||!signature(&d,id,descriptor,&argc))goto fail;
  sig=id==entry?entry_sig:descriptor;off=method.code;flags=method.flags;
  if(flags&(0x100|0x400|0x20|0x20000)){why="Unsupported native, abstract or synchronized method";goto fail;}
  if(!add(&out,"m[%u]=",id)||!emit_method(d,&bundle,&out,id,off,flags,argc,sig,err)){
   if(out.bad)goto fail;
   free(out.p);free(d.classes);return -1;
  }
  add(&out,";");
 }
 for(size_t i=0;i<callback_count;i++)if((bundle.callback_mask&(UINT32_C(1)<<i))&&!emit_callback(&d,&bundle,&out,callbacks+i)){why="Unsupported registered callback";goto fail;}
 for(unsigned i=0;i<bundle.init_count;i++){
  InitClass *c=bundle.inits+i;
  if(c->parent!=UINT32_MAX)add(&out,"parents[%u]=%u;",c->type,c->parent);
  if(c->method!=UINT32_MAX)add(&out,"initializers[%u]=%u;",c->type,c->method);
 }
 if(entry_flags&8)add(&out,"init(%u);",entry_type);
 if(point){
  add(&out,"function step(v){if(v!==marker)return {done:true,value:v};"
      "if(!pending)throw Error('Missing suspension');const p=pending;pending=null;let used=false;"
      "function advance(x){if(used)throw Error('Already resumed');used=true;let f=p.frame;"
      "while(f!==root){if(!f||!m[f.resumeId]||--fuel<0)throw Error('Invalid continuation');"
      "x=m[f.resumeId](f,x);if(x===marker)return step(x);f=f.parent;}"
      "if(x?.[failure])throw x.error;return step(x);}"
      "return {done:false,receiver:p.receiver,resume:advance,fail:e=>advance({[failure]:true,error:e})};}"
      "return step(m[%u](%s...input,root));})",entry,stateless?"receiver,":"");
 }else add(&out,"return m[%u](%s...input);})",entry,stateless?"receiver,":"");
 if(out.bad)goto fail;
 free(d.classes);*js=out.p;err[0]=0;return 0;
fail:snprintf(err,256,"%s",out.bad?"AOT bundle size limit":why);free(out.p);free(d.classes);return -1;
}

int dex_aot_compile_bound(const void *image,size_t size,const char *cls,const char *name,const char *sig,
                          const DexProperty *properties,size_t property_count,char **js,char err[256]){
 return compile_bundle(image,size,cls,name,sig,properties,property_count,NULL,NULL,0,0,0,0,NULL,0,NULL,js,err);
}
int dex_aot_compile_resumable(const void *image,size_t size,const char *cls,const char *name,const char *sig,
                             const DexSuspendPoint *point,char **js,char err[256]){
 if(!point){*js=NULL;snprintf(err,256,"Missing suspend point");return -1;}
 return compile_bundle(image,size,cls,name,sig,NULL,0,point,NULL,0,0,0,0,NULL,0,NULL,js,err);
}
int dex_aot_compile_ex(const void *image,size_t size,const char *cls,const char *name,const char *sig,
                       const DexAotOptions *options,char **js,char err[256]){
 DexAotOptions empty={0};if(!options)options=&empty;
 return compile_bundle(image,size,cls,name,sig,options->properties,options->property_count,
                       options->suspend,options->bindings,options->binding_count,options->stateless_receiver,
                       options->trusted_profile,options->fuel,options->callbacks,options->callback_count,options->input_adapter,js,err);
}
int dex_aot_compile(const void *image,size_t size,const char *cls,const char *name,const char *sig,char **js,char err[256]){
 return dex_aot_compile_bound(image,size,cls,name,sig,NULL,0,js,err);
}

#include "dex_factory.inc"
