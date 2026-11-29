#include "framebuffer.h"
#include "display_backend.h"
#include "../../Platform/platform.h"
#include "../../Platform/sections.h"
#include "../../Runtime/Image/image.h"
#include <stddef.h>
extern void *memset(void *destination, int value, size_t count);
static framebuffer screen;
extern const uint8_t bootlogo_start[],bootlogo_end[];
extern const uint8_t panic_font_start[],panic_font_end[];
static image_surface boot_logo;
static uint32_t splash_step;
static int splash_active,splash_deferred_scene;
static int32_t splash_previous_left,splash_previous_right,splash_bar_y;
static uint64_t splash_last_ms,splash_elapsed_ms;static int splash_irq_enabled;
static const uint16_t splash_positions[48]={0,0,0,1,3,5,9,14,20,27,35,45,57,69,83,98,115,132,150,169,188,209,229,250,270,291,311,332,351,370,388,405,422,437,451,463,475,485,493,500,506,511,515,517,519,520,520,520};
static int32_t clip_left,clip_top,clip_right=2147483647,clip_bottom=2147483647;
static uint8_t paint_opacity=255;
void framebuffer_paint_region(int32_t x,int32_t y,uint32_t width,uint32_t height,uint8_t opacity){
    clip_left=x;clip_top=y;clip_right=x+(int32_t)width;clip_bottom=y+(int32_t)height;paint_opacity=opacity;
}
void framebuffer_paint_reset(void){clip_left=clip_top=0;clip_right=2147483647;clip_bottom=2147483647;paint_opacity=255;}
static uint8_t frame_pixels[16u*1024u*1024u] ENVY_NOINIT;static volatile uint8_t *front_pixels;static int composing,frame_pixels_initialized;
static int rgb32;
static uint32_t display_brightness=100,software_brightness=100;
static uint32_t published_bytes;
static uint32_t blur_pixels;
static int damage_enabled,damage_count;static int32_t damage_left[2],damage_top[2],damage_right[2],damage_bottom[2];
static void copy_bytes(volatile uint8_t *destination,const volatile uint8_t *source,uint32_t count){
    for(uint32_t i=0;i<count;i++)destination[i]=source[i];
}
static void copy_region(volatile uint8_t *to,const volatile uint8_t *from,int32_t left,int32_t top,int32_t right,int32_t bottom){
    if(left<0)left=0;if(top<0)top=0;if(right>(int32_t)screen.width)right=(int32_t)screen.width;if(bottom>(int32_t)screen.height)bottom=(int32_t)screen.height;
    if(left>=right||top>=bottom)return;uint32_t bytes=(uint32_t)(right-left)*screen.bytes_per_pixel;
    for(int32_t y=top;y<bottom;y++){uint32_t offset=(uint32_t)y*screen.pitch+(uint32_t)left*screen.bytes_per_pixel;copy_bytes(to+offset,from+offset,bytes);}
}
static uint32_t native_color(uint32_t rgb){
    if(software_brightness<100){rgb=(((rgb>>16)&255)*software_brightness/100)<<16|
        (((rgb>>8)&255)*software_brightness/100)<<8|((rgb&255)*software_brightness/100);}
    if(rgb32)return rgb&0xffffffu;
    return (((rgb>>16)&255)>>(8-screen.red_bits))<<screen.red_shift |
        (((rgb>>8)&255)>>(8-screen.green_bits))<<screen.green_shift |
        ((rgb&255)>>(8-screen.blue_bits))<<screen.blue_shift;
}
static uint32_t console_x, console_y;
static int32_t pointer_x,pointer_y;static int pointer_visible,pointer_enabled;
enum { POINTER_WIDTH=18, POINTER_HEIGHT=26 };
/* The top-left pixel is the click hotspot. Include room for the shadow. */
static const char pointer_shape[24][17]={
    "#", "##", "#o#", "#oo#", "#ooo#", "#oooo#",
    "#ooooo#", "#oooooo#", "#ooooooo#", "#oooooooo#",
    "#ooooooooo#", "#oooooooooo#", "#ooooooooooo#",
    "#oooooooooooo#", "#ooooooo#######", "#oooo#oo#",
    "#ooo##oo#", "#oo#  #oo#", "#o#   #oo#", "##     #oo#",
    "#      #oo#", "        #oo#", "        #oo#", "         ##"
};
static uint8_t pointer_saved[POINTER_WIDTH*POINTER_HEIGHT*4];
static void copy_pointer_region(volatile uint8_t *to,const volatile uint8_t *from){
    if(!pointer_enabled)return;copy_region(to,from,pointer_x,pointer_y,pointer_x+POINTER_WIDTH,pointer_y+POINTER_HEIGHT);
}
int framebuffer_init(void) {
    screen.pixels=0;front_pixels=0;composing=0;damage_enabled=0;frame_pixels_initialized=0;
    framebuffer_paint_reset();
    if(!display_backend_init(&screen))return 0;
    display_brightness=display_backend_brightness();software_brightness=100;
    rgb32=screen.bytes_per_pixel==4&&screen.red_bits==8&&screen.red_shift==16&&screen.green_bits==8&&screen.green_shift==8&&screen.blue_bits==8&&screen.blue_shift==0;
    console_x=console_y=8;
    framebuffer_rect(0,0,screen.width,screen.height,0x000000); return 1;
}
void framebuffer_boot_splash_start(void){
    if(!screen.pixels)return;
    const framebuffer *fb=framebuffer_get();if(!fb)return;
    splash_active=1;splash_deferred_scene=0;splash_step=0;splash_elapsed_ms=0;splash_last_ms=platform_uptime_ms();splash_previous_left=splash_previous_right=0;framebuffer_rect(0,0,fb->width,fb->height,0x000000);
    uint32_t bytes=(uint32_t)(bootlogo_end-bootlogo_start);
    if(!image_decode(bootlogo_start,bytes,0,0,&boot_logo)){boot_logo=(image_surface){0};return;}
    uint32_t width=boot_logo.width,height=boot_logo.height;
    if(width>560||height>300){uint32_t scale_w=560u*65536u/width,scale_h=300u*65536u/height,scale=scale_w<scale_h?scale_w:scale_h;
        width=width*scale/65536u;height=height*scale/65536u;}
    framebuffer_image(boot_logo.pixels,boot_logo.width,boot_logo.height,
        ((int32_t)fb->width-(int32_t)width)/2,((int32_t)fb->height-(int32_t)height)/2-70,width,height);
    splash_bar_y=(int32_t)(fb->height+height)/2+14;if(splash_bar_y+6>(int32_t)fb->height-20)splash_bar_y=(int32_t)fb->height-32;
    framebuffer_rect((int32_t)(fb->width-380)/2,splash_bar_y,380,6,0x282828);
    framebuffer_boot_splash_update();
}
static void splash_draw_frame(void){
    const framebuffer *fb=framebuffer_get();if(!fb)return;
    int32_t old_left=clip_left,old_top=clip_top,old_right=clip_right,old_bottom=clip_bottom;uint8_t old_opacity=paint_opacity;
    volatile uint8_t *draw_pixels=screen.pixels;if(front_pixels)screen.pixels=front_pixels;framebuffer_paint_reset();
    int32_t x=((int32_t)fb->width-380)/2,y=splash_bar_y;
    if(splash_previous_left<splash_previous_right)framebuffer_rect(splash_previous_left,y,(uint32_t)(splash_previous_right-splash_previous_left),6,0x282828);
    uint32_t phase=splash_step%144u,index=phase/3u,remainder=phase%3u;
    uint32_t first=splash_positions[index],second=index==47u?first:splash_positions[index+1u];
    uint32_t position=(first*(3u-remainder)+second*remainder)/3u;int32_t segment_x=x+(int32_t)position-140;
    int32_t left=segment_x<x?x:segment_x,right=segment_x+140>x+380?x+380:segment_x+140;
    if(left<right)framebuffer_rect(left,y,(uint32_t)(right-left),6,0x68b5ff);
    splash_previous_left=left;splash_previous_right=right;
    screen.pixels=draw_pixels;clip_left=old_left;clip_top=old_top;clip_right=old_right;clip_bottom=old_bottom;paint_opacity=old_opacity;
}
int framebuffer_boot_splash_update(void){
    if(!splash_active)return 0;if(splash_irq_enabled)return 1;const framebuffer *fb=framebuffer_get();if(!fb)return 0;
    uint64_t now=platform_uptime_ms();if(now>=splash_last_ms)splash_elapsed_ms+=now-splash_last_ms;splash_last_ms=now;
    if(splash_elapsed_ms<16u)return 1;
    splash_step=(splash_step+(uint32_t)(splash_elapsed_ms/16u)*3u)%144u;splash_elapsed_ms%=16u;splash_draw_frame();return 1;
}
int framebuffer_boot_splash_active(void){return splash_active;}
void framebuffer_boot_splash_irq_mode(int enabled){splash_irq_enabled=enabled!=0;}
void framebuffer_boot_splash_irq(void){if(splash_active&&splash_irq_enabled){splash_step=(splash_step+2u)%144u;splash_draw_frame();}}
void framebuffer_boot_splash_stop(void){
    if(!splash_active)return;splash_active=0;splash_irq_enabled=0;
    if(splash_deferred_scene){copy_bytes(screen.pixels,frame_pixels,screen.pitch*screen.height);splash_deferred_scene=0;}
}
const framebuffer *framebuffer_get(void) { return screen.pixels?&screen:0; }
uint32_t framebuffer_resolution_count(void){
    return screen.pixels?display_backend_resolution_count():0;
}
int framebuffer_resolution_get(uint32_t index,uint32_t *width,uint32_t *height){
    return screen.pixels&&index<framebuffer_resolution_count()&&display_backend_resolution_get(index,width,height);
}
int framebuffer_set_resolution(uint32_t width,uint32_t height){
    if(!screen.pixels)return 0;
    if(width==screen.width&&height==screen.height)return 1;
    if(!display_backend_set_resolution(&screen,width,height))return 0;
    composing=0;front_pixels=screen.pixels;damage_enabled=0;damage_count=0;published_bytes=0;framebuffer_paint_reset();
    framebuffer_rect(0,0,width,height,0x000000);return 1;
}
static void begin_frame(int preserve){
    if(!screen.pixels||composing)return;front_pixels=screen.pixels;
    if(!frame_pixels_initialized){memset(frame_pixels,0,sizeof(frame_pixels));frame_pixels_initialized=1;}
    if(preserve){if(damage_enabled){for(int i=0;i<damage_count;i++)copy_region(frame_pixels,front_pixels,damage_left[i],damage_top[i],damage_right[i],damage_bottom[i]);copy_pointer_region(frame_pixels,front_pixels);}
        else copy_bytes(frame_pixels,front_pixels,screen.pitch*screen.height);}
    screen.pixels=frame_pixels;composing=1;framebuffer_cursor_restore();
}
void framebuffer_begin_frame(void){begin_frame(1);}
void framebuffer_begin_scene(void){begin_frame(0);}
void framebuffer_damage_region(int32_t x,int32_t y,uint32_t width,uint32_t height){
    framebuffer_damage_regions(x,y,width,height,0,0,0,0);
}
static void damage_set(int i,int32_t x,int32_t y,uint32_t width,uint32_t height){
    int64_t right=(int64_t)x+width,bottom=(int64_t)y+height;damage_left[i]=x;damage_top[i]=y;
    damage_right[i]=right>2147483647?2147483647:(int32_t)right;damage_bottom[i]=bottom>2147483647?2147483647:(int32_t)bottom;
    if(damage_left[i]<0)damage_left[i]=0;if(damage_top[i]<0)damage_top[i]=0;
    if(damage_right[i]<0)damage_right[i]=0;if(damage_bottom[i]<0)damage_bottom[i]=0;
    if(damage_left[i]>(int32_t)screen.width)damage_left[i]=(int32_t)screen.width;
    if(damage_top[i]>(int32_t)screen.height)damage_top[i]=(int32_t)screen.height;
    if(damage_right[i]>(int32_t)screen.width)damage_right[i]=(int32_t)screen.width;
    if(damage_bottom[i]>(int32_t)screen.height)damage_bottom[i]=(int32_t)screen.height;
}
void framebuffer_damage_regions(int32_t x1,int32_t y1,uint32_t w1,uint32_t h1,int32_t x2,int32_t y2,uint32_t w2,uint32_t h2){
    damage_set(0,x1,y1,w1,h1);damage_count=1;
    if(w2&&h2){damage_set(1,x2,y2,w2,h2);damage_count=2;}damage_enabled=1;
}
uint32_t framebuffer_published_bytes(void){return published_bytes;}
uint32_t framebuffer_brightness(void){return display_brightness;}
int framebuffer_hardware_brightness_available(void){return display_backend_hardware_brightness_available();}
int framebuffer_set_brightness(uint32_t percent){
    if(percent<10||percent>100)return 0;display_brightness=percent;
    if(display_backend_set_brightness(percent)){software_brightness=100;return 1;}
    software_brightness=percent;return 1;
}
uint32_t framebuffer_blur_pixels(void){return blur_pixels;}
void framebuffer_reset_blur_pixels(void){blur_pixels=0;}
void framebuffer_end_frame(void){
    if(!composing)return;
    /* Keep the old cursor visible until the new scene, including its cursor,
       is ready. Never expose the cursor-free rendering buffer. */
    framebuffer_cursor_redraw();
    if(splash_active){
        /* Keep the splash visible until the first browser scene is complete. */
        splash_deferred_scene=1;screen.pixels=front_pixels;front_pixels=0;composing=0;
        damage_enabled=0;damage_count=0;published_bytes=0;return;
    }
    /* Copy only changed spans after the whole frame is ready. No clear is shown. */
    published_bytes=0;
    if(damage_enabled){
        for(int i=0;i<damage_count;i++){
            uint32_t bytes=(uint32_t)(damage_right[i]-damage_left[i])*screen.bytes_per_pixel;
            for(int32_t y=damage_top[i];y<damage_bottom[i];y++){
                uint32_t offset=(uint32_t)y*screen.pitch+(uint32_t)damage_left[i]*screen.bytes_per_pixel;
                copy_bytes(front_pixels+offset,frame_pixels+offset,bytes);
            }
            published_bytes+=bytes*(uint32_t)(damage_bottom[i]-damage_top[i]);
        }
        if(pointer_enabled){copy_region(front_pixels,frame_pixels,pointer_x,pointer_y,pointer_x+POINTER_WIDTH,pointer_y+POINTER_HEIGHT);
            published_bytes+=(uint32_t)POINTER_WIDTH*POINTER_HEIGHT*screen.bytes_per_pixel;}
        screen.pixels=front_pixels;front_pixels=0;composing=0;damage_enabled=0;framebuffer_cursor_redraw();return;
    }
    /* A non-damage frame is a full scene repaint. Copy it in one bulk move;
       scanning every pixel for changed spans costs more than publishing the
       completed frame on the write-combined VBE framebuffer. */
    uint32_t frame_bytes=screen.pitch*screen.height;
    copy_bytes(front_pixels,frame_pixels,frame_bytes);published_bytes=frame_bytes;
    screen.pixels=front_pixels;front_pixels=0;composing=0;damage_enabled=0;framebuffer_cursor_redraw();
}
void framebuffer_cursor_restore(void) {
    if(!pointer_visible||!screen.pixels)return;
    for(int32_t y=0;y<POINTER_HEIGHT;y++)for(int32_t x=0;x<POINTER_WIDTH;x++) {
        int32_t px=pointer_x+x,py=pointer_y+y;if(px<0||py<0||(uint32_t)px>=screen.width||(uint32_t)py>=screen.height)continue;
        volatile uint8_t *pixel=screen.pixels+(uint32_t)py*screen.pitch+(uint32_t)px*screen.bytes_per_pixel;
        for(uint32_t b=0;b<screen.bytes_per_pixel;b++)pixel[b]=pointer_saved[((uint32_t)y*POINTER_WIDTH+(uint32_t)x)*screen.bytes_per_pixel+b];
    }
    pointer_visible=0;
}
void framebuffer_cursor_redraw(void) {
    if(!pointer_enabled||pointer_visible||!screen.pixels)return;
    int32_t left=clip_left,top=clip_top,right=clip_right,bottom=clip_bottom;uint8_t opacity=paint_opacity;
    framebuffer_paint_reset();
    for(int32_t y=0;y<POINTER_HEIGHT;y++)for(int32_t x=0;x<POINTER_WIDTH;x++) {
        int32_t px=pointer_x+x,py=pointer_y+y;if(px<0||py<0||(uint32_t)px>=screen.width||(uint32_t)py>=screen.height)continue;
        volatile uint8_t *pixel=screen.pixels+(uint32_t)py*screen.pitch+(uint32_t)px*screen.bytes_per_pixel;
        for(uint32_t b=0;b<screen.bytes_per_pixel;b++)pointer_saved[((uint32_t)y*POINTER_WIDTH+(uint32_t)x)*screen.bytes_per_pixel+b]=pixel[b];
    }
    /* Save the entire backing first so neither outline nor shadow leaves trails. */
    for(int32_t y=0;y<24;y++)for(int32_t x=0;x<16;x++)
        if(pointer_shape[y][x]=='#'||pointer_shape[y][x]=='o')
            framebuffer_blend(pointer_x+x+1,pointer_y+y+2,0,80);
    for(int32_t y=0;y<24;y++)for(int32_t x=0;x<16;x++) {
        char ink=pointer_shape[y][x];
        if(ink=='#'||ink=='o')framebuffer_pixel(pointer_x+x,pointer_y+y,ink=='#'?0x15191e:0xffffff);
    }
    pointer_visible=1;
    clip_left=left;clip_top=top;clip_right=right;clip_bottom=bottom;paint_opacity=opacity;
}
static void copy_pointer_area(volatile uint8_t *to,const volatile uint8_t *from,int32_t x,int32_t y){
    for(int32_t row=0;row<POINTER_HEIGHT;row++)for(int32_t col=0;col<POINTER_WIDTH;col++){
        int32_t px=x+col,py=y+row;if(px<0||py<0||(uint32_t)px>=screen.width||(uint32_t)py>=screen.height)continue;
        uint32_t offset=(uint32_t)py*screen.pitch+(uint32_t)px*screen.bytes_per_pixel;
        for(uint32_t b=0;b<screen.bytes_per_pixel;b++)to[offset+b]=from[offset+b];
    }
}
void framebuffer_cursor_move(int32_t x,int32_t y){
    if(pointer_enabled&&pointer_visible&&x==pointer_x&&y==pointer_y)return;
    if(!screen.pixels)return;
    if(composing){framebuffer_cursor_restore();pointer_x=x;pointer_y=y;pointer_enabled=1;return;}
    /* Compose only the old/new cursor rectangles before publishing either. */
    volatile uint8_t *front=screen.pixels;int32_t old_x=pointer_x,old_y=pointer_y;
    copy_pointer_area(frame_pixels,front,old_x,old_y);copy_pointer_area(frame_pixels,front,x,y);
    screen.pixels=frame_pixels;framebuffer_cursor_restore();pointer_x=x;pointer_y=y;pointer_enabled=1;framebuffer_cursor_redraw();
    copy_pointer_area(front,frame_pixels,old_x,old_y);copy_pointer_area(front,frame_pixels,x,y);screen.pixels=front;
}
static void put_pixel(int32_t x,int32_t y,uint32_t rgb) {
    if(!screen.pixels || x<0 || y<0 || (uint32_t)x>=screen.width || (uint32_t)y>=screen.height) return;
    uint32_t value=native_color(rgb);
    volatile uint8_t *pixel=screen.pixels+(uint32_t)y*screen.pitch+(uint32_t)x*screen.bytes_per_pixel;
    if(screen.bytes_per_pixel==4)*(volatile uint32_t *)pixel=value;
    else for(uint32_t i=0;i<screen.bytes_per_pixel;i++)pixel[i]=(uint8_t)(value>>(8*i));
}
void framebuffer_pixel(int32_t x,int32_t y,uint32_t rgb){framebuffer_blend(x,y,rgb,255);}
void framebuffer_blend(int32_t x,int32_t y,uint32_t rgb,uint8_t coverage) {
    if(x<clip_left||y<clip_top||x>=clip_right||y>=clip_bottom)return;
    uint32_t opacity_product=(uint32_t)coverage*paint_opacity+127u;
    coverage=(uint8_t)((opacity_product+1u+(opacity_product>>8))>>8);
    if(!screen.pixels||x<0||y<0||(uint32_t)x>=screen.width||(uint32_t)y>=screen.height||!coverage)return;
    if(coverage==255){put_pixel(x,y,rgb);return;}
    volatile uint8_t *p=screen.pixels+(uint32_t)y*screen.pitch+(uint32_t)x*screen.bytes_per_pixel;uint32_t old=0;
    if(rgb32){old=*(volatile uint32_t *)p;uint32_t inverse=255-coverage;
        uint32_t red_mix=((rgb>>16)&255)*coverage+((old>>16)&255)*inverse+127;
        uint32_t green_mix=((rgb>>8)&255)*coverage+((old>>8)&255)*inverse+127;
        uint32_t blue_mix=(rgb&255)*coverage+(old&255)*inverse+127;
        uint32_t red=(red_mix+1+(red_mix>>8))>>8;
        uint32_t green=(green_mix+1+(green_mix>>8))>>8;
        uint32_t blue=(blue_mix+1+(blue_mix>>8))>>8;
        *(volatile uint32_t *)p=(red<<16)|(green<<8)|blue;return;}
    for(uint32_t i=0;i<screen.bytes_per_pixel;i++)old|=(uint32_t)p[i]<<(i*8);
    uint32_t result=0;uint8_t bits[3]={screen.blue_bits,screen.green_bits,screen.red_bits},shifts[3]={screen.blue_shift,screen.green_shift,screen.red_shift};
    for(uint32_t i=0;i<3;i++){uint32_t mask=(1u<<bits[i])-1,background=((old>>shifts[i])&mask)*255/mask;
        result|=((((rgb>>(i*8))&255)*coverage+background*(255-coverage)+127)/255)<<(i*8);}
    put_pixel(x,y,result);
}
void framebuffer_rect(int32_t x,int32_t y,uint32_t width,uint32_t height,uint32_t rgb) {
    if(!paint_opacity||!screen.pixels || x>=(int32_t)screen.width || y>=(int32_t)screen.height ||
        !width || !height) return;
    if(x<0) { uint32_t clipped=(uint32_t)(-(int64_t)x); if(clipped>=width) return; width-=clipped; x=0; }
    if(y<0) { uint32_t clipped=(uint32_t)(-(int64_t)y); if(clipped>=height) return; height-=clipped; y=0; }
    if(width>screen.width-(uint32_t)x) width=screen.width-(uint32_t)x;
    if(height>screen.height-(uint32_t)y) height=screen.height-(uint32_t)y;
    if(x<clip_left){uint32_t trim=(uint32_t)((int64_t)clip_left-x);if(trim>=width)return;x=clip_left;width-=trim;}
    if(y<clip_top){uint32_t trim=(uint32_t)((int64_t)clip_top-y);if(trim>=height)return;y=clip_top;height-=trim;}
    if(x>=clip_right||y>=clip_bottom)return;
    if(width>(uint32_t)(clip_right-x))width=(uint32_t)(clip_right-x);
    if(height>(uint32_t)(clip_bottom-y))height=(uint32_t)(clip_bottom-y);
    if(paint_opacity==255){uint32_t value=native_color(rgb);
        for(uint32_t row=0;row<height;row++){volatile uint8_t *pixel=screen.pixels+((uint32_t)y+row)*screen.pitch+(uint32_t)x*screen.bytes_per_pixel;
            if(screen.bytes_per_pixel==4){volatile uint32_t *word=(volatile uint32_t *)pixel;for(uint32_t col=0;col<width;col++)word[col]=value;}
            else for(uint32_t col=0;col<width;col++){pixel[0]=(uint8_t)value;pixel[1]=(uint8_t)(value>>8);pixel[2]=(uint8_t)(value>>16);pixel+=3;}}
        return;}
    for(uint32_t row=0;row<height;row++) for(uint32_t col=0;col<width;col++)
        framebuffer_pixel(x+(int32_t)col,y+(int32_t)row,rgb);
}
void framebuffer_image(const uint8_t *rgba,uint32_t source_width,uint32_t source_height,int32_t x,int32_t y,uint32_t width,uint32_t height){
    if(!screen.pixels||!rgba||!source_width||!source_height||source_width>8192||source_height>8192||!width||!height||width>8192||height>8192||!paint_opacity)return;
    int64_t end_x=(int64_t)x+width,end_y=(int64_t)y+height;
    int32_t left=x>clip_left?x:clip_left,top=y>clip_top?y:clip_top;if(left<0)left=0;if(top<0)top=0;
    int32_t right=(int32_t)screen.width,bottom=(int32_t)screen.height;if(end_x<right)right=(int32_t)end_x;if(end_y<bottom)bottom=(int32_t)end_y;
    if(right>clip_right)right=clip_right;if(bottom>clip_bottom)bottom=clip_bottom;if(left>=right||top>=bottom)return;
    uint32_t first=(uint32_t)(left-x)*source_width,step=source_width/width,remainder_step=source_width%width;
    for(int32_t py=top;py<bottom;py++){uint32_t sy=(uint32_t)(py-y)*source_height/height,sx=first/width,remainder=first%width;
        volatile uint8_t *destination=screen.pixels+(uint32_t)py*screen.pitch+(uint32_t)left*screen.bytes_per_pixel;
        for(int32_t px=left;px<right;px++){const uint8_t *pixel=rgba+(sy*source_width+sx)*4;uint32_t color=(uint32_t)pixel[0]<<16|(uint32_t)pixel[1]<<8|pixel[2];
            if(rgb32&&paint_opacity==255&&pixel[3]==255&&software_brightness==100)*(volatile uint32_t *)destination=color;
            else if(pixel[3])framebuffer_blend(px,py,color,pixel[3]);
            destination+=screen.bytes_per_pixel;sx+=step;remainder+=remainder_step;if(remainder>=width){remainder-=width;sx++;}}
    }
}
/* A separable blur keeps only its source rows. Every source row is sampled
   before output touches it, avoiding feedback and a second full framebuffer. */
