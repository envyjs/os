#ifndef ENVY_IMAGE_MATH_H
#define ENVY_IMAGE_MATH_H
static inline float fabsf(float x){return x<0?-x:x;}
static inline double fabs(double x){return x<0?-x:x;}
static inline int isnan(double x){return x!=x;}
static inline float sqrtf(float x){if(x<=0)return x==0?0:0;float r=x>1?x:1;for(int i=0;i<20;i++)r=(r+x/r)*0.5f;return r;}
static inline double sqrt(double x){if(x<=0)return x==0?0:0;double r=x>1?x:1;for(int i=0;i<32;i++)r=(r+x/r)*0.5;return r;}
static inline float sinf(float x){const float pi=3.14159265358979323846f,two_pi=6.28318530717958647692f;while(x>pi)x-=two_pi;while(x< -pi)x+=two_pi;float x2=x*x,term=x,sum=x;for(int n=1;n<8;n++){term*=-x2/((2*n)*(2*n+1));sum+=term;}return sum;}
static inline float cosf(float x){return sinf(x+1.57079632679489661923f);}
static inline float tanf(float x){return sinf(x)/cosf(x);}
static inline float image_atan(float x){int negative=x<0;if(negative)x=-x;int invert=x>1;if(invert)x=1/x;float x2=x*x,term=x,sum=x;for(int n=1;n<24;n++){term*=-x2;sum+=term/(2*n+1);}if(invert)sum=1.57079632679489661923f-sum;return negative?-sum:sum;}
static inline float atan2f(float y,float x){const float pi=3.14159265358979323846f;if(x>0)return image_atan(y/x);if(x<0)return y>=0?image_atan(y/x)+pi:image_atan(y/x)-pi;if(y>0)return pi/2;if(y<0)return -pi/2;return 0;}
static inline float acosf(float x){if(x>1)x=1;if(x<-1)x=-1;return atan2f(sqrtf(1-x*x),x);}
static inline float floorf(float x){if(!(x>-2147483648.0f&&x<2147483648.0f))return x;int n=(int)x;return (float)(n-(x<(float)n));}
static inline float ceilf(float x){if(!(x>-2147483648.0f&&x<2147483648.0f))return x;int n=(int)x;return (float)(n+(x>(float)n));}
static inline float roundf(float x){return x<0?ceilf(x-0.5f):floorf(x+0.5f);}
static inline float fmodf(float x,float y){if(y==0)return 0;int n=(int)(x/y);return x-(float)n*y;}
/* NanoSVG calls pow only for decimal integer exponents. */
static inline double pow(double base,double exponent){
    if(exponent>308)return 1.7976931348623157e308;if(exponent<-308)return 0;
    int n=(int)exponent;double result=1;if(n<0){base=1/base;n=-n;}
    while(n){if(n&1)result*=base;n>>=1;if(n)base*=base;}return result;
}
#endif
