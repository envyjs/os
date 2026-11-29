#include "../../FS/CDFS/cdfs.h"
#include "../../FS/RamFS/ramfs.h"
#include "../../FS/fs.h"
#include "../../Drivers/Storage/atapi.h"
#include "../../Arch/x86/io.h"
#include "../../Browser/browser.h"
#include "../../Drivers/Video/framebuffer.h"
#include "../../Drivers/Input/ps2.h"
#include "../../Drivers/Storage/sata.h"
#include "../../Drivers/USB/usb.h"
#include "../../Drivers/Audio/hda.h"
#include "bootlog.h"
#include "../../Arch/x86/platform.h"
#include "../../FS/FAT32/fat32.h"
#define VTOY_MAX_REGIONS 2048u
typedef struct { uint32_t count, image_start; uint64_t disk_start; } __attribute__((packed)) ventoy_region;
typedef struct {
    uint8_t guid[16], disk_guid[16];
    uint8_t disk_signature[4];
    uint32_t image_sector_size, disk_sector_size, region_count;
    uint64_t image_size, disk_size;
    ventoy_region regions[VTOY_MAX_REGIONS];
    usb_msc_device *disk;
    uint32_t storage_count, controller_count, controller_ready, connected_ports, controller_error;
    uint32_t command_type, command_error, command_code;
    int handoff_found, valid, guid_match, signature_match, size_match;
} ventoy_boot_info;
static ventoy_boot_info ventoy_boot;
static sata_device sata_disks[SATA_MAX_DEVICES];
static fat32 disk_filesystems[SATA_MAX_DEVICES];
static usb_controller usb_controllers[USB_MAX_CONTROLLERS];
static fat32 usb_filesystems[USB_MAX_STORAGE];
static fs filesystem;
#if defined(BOOT_TESTS) || defined(BOOT_IMAGE_TESTS) || defined(BOOT_FONT_TESTS)
static cdfs test_filesystem;
static atapi_device devices[ATAPI_MAX_DEVICES];
#endif
static uint32_t cursor;
static char boot_log[8192];
static volatile uint32_t boot_log_head,boot_log_used,boot_verbose;
static volatile uint32_t boot_keyboard_toggle_enabled=1;
static volatile uint8_t boot_toggle_key;
static void print(const char *text);

static const char *usb_enumeration_error_text(void) {
    if (usb_last_enumeration_error() == 455) return "xHCI descriptor transfer timed out";
    if (usb_last_enumeration_error() >= 200 && usb_last_enumeration_error() <= 236) {
        switch (usb_last_enumeration_error() - 200) {
        case 1: return "xHCI descriptor transfer returned incomplete data";
        case 4: return "xHCI descriptor transfer: USB transaction error";
        case 6: return "xHCI descriptor transfer stalled";
        case 13: return "xHCI returned a short device descriptor";
        case 17: return "xHCI descriptor transfer: invalid parameter";
        case 20: return "xHCI descriptor transfer: device did not respond";
        default: return "xHCI descriptor transfer completion error";
        }
    }
    if (usb_last_enumeration_error() == 454) return "xHCI endpoint-zero packet-size update failed";
    switch (usb_last_enumeration_error()) {
    case 0: return "not identified";
    case 100: return "xHCI port connection lost";
    case 101: return "xHCI port reset timed out";
    case 102: return "xHCI port did not enable";
    case 106: return "xHCI device disconnected after warm reset";
    case 107: return "SuperSpeed link did not reach U0 after warm reset";
    case 103:
        if (ventoy_boot.command_error == 1) return "xHCI Enable Slot completion timed out";
        if (!ventoy_boot.command_error && ventoy_boot.command_code == 1) return "xHCI Enable Slot returned an invalid slot ID";
        if (ventoy_boot.command_code == 2) return "xHCI Enable Slot: data buffer error";
        if (ventoy_boot.command_code == 3) return "xHCI Enable Slot: babble detected";
        if (ventoy_boot.command_code == 4) return "xHCI Enable Slot: USB transaction error";
        if (ventoy_boot.command_code == 5) return "xHCI Enable Slot: invalid command TRB";
        if (ventoy_boot.command_code == 6) return "xHCI Enable Slot: command stalled";
        if (ventoy_boot.command_code == 7) return "xHCI Enable Slot: resources exhausted";
        if (ventoy_boot.command_code == 8) return "xHCI Enable Slot: bandwidth error";
        if (ventoy_boot.command_code == 9) return "xHCI Enable Slot: no slots available";
        if (ventoy_boot.command_code == 11) return "xHCI Enable Slot: slot not enabled";
        if (ventoy_boot.command_code == 17) return "xHCI Enable Slot: parameter error";
        if (ventoy_boot.command_code == 24) return "xHCI Enable Slot: command ring stopped";
        if (ventoy_boot.command_code == 25) return "xHCI Enable Slot: command aborted";
        return "xHCI Enable Slot completion error";
    case 104: return "xHCI Address Device failed";
    case 105: return "xHCI returned no device address";
    case 20: return "device descriptor request failed";
    case 21: return "unsupported endpoint-zero packet size";
    case 22: return "full device descriptor request failed";
    case 24: return "configuration header request failed";
    case 25: return "invalid configuration descriptor length";
    case 26: return "configuration descriptor request failed";
    case 27: return "malformed USB configuration descriptor";
    case 28: return "USB set-configuration request failed";
    default: return "USB enumeration failed";
    }
}

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint64_t read_le64(const uint8_t *p) {
    return (uint64_t)read_le32(p) | (uint64_t)read_le32(p + 4) << 32;
}

