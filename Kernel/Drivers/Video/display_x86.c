#include "display_backend.h"
#include "../../Arch/x86/io.h"
#include <stddef.h>

enum { VBE_INDEX=0x1ce,VBE_DATA=0x1cf,VBE_ID=0,VBE_XRES=1,VBE_YRES=2,VBE_BPP=3,VBE_ENABLE=4,VBE_VIRT_WIDTH=6,VBE_MEMORY=10 };
static const uint16_t standard_modes[][2]={{640,480},{800,600},{1024,768},{1280,720},{1280,800},{1280,1024},{1366,768},{1440,900},{1600,900},{1600,1200},{1920,1080}};
static int vbe;
static volatile uint32_t *gpu_mmio;
static uint32_t backlight_register,backlight_max,brightness=100;
static int backlight_available,backlight_inverted;
static uint16_t read16(const uint8_t *p){return p[0]|(uint16_t)p[1]<<8;}
static uint32_t read32(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static uint16_t vbe_read(uint16_t index){out16(VBE_INDEX,index);return in16(VBE_DATA);}
static void vbe_write(uint16_t index,uint16_t value){out16(VBE_INDEX,index);out16(VBE_DATA,value);}
static uint32_t pci_read(uint32_t address,uint8_t offset){out32(0xcf8,address|(offset&0xfcu));return in32(0xcfc);}
static void detect_backlight(void){
    for(uint32_t device=0;device<32;device++){
        uint32_t address=0x80000000u|(device<<11),identity=pci_read(address,0);
        if((identity&0xffffu)!=0x8086u)continue;uint16_t id=(uint16_t)(identity>>16);
        uint32_t class_code=pci_read(address,8)>>8;
        if((id!=0x5916u&&id!=0x5917u&&id!=0x3ea0u)||(class_code&0xffff00u)!=0x030000u)continue;
        uint32_t command=pci_read(address,4),bar=pci_read(address,0x10),type=(bar>>1)&3u;
        if(!(command&2u)||(bar&1u)||(type!=0u&&type!=2u))continue;
        if(type==2u&&pci_read(address,0x14))continue;
        uint32_t base=bar&~15u;if(base<0x10000000u||base>0xf0000000u)continue;
        volatile uint32_t *mmio=(volatile uint32_t *)(uintptr_t)base;
        uint32_t cpu_enable=mmio[0x48250u/4u],cpu_ctl=mmio[0x48254u/4u];
        uint32_t pch_enable=mmio[0xc8250u/4u],pch_ctl=mmio[0xc8254u/4u];
        uint32_t max=pch_ctl>>16,duty=pch_ctl&0xffffu,reg=0xc8254u/4u;int inverted=!!(pch_enable&(1u<<29));
        if(!(pch_enable&0x80000000u)||!max||max>65535u||duty>max){
            max=cpu_ctl>>16;duty=cpu_ctl&0xffffu;reg=0x48254u/4u;inverted=!!(cpu_enable&(1u<<28));
            if(!(cpu_enable&0x80000000u)||!max||max>65535u||duty>max)continue;
        }
        gpu_mmio=mmio;backlight_register=reg;backlight_max=max;backlight_available=1;backlight_inverted=inverted;
        if(inverted)duty=max-duty;brightness=(duty*100u+max/2u)/max;
        if(brightness<10)brightness=10;if(brightness>100)brightness=100;return;
    }
}
static uint32_t mode_count(void){uint32_t n=read16((const uint8_t *)0x54f0);return n>128?128:n;}
static int mode_get(uint32_t i,uint32_t *w,uint32_t *h){if(i>=mode_count()||!w||!h)return 0;const uint8_t *p=(const uint8_t *)(uintptr_t)(0x5500+i*4);*w=read16(p);*h=read16(p+2);return *w&&*h;}
static int mode_contains(uint32_t w,uint32_t h){for(uint32_t i=0;i<mode_count();i++){uint32_t x,y;if(mode_get(i,&x,&y)&&x==w&&y==h)return 1;}return 0;}
static int mode_fits(const framebuffer *fb,uint32_t w,uint32_t h){
    if(!w||!h||w>4096||h>2048||!fb->bytes_per_pixel)return 0;uint32_t pitch=w*fb->bytes_per_pixel;
    if(pitch>16384||h>16u*1024u*1024u/pitch)return 0;
    if(vbe){uint32_t memory=(uint32_t)vbe_read(VBE_MEMORY)*65536u;if(memory&&(uint64_t)pitch*h>memory)return 0;}return 1;
}
int display_backend_init(framebuffer *fb){
    if(!fb||*(volatile uint32_t *)(uintptr_t)0x5400!=0x31454256u)return 0;
    const uint8_t *info=(const uint8_t *)(uintptr_t)0x5200;
    uint32_t w=read16(info+18),h=read16(info+20),pitch=read16(info+16),address=read32(info+40),bytes=info[25]/8;
    if((read16(info)&0x91)!=0x91||info[27]!=6||!address||!w||!h||w>4096||h>2048||(info[25]!=24&&info[25]!=32)||pitch<w*bytes||pitch>16384||h>0x1000000u/pitch||address>0xffffffffu-h*pitch)return 0;
    uint32_t masks=31;if(read16((const uint8_t *)(uintptr_t)0x5004)>=0x0300){pitch=read16(info+50);masks=54;if(pitch<w*bytes||pitch>16384||h>0x1000000u/pitch||address>0xffffffffu-h*pitch)return 0;}
    if(h>16u*1024u*1024u/pitch||!info[masks]||info[masks]>8||!info[masks+2]||info[masks+2]>8||!info[masks+4]||info[masks+4]>8||info[masks]+info[masks+1]>info[25]||info[masks+2]+info[masks+3]>info[25]||info[masks+4]+info[masks+5]>info[25])return 0;
    *fb=(framebuffer){(volatile uint8_t *)(uintptr_t)address,w,h,pitch,bytes,info[masks],info[masks+1],info[masks+2],info[masks+3],info[masks+4],info[masks+5]};
    detect_backlight();vbe=vbe_read(VBE_ID)>=0xb0c0;return 1;
}
uint32_t display_backend_resolution_count(void){
    if(!vbe)return 1;uint32_t count=0,w,h;
    for(uint32_t i=0;i<mode_count();i++)if(mode_get(i,&w,&h)&&mode_fits(&(framebuffer){.bytes_per_pixel=4},w,h))count++;
    for(uint32_t i=0;i<sizeof(standard_modes)/sizeof(standard_modes[0]);i++)if(!mode_contains(standard_modes[i][0],standard_modes[i][1])&&mode_fits(&(framebuffer){.bytes_per_pixel=4},standard_modes[i][0],standard_modes[i][1]))count++;
    return count;
}
int display_backend_resolution_get(uint32_t index,uint32_t *w,uint32_t *h){
    if(!w||!h)return 0;if(!vbe){if(index)return 0;const uint8_t *info=(const uint8_t *)(uintptr_t)0x5200;*w=read16(info+18);*h=read16(info+20);return 1;}
    uint32_t at=0;for(uint32_t i=0;i<mode_count();i++){uint32_t x,y;if(!mode_get(i,&x,&y)||!mode_fits(&(framebuffer){.bytes_per_pixel=4},x,y))continue;if(at++==index){*w=x;*h=y;return 1;}}
    for(uint32_t i=0;i<sizeof(standard_modes)/sizeof(standard_modes[0]);i++){uint32_t x=standard_modes[i][0],y=standard_modes[i][1];if(mode_contains(x,y)||!mode_fits(&(framebuffer){.bytes_per_pixel=4},x,y))continue;if(at++==index){*w=x;*h=y;return 1;}}
    return 0;
}
int display_backend_set_resolution(framebuffer *fb,uint32_t w,uint32_t h){
    if(!fb||!fb->pixels||!vbe||!mode_fits(fb,w,h))return fb&&w==fb->width&&h==fb->height;
    vbe_write(VBE_ENABLE,0);vbe_write(VBE_XRES,(uint16_t)w);vbe_write(VBE_YRES,(uint16_t)h);vbe_write(VBE_BPP,(uint16_t)(fb->bytes_per_pixel*8));vbe_write(VBE_VIRT_WIDTH,(uint16_t)w);vbe_write(VBE_ENABLE,0x41);
    if(vbe_read(VBE_XRES)!=w||vbe_read(VBE_YRES)!=h){vbe_write(VBE_ENABLE,0);vbe_write(VBE_XRES,(uint16_t)fb->width);vbe_write(VBE_YRES,(uint16_t)fb->height);vbe_write(VBE_BPP,(uint16_t)(fb->bytes_per_pixel*8));vbe_write(VBE_VIRT_WIDTH,(uint16_t)fb->width);vbe_write(VBE_ENABLE,0x41);return 0;}
    fb->width=w;fb->height=h;fb->pitch=w*fb->bytes_per_pixel;return 1;
}
uint32_t display_backend_brightness(void){return brightness;}
int display_backend_hardware_brightness_available(void){return backlight_available;}
int display_backend_set_brightness(uint32_t percent){
    if(!backlight_available)return 0;uint32_t value=gpu_mmio[backlight_register],duty=(backlight_max*percent+50u)/100u;
    if(backlight_inverted)duty=backlight_max-duty;gpu_mmio[backlight_register]=(value&0xffff0000u)|duty;
    if((gpu_mmio[backlight_register]&0xffffu)!=duty){backlight_available=0;return 0;}brightness=percent;return 1;
}
