#include "../../Runtime/JS/compat/math.h"

double envy_floor(double x){if(!isfinite(x)||x>9.22e18||x< -9.22e18)return x;int64_t n=(int64_t)x;return (double)(n-(x<(double)n));}
double envy_ceil(double x){if(!isfinite(x)||x>9.22e18||x< -9.22e18)return x;int64_t n=(int64_t)x;return (double)(n+(x>(double)n));}
double envy_sqrt(double x){if(x<0)return NAN;if(x==0||isinf(x))return x;double r=x>1?x:1;for(unsigned i=0;i<32;i++)r=(r+x/r)*0.5;return r;}
double envy_fmod(double x,double y){if(y==0||!isfinite(x)||isnan(y))return NAN;if(isinf(y))return x;return x-envy_floor(x/y)*y;}
double envy_trunc(double x){return x<0?envy_ceil(x):envy_floor(x);}
double envy_sin(double x){const double pi=3.14159265358979323846,two_pi=6.28318530717958647692;x=envy_fmod(x,two_pi);if(x>pi)x-=two_pi;if(x< -pi)x+=two_pi;double x2=x*x,term=x,sum=x;for(unsigned n=1;n<10;n++){term*=-x2/((2*n)*(2*n+1));sum+=term;}return sum;}
double envy_cos(double x){return envy_sin(x+1.57079632679489661923);}
double envy_tan(double x){return envy_sin(x)/envy_cos(x);}
double envy_atan(double x){int neg=x<0;if(neg)x=-x;int invert=x>1;if(invert)x=1/x;double x2=x*x,term=x,sum=x;for(unsigned n=1;n<40;n++){term*=-x2;sum+=term/(2*n+1);}if(invert)sum=1.57079632679489661923-sum;return neg?-sum:sum;}
double envy_atan2(double y,double x){const double pi=3.14159265358979323846;if(x>0)return envy_atan(y/x);if(x<0)return y>=0?envy_atan(y/x)+pi:envy_atan(y/x)-pi;if(y>0)return pi/2;if(y<0)return -pi/2;return 0;}
double envy_asin(double x){return envy_atan2(x,envy_sqrt(1-x*x));}
double envy_acos(double x){return envy_atan2(envy_sqrt(1-x*x),x);}
double envy_log(double x){if(x<0)return NAN;if(x==0)return -INFINITY;if(isinf(x))return INFINITY;int exponent=0;while(x>=2){x*=0.5;exponent++;}while(x<1){x*=2;exponent--;}double z=(x-1)/(x+1),z2=z*z,term=z,sum=z;for(unsigned n=1;n<40;n++){term*=z2;sum+=term/(2*n+1);}return 2*sum+exponent*0.69314718055994530942;}
double envy_exp(double x){if(x>709)return INFINITY;if(x< -745)return 0;const double ln2=0.69314718055994530942;int n=(int)envy_floor(x/ln2);double r=x-n*ln2,term=1,sum=1;for(unsigned i=1;i<32;i++){term*=r/i;sum+=term;}while(n>0){sum*=2;n--;}while(n<0){sum*=0.5;n++;}return sum;}
double envy_pow(double x,double y){if(y==0)return 1;if(x<0){if(envy_floor(y)!=y)return NAN;double magnitude=envy_exp(y*envy_log(-x));return envy_fmod(y,2)==0?magnitude:-magnitude;}return envy_exp(y*envy_log(x));}