/* Ventoy places its legacy handoff in low memory. Copy the extent table before
   normal kernel work can reuse that area. */
static void ventoy_capture(void) {
    static const uint8_t signature[16] = {
        0x20,0x20,0x77,0x77,0x77,0x2e,0x76,0x65,
        0x6e,0x74,0x6f,0x79,0x2e,0x6e,0x65,0x74
    };
    const uint8_t *param = 0;
    for (uint32_t address = 0x80000; address + 512 <= 0xa0000; address += 16) {
        const uint8_t *candidate = (const uint8_t *)(uintptr_t)address;
        if (candidate[0] != signature[0]) continue;
        uint32_t sum = 0;
        uint32_t matched = 1;
        for (uint32_t i = 1; i < 16; ++i) if (candidate[i] != signature[i]) { matched = 0; break; }
        if (!matched) continue;
        for (uint32_t i = 0; i < 512; ++i) sum += candidate[i];
        if (!(sum & 255u)) { param = candidate; break; }
    }
    if (!param) return;
    ventoy_boot.handoff_found = 1;
    for (uint32_t i = 0; i < 16; ++i) ventoy_boot.guid[i] = param[i];
    for (uint32_t i = 0; i < 16; ++i) ventoy_boot.disk_guid[i] = param[17 + i];
    for (uint32_t i = 0; i < 4; ++i) ventoy_boot.disk_signature[i] = param[481 + i];
    ventoy_boot.disk_size = read_le64(param + 33);
    ventoy_boot.image_size = read_le64(param + 429);
    uint64_t location = read_le64(param + 437);
    uint32_t length = read_le32(param + 445);
    if (location < 0x100000u || location > 0xfffffff0u || length < 28 ||
        length > 28u + VTOY_MAX_REGIONS * 16u || location + length > 0x100000000ull) return;
    const uint8_t *table = (const uint8_t *)(uintptr_t)(uint32_t)location;
    for (uint32_t i = 0; i < 16; ++i) if (table[i] != signature[i]) return;
    uint32_t image_sector_size = read_le32(table + 16);
    uint32_t disk_sector_size = read_le32(table + 20);
    uint32_t region_count = read_le32(table + 24);
    if (image_sector_size != 2048 || disk_sector_size != 512 || !region_count ||
        region_count > VTOY_MAX_REGIONS || 28u + region_count * 16u > length ||
        !ventoy_boot.image_size) return;
    ventoy_boot.image_sector_size = image_sector_size;
    ventoy_boot.disk_sector_size = disk_sector_size;
    ventoy_boot.region_count = region_count;
    for (uint32_t i = 0; i < region_count; ++i) {
        const uint8_t *entry = table + 28 + i * 16;
        ventoy_boot.regions[i].count = read_le32(entry);
        ventoy_boot.regions[i].image_start = read_le32(entry + 4);
        ventoy_boot.regions[i].disk_start = read_le64(entry + 8);
        if (!ventoy_boot.regions[i].count) return;
    }
    ventoy_boot.valid = 1;
}

