#include <stdint.h>
#include <stddef.h>
#include "../../Platform/platform.h"
#include "../../Drivers/Video/display_backend.h"
#include "../../Drivers/Video/framebuffer.h"
#include "../../Drivers/Input/input.h"
#include "../../FS/RamFS/ramfs.h"
#include "../../FS/fs.h"
#include "../../Browser/browser.h"
#include "../bootlog.h"

typedef uint64_t efi_status;
typedef void *efi_handle;
typedef struct {uint32_t a;uint16_t b,c;uint8_t d[8];} efi_guid;
typedef struct {uint64_t signature;uint32_t revision,header_size,crc,reserved;} efi_header;
typedef struct efi_system_table efi_system_table;
typedef struct efi_boot_services efi_boot_services;
typedef struct {uint32_t version,width,height,format;uint32_t masks[4];uint32_t pixels_per_scanline;} efi_gop_info;
typedef struct {uint32_t max_mode,mode;efi_gop_info *info;uintptr_t info_size;uint64_t framebuffer_base,framebuffer_size;} efi_gop_mode;
typedef struct {void *query_mode,*set_mode,*blt;efi_gop_mode *mode;} efi_gop;
typedef struct {uint16_t scan,unicode;} efi_key;
typedef struct {efi_status (*reset)(void *,uint8_t);efi_status (*read_key)(void *,efi_key *);void *wait;} efi_text_input;
typedef struct {int32_t x,y,z;uint8_t left,right;} efi_pointer_state;
typedef struct {uint64_t x,y,z;uint8_t left,right;} efi_pointer_mode;
typedef struct {efi_status (*reset)(void *,uint8_t);efi_status (*get_state)(void *,efi_pointer_state *);void *wait;efi_pointer_mode *mode;} efi_pointer;
typedef struct {uint64_t x,y,z;uint32_t buttons;} efi_absolute_state;
typedef struct {uint64_t min_x,min_y,min_z,max_x,max_y,max_z;uint32_t attributes;} efi_absolute_mode;
typedef struct {efi_status (*reset)(void *,uint8_t);efi_status (*get_state)(void *,efi_absolute_state *);void *wait;efi_absolute_mode *mode;} efi_absolute_pointer;
typedef struct {uint16_t *buffer;uint32_t size;} efi_file_path;
struct efi_boot_services {
    efi_header header;void *raise_tpl,*restore_tpl,*allocate_pages,*free_pages,*get_memory_map,*allocate_pool;efi_status (*free_pool)(void *);
    efi_status (*create_event)(uint32_t,uintptr_t,void (*)(void *,void *),void *,void **);efi_status (*set_timer)(void *,uint32_t,uint64_t);void *wait_for_event,*signal_event;efi_status (*close_event)(void *);void *check_event;
    void *install_protocol,*reinstall_protocol,*uninstall_protocol;void *handle_protocol,*reserved,*register_notify,*locate_handle,*locate_device_path,*install_configuration;
    void *load_image,*start_image,*exit,*unload_image,*exit_boot_services,*monotonic;efi_status (*stall)(uint64_t);void *watchdog;efi_status (*connect)(efi_handle,efi_handle,void *,uint8_t);void *disconnect;
    void *open_protocol,*close_protocol,*open_protocol_information,*protocols_per_handle;efi_status (*locate_handle_buffer)(uint32_t,efi_guid *,void *,uintptr_t *,efi_handle **);
    efi_status (*locate_protocol)(efi_guid *,void *,void **);
};
struct efi_system_table {
    efi_header header;uint16_t *vendor;uint32_t revision;efi_handle console_in_handle;efi_text_input *console_in;
    efi_handle console_out_handle;void *console_out;efi_handle stderr_handle;void *stderr;void *runtime;efi_boot_services *boot;
    uintptr_t config_count;void *config_table;
};
static efi_boot_services *firmware_boot;
extern void platform_arm64_set_runtime(void *runtime_services);
extern void display_backend_arm64_configure(uint64_t,uint32_t,uint32_t,uint32_t,uint32_t,const uint32_t *);
extern const uint8_t kernel_initrd_start[],kernel_initrd_end[];
static const efi_guid gop_guid={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};
static const efi_guid pointer_guid={0x31878c87,0x0b75,0x11d5,{0x9a,0x4f,0x00,0x90,0x27,0x3f,0xc1,0x4d}};
static const efi_guid absolute_pointer_guid={0x8d59d32b,0xc655,0x4ae9,{0x9b,0x15,0xf2,0x59,0x04,0x99,0x2a,0x43}};
static char boot_log[8192];static uint32_t boot_log_head,boot_log_used;
static efi_text_input *keyboard;static efi_pointer *mouse;static efi_absolute_pointer *absolute_mouse;static int32_t pointer_x,pointer_y;static uint8_t pointer_buttons;
static input_event queued_input[128];static volatile uint32_t input_read_index,input_write_index;static int capture_input;static uint8_t input_debug_seen,absolute_state_seen,absolute_status_seen,timer_callback_seen;
static void debug_hex(uint64_t value){static const char digits[]="0123456789abcdef";char text[19]="0x0000000000000000\n";for(uint32_t i=0;i<16;i++)text[17-i]=digits[(value>>(i*4))&15u];platform_debug_write(text);}
static void key_events(void);static void pointer_events(void);
static void submit_input(const input_event *event){
    uint8_t kind=event->type==INPUT_KEY?1u:2u;if(!(input_debug_seen&kind)){input_debug_seen|=kind;platform_debug_write(kind==1u?"ARM64 key event received\n":"ARM64 pointer event received\n");}
    if(!capture_input){browser_input(event);return;}
    uint32_t next=(input_write_index+1u)%128u;
    if(event->type==INPUT_POINTER&&input_read_index!=input_write_index){input_event *last=&queued_input[(input_write_index+127u)%128u];
        if(last->type==INPUT_POINTER&&last->buttons==event->buttons){last->x=event->x;last->y=event->y;last->dx+=event->dx;last->dy+=event->dy;last->wheel+=event->wheel;return;}}
    if(next==input_read_index)input_read_index=(input_read_index+1u)%128u;
    queued_input[input_write_index]=*event;input_write_index=next;
}
static void firmware_input_timer(void *context,void *event){(void)context;(void)event;if(!timer_callback_seen){timer_callback_seen=1;platform_debug_write("ARM64 input timer callback running\n");}key_events();pointer_events();(void)framebuffer_boot_splash_update();}
static void drain_queued_input(void){while(input_read_index!=input_write_index){input_event event=queued_input[input_read_index];input_read_index=(input_read_index+1u)%128u;browser_input(&event);}}
static void connect_firmware_controllers(void){
    if(!firmware_boot||!firmware_boot->locate_handle_buffer||!firmware_boot->connect)return;
    uintptr_t count=0;efi_handle *handles=0;
    if(firmware_boot->locate_handle_buffer(0,0,0,&count,&handles)||!handles)return;
    for(uintptr_t i=0;i<count;i++)(void)firmware_boot->connect(handles[i],0,0,1);
    if(firmware_boot->free_pool)firmware_boot->free_pool(handles);
}
uint32_t boot_log_read(char *destination,uint32_t capacity){
    if(!destination||!capacity)return 0;uint32_t used=boot_log_used;if(used>=capacity)used=capacity-1;
    uint32_t start=(boot_log_head+sizeof(boot_log)-boot_log_used+(boot_log_used-used))%sizeof(boot_log);
    for(uint32_t i=0;i<used;i++)destination[i]=boot_log[(start+i)%sizeof(boot_log)];destination[used]=0;return used;
}
static void print(const char *text){
    for(const char *p=text;*p;p++){boot_log[boot_log_head]=*p;boot_log_head=(boot_log_head+1)%sizeof(boot_log);if(boot_log_used<sizeof(boot_log))boot_log_used++;}
    platform_debug_write(text);if(framebuffer_get())framebuffer_console_write(text);
}
static uint16_t key_code_from_character(uint8_t character){
    if(character>='A'&&character<='Z')character=(uint8_t)(character+('a'-'A'));
    switch(character){case '1':case '!':return 2;case '2':case '@':return 3;case '3':case '#':return 4;case '4':case '$':return 5;case '5':case '%':return 6;case '6':case '^':return 7;case '7':case '&':return 8;case '8':case '*':return 9;case '9':case '(':return 10;case '0':case ')':return 11;case '-':case '_':return 12;case '=':case '+':return 13;
        case 'q':return 0x10;case 'w':return 0x11;case 'e':return 0x12;case 'r':return 0x13;case 't':return 0x14;case 'y':return 0x15;case 'u':return 0x16;case 'i':return 0x17;case 'o':return 0x18;case 'p':return 0x19;
        case '[':case '{':return 0x1a;case ']':case '}':return 0x1b;case 'a':return 0x1e;case 's':return 0x1f;case 'd':return 0x20;case 'f':return 0x21;case 'g':return 0x22;case 'h':return 0x23;case 'j':return 0x24;case 'k':return 0x25;case 'l':return 0x26;
        case ';':case ':':return 0x27;case '\'':case '"':return 0x28;case '`':case '~':return 0x29;case '\\':case '|':return 0x2b;case 'z':return 0x2c;case 'x':return 0x2d;case 'c':return 0x2e;case 'v':return 0x2f;case 'b':return 0x30;case 'n':return 0x31;case 'm':return 0x32;case ',':case '<':return 0x33;case '.':case '>':return 0x34;case '/':case '?':return 0x35;case ' ':return 0x39;default:return 0;}
}
static void key_events(void){
    if(!keyboard)return;efi_key key;
    while(keyboard->read_key(keyboard,&key)==0){uint8_t character=(uint8_t)key.unicode;input_event event={.type=INPUT_KEY,.pressed=1,.character=character};
        switch(key.scan){case 1:event.key=0x148;event.scancode=0x48;break;case 2:event.key=0x150;event.scancode=0x50;break;case 3:event.key=0x14d;event.scancode=0x4d;break;case 4:event.key=0x14b;event.scancode=0x4b;break;
            case 5:event.key=0x147;event.scancode=0x47;break;case 6:event.key=0x14f;event.scancode=0x4f;break;case 7:event.key=0x152;event.scancode=0x52;break;case 8:event.key=0x153;event.scancode=0x53;break;case 9:event.key=0x149;event.scancode=0x49;break;case 10:event.key=0x151;event.scancode=0x51;break;default:
            if(key.scan==0x17){event.key=1;event.scancode=1;}else if(key.unicode=='\r'){event.key=0x1c;event.scancode=0x1c;event.character='\n';}else if(key.unicode=='\b'){event.key=0x0e;event.scancode=0x0e;}else if(key.unicode=='\t'){event.key=0x0f;event.scancode=0x0f;}else {
                if(character>=1&&character<=26){event.modifiers|=INPUT_CONTROL;character=(uint8_t)('a'+character-1);event.character=character;}
                uint16_t code=key_code_from_character(character);if(code){event.key=code;event.scancode=(uint8_t)code;if(key.unicode>='A'&&key.unicode<='Z')event.modifiers|=INPUT_SHIFT;}
            }break;}
        submit_input(&event);event.pressed=0;if(event.scancode)event.scancode|=0x80;submit_input(&event);
    }
}
static void pointer_events(void){
    const framebuffer *fb=framebuffer_get();if(!fb)return;int32_t dx=0,dy=0;uint8_t buttons=pointer_buttons;int received=0;
    if(absolute_mouse&&absolute_mouse->mode){efi_absolute_state state;efi_status status=absolute_mouse->get_state(absolute_mouse,&state);efi_absolute_mode *mode=absolute_mouse->mode;
        if(!status&&mode->max_x>mode->min_x&&mode->max_y>mode->min_y){if(!absolute_state_seen){absolute_state_seen=1;platform_debug_write("ARM64 absolute state polled\n");}
        uint64_t x=state.x<mode->min_x?mode->min_x:state.x>mode->max_x?mode->max_x:state.x;
        uint64_t y=state.y<mode->min_y?mode->min_y:state.y>mode->max_y?mode->max_y:state.y;
        int32_t next_x=(int32_t)((x-mode->min_x)*(fb->width-1)/(mode->max_x-mode->min_x));
        int32_t next_y=(int32_t)((y-mode->min_y)*(fb->height-1)/(mode->max_y-mode->min_y));dx=next_x-pointer_x;dy=next_y-pointer_y;pointer_x=next_x;pointer_y=next_y;buttons=(state.buttons&1u)?1u:0u;
        received=1;
        }else if(status&&status!=0x8000000000000006ull&&!absolute_status_seen){absolute_status_seen=1;platform_debug_write("ARM64 absolute GetState status ");debug_hex(status);}}
    if(!received&&mouse){efi_pointer_state state;if(mouse->get_state(mouse,&state))return;dx=state.x;dy=state.y;
        pointer_x+=dx;pointer_y+=dy;if(pointer_x<0)pointer_x=0;if(pointer_y<0)pointer_y=0;
        if(pointer_x>=(int32_t)fb->width)pointer_x=(int32_t)fb->width-1;if(pointer_y>=(int32_t)fb->height)pointer_y=(int32_t)fb->height-1;
        buttons=(state.left?1u:0u)|(state.right?2u:0u);
        received=1;
    }if(!received)return;
    if(dx||dy||buttons!=pointer_buttons){input_event event={.type=INPUT_POINTER,.x=pointer_x,.y=pointer_y,.dx=dx,.dy=dy,.buttons=buttons};submit_input(&event);pointer_buttons=buttons;}
}
static void kernel_main(void){
    static ramfs root;static fs filesystem;uint32_t archive_size=(uint32_t)(kernel_initrd_end-kernel_initrd_start);
    if(ramfs_mount(&root,kernel_initrd_start,archive_size)!=RAMFS_OK){print("ARM64: embedded filesystem mount failed\n");for(;;)__asm__ volatile("wfe");}
    fs_from_ramfs(&filesystem,&root);print("ARM64: embedded filesystem mounted\n");
    if(!framebuffer_init()){print("ARM64: GOP framebuffer unavailable\n");for(;;)__asm__ volatile("wfe");}
    pointer_x=(int32_t)framebuffer_get()->width/2;pointer_y=(int32_t)framebuffer_get()->height/2;
    framebuffer_boot_splash_start();
    print("ARM64: starting internal browser\n");
    void *input_timer=0;capture_input=1;
    if(firmware_boot&&firmware_boot->create_event&&firmware_boot->set_timer&&
       !firmware_boot->create_event(0x80000200u,8,firmware_input_timer,0,&input_timer)){
        if(!firmware_boot->set_timer(input_timer,1,10000u))platform_debug_write("ARM64 input timer active\n");
        else {platform_debug_write("ARM64 input timer setup failed\n");input_timer=0;}
    }else platform_debug_write("ARM64 input timer unavailable\n");
    if(!browser_start_fs(&filesystem,print))print("ARM64: browser reported a page error\n");
    if(input_timer){(void)firmware_boot->set_timer(input_timer,0,0);if(firmware_boot->close_event)firmware_boot->close_event(input_timer);}
    capture_input=0;
    framebuffer_boot_splash_stop();
    drain_queued_input();
    for(;;){key_events();pointer_events();browser_poll();framebuffer_boot_splash_update();if(firmware_boot&&firmware_boot->stall)firmware_boot->stall(1000);else __asm__ volatile("yield");}
}
efi_status efi_main(efi_handle image,efi_system_table *st){
    (void)image;platform_debug_write("ARM64 EFI entry\n");if(!st||!st->boot)return 1;firmware_boot=st->boot;platform_debug_write("ARM64 EFI services ready\n");platform_arm64_set_runtime(st->runtime);
    efi_gop *gop=0;platform_debug_write("ARM64 GOP lookup\n");if(st->boot->locate_protocol((efi_guid *)&gop_guid,0,(void **)&gop)||!gop||!gop->mode||!gop->mode->info)return 1;platform_debug_write("ARM64 GOP ready\n");
    efi_gop_info *info=gop->mode->info;display_backend_arm64_configure(gop->mode->framebuffer_base,info->width,info->height,info->pixels_per_scanline*4u,info->format,info->masks);
    connect_firmware_controllers();
    keyboard=st->console_in;if(keyboard&&keyboard->reset)keyboard->reset(keyboard,0);
    void *protocol=0;if(!st->boot->locate_protocol((efi_guid *)&absolute_pointer_guid,0,&protocol))absolute_mouse=protocol;
    protocol=0;if(!st->boot->locate_protocol((efi_guid *)&pointer_guid,0,&protocol))mouse=protocol;
    if(absolute_mouse&&absolute_mouse->reset)absolute_mouse->reset(absolute_mouse,0);
    if(mouse&&mouse->reset)mouse->reset(mouse,0);
    platform_debug_write(keyboard?"ARM64 keyboard ready\n":"ARM64 keyboard missing\n");
    platform_debug_write(absolute_mouse?"ARM64 absolute pointer ready\n":mouse?"ARM64 relative pointer ready\n":"ARM64 pointer missing\n");
    if(absolute_mouse&&absolute_mouse->mode&&absolute_mouse->mode->max_x>absolute_mouse->mode->min_x&&absolute_mouse->mode->max_y>absolute_mouse->mode->min_y)platform_debug_write("ARM64 absolute mode valid\n");
    platform_debug_write("ARM64 entering kernel\n");kernel_main();return 0;
}
