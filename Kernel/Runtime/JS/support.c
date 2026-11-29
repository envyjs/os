#include "compat/stdlib.h"
#include "compat/string.h"
#include "compat/stdio.h"
#include "compat/math.h"
#include "compat/time.h"
#include "../../Platform/platform.h"
#include <stdint.h>
/* Reclaimable allocator for interpreter bytecode, objects, and GC scratch. */
static _Alignas(16) uint8_t heap[8u*1024u*1024u];
typedef struct {uint32_t size,next,free,previous;} block;
static int initialized;
static uint32_t cursor;
int envy_js_errno;
void *envy_js_alloc(void *context,void *pointer,int count){
    (void)context;
    if(!initialized){*(block *)heap=(block){sizeof(heap)-sizeof(block),0,1,0};initialized=1;}
    if(count<0||(uint32_t)count>sizeof(heap)-32)return NULL;
    if(!count){
        if(!pointer)return NULL;
        block *b=(block *)pointer-1;uint32_t off=(uint32_t)((uint8_t *)b-heap);b->free=1;
        if(off){block *previous=(block *)(heap+b->previous);
            if(previous->free){previous->size+=sizeof(block)+b->size;previous->next=b->next;off=b->previous;b=previous;}}
        if(b->next){block *next=(block *)(heap+b->next);
            if(next->free){b->size+=sizeof(block)+next->size;b->next=next->next;}}
        if(b->next)((block *)(heap+b->next))->previous=off;
        cursor=off;
        return NULL;
    }
    uint32_t size=((uint32_t)count+15)&~15u;
    if(pointer&&((block *)pointer-1)->size>=size)return pointer;
    uint32_t start=cursor,off=start;
    do{block *b=(block *)(heap+off);
        if(b->free&&b->size>=size){
            if(b->size-size>=32){uint32_t next=off+sizeof(block)+size;
                *(block *)(heap+next)=(block){b->size-size-sizeof(block),b->next,1,off};
                if(b->next)((block *)(heap+b->next))->previous=next;b->next=next;b->size=size;}
            b->free=0;cursor=b->next;void *result=b+1;
            if(pointer){memcpy(result,pointer,((block *)pointer-1)->size);envy_js_alloc(context,pointer,0);}return result;
        }
        off=b->next;
    }while(off!=start);
    return NULL;
}
void envy_js_abort(void){for(;;){}}
char *envy_strcpy(char *d,const char *s){char *result=d;while((*d++=*s++)){}return result;}
char *envy_strcat(char *d,const char *s){envy_strcpy(d+strlen(d),s);return d;}
char *envy_strrchr(const char *s,int c){const char *found=NULL;do{if(*s==c)found=s;}while(*s++);return (char *)found;}
int envy_atoi(const char *s){int n=0,negative=0;while(*s&&*s<=32)s++;if(*s=='-'||*s=='+')negative=*s++=='-';while(*s>='0'&&*s<='9')n=n*10+*s++-'0';return negative?-n:n;}
static void emit(char *out,size_t size,size_t *used,char c){if(*used+1<size)out[*used]=c;(*used)++;}
int envy_vsnprintf(char *out,size_t size,const char *format,va_list args){
    size_t used=0;
    while(*format){if(*format!='%'){emit(out,size,&used,*format++);continue;}format++;
        if(*format=='%'){emit(out,size,&used,*format++);continue;}
        int pad=0;char padding=' ';if(*format=='0'){padding='0';format++;}
        while(*format>='0'&&*format<='9')pad=pad*10+*format++-'0';
        if(*format=='.'){format++;while(*format>='0'&&*format<='9')format++;}
        int wide=0;if(*format=='l'||*format=='z'){wide=1;format++;if(*format=='l')format++;}
        char type=*format++;(void)wide;
        if(type=='s'){const char *s=va_arg(args,const char *);if(!s)s="(null)";while(*s)emit(out,size,&used,*s++);}
        else if(type=='c')emit(out,size,&used,(char)va_arg(args,int));
        else if(type=='d'||type=='i'||type=='u'||type=='x'||type=='p'){
            uint32_t n=va_arg(args,uint32_t);int negative=(type=='d'||type=='i')&&(int32_t)n<0;
            if(negative)n=0-n;char digits[12];int count=0;uint32_t base=type=='x'||type=='p'?16:10;
            do{digits[count++]="0123456789abcdef"[n%base];n/=base;}while(n);
            if(negative)emit(out,size,&used,'-');while(pad>count){emit(out,size,&used,padding);pad--;}
            while(count)emit(out,size,&used,digits[--count]);
        }else if(type=='g'||type=='f'){double n=va_arg(args,double);(void)n;emit(out,size,&used,'?');}
    }
    if(size)out[used<size?used:size-1]=0;return (int)used;
}
int envy_snprintf(char *out,size_t size,const char *format,...){va_list a;va_start(a,format);int n=envy_vsnprintf(out,size,format,a);va_end(a);return n;}
int envy_sprintf(char *out,const char *format,...){va_list a;va_start(a,format);int n=envy_vsnprintf(out,0x7fffffff,format,a);va_end(a);return n;}
int envy_fputc(int c,FILE *f){(void)f;char text[2]={(char)c,0};platform_debug_write(text);return c;}
int envy_fputs(const char *s,FILE *f){while(*s)envy_fputc(*s++,f);return 0;}
int envy_printf(const char *format,...){char out[512];va_list a;va_start(a,format);int n=envy_vsnprintf(out,sizeof(out),format,a);va_end(a);envy_fputs(out,NULL);return n;}
time_t envy_js_time(time_t *out){extern int64_t envy_js_now_ms(void);time_t t=(time_t)(envy_js_now_ms()/1000);if(out)*out=t;return t;}

int envy_fprintf(FILE *f,const char *format,...){char out[512];va_list args;va_start(args,format);int n=envy_vsnprintf(out,sizeof(out),format,args);va_end(args);envy_fputs(out,f);return n;}
#include "compat/sys/time.h"
extern int64_t envy_js_now_ms(void);
int gettimeofday(struct timeval *tv,void *zone){(void)zone;int64_t ms=envy_js_now_ms();tv->tv_sec=(long)(ms/1000);tv->tv_usec=(long)((ms%1000)*1000);return 0;}