#if defined(BOOT_TESTS) || defined(BOOT_IMAGE_TESTS) || defined(BOOT_FONT_TESTS)
/* ISO images written to USB media keep the 2048-byte ISO block layout. */
static int usb_cdfs_read_block(void *context, uint32_t lba, uint8_t *buffer) {
    usb_msc_device *disk = context;
    if (!disk || !buffer || (uint64_t)lba * 4u > disk->sectors ||
        4u > disk->sectors - (uint64_t)lba * 4u) return -1;
    return usb_msc_read(disk, (uint64_t)lba * 4u, 4, buffer);
}

static int ventoy_cdfs_read_block(void *context, uint32_t lba, uint8_t *buffer) {
    ventoy_boot_info *info = context;
    if (!info || !info->disk || !buffer || (uint64_t)lba * 2048u >= info->image_size) return -1;
    for (uint32_t i = 0; i < info->region_count; ++i) {
        ventoy_region *region = &info->regions[i];
        uint64_t end = (uint64_t)region->image_start + region->count;
        if (lba < region->image_start || (uint64_t)lba >= end) continue;
        uint64_t delta = (uint64_t)lba - region->image_start;
        if (region->disk_start > info->disk->sectors ||
            delta > (info->disk->sectors - region->disk_start) / 4u) return -1;
        uint64_t disk_lba = region->disk_start + delta * 4u;
        if (disk_lba > info->disk->sectors || 4u > info->disk->sectors - disk_lba) return -1;
        return usb_msc_read(info->disk, disk_lba, 4, buffer);
    }
    return -1;
}

#endif

static void ventoy_find_disk(void) {
    if (!ventoy_boot.valid) return;
    uint8_t sector[512];
    ventoy_boot.storage_count = usb_storage_count();
    for (uint32_t i = 0; i < ventoy_boot.storage_count; ++i) {
        usb_msc_device *disk = usb_storage_get(i);
        if (!disk || disk->sectors == 0 || usb_msc_read(disk, 0, 1, sector)) continue;
        uint32_t guid_match = 1, signature_match = 1;
        for (uint32_t j = 0; j < 16; ++j) if (sector[384 + j] != ventoy_boot.disk_guid[j]) { guid_match = 0; break; }
        for (uint32_t j = 0; j < 4; ++j) if (sector[440 + j] != ventoy_boot.disk_signature[j]) { signature_match = 0; break; }
        uint32_t size_match = disk->sectors <= UINT64_MAX / disk->sector_size &&
            disk->sectors * disk->sector_size == ventoy_boot.disk_size;
        ventoy_boot.guid_match |= guid_match;
        ventoy_boot.signature_match |= signature_match;
        ventoy_boot.size_match |= size_match;
        if (guid_match && signature_match) { ventoy_boot.disk = disk; return; }
    }
}

