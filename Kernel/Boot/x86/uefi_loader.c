#include <stdint.h>
#include <stddef.h>

#define EFIAPI __attribute__((ms_abi))
#define EFI_ERROR(s) ((int64_t)(s)<0)
#define EFI_BUFFER_TOO_SMALL ((uint64_t)0x8000000000000005ull)
#define EFI_SUCCESS 0
#define EFI_NOT_FOUND 14
#define EFI_ALLOCATE_ADDRESS 2u
#define EFI_ALLOCATE_ANY_PAGES 0u
#define EFI_ALLOCATE_MAX_ADDRESS 1u
#define EFI_LOADER_CODE 1u
#define EFI_LOADER_DATA 2u
#define EFI_FILE_MODE_READ 1ull
#define PAYLOAD_ADDRESS 0x00100000ull
#define PAYLOAD_RESERVE (256ull*1024ull*1024ull)
#define PAGE_SIZE 4096ull

typedef uint64_t efi_status;
typedef uintptr_t efi_uintn;
typedef void *efi_handle;
typedef struct {uint32_t a;uint16_t b,c;uint8_t d[8];} efi_guid;
typedef struct {uint64_t signature;uint32_t revision,header_size,crc,reserved;} efi_table_header;
typedef struct efi_system_table efi_system_table;
typedef struct efi_boot_services efi_boot_services;
typedef struct efi_text_output efi_text_output;
typedef struct {uint32_t revision;efi_handle parent,system_table,device_handle,file_path,reserved;uint32_t load_options_size;void *load_options;void *image_base;uint64_t image_size;uint32_t image_code_type,image_data_type;void *unload;} efi_loaded_image;
typedef struct efi_file efi_file;
typedef struct {uint64_t revision;efi_status (EFIAPI *open_volume)(void *,efi_file **);} efi_simple_fs;
struct efi_file {
    uint64_t revision;
    efi_status (EFIAPI *open)(efi_file *,efi_file **,const uint16_t *,uint64_t,uint64_t);
    efi_status (EFIAPI *close)(efi_file *);
    void *delete_file;
    efi_status (EFIAPI *read)(efi_file *,efi_uintn *,void *);
    void *write,*get_position,*set_position;
    efi_status (EFIAPI *get_info)(efi_file *,efi_guid *,efi_uintn *,void *);
};
typedef struct {uint32_t red_mask,green_mask,blue_mask,reserved_mask;} efi_pixel_mask;
typedef struct {uint32_t version,width,height,format;efi_pixel_mask masks;uint32_t pixels_per_scanline;} efi_gop_info;
typedef struct {uint32_t max_mode,mode;efi_gop_info *info;efi_uintn info_size;uint64_t framebuffer_base;efi_uintn framebuffer_size;} efi_gop_mode;
typedef struct {efi_status (EFIAPI *reset)(void *,uint8_t);efi_status (EFIAPI *query_mode)(void *,uint32_t,efi_uintn *,efi_gop_info **);efi_status (EFIAPI *set_mode)(void *,uint32_t);void *blt;efi_gop_mode *mode;} efi_gop;

struct efi_text_output {void *reset;efi_status (EFIAPI *output_string)(efi_text_output *,const uint16_t *);};
struct efi_boot_services {
    efi_table_header header;
    void *raise_tpl,*restore_tpl,*allocate_pages,*free_pages,*get_memory_map,*allocate_pool,*free_pool;
    void *create_event,*set_timer,*wait_for_event,*signal_event,*close_event,*check_event;
    void *install_protocol,*reinstall_protocol,*uninstall_protocol;
    efi_status (EFIAPI *handle_protocol)(efi_handle,efi_guid *,void **);
    void *reserved,*register_protocol_notify,*locate_handle,*locate_device_path,*install_configuration;
    void *load_image,*start_image,*exit,*unload_image;
    efi_status (EFIAPI *exit_boot_services)(efi_handle,efi_uintn);
    void *get_next_monotonic,*stall,*set_watchdog,*connect_controller,*disconnect_controller;
    void *open_protocol,*close_protocol,*open_protocol_information,*protocols_per_handle,*locate_handle_buffer;
    efi_status (EFIAPI *locate_protocol)(efi_guid *,void *,void **);
};
struct efi_system_table {
    efi_table_header header;uint16_t *firmware_vendor;uint32_t firmware_revision;
    efi_handle console_in_handle;void *console_in;efi_handle console_out_handle;efi_text_output *console_out;
    efi_handle standard_error_handle;void *standard_error;void *runtime_services;efi_boot_services *boot_services;
    efi_uintn table_count;void *configuration_table;
};

