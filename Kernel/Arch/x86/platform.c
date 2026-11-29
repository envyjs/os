#include "io.h"
#include "../../Platform/platform.h"
#include <stdint.h>

static uint32_t pit_reload=65536u;
static uint16_t pit_last;
static uint64_t pit_elapsed;
static int pit_initialized;

void platform_clock_set_pit_reload(uint32_t reload){pit_reload=reload?reload:65536u;pit_initialized=0;}
static uint16_t pit_counter(void){out8(0x43,0);uint16_t low=in8(0x40);return low|(uint16_t)in8(0x40)<<8;}
uint64_t platform_uptime_ms(void){
    uint16_t now=pit_counter();
    if(!pit_initialized){pit_last=now;pit_initialized=1;return pit_elapsed;}
    uint32_t delta=pit_last>=now?(uint32_t)(pit_last-now):(uint32_t)pit_last+pit_reload-now;
    pit_last=now;pit_elapsed+=((uint64_t)delta*1000u)/1193182u;return pit_elapsed;
}
void platform_debug_write(const char *text){while(*text)out8(0xe9,(uint8_t)*text++);}

static uint8_t rtc_read(uint8_t reg){out8(0x70,reg);return in8(0x71);}
static int snapshot(uint8_t *v){
    const uint8_t regs[]={4,2,7,8,6};
    for(uint32_t attempt=0;attempt<8;attempt++){
        uint32_t budget=100000;while((rtc_read(10)&128)&&--budget){}
        if(!budget)return 0;uint8_t sec=rtc_read(0),mode=rtc_read(11);
        for(uint32_t i=0;i<5;i++)v[i]=rtc_read(regs[i]);
        if((rtc_read(10)&128)||sec!=rtc_read(0))continue;
        uint8_t pm=v[0]&128;v[0]&=127;
        if(!(mode&4))for(uint32_t i=0;i<5;i++)v[i]=(uint8_t)((v[i]>>4)*10+(v[i]&15));
        if(!(mode&2))v[0]=(uint8_t)(v[0]%12+(pm?12:0));
        v[3]--;return 1;
    }
    return 0;
}
int platform_get_datetime(platform_datetime *date){
    if(!date)return 0;uint8_t v[5];
    for(uint32_t attempt=0;attempt<8;attempt++){
        uint8_t sec=rtc_read(0),year=rtc_read(9),century=rtc_read(0x32),mode=rtc_read(11);
        if(!snapshot(v)||(rtc_read(10)&128)||sec!=rtc_read(0)||year!=rtc_read(9))continue;
        if(!(mode&4)){sec=(uint8_t)((sec>>4)*10+(sec&15));year=(uint8_t)((year>>4)*10+(year&15));century=(uint8_t)((century>>4)*10+(century&15));}
        date->year=(uint16_t)((century>=19&&century<=99?century:20)*100u+year);
        date->month=v[3];date->day=v[2];date->weekday=v[4];date->hour=v[0];date->minute=v[1];date->second=sec;return 1;
    }
    return 0;
}
int64_t platform_epoch_ms(void){
    uint8_t v[5];
    for(uint32_t attempt=0;attempt<8;attempt++){
        uint8_t second=rtc_read(0),year=rtc_read(9),century=rtc_read(0x32),mode=rtc_read(11);
        if(!snapshot(v)||(rtc_read(10)&128)||second!=rtc_read(0)||year!=rtc_read(9))continue;
        if(!(mode&4)){second=(uint8_t)((second>>4)*10+(second&15));year=(uint8_t)((year>>4)*10+(year&15));century=(uint8_t)((century>>4)*10+(century&15));}
        uint32_t full_year=(century>=19&&century<=99?century:20)*100u+year;
        if(full_year<1970||v[3]>=12||!v[2]||v[2]>31||second>59)return -1;
        uint32_t days=0;for(uint32_t y=1970;y<full_year;y++)days+=365+(y%4==0&&(y%100!=0||y%400==0));
        static const uint8_t months[]={31,28,31,30,31,30,31,31,30,31,30,31};
        for(uint32_t m=0;m<v[3];m++)days+=months[m]+(m==1&&full_year%4==0&&(full_year%100!=0||full_year%400==0));
        days+=v[2]-1;
        return ((int64_t)days*86400+v[0]*3600u+v[1]*60u+second)*1000;
    }
    return -1;
}