extern const uint8_t panic_font_start[], panic_font_end[];
static const uint8_t *panic_glyph(uint8_t character) {
    if (character < 32 || character > 126) character = '?';
    return panic_font_start + 8u + (uint32_t)(character - 32u) * 9u;
}
static uint32_t panic_font_size(void) {
    return (uint32_t)(panic_font_end - panic_font_start) >= 8u &&
           panic_font_start[0] == 'R' && panic_font_start[1] == 'P' &&
           panic_font_start[2] == 'F' && panic_font_start[3] == '1'
        ? (uint32_t)panic_font_start[6] | (uint32_t)panic_font_start[7] << 8 : 0;
}
static int32_t panic_text_width(const char *text, uint32_t size, uint32_t base_size) {
    int32_t width = 0;
    for (uint32_t i = 0; text[i] && i < 180u; ++i)
        width += ((uint32_t)panic_glyph((uint8_t)text[i])[0] * size + base_size / 2u) / base_size;
    return width;
}
static void panic_centered_text(const framebuffer *fb, int32_t top, const char *text,
                                uint32_t color, uint32_t size) {
    uint32_t base_size = panic_font_size();
    if (!base_size) return;
    int32_t x = (int32_t)(fb->width / 2u) - panic_text_width(text, size, base_size) / 2;
    int32_t ascent = (int16_t)((uint16_t)panic_font_start[4] | (uint16_t)panic_font_start[5] << 8);
    int32_t baseline = top + ascent * (int32_t)size / (int32_t)base_size;
    for (uint32_t i = 0; text[i] && i < 180u; ++i) {
        const uint8_t *g = panic_glyph((uint8_t)text[i]);
        int32_t left = (int8_t)g[1] * (int32_t)size / (int32_t)base_size;
        int32_t glyph_top = (int8_t)g[2] * (int32_t)size / (int32_t)base_size;
        uint32_t glyph_width = ((uint32_t)g[3] * size + base_size / 2u) / base_size;
        uint32_t glyph_height = ((uint32_t)g[4] * size + base_size / 2u) / base_size;
        uint32_t offset = (uint32_t)g[5] | (uint32_t)g[6] << 8 | (uint32_t)g[7] << 16 | (uint32_t)g[8] << 24;
        for (uint32_t py = 0; py < glyph_height; ++py) for (uint32_t px = 0; px < glyph_width; ++px) {
            uint32_t source_x = px * base_size / size, source_y = py * base_size / size;
            uint32_t source_pixel = source_y * g[3] + source_x;
            uint8_t packed = panic_font_start[offset + source_pixel / 2u];
            uint8_t coverage = (uint8_t)(((packed >> (4u - (source_pixel % 2u) * 4u)) & 15u) * 17u);
            if (coverage) framebuffer_blend(x + left + (int32_t)px, baseline + glyph_top + (int32_t)py, color, coverage);
        }
        x += ((uint32_t)g[0] * size + base_size / 2u) / base_size;
    }
}

