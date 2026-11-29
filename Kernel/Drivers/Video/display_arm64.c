#include "display_backend.h"

static framebuffer boot_display;
static int configured;
void display_backend_arm64_configure(uint64_t base,uint32_t width,uint32_t height,uint32_t pitch,
                                     uint32_t format,const uint32_t masks[4]){
    uint8_t rb=0,rs=0,gb=0,gs=0,bb=0,bs=0;
    if(format==0){rb=gb=bb=8;rs=0;gs=8;bs=16;}
    else if(format==1){rb=gb=bb=8;rs=16;gs=8;bs=0;}
    else if(format==2&&masks){uint32_t values[3]={masks[0],masks[1],masks[2]};uint8_t *bits[3]={&rb,&gb,&bb},*shifts[3]={&rs,&gs,&bs};
        for(uint32_t i=0;i<3;i++){uint32_t mask=values[i];while(mask&&!(mask&1u)){mask>>=1;(*shifts[i])++;}while(mask&1u){(*bits[i])++;mask>>=1;}}
    }
    configured=0;if(!base||!width||!height||width>4096||height>2048||pitch<width*4u||pitch>16384||height>16u*1024u*1024u/pitch||!rb||!gb||!bb)return;
    boot_display=(framebuffer){(volatile uint8_t *)(uintptr_t)base,width,height,pitch,4,rb,rs,gb,gs,bb,bs};configured=1;
}
int display_backend_init(framebuffer *screen){if(!configured||!screen)return 0;*screen=boot_display;return 1;}
uint32_t display_backend_resolution_count(void){return configured?1:0;}
int display_backend_resolution_get(uint32_t index,uint32_t *width,uint32_t *height){
    if(!configured||index||!width||!height)return 0;*width=boot_display.width;*height=boot_display.height;return 1;
}
int display_backend_set_resolution(framebuffer *screen,uint32_t width,uint32_t height){return screen&&width==screen->width&&height==screen->height;}
uint32_t display_backend_brightness(void){return 100;}
int display_backend_set_brightness(uint32_t percent){(void)percent;return 0;}
int display_backend_hardware_brightness_available(void){return 0;}
