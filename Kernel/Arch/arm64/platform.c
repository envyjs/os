#include "../../Platform/platform.h"
#include <stddef.h>

typedef uint64_t efi_status;
typedef struct {uint32_t a;uint16_t b,c;uint8_t d[8];} efi_guid;
typedef struct {uint32_t year;uint8_t month,day,hour,minute,second,pad1;uint32_t nanosecond;int16_t timezone;uint8_t daylight,pad2;} efi_time;
typedef efi_status (*efi_get_time_fn)(efi_time *,void *);
static efi_get_time_fn get_time;
static uint64_t counter_origin,counter_frequency;
static int uart_ready;
void platform_arm64_set_runtime(void *runtime_services){
    if(runtime_services){void **table=runtime_services;get_time=(efi_get_time_fn)table[3];}
    __asm__ volatile("mrs %0,cntfrq_el0":"=r"(counter_frequency));
    __asm__ volatile("mrs %0,cntpct_el0":"=r"(counter_origin));
}
uint64_t platform_uptime_ms(void){
    uint64_t now;__asm__ volatile("mrs %0,cntpct_el0":"=r"(now));
    return counter_frequency?(now-counter_origin)*1000u/counter_frequency:0;
}
void platform_debug_write(const char *text){
    volatile uint32_t *uart=(volatile uint32_t *)(uintptr_t)0x09000000u;
    if(!uart_ready){uart[0x30/4]=0;uart[0x24/4]=13;uart[0x28/4]=1;uart[0x2c/4]=0x70;uart[0x30/4]=0x301;uart_ready=1;}
    while(*text){while(uart[6]&(1u<<5)){}uart[0]=(uint8_t)*text++;}
}
static uint32_t days_before_year(uint32_t year){uint32_t days=0;for(uint32_t y=1970;y<year;y++)days+=365u+(y%4u==0&&(y%100u!=0||y%400u==0));return days;}
int platform_get_datetime(platform_datetime *date){
    if(!get_time||!date)return 0;efi_time time={0};if(get_time(&time,0))return 0;
    date->year=(uint16_t)time.year;date->month=(uint8_t)(time.month-1);date->day=time.day;
    date->hour=time.hour;date->minute=time.minute;date->second=time.second;
    static const uint8_t month_days[]={31,28,31,30,31,30,31,31,30,31,30,31};uint32_t days=days_before_year(date->year);
    for(uint32_t month=0;month<date->month;month++)days+=month_days[month]+(month==1&&date->year%4u==0&&(date->year%100u!=0||date->year%400u==0));
    date->weekday=(uint8_t)((days+4u)%7u);return 1;
}
int64_t platform_epoch_ms(void){
    platform_datetime d;if(!platform_get_datetime(&d))return -1;
    static const uint8_t month_days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    uint32_t days=days_before_year(d.year);
    for(uint32_t month=0;month<d.month;month++)days+=month_days[month]+(month==1&&d.year%4u==0&&(d.year%100u!=0||d.year%400u==0));
    days+=d.day-1u;
    return ((int64_t)days*86400+d.hour*3600u+d.minute*60u+d.second)*1000+(int64_t)(platform_uptime_ms()%1000u);
}
