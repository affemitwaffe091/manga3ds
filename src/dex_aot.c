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
typedef struct {const uint8_t *b;size_t n;uint32_t ns,so,nt,to,np,po,nm,mo,nc,co;} Dex;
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
 d->nc=u32(p+96);d->co=u32(p+100);
 return table(d,d->so,d->ns,4)&&table(d,d->to,d->nt,4)&&table(d,d->po,d->np,12)&&table(d,d->mo,d->nm,8)&&table(d,d->co,d->nc,32);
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
static int type_sig(const Dex *d,uint32_t t,const char **s,int result){
 if(!**s)return 0;
 if(**s=='I'||**s=='Z'||(result&&**s=='V')){char b[2]={**s,0};if(!type_eq(d,t,b))return 0;(*s)++;return 1;}
 const char *str="Ljava/lang/String;";size_t n=strlen(str);
 if(!strncmp(*s,str,n)&&type_eq(d,t,str)){*s+=n;return 1;}return 0;
}
static int proto(const Dex *d,uint32_t p,const char *sig,unsigned *argc){
 if(p>=d->np||!*sig||*sig++!='(')return 0;
 const uint8_t *a=d->b+d->po+12*p;uint32_t off=u32(a+8),n=0;
 if(off){if(!range(d,off,4))return 0;n=u32(d->b+off);if(n>32||!range(d,(size_t)off+4,2*n))return 0;}
 for(uint32_t i=0;i<n;i++)if(!type_sig(d,u16(d->b+off+4+2*i),&sig,0))return 0;
 if(*sig++!=')'||!type_sig(d,u32(a+4),&sig,1)||*sig)return 0;
 *argc=n;return 1;
}
static int locate(const Dex *d,const char *cls,const char *name,const char *sig,uint32_t *code,uint32_t *flags,unsigned *argc){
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
    if(found++||!c)return 0;*code=c;*flags=f;*argc=a;
   }
  }
 }return found==1;
}
static unsigned width(unsigned op){
 if(op==0x00||op==0x01||op==0x07||op==0x0e||op==0x0f||op==0x11||op==0x12||op==0x28||op==0x7b||op==0x7c|| (op>=0xb0&&op<=0xba))return 1;
 if(op==0x02||op==0x08||op==0x13||op==0x15||op==0x1a||op==0x29||(op>=0x32&&op<=0x3d)||(op>=0x90&&op<=0x9a)||(op>=0xd0&&op<=0xd7)||(op>=0xd8&&op<=0xe2))return 2;
 if(op==0x03||op==0x09||op==0x14||op==0x1b||op==0x2a)return 3;
 return 0;
}
static int jump(Out *o,const uint8_t *starts,uint32_t count,int64_t t){
 return t>=0&&(uint64_t)t<count&&starts[t]&&add(o,"pc=%u;break;",(unsigned)t);
}
static int binary(Out *o,unsigned op,unsigned a,unsigned b,const char *rhs,unsigned c,int literal_rhs){
 if(op>10)return 0;
 char l[32],r[32];snprintf(l,sizeof l,"(r[%u]|0)",b);
 if(literal_rhs)snprintf(r,sizeof r,"(%s|0)",rhs);else snprintf(r,sizeof r,"(r[%u]|0)",c);
 switch(op){
 case 0:return add(o,"r[%u]=(%s+%s)|0;",a,l,r);
 case 1:return add(o,"r[%u]=(%s-%s)|0;",a,l,r);
 case 2:return add(o,"r[%u]=Math.imul(%s,%s);",a,l,r);
 case 3:case 4:return add(o,"if(%s===0)throw Error('DEX divide by zero');r[%u]=(%s%s%s)|0;",r,a,l,op==3?"/":"%",r);
 case 5:case 6:case 7:return add(o,"r[%u]=%s%s%s;",a,l,op==5?"&":op==6?"|":"^",r);
 case 8:case 9:case 10:return add(o,"r[%u]=(%s%s%s)|0;",a,l,op==8?"<<":op==9?">>":">>>",r);
 }return 0;
}
int dex_aot_compile(const void *image,size_t size,const char *cls,const char *name,const char *sig,char **js,char err[256]){
 *js=NULL;Dex d;Out o={0};uint8_t *starts=NULL;uint32_t off=0,flags=0;unsigned argc=0;
 const char *why="Invalid or unsupported DEX header";
 if(!open_dex(&d,image,size))goto fail;
 why="Method missing or unsupported signature";if(!cls||!name||!sig||!locate(&d,cls,name,sig,&off,&flags,&argc))goto fail;
 why="Invalid code item or unsupported exception handlers";
 if(off%4||!range(&d,off,16))goto fail;const uint8_t *c=d.b+off;
 unsigned regs=u16(c),ins=u16(c+2);uint32_t count=u32(c+12);
 if(!regs||regs>REG_CAP||ins>regs||ins!=argc+!(flags&8)||u16(c+6)||!count||count>CODE_CAP||!range(&d,(size_t)off+16,2*count))goto fail;
 const uint8_t *code=c+16;starts=calloc(count,1);if(!starts){why="Conversion memory limit";goto fail;}
 for(unsigned pc=0;pc<count;){
  unsigned x=u16(code+2*pc),op=x&255,w=width(op);
  if(!w||w>count-pc||(op==0&&x)){snprintf(err,256,"Unsupported DEX opcode 0x%02x at %u",op,pc);goto failmsg;}
  starts[pc]=1;pc+=w;
 }
 if(!add(&o,"(function(...args){if(args.length!==%u)throw Error('DEX arity');const r=Array(%u).fill(0);for(let i=0;i<args.length;i++)r[%u+i]=args[i];let pc=0;for(let fuel=100000;fuel>0;fuel--){switch(pc){",ins,regs,regs-ins))goto fail;
 for(unsigned pc=0;pc<count;){
  unsigned x=u16(code+2*pc),op=x&255,w=width(op),a=x>>8,b=0,k=0;int32_t lit=0;char rhs[32];
  unsigned y=w>=2?u16(code+2*(pc+1)):0,z=w>=3?u16(code+2*(pc+2)):0;
  int terminal=0;why="Invalid register, branch, literal, or return";
  if(!add(&o,"case %u:",pc))goto fail;
#define REG(i) do{if((i)>=regs)goto fail;}while(0)
  switch(op){
   case 0x00:break;
   case 0x01:case 0x07:b=a>>4;a&=15;REG(a);REG(b);add(&o,"r[%u]=r[%u];",a,b);break;
   case 0x02:case 0x08:b=y;REG(a);REG(b);add(&o,"r[%u]=r[%u];",a,b);break;
   case 0x03:case 0x09:a=y;b=z;REG(a);REG(b);add(&o,"r[%u]=r[%u];",a,b);break;
   case 0x0e:if(sig[strlen(sig)-1]!='V')goto fail;add(&o,"return undefined;");terminal=1;break;
   case 0x0f:if(sig[strlen(sig)-1]!='I'&&sig[strlen(sig)-1]!='Z')goto fail;REG(a);add(&o,"return r[%u]|0;",a);terminal=1;break;
   case 0x11:if(sig[strlen(sig)-1]!=';')goto fail;REG(a);add(&o,"return r[%u]===0?null:r[%u];",a,a);terminal=1;break;
   case 0x12:lit=(int32_t)(a>>4);if(lit>=8)lit-=16;a&=15;REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x13:lit=(int16_t)y;REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x14:lit=(int32_t)((uint32_t)y|((uint32_t)z<<16));REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x15:lit=(int32_t)((uint32_t)y<<16);REG(a);add(&o,"r[%u]=%d;",a,lit);break;
   case 0x1a:case 0x1b:REG(a);add(&o,"r[%u]=",a);if(!literal(&d,(uint32_t)y|((uint32_t)z<<16),&o))goto fail;add(&o,";");break;
   case 0x28:case 0x29:case 0x2a:
    lit=op==0x28?(int8_t)a:op==0x29?(int16_t)y:(int32_t)((uint32_t)y|((uint32_t)z<<16));
    if(!jump(&o,starts,count,(int64_t)pc+lit))goto fail;terminal=1;break;
   case 0x7b:case 0x7c:b=a>>4;a&=15;REG(a);REG(b);add(&o,"r[%u]=(%sr[%u])|0;",a,op==0x7b?"-":"~",b);break;
   default:
    if(op>=0x32&&op<=0x3d){
     const char *cmp[]={"===","!==","<",">=","<=",">"};unsigned q=op>=0x38?op-0x38:op-0x32;
     if(op<0x38){b=a>>4;a&=15;REG(a);REG(b);add(&o,"if(r[%u]%sr[%u]){",a,cmp[q],b);}
     else {REG(a);add(&o,"if(r[%u]%s0){",a,cmp[q]);}
     if(!jump(&o,starts,count,(int64_t)pc+(int16_t)y))goto fail;add(&o,"}");
    }else if(op>=0x90&&op<=0x9a){b=y&255;k=y>>8;REG(a);REG(b);REG(k);if(!binary(&o,op-0x90,a,b,NULL,k,0))goto fail;}
    else if(op>=0xb0&&op<=0xba){b=a>>4;a&=15;REG(a);REG(b);if(!binary(&o,op-0xb0,a,a,NULL,b,0))goto fail;}
    else if(op>=0xd0&&op<=0xd7){b=a>>4;a&=15;REG(a);REG(b);lit=(int16_t)y;snprintf(rhs,sizeof rhs,"%d",lit);if(op==0xd1)add(&o,"r[%u]=(%d-r[%u])|0;",a,lit,b);else if(!binary(&o,op-0xd0,a,b,rhs,0,1))goto fail;}
    else if(op>=0xd8&&op<=0xe2){b=y&255;REG(a);REG(b);lit=(int8_t)(y>>8);snprintf(rhs,sizeof rhs,"%d",lit);if(op==0xd9)add(&o,"r[%u]=(%d-r[%u])|0;",a,lit,b);else if(!binary(&o,op-0xd8,a,b,rhs,0,1))goto fail;}
    else goto fail;
  }
#undef REG
  if(!terminal&&!jump(&o,starts,count,(int64_t)pc+w))goto fail;
  if(o.bad){why="Generated JavaScript size limit";goto fail;}pc+=w;
 }
 if(!add(&o,"default:throw Error('DEX PC');}}throw Error('DEX instruction limit');})"))goto fail;
 free(starts);*js=o.p;err[0]=0;return 0;
fail:snprintf(err,256,"%s",why);
failmsg:free(starts);free(o.p);return -1;
}
