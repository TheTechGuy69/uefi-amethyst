/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "mini.h"
int errno;
void *memcpy(void *d, const void *s, size_t n){ uint8_t *a=d; const uint8_t *b=s;
  if((((uintptr_t)a|(uintptr_t)b)&7)==0) for(;n>=8;n-=8,a+=8,b+=8) *(uint64_t*)a=*(const uint64_t*)b;
  while(n--) *a++=*b++; return d; }
void *memmove(void *d, const void *s, size_t n){ uint8_t *a=d; const uint8_t *b=s; if(a<=b||a>=b+n) return memcpy(d,s,n); while(n--) a[n]=b[n]; return d; }
void *memset(void *d, int c, size_t n){ uint8_t *a=d; while(n--) *a++=(uint8_t)c; return d; }
int memcmp(const void *x, const void *y, size_t n){ const uint8_t *a=x,*b=y; for(;n--;a++,b++) if(*a!=*b) return *a-*b; return 0; }
size_t strlen(const char *s){ size_t n=0; while(s[n]) n++; return n; }
char *strcpy(char *d,const char *s){ char *r=d; while((*d++=*s++)); return r; }
char *strncpy(char *d,const char *s,size_t n){ size_t i=0; for(;i<n&&s[i];i++) d[i]=s[i]; for(;i<n;i++) d[i]=0; return d; }
char *strcat(char *d,const char *s){ strcpy(d+strlen(d),s); return d; }
int toupper(int c){ return c>='a'&&c<='z'?c-32:c; } int tolower(int c){ return c>='A'&&c<='Z'?c+32:c; }
int isspace(int c){ return c==' '||(c>=9&&c<=13); } int isdigit(int c){ return c>='0'&&c<='9'; }
int isupper(int c){ return c>='A'&&c<='Z'; } int isalpha(int c){ c=toupper(c); return c>='A'&&c<='Z'; } int isprint(int c){ return c>=32&&c<127; } int isalnum(int c){ return isalpha(c)||isdigit(c); }
int strcmp(const char *a,const char *b){ while(*a&&*a==*b) a++,b++; return (uint8_t)*a-(uint8_t)*b; }
int strncmp(const char *a,const char *b,size_t n){ for(;n;n--,a++,b++) if(*a!=*b||!*a) return (uint8_t)*a-(uint8_t)*b; return 0; }
int strcasecmp(const char *a,const char *b){ while(*a&&tolower(*a)==tolower(*b)) a++,b++; return tolower((uint8_t)*a)-tolower((uint8_t)*b); }
int strncasecmp(const char *a,const char *b,size_t n){ for(;n;n--,a++,b++) if(tolower(*a)!=tolower(*b)||!*a) return tolower((uint8_t)*a)-tolower((uint8_t)*b); return 0; }
char *strchr(const char *s,int c){ for(;;s++){ if(*s==(char)c) return (char*)s; if(!*s) return 0; } }
char *strrchr(const char *s,int c){ const char *r=0; for(;;s++){ if(*s==(char)c) r=s; if(!*s) return (char*)r; } }
char *strstr(const char *h,const char *n){ size_t l=strlen(n); for(;;h++){ if(!strncmp(h,n,l)) return (char*)h; if(!*h) return 0; } }
/* heap: the size sits in front of every block */
void *malloc(size_t n){ size_t *p=plat_alloc(n+16); if(!p) return 0; p[0]=n; return p+2; }
void free(void *p){ if(p) plat_free((size_t*)p-2); }
void *calloc(size_t a,size_t b){ if(b&&a>(size_t)-1/b) return 0; void *p=malloc(a*b); if(p) memset(p,0,a*b); return p; }
void *realloc(void *o,size_t n){ void *p=malloc(n); if(p&&o){ size_t k=((size_t*)o)[-2]; memcpy(p,o,k<n?k:n); free(o); } return p; }
char *strdup(const char *s){ char *p=malloc(strlen(s)+1); return p?strcpy(p,s):0; }
int abs(int v){ return v<0?-v:v; } double fabs(double v){ return v<0?-v:v; }
long strtol(const char *s,char **e,int b){ while(isspace(*s)) s++; int neg=0; if(*s=='-'||*s=='+') neg=*s++=='-';
  if((b==0||b==16)&&s[0]=='0'&&(s[1]|32)=='x'){ s+=2; b=16; } else if(b==0) b=s[0]=='0'?8:10;
  unsigned long v=0; for(;;s++){ int c=tolower(*s),d=isdigit(c)?c-'0':isalpha(c)?c-'a'+10:99; if(d>=b) break; v=v*b+d; } if(e) *e=(char*)s; return neg?-(long)v:(long)v; }