typedef efi_status (EFIAPI *allocate_pages_fn)(uint32_t,uint32_t,efi_uintn,uint64_t *);
typedef efi_status (EFIAPI *allocate_pool_fn)(uint32_t,efi_uintn,void **);
typedef efi_status (EFIAPI *free_pool_fn)(void *);
typedef efi_status (EFIAPI *get_memory_map_fn)(efi_uintn *,void *,efi_uintn *,efi_uintn *,uint32_t *);
typedef efi_status (EFIAPI *locate_handle_buffer_fn)(uint32_t,efi_guid *,void *,efi_uintn *,efi_handle **);
typedef void (EFIAPI *transition_fn)(uint32_t,uint32_t);
extern const uint8_t uefi_transition_blob_start[],uefi_transition_blob_end[];

static efi_guid loaded_image_guid={0x5b1b31a1,0x9562,0x11d2,{0x8e,0x3f,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static efi_guid simple_fs_guid={0x964e5b22,0x6459,0x11d2,{0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static efi_guid file_info_guid={0x09576e92,0x6d3f,0x11d2,{0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b}};
static efi_guid gop_guid={0x9042a9de,0x23dc,0x4a38,{0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a}};

static void output(efi_system_table *st,const uint16_t *text){if(st&&st->console_out&&st->console_out->output_string)(void)st->console_out->output_string(st->console_out,text);}
static void write16(volatile uint8_t *p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void write32(volatile uint8_t *p,uint32_t v){for(uint32_t i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
static uint8_t shift_of(uint32_t mask){if(!mask)return 0;uint8_t n=0;while(!(mask&1u)){mask>>=1;n++;}return n;}
static uint8_t bits_of(uint32_t mask){uint8_t n=0;while(mask&1u){n++;mask>>=1;}return n;}

static int setup_video(efi_system_table *st) {
    efi_gop *gop=0;
    if(EFI_ERROR(st->boot_services->locate_protocol(&gop_guid,0,(void **)&gop))||!gop||!gop->mode||!gop->mode->info)return 0;
    efi_gop_info *i=gop->mode->info;uint64_t base=gop->mode->framebuffer_base;
    uint32_t width=i->width,height=i->height,pitch=i->pixels_per_scanline*4u;
    if(!base||base>0xffffffffull||!width||!height||width>4096||height>2048||pitch<width*4u||pitch>16384||height>0x1000000u/pitch)return 0;
    uint32_t red=0,green=0,blue=0;
    if(i->format==0){red=0x000000ffu;green=0x0000ff00u;blue=0x00ff0000u;}
    else if(i->format==1){red=0x00ff0000u;green=0x0000ff00u;blue=0x000000ffu;}
    else if(i->format==2){red=i->masks.red_mask;green=i->masks.green_mask;blue=i->masks.blue_mask;}
    if(!red||!green||!blue)return 0;
    volatile uint8_t *info=(volatile uint8_t *)0x5200;
    for(uint32_t n=0;n<256;n++)info[n]=0;
    write16(info,0x0091);write16(info+16,(uint16_t)pitch);write16(info+18,(uint16_t)width);write16(info+20,(uint16_t)height);
    info[25]=32;info[27]=6;write32(info+40,(uint32_t)base);write16(info+50,(uint16_t)pitch);
    info[54]=bits_of(red);info[55]=shift_of(red);info[56]=bits_of(green);info[57]=shift_of(green);info[58]=bits_of(blue);info[59]=shift_of(blue);
    write16((volatile uint8_t *)0x5004,0x0300);write32((volatile uint8_t *)0x5400,0x31454256u);
    write16((volatile uint8_t *)0x54f0,1);write16((volatile uint8_t *)0x5500,(uint16_t)width);write16((volatile uint8_t *)0x5502,(uint16_t)height);
    return 1;
}

static efi_status open_payload_on_device(efi_system_table *st,efi_handle device,efi_file **root_out,efi_file **file_out) {
    void *filesystem=0;
    efi_status status=st->boot_services->handle_protocol(device,&simple_fs_guid,&filesystem);
    if(EFI_ERROR(status))return status;
    if(!filesystem)return EFI_NOT_FOUND;
    efi_file *root=0,*file=0;
    status=((efi_simple_fs *)filesystem)->open_volume(filesystem,&root);
    if(EFI_ERROR(status))return status;
    if(!root)return EFI_NOT_FOUND;
    static const uint16_t filename[]={'p','a','y','l','o','a','d','.','b','i','n',0};
    status=root->open(root,&file,filename,EFI_FILE_MODE_READ,0);
    if(EFI_ERROR(status)||!file){(void)root->close(root);return EFI_ERROR(status)?status:EFI_NOT_FOUND;}
    *root_out=root;*file_out=file;
    return EFI_SUCCESS;
}

static efi_status load_payload(efi_system_table *st,efi_handle image,uint64_t *payload_size) {
    void *loaded=0;efi_file *root=0,*file=0;void *file_info=0;efi_handle device=0;
    efi_status status=st->boot_services->handle_protocol(image,&loaded_image_guid,&loaded);
    if(EFI_ERROR(status)||!loaded)return status;
    efi_loaded_image *li=(efi_loaded_image *)loaded;
    device=li->device_handle;
    status=open_payload_on_device(st,device,&root,&file);
    if(EFI_ERROR(status)){
        efi_uintn handle_count=0;efi_handle *handles=0;
        status=((locate_handle_buffer_fn)st->boot_services->locate_handle_buffer)(2,&simple_fs_guid,0,&handle_count,&handles);
        if(EFI_ERROR(status))return status;
        int found=0;
        for(efi_uintn i=0;i<handle_count;i++){
            if(handles[i]==device)continue;
            status=open_payload_on_device(st,handles[i],&root,&file);
            if(!EFI_ERROR(status)){device=handles[i];found=1;break;}
        }
        (void)((free_pool_fn)st->boot_services->free_pool)(handles);
        if(!found)return EFI_NOT_FOUND;
    }
    efi_uintn info_size=0;status=file->get_info(file,&file_info_guid,&info_size,0);
    if(status!=EFI_BUFFER_TOO_SMALL||info_size<16){(void)file->close(file);(void)root->close(root);return status;}
    status=((allocate_pool_fn)st->boot_services->allocate_pool)(EFI_LOADER_DATA,info_size,&file_info);
    if(EFI_ERROR(status)){(void)file->close(file);(void)root->close(root);return status;}
    status=file->get_info(file,&file_info_guid,&info_size,file_info);
    if(EFI_ERROR(status)){(void)((free_pool_fn)st->boot_services->free_pool)(file_info);(void)file->close(file);(void)root->close(root);return status;}
    uint64_t size=*(uint64_t *)((uint8_t *)file_info+8);
    (void)((free_pool_fn)st->boot_services->free_pool)(file_info);
    (void)file->close(file);(void)root->close(root);
    if(!size||size>PAYLOAD_RESERVE-0x10000u)return EFI_BUFFER_TOO_SMALL;
    uint64_t address=PAYLOAD_ADDRESS;
    status=((allocate_pages_fn)st->boot_services->allocate_pages)(EFI_ALLOCATE_ADDRESS,EFI_LOADER_DATA,(PAYLOAD_RESERVE/PAGE_SIZE),&address);
    if(EFI_ERROR(status))return status;if(address!=PAYLOAD_ADDRESS)return 14;
    /* Reopen the file so memory-map churn occurs before ExitBootServices. */
    status=open_payload_on_device(st,device,&root,&file);if(EFI_ERROR(status))return status;
    efi_uintn remaining=(efi_uintn)size;uint8_t *destination=(uint8_t *)(uintptr_t)PAYLOAD_ADDRESS;
    while(remaining){efi_uintn part=remaining>1024u*1024u?1024u*1024u:remaining;status=file->read(file,&part,destination);
        if(EFI_ERROR(status)||!part){(void)file->close(file);(void)root->close(root);return EFI_ERROR(status)?status:EFI_BUFFER_TOO_SMALL;}
        remaining-=part;destination+=part;}
    (void)file->close(file);(void)root->close(root);*payload_size=size;return EFI_SUCCESS;
}

efi_status EFIAPI efi_main(efi_handle image,efi_system_table *st) {
    static const uint16_t start_msg[]={'E','n','v','y',' ','U','E','F','I',' ','l','o','a','d','e','r','\r','\n',0};
    static const uint16_t fail_msg[]={'E','n','v','y',' ','U','E','F','I',':',' ','l','o','a','d',' ','f','a','i','l','e','d',';',' ','r','e','s','t','a','r','t',' ','a','n','d',' ','c','h','e','c','k',' ','t','h','e',' ','b','o','o','t',' ','i','m','a','g','e','.','\r','\n',0};
    output(st,start_msg);
    uint64_t payload_size=0;
    if(!setup_video(st)||EFI_ERROR(load_payload(st,image,&payload_size))){output(st,fail_msg);return 1;}
    uint64_t trampoline_address=0xffffffffull;
    efi_status status=((allocate_pages_fn)st->boot_services->allocate_pages)(EFI_ALLOCATE_MAX_ADDRESS,EFI_LOADER_CODE,1,&trampoline_address);
    if(EFI_ERROR(status))return status;
    uint8_t *trampoline=(uint8_t *)(uintptr_t)trampoline_address;
    uint64_t code_size=(uint64_t)(uefi_transition_blob_end-uefi_transition_blob_start);
    if(code_size>PAGE_SIZE)return 1;
    for(uint64_t i=0;i<code_size;i++)trampoline[i]=uefi_transition_blob_start[i];
    efi_uintn map_size=0,map_key=0,descriptor_size=0;uint32_t descriptor_version=0;void *map=0;
    status=((get_memory_map_fn)st->boot_services->get_memory_map)(&map_size,0,&map_key,&descriptor_size,&descriptor_version);
    if(status!=EFI_BUFFER_TOO_SMALL)return 1;
    map_size+=descriptor_size*8+4096;
    status=((allocate_pool_fn)st->boot_services->allocate_pool)(EFI_LOADER_DATA,map_size,&map);if(EFI_ERROR(status))return status;
    for(uint32_t attempt=0;attempt<4;attempt++){
        efi_uintn current_size=map_size;
        status=((get_memory_map_fn)st->boot_services->get_memory_map)(&current_size,map,&map_key,&descriptor_size,&descriptor_version);
        if(EFI_ERROR(status))break;
        status=st->boot_services->exit_boot_services(image,map_key);
        if(!EFI_ERROR(status)){
            transition_fn enter=(transition_fn)(uintptr_t)trampoline_address;
            enter((uint32_t)PAYLOAD_ADDRESS,(uint32_t)trampoline_address);
        }
    }
    output(st,fail_msg);return status;
}
