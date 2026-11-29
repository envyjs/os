#include "../../Runtime/JS/compat/math.h"
static double round_mode(double x,unsigned short mode){unsigned short old,changed;double r;
    __asm__ volatile("fnstcw %0":"=m"(old));changed=(old&~0xc00u)|mode;
    __asm__ volatile("fldcw %1; frndint; fldcw %2":"=t"(r):"m"(changed),"m"(old),"0"(x));return r;}
double envy_floor(double x){return round_mode(x,0x400);}
double envy_ceil(double x){return round_mode(x,0x800);}
double envy_sqrt(double x){double r;__asm__("fsqrt":"=t"(r):"0"(x));return r;}
double envy_sin(double x){double r;__asm__("fsin":"=t"(r):"0"(x));return r;}
double envy_cos(double x){double r;__asm__("fcos":"=t"(r):"0"(x));return r;}
double envy_tan(double x){return envy_sin(x)/envy_cos(x);}
double envy_atan2(double y,double x){double r;__asm__("fpatan":"=t"(r):"0"(x),"u"(y):"st(1)");return r;}
double envy_atan(double x){return envy_atan2(x,1);}
double envy_asin(double x){return envy_atan2(x,envy_sqrt(1-x*x));}
double envy_acos(double x){return envy_atan2(envy_sqrt(1-x*x),x);}
double envy_fmod(double x,double y){double r;unsigned short status;
    __asm__ volatile("1: fprem; fnstsw %%ax; testw $0x400,%%ax; jnz 1b":"=t"(r),"=a"(status):"0"(x),"u"(y));return r;}
static double log2_value(double x){double r;__asm__("fyl2x":"=t"(r):"0"(x),"u"(1.0):"st(1)");return r;}
double envy_log(double x){return log2_value(x)*0.69314718055994530942;}
static double exp2_value(double x){if(isnan(x))return x;if(x>1024)return INFINITY;if(x<-1075)return 0;
    double whole=envy_floor(x),fraction=x-whole,r;
    __asm__("f2xm1; fld1; faddp":"=t"(r):"0"(fraction));
    __asm__("fscale":"=t"(r):"0"(r),"u"(whole));return r;}
double envy_exp(double x){return exp2_value(x*1.4426950408889634074);}
double envy_pow(double x,double y){
    if(y==0)return 1;if(isnan(y)||isnan(x))return NAN;
    if(x==0)return y<0?INFINITY:0;
    if(x<0){if(!isfinite(y)||envy_floor(y)!=y)return NAN;double n=exp2_value(log2_value(-x)*y);return envy_fmod(y,2)!=0?-n:n;}
    return exp2_value(log2_value(x)*y);
}