int atoi(const char *s){ return (int)strtol(s,0,10); }
double atof(const char *s){ char *e; long i=strtol(s,&e,10); double v=i<0?-i:i,f=.1; if(*e=='.') for(e++;isdigit(*e);e++,f/=10) v+=(*e-'0')*f; return *s=='-'?-v:v; }
char *getenv(const char *n){ (void)n; return 0; } int system(const char *c){ (void)c; return -1; }
/* printf: flags - 0, width, precision, * , h l ll z, d i u x X p c s % f */
int vsnprintf(char *o,size_t cap,const char *f,va_list ap){ size_t n=0;
#define PUT(ch) do{ if(n+1<cap) o[n]=(ch); n++; }while(0)
  for(;*f;f++){ if(*f!='%'){ PUT(*f); continue; } f++; int left=0,zero=0,w=0,p=-1,l=0,plus=0;
    for(;;f++){ if(*f=='-') left=1; else if(*f=='0') zero=1; else if(*f=='+') plus=1; else if(*f==' '||*f=='#'){} else break; }
    if(*f=='*'){ w=va_arg(ap,int); f++; if(w<0){ left=1; w=-w; } } else while(isdigit(*f)) w=w*10+*f++-'0';
    if(*f=='.'){ f++; p=0; if(*f=='*'){ p=va_arg(ap,int); f++; } else while(isdigit(*f)) p=p*10+*f++-'0'; }
    for(;;f++){ if(*f=='l') l++; else if(*f=='z') l=2; else if(*f!='h') break; }
    char t[72]; const char *s=t; int len=0,neg=0; 
    if(!*f) break;
    if(*f=='s'){ s=va_arg(ap,char*); if(!s) s="(null)"; while((p<0||len<p)&&s[len]) len++; zero=0; }
    else if(*f=='c'){ t[0]=(char)va_arg(ap,int); len=1; zero=0; }
    else if(*f=='%'){ t[0]='%'; len=1; zero=0; }
    else { uint64_t v; unsigned b=10; 
      if(*f=='d'||*f=='i'){ int64_t x=l>=2?va_arg(ap,int64_t):l?va_arg(ap,long):va_arg(ap,int); neg=x<0; v=neg?0-(uint64_t)x:(uint64_t)x; }
      else if(*f=='p'){ v=(uintptr_t)va_arg(ap,void*); b=16; }
      else if(*f=='f'){ double d=va_arg(ap,double); neg=d<0; if(neg) d=-d; int q=p<0?6:p>9?9:p; uint64_t m=1; for(int i=0;i<q;i++) m*=10; uint64_t x=(uint64_t)(d*(double)m+.5);
        char r[72]; int k=0; for(int i=0;i<q;i++){ r[k++]='0'+x%10; x/=10; } if(q) r[k++]='.'; do{ r[k++]='0'+x%10; x/=10; }while(x); while(k) t[len++]=r[--k]; v=0; b=0; }
      else { v=l>=2?va_arg(ap,uint64_t):l?va_arg(ap,unsigned long):va_arg(ap,unsigned); if((*f|32)=='x') b=16; }
      if(b){ char r[72]; int k=0; while(v||(!k&&p)){ unsigned d=v%b; r[k++]=d<10?'0'+d:(*f=='X'?'A':'a')+d-10; v/=b; } while(k<p&&k<64) r[k++]='0'; if(p>=0) zero=0; while(k) t[len++]=r[--k]; } }
    int sign=neg||(plus&&(*f=='d'||*f=='i')); int pad=w-len-sign; 
    if(!left&&!zero) while(pad-->0) PUT(' ');
    if(sign) PUT(neg?'-':'+');
    if(!left&&zero) while(pad-->0) PUT('0');
    for(int i=0;i<len;i++) PUT(s[i]);
    if(left) while(pad-->0) PUT(' ');
  } if(cap) o[n<cap?n:cap-1]=0; return (int)n; }
int snprintf(char *o,size_t c,const char *f,...){ va_list a; va_start(a,f); int r=vsnprintf(o,c,f,a); va_end(a); return r; }
int sprintf(char *o,const char *f,...){ va_list a; va_start(a,f); int r=vsnprintf(o,4096,f,a); va_end(a); return r; }
/* sscanf: only integers (%d %i %x) and literal text, all that DOOM uses here */
int sscanf(const char *s,const char *f,...){ va_list a; va_start(a,f); int n=0; for(;*f;f++){ if(isspace(*f)){ while(isspace(*s)) s++; continue; }
    if(*f!='%'){ if(*s!=*f) break; s++; continue; } f++; char *e; int b=*f=='i'?0:*f=='x'?16:10; if(*f!='d'&&*f!='i'&&*f!='x') break; long v=strtol(s,&e,b); if(e==s) break; *va_arg(a,int*)=(int)v; s=e; n++; } va_end(a); return n; }