static void boot_panic(const char *message) {
    framebuffer_boot_splash_stop();
    const framebuffer *fb = framebuffer_get();
    if (fb) {
        framebuffer_rect(0, 0, fb->width, fb->height, 0x000000);
        panic_centered_text(fb, (int32_t)(fb->height * 43u / 100u), "Your computer needs to restart.", 0xf2f3f5, 28);
        panic_centered_text(fb, (int32_t)(fb->height * 49u / 100u), "Hold the power button, or press Restart.", 0xc7c9ce, 19);
        const char *reason = message;
        if (usb_last_enumeration_error() && ventoy_boot.valid)
            reason = usb_enumeration_error_text();
        char reason_line[220] = "Reason: ";
        uint32_t n = 8;
        while (reason[n - 8] && n < sizeof(reason_line) - 1u) { reason_line[n] = reason[n - 8]; ++n; }
        reason_line[n] = 0;
        panic_centered_text(fb, (int32_t)(fb->height * 58u / 100u), reason_line, 0xe0e1e4, 18);
    } else {
        print("\n*** KERNEL PANIC ***\n");
        print("Your computer needs to restart. Hold the power button, or press Restart.\nReason: ");
        if (usb_last_enumeration_error() && ventoy_boot.valid) print(usb_enumeration_error_text());
        else print(message);
        print("\n");
    }
}
static void print(const char *text) {
    const char *log_text=text;
    while(*log_text){boot_log[boot_log_head]=*log_text++;boot_log_head=(boot_log_head+1u)%sizeof(boot_log);if(boot_log_used<sizeof(boot_log))boot_log_used++;}
    if(framebuffer_get()) {
#ifdef BOOT_TESTS
        for(const char *p=text;*p;p++) out8(0xe9,(uint8_t)*p);
#endif
        if(!boot_verbose&&framebuffer_boot_splash_update())return;
        framebuffer_console_write(text);return;
    }
    volatile uint16_t *screen = (volatile uint16_t *)0xb8000;
    while (*text && cursor < 2000) {
#ifdef BOOT_TESTS
        out8(0xe9, (uint8_t)*text);
#endif
        if (*text == '\n') cursor = (cursor / 80 + 1) * 80;
        else if (*text != '\r') screen[cursor++] = 0x0f00 | (uint8_t)*text;
        ++text;
    }
}
uint32_t boot_log_read(char *destination,uint32_t capacity) {
    if(!destination||!capacity)return 0;
    uint32_t used=boot_log_used;if(used>=capacity)used=capacity-1u;
    uint32_t skip=boot_log_used-used;
    uint32_t start=(boot_log_head+sizeof(boot_log)-boot_log_used+skip)%sizeof(boot_log);
    for(uint32_t i=0;i<used;i++)destination[i]=boot_log[(start+i)%sizeof(boot_log)];
    destination[used]=0;return used;
}
static void boot_verbose_toggle(void) {
    const framebuffer *fb=framebuffer_get();if(!fb)return;
    if(boot_verbose){
        boot_verbose=0;framebuffer_rect(0,0,fb->width,fb->height,0x000000);
        framebuffer_boot_splash_start();framebuffer_boot_splash_irq_mode(1);return;
    }
    boot_verbose=1;framebuffer_boot_splash_stop();
    framebuffer_rect(0,0,fb->width,fb->height,0x000000);
    uint32_t start=(boot_log_head+sizeof(boot_log)-boot_log_used)%sizeof(boot_log);
    for(uint32_t i=0;i<boot_log_used;i++){char text[2]={boot_log[(start+i)%sizeof(boot_log)],0};framebuffer_console_write(text);}
    framebuffer_console_write("\n");
}
void boot_timer_irq(void) {
    framebuffer_boot_splash_irq();
}
void boot_keyboard_irq(void) {
    uint8_t status=in8(0x64);if(!(status&1u)||(status&0x20u))return;
    uint8_t scan=in8(0x60);
    if(!boot_keyboard_toggle_enabled)return;
    uint8_t code=scan&0x7fu;
    if(code!=0x01u&&code!=0x76u)return;
    if(scan&0x80u){if(boot_toggle_key==code)boot_toggle_key=0;return;}
    if(!boot_toggle_key){boot_toggle_key=code;boot_verbose_toggle();}
}
#ifdef BOOT_TESTS
static void test_exit(uint32_t result) { out32(0xf4, result); }
#endif
#ifdef BOOT_FONT_TESTS
static void font_test_exit(uint32_t result) { out32(0xf4,result); }
#endif
#ifdef BOOT_IMAGE_TESTS
static void image_test_exit(uint32_t result) { out32(0xf4,result); }
#endif
typedef struct {uint16_t offset_low,selector;uint8_t zero,flags;uint16_t offset_high;} __attribute__((packed)) boot_idt_gate;
typedef struct {uint16_t limit;uint32_t base;} __attribute__((packed)) boot_idtr;
static boot_idt_gate boot_idt[256];
extern void boot_splash_irq_stub(void);
extern void boot_keyboard_irq_stub(void);
static void boot_splash_timer_start(void){
    for(uint32_t i=0;i<256;i++)boot_idt[i]=(boot_idt_gate){0};
    uint32_t handler=(uint32_t)(uintptr_t)boot_splash_irq_stub;
    boot_idt[32]=(boot_idt_gate){(uint16_t)handler,0x08,0,0x8e,(uint16_t)(handler>>16)};
    handler=(uint32_t)(uintptr_t)boot_keyboard_irq_stub;
    boot_idt[33]=(boot_idt_gate){(uint16_t)handler,0x08,0,0x8e,(uint16_t)(handler>>16)};
    boot_idtr idtr={(uint16_t)(sizeof(boot_idt)-1),(uint32_t)(uintptr_t)boot_idt};
    __asm__ volatile("lidt %0"::"m"(idtr));
    out8(0x20,0x11);out8(0xa0,0x11);out8(0x21,0x20);out8(0xa1,0x28);
    out8(0x21,0x04);out8(0xa1,0x02);out8(0x21,0x01);out8(0xa1,0x01);
    out8(0x43,0x34);out8(0x40,0xae);out8(0x40,0x4d);
    platform_clock_set_pit_reload(19886);framebuffer_boot_splash_irq_mode(1);out8(0xa1,0xff);out8(0x21,0xfc);
    __asm__ volatile("sti":: :"memory");
}
void boot_main(void) {
    ventoy_capture();
    framebuffer_init();
#if !defined(BOOT_TESTS) && !defined(BOOT_FONT_TESTS) && !defined(BOOT_IMAGE_TESTS) && !defined(BOOT_STORAGE_TESTS)
    framebuffer_boot_splash_start();
    boot_splash_timer_start();
#endif
    print("Bootloader ready: x86-32 protected mode\n");
#ifdef BOOT_STORAGE_TESTS
    extern int storage_self_test(void);int storage_failure=storage_self_test();
    const char *storage_message=storage_failure?"Storage tests FAILED: ":"Storage tests PASSED: ";for(const char *p=storage_message;*p;p++)out8(0xe9,(uint8_t)*p);
    const char *storage_digits="0123456789abcdef";for(int i=28;i>=0;i-=4)out8(0xe9,(uint8_t)storage_digits[((uint32_t)storage_failure>>(uint32_t)i)&15]);out8(0xe9,'\n');out32(0xf4,storage_failure?(uint32_t)storage_failure:16);return;
#endif
    print("Probing SATA devices...\n");
    uint32_t disk_count=sata_probe(sata_disks,SATA_MAX_DEVICES);
    framebuffer_boot_splash_update();
    for(uint32_t i=0;i<disk_count;i++){print("SATA AHCI: ");print(sata_disks[i].model);print("\n");if(!fat32_mount(&disk_filesystems[i],sata_read,sata_write,sata_flush,&sata_disks[i],sata_disks[i].sectors))print("FAT32 volume mounted\n");}
    usb_set_trace_callback(print);
    uint32_t usb_count=usb_init(usb_controllers,USB_MAX_CONTROLLERS);
    ventoy_find_disk();
    ventoy_boot.controller_count=usb_count;
    for(uint32_t i=0;i<usb_count;i++){
        if(usb_controllers[i].ready)ventoy_boot.controller_ready++;
        if(!usb_controllers[i].ready&&usb_controllers[i].kind==USB_CONTROLLER_XHCI)
            ventoy_boot.controller_error=usb_controllers[i].start_error;
        if(usb_controllers[i].kind==USB_CONTROLLER_XHCI){
            ventoy_boot.command_type=usb_controllers[i].last_command_type;
            ventoy_boot.command_error=usb_controllers[i].last_command_error;
            ventoy_boot.command_code=usb_controllers[i].last_command_code;
        }
        uint32_t ports=usb_controllers[i].connected_ports;
        while(ports){ventoy_boot.connected_ports+=ports&1u;ports>>=1;}
    }
    framebuffer_boot_splash_update();
    for(uint32_t i=0;i<usb_count;i++){
        print("USB host: ");print(usb_controller_name(usb_controllers[i].kind));
        print(usb_controllers[i].connected_ports?" (device attached)\n":" (no device attached)\n");
    }
    if(hda_init()){
        uint16_t codec_mask=hda_codec_mask();
        print("Audio: HD Audio controller initialized\n");
        for(uint8_t codec=0;codec<15;codec++)if(codec_mask&(1u<<codec)){
            uint32_t id=hda_codec_id(codec);
            print((id>>16)==0x10ecu?"Audio: Realtek codec detected\n":"Audio: HD Audio codec detected\n");
        }
        if(!codec_mask)print("Audio: no responding codec found\n");
    }else{
        switch(hda_probe_status()){
        case HDA_STATUS_NOT_FOUND: print("Audio: PCI HD Audio controller not found\n");break;
        case HDA_STATUS_BAD_BAR: print("Audio: HD Audio controller has an invalid MMIO BAR\n");break;
        case HDA_STATUS_MMIO_INVALID: print("Audio: HD Audio controller MMIO did not respond\n");break;
        case HDA_STATUS_RESET_FAILED: print("Audio: HD Audio controller reset failed\n");break;
        default: print("Audio: HD Audio controller unavailable\n");break;
        }
    }
    for(uint32_t i=0;i<usb_storage_count();i++){
        usb_msc_device *disk=usb_storage_get(i);if(!disk)continue;
        if(!fat32_mount(&usb_filesystems[i],usb_msc_read,usb_msc_write,usb_msc_flush,disk,disk->sectors))print("USB Mass Storage FAT32 volume mounted\n");
    }
#if defined(BOOT_TESTS) || defined(BOOT_IMAGE_TESTS) || defined(BOOT_FONT_TESTS)
    uint32_t count = atapi_probe(devices, ATAPI_MAX_DEVICES);
    framebuffer_boot_splash_update();
    atapi_device *cd = 0;
    int filesystem_mounted = 0;
    for (uint32_t i = 0; i < count; ++i) {
        int ready = atapi_media_ready(&devices[i]);
        if (ready) continue;
        if (!cdfs_mount(&test_filesystem, atapi_read_block, &devices[i])) {
            cd = &devices[i]; filesystem_mounted = 1; break;
        }
    }
    if (!filesystem_mounted) {
        for (uint32_t i = 0; i < usb_storage_count(); ++i) {
            usb_msc_device *disk = usb_storage_get(i);
            if (disk && !cdfs_mount(&test_filesystem, usb_cdfs_read_block, disk)) {
                filesystem_mounted = 1;
                print("USB Mass Storage: ISO 9660 volume mounted\n");
                break;
            }
        }
    }
    if (!filesystem_mounted && ventoy_boot.disk &&
        !cdfs_mount(&test_filesystem, ventoy_cdfs_read_block, &ventoy_boot)) {
        filesystem_mounted = 1;
        print("Ventoy ISO: ISO 9660 volume mounted\n");
    }
    if (!filesystem_mounted) {
        boot_panic("Unable to find the boot volume.");
#ifdef BOOT_TESTS
        test_exit(count ? 99 : 100);
        return;
#endif
        __asm__ volatile("cli" ::: "memory");
        for (;;) __asm__ volatile("hlt");
    }
    if (filesystem_mounted) fs_from_cdfs(&filesystem, &test_filesystem);
#else
    extern const uint8_t initrd_start[], initrd_end[];
    static ramfs boot_ramfs;
    uint32_t initrd_size=(uint32_t)(initrd_end-initrd_start);
    if(ramfs_mount(&boot_ramfs,initrd_start,initrd_size)!=RAMFS_OK) {
        boot_panic("Unable to mount the embedded RAMFS.");
        __asm__ volatile("cli" ::: "memory");
        for(;;) __asm__ volatile("hlt");
    }
    fs_from_ramfs(&filesystem,&boot_ramfs);
    print("Embedded RAMFS mounted\n");
#endif
#if defined(BOOT_TESTS) || defined(BOOT_IMAGE_TESTS) || defined(BOOT_FONT_TESTS)
    if (cd) { print("Native ATAPI PIO: "); print(cd->model); print("\n"); }
#endif
#ifdef BOOT_IMAGE_TESTS
    extern int image_self_test(cdfs *fs);
    int image_failure=image_self_test(&test_filesystem);
    const char *image_message=image_failure?"Image tests FAILED: ":"Image tests PASSED: ";
    for(const char *p=image_message;*p;p++)out8(0xe9,(uint8_t)*p);
    const char *digits="0123456789abcdef";for(int i=28;i>=0;i-=4)out8(0xe9,(uint8_t)digits[((uint32_t)image_failure>>(uint32_t)i)&15]);out8(0xe9,'\n');
    image_test_exit(image_failure?(uint32_t)image_failure:16);return;
#endif
#ifdef BOOT_FONT_TESTS
    extern int font_self_test(cdfs *fs);
    int font_failure=font_self_test(&test_filesystem);
    const char *message=font_failure?"Font tests FAILED\n":"Font tests PASSED\n";
    for(const char *p=message;*p;p++)out8(0xe9,(uint8_t)*p);
    font_test_exit(font_failure?(uint32_t)font_failure:16);return;
#endif
#ifdef BOOT_TESTS
    extern int atapi_self_test(atapi_device *device, cdfs *fs);
    extern int cdfs_self_test(cdfs *fs, atapi_device *device);
    extern int js_self_test(void);
    extern int css_self_test(void);
    extern int input_self_test(void);
    int failure = atapi_self_test(cd, &test_filesystem);
    if (!failure) failure = cdfs_self_test(&test_filesystem, cd);
    if (!failure) failure = js_self_test();
    if (!failure) failure = css_self_test();
    if (!failure) failure = input_self_test();
    print(failure ? "ATAPI/CDFS/JS/CSS tests FAILED\n" : "ATAPI/CDFS/JS/CSS tests PASSED\n");
    uint32_t result = failure ? (uint32_t)failure : 16;
    if(failure){const char *digits="0123456789abcdef";for(int i=28;i>=0;i-=4)out8(0xe9,(uint8_t)digits[(result>>(uint32_t)i)&15]);out8(0xe9,'\n');}
    test_exit(result);
    return;
#endif
    boot_keyboard_toggle_enabled=0;out8(0x21,0xfe);
    const framebuffer *fb=framebuffer_get();int input_status=input_init(fb?fb->width:800,fb?fb->height:600);
    print(input_status&1?"PS/2 keyboard active\n":"PS/2 keyboard unavailable\n");
    print(input_status&2?(input_synaptics_active()?"PS/2 Synaptics touchpad protocol active\n":"PS/2 mouse-compatible pointer active\n"):
                         "PS/2 auxiliary pointing device unavailable\n");
    if(input_synaptics_active())print(input_trackpoint_active()?"PS/2 Synaptics TrackPoint pass-through active\n":"PS/2 Synaptics TrackPoint pass-through unavailable\n");
    browser_start_fs(&filesystem, print);
    __asm__ volatile("cli":: :"memory");out8(0x21,0xff);out8(0xa1,0xff);
    framebuffer_boot_splash_stop();
    /* Poll with interrupts disabled until an IDT and IRQ handlers exist. */
    for(;;) {
        input_poll();usb_poll();input_event event,pending;int have_pending=0;
        while(input_next(&event)){
            if(have_pending&&pending.type==INPUT_POINTER&&event.type==INPUT_POINTER&&pending.buttons==event.buttons&&
                pending.modifiers==event.modifiers&&!pending.wheel&&!event.wheel){
                pending.dx+=event.dx;pending.dy+=event.dy;pending.x=event.x;pending.y=event.y;continue;
            }
            if(have_pending){browser_input(&pending);have_pending=0;}
            if(event.type==INPUT_POINTER&&!event.wheel){pending=event;have_pending=1;}
            else browser_input(&event);
        }
        if(have_pending)browser_input(&pending);
        browser_poll();
        __asm__ volatile ("pause");
    }
}