static uint8_t blur_rows[65][4096*3];static uint32_t blur_sums[4096*3];
static uint32_t backdrop_rgb(int32_t x,int32_t y){
    if(x<0)x=0;if(y<0)y=0;if((uint32_t)x>=screen.width)x=(int32_t)screen.width-1;if((uint32_t)y>=screen.height)y=(int32_t)screen.height-1;
    volatile uint8_t *pixel=screen.pixels+(uint32_t)y*screen.pitch+(uint32_t)x*screen.bytes_per_pixel;uint32_t raw=0,rgb=0;
    if(rgb32)return *(const volatile uint32_t *)pixel&0xffffffu;
    for(uint32_t b=0;b<screen.bytes_per_pixel;b++)raw|=(uint32_t)pixel[b]<<(b*8);
    uint8_t bits[]={screen.blue_bits,screen.green_bits,screen.red_bits},shifts[]={screen.blue_shift,screen.green_shift,screen.red_shift};
    for(uint32_t c=0;c<3;c++){uint32_t mask=(1u<<bits[c])-1,value=(raw>>shifts[c])&mask;
        if(bits[c]!=8)value=value*255/mask;rgb|=value<<(c*8);}return rgb;
}
static void backdrop_row(uint32_t slot,int32_t left,int32_t y,uint32_t width,uint32_t radius){
    uint32_t sums[3]={0},count=radius*2+1;
    for(int32_t i=-(int32_t)radius;i<=(int32_t)radius;i++){uint32_t rgb=backdrop_rgb(left+i*2,y);for(uint32_t c=0;c<3;c++)sums[c]+=(rgb>>(c*8))&255;}
    for(uint32_t x=0;x<width;x++){
        for(uint32_t c=0;c<3;c++)blur_rows[slot][x*3+c]=(uint8_t)((sums[c]+count/2)/count);
        uint32_t remove=backdrop_rgb(left+((int32_t)x-(int32_t)radius)*2,y),add=backdrop_rgb(left+((int32_t)x+(int32_t)radius+1)*2,y);
        for(uint32_t c=0;c<3;c++)sums[c]+=((add>>(c*8))&255)-((remove>>(c*8))&255);
    }
}
void framebuffer_backdrop(int32_t x,int32_t y,uint32_t width,uint32_t height,uint32_t blur,uint32_t brightness,int32_t radius){
    if(!screen.pixels||!width||!height||!paint_opacity||brightness>8000)return;if(blur>32)blur=32;
    int32_t left=x<clip_left?clip_left:x,top=y<clip_top?clip_top:y,right=x+(int32_t)width,bottom=y+(int32_t)height;
    if(left<0)left=0;if(top<0)top=0;if(right>clip_right)right=clip_right;if(bottom>clip_bottom)bottom=clip_bottom;
    if(right>(int32_t)screen.width)right=(int32_t)screen.width;if(bottom>(int32_t)screen.height)bottom=(int32_t)screen.height;
    if(right<=left||bottom<=top)return;uint32_t span=(uint32_t)(right-left),coarse_span=(span+1)/2;
    if(blur)blur=(blur+1)/2;uint32_t count=blur*2+1;
    if(radius>(int32_t)width/2)radius=(int32_t)width/2;if(radius>(int32_t)height/2)radius=(int32_t)height/2;
    if(blur){for(uint32_t b=0;b<coarse_span*3;b++)blur_sums[b]=0;
        for(uint32_t row=0;row<count;row++){backdrop_row(row,left,top+((int32_t)row-(int32_t)blur)*2,coarse_span,blur);for(uint32_t b=0;b<coarse_span*3;b++)blur_sums[b]+=blur_rows[row][b];}}
    uint32_t last_coarse_y=0;
    for(int32_t py=top;py<bottom;py++){
        uint32_t coarse_y=(uint32_t)(py-top)/2;
        if(blur&&coarse_y>last_coarse_y){uint32_t slot=(coarse_y-1)%count;for(uint32_t b=0;b<coarse_span*3;b++)blur_sums[b]-=blur_rows[slot][b];
            backdrop_row(slot,left,top+((int32_t)coarse_y+(int32_t)blur)*2,coarse_span,blur);for(uint32_t b=0;b<coarse_span*3;b++)blur_sums[b]+=blur_rows[slot][b];last_coarse_y=coarse_y;}
        for(int32_t px=left;px<right;px++){
            int32_t lx=px-x,ly=py-y,dx=lx<radius?radius-1-lx:lx>=(int32_t)width-radius?lx-((int32_t)width-radius):0;
            int32_t dy=ly<radius?radius-1-ly:ly>=(int32_t)height-radius?ly-((int32_t)height-radius):0;
            if(radius>0&&dx*dx+dy*dy>radius*radius)continue;
            uint32_t old=blur?0:backdrop_rgb(px,py),rgb=0;if(blur)blur_pixels++;
            for(uint32_t c=0;c<3;c++){uint32_t channel=blur?(blur_sums[((uint32_t)(px-left)/2)*3+c]+count/2)/count:(old>>(c*8))&255;
                channel=(channel*brightness+500)/1000;if(channel>255)channel=255;rgb|=channel<<(c*8);}
            if(paint_opacity==255)put_pixel(px,py,rgb);else framebuffer_blend(px,py,rgb,255);
        }
    }
}
static uint32_t draw_text_glyph(int32_t x,int32_t y,uint8_t character,uint32_t rgb,uint32_t height,uint32_t max_width){
    if(character<32||character>126)character='?';
    if((uint32_t)(panic_font_end-panic_font_start)<8||panic_font_start[0]!='R'||panic_font_start[1]!='P'||panic_font_start[2]!='F'||panic_font_start[3]!='1')return max_width;
    uint32_t base=panic_font_start[6]|(uint32_t)panic_font_start[7]<<8;if(!base)return max_width;
    const uint8_t *g=panic_font_start+8u+(uint32_t)(character-32u)*9u;uint32_t advance=((uint32_t)g[0]*height+base/2)/base;
    int32_t left=(int8_t)g[1],top=(int8_t)g[2];
    uint32_t width=((uint32_t)g[3]*height+base/2)/base,rows=((uint32_t)g[4]*height+base/2)/base;
    if(width>max_width)width=max_width;uint32_t offset=(uint32_t)g[5]|(uint32_t)g[6]<<8|(uint32_t)g[7]<<16|(uint32_t)g[8]<<24;
    int32_t draw_x=x+(int32_t)((left*(int32_t)height)/((int32_t)base));
    int32_t draw_y=y+(int32_t)(((int32_t)base+top)*(int32_t)height/(int32_t)base);
    uint32_t total=(uint32_t)(panic_font_end-panic_font_start);
    for(uint32_t py=0;py<rows;py++)for(uint32_t px=0;px<width;px++){
        uint32_t source_x=px*base/height,source_y=py*base/height,source=source_y*g[3]+source_x,index=offset+source/2;
        if(index>=total)continue;uint8_t byte=panic_font_start[index],coverage=(uint8_t)(((byte>>(4u-(source%2u)*4u))&15u)*17u);
        if(coverage)framebuffer_blend(draw_x+(int32_t)px,draw_y+(int32_t)py,rgb,coverage);
    }
    return advance?advance:max_width;
}
static uint32_t glyph(int32_t x,int32_t y,uint8_t character,uint32_t rgb,uint32_t max_width) {
    return draw_text_glyph(x,y,character,rgb,16,max_width);
}
void framebuffer_text(int32_t x,int32_t y,const char *text,uint32_t rgb) {
    int32_t start=x;
    for(uint32_t i=0;text[i] && i<4096;i++) {
        if(text[i]=='\n') { y+=18; x=start; }
        else if(text[i]!='\r') { x+=(int32_t)glyph(x,y,(uint8_t)text[i],rgb,24); }
    }
}
void framebuffer_text_size(int32_t x,int32_t y,const char *text,uint32_t rgb,uint32_t height) {
    if(!height||height>256)return;uint32_t width=height*2;
    for(uint32_t i=0;text[i]&&i<4096;i++)x+=(int32_t)draw_text_glyph(x,y,(uint8_t)text[i],rgb,height,width);
}
void framebuffer_console_write(const char *text) {
    if(!screen.pixels) return;
    for(;*text;text++) {
        if(*text=='\n'||console_x+24>screen.width) { console_x=8; console_y+=20; if(*text=='\n') continue; }
        if(console_y+16>screen.height) { framebuffer_rect(0,0,screen.width,screen.height,0x101820); console_x=console_y=8; }
        if(*text!='\r') console_x+=glyph((int32_t)console_x,(int32_t)console_y,(uint8_t)*text,0xe8edf2,24);
    }
}