int fscanf(FILE *f,const char *s,...){ (void)f;(void)s; return -1; }
/* files: the WAD (read only, in memory) and a few files in RAM (saved games). Nothing ever reaches a disk. */
struct ram { char name[64]; uint8_t *d; size_t n,cap; int used; };
struct mini_file { struct ram *r; const uint8_t *ro; size_t n,pos; int wr,open; };
static struct ram rams[16]; static struct mini_file files[8]; FILE mini_out, mini_err; static char lasterr[512];
static struct ram *find(const char *n){ for(int i=0;i<16;i++) if(rams[i].used&&!strcmp(rams[i].name,n)) return &rams[i]; return 0; }
static int is_wad(const char *n){ const char *b=strrchr(n,'/'); b=b?b+1:n; return plat_wad&&!strcasecmp(b,WAD_NAME); }
FILE *fopen(const char *n,const char *m){ FILE *f=0; for(int i=0;i<8;i++) if(!files[i].open){ f=&files[i]; break; } if(!f) return 0; memset(f,0,sizeof *f);
  if(is_wad(n)){ if(*m!='r') return 0; f->ro=plat_wad; f->n=plat_wad_size; f->open=1; return f; }
  struct ram *r=find(n); if(*m=='r'){ if(!r){ errno=ENOENT; return 0; } } else { if(!r) for(int i=0;i<16;i++) if(!rams[i].used){ r=&rams[i]; break; } if(!r||strlen(n)>=64) return 0; strcpy(r->name,n); r->used=1; if(*m=='w') r->n=0; f->wr=1; if(*m=='a') f->pos=r->n; }
  f->r=r; f->open=1; return f; }
int fclose(FILE *f){ if(f&&f!=stdout&&f!=stderr) f->open=0; return 0; }
size_t fread(void *p,size_t s,size_t c,FILE *f){ if(!s||!f->open) return 0; const uint8_t *d=f->ro?f->ro:f->r->d; size_t n=f->ro?f->n:f->r->n; size_t left=f->pos<n?n-f->pos:0; if(c>left/s) c=left/s; memcpy(p,d+f->pos,s*c); f->pos+=s*c; return c; }
size_t fwrite(const void *p,size_t s,size_t c,FILE *f){ if(f==stdout||f==stderr) return c; if(!f->wr) return 0; size_t n=s*c,e=f->pos+n; struct ram *r=f->r; if(e>r->cap){ if(e>4u<<20) return 0; uint8_t *q=realloc(r->d,e*2); if(!q) return 0; r->d=q; r->cap=e*2; } memcpy(r->d+f->pos,p,n); f->pos=e; if(e>r->n) r->n=e; return c; }
int fseek(FILE *f,long o,int w){ size_t n=f->ro?f->n:f->r->n; int64_t b=w==SEEK_SET?0:w==SEEK_CUR?(int64_t)f->pos:(int64_t)n; b+=o; if(b<0||(size_t)b>n) return -1; f->pos=(size_t)b; return 0; }
long ftell(FILE *f){ return (long)f->pos; } int fflush(FILE *f){ (void)f; return 0; } int feof(FILE *f){ return f->pos>=(f->ro?f->n:f->r->n); }
int remove(const char *n){ struct ram *r=find(n); if(!r) return -1; free(r->d); memset(r,0,sizeof *r); return 0; }
int rename(const char *a,const char *b){ struct ram *r=find(a); if(!r||strlen(b)>=64) return -1; remove(b); strcpy(r->name,b); return 0; }
int mkdir(const char *n,int m){ (void)n;(void)m; return 0; }
int vfprintf(FILE *f,const char *s,va_list a){ char b[512]; int r=vsnprintf(b,sizeof b,s,a); if(f==stdout||f==stderr){ plat_print(b); if(f==stderr){ size_t k=strlen(lasterr); if(k+strlen(b)<sizeof lasterr) strcpy(lasterr+k,b); else strcpy(lasterr,b); } } else fwrite(b,1,strlen(b),f); return r; }
int fprintf(FILE *f,const char *s,...){ va_list a; va_start(a,s); int r=vfprintf(f,s,a); va_end(a); return r; }
int printf(const char *s,...){ va_list a; va_start(a,s); int r=vfprintf(stdout,s,a); va_end(a); return r; }
int puts(const char *s){ return printf("%s\n",s); } int putchar(int c){ return printf("%c",c); } int fputs(const char *s,FILE *f){ return fprintf(f,"%s",s); } int fputc(int c,FILE *f){ return fprintf(f,"%c",c); } int getchar(void){ return -1; }
int atexit(void (*f)(void)){ (void)f; return 0; }
_Noreturn void exit(int c){ plat_exit(c,lasterr); } _Noreturn void abort(void){ plat_exit(3,"ABORT"); }
_Noreturn void mini_assert(const char *x,const char *f,int l){ fprintf(stderr,"ASSERT %s %s %d",x,f,l); exit(3); }
