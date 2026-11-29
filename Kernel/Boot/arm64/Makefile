ROOT := ../../..
OUT := $(ROOT)/Build/Boot/arm64
CLANG ?= clang
LLD_LINK ?= lld-link
AAVMF_VARS ?= /usr/share/AAVMF/AAVMF_VARS.fd
TARGET := --target=aarch64-pc-win32-coff
CFLAGS := $(TARGET) -ffreestanding -fno-builtin -fno-stack-protector -fshort-wchar -mno-red-zone -mno-stack-arg-probe -std=c11 -Wall -Wextra -Werror -Oz -ffunction-sections -fdata-sections
HOT_CFLAGS := $(CFLAGS) -Os
JS := ../../Runtime/JS
QJS := $(JS)/vendor/quickjs
JS_HEADERS := $(wildcard $(JS)/compat/*.h) $(wildcard $(JS)/compat/sys/*.h) $(wildcard $(QJS)/*.h)
QJS_HEADERS := $(wildcard $(QJS)/*.h) $(wildcard $(JS)/compat/*.h) $(wildcard $(JS)/compat/sys/*.h)
QJS_FLAGS := $(CFLAGS) -U_WIN32 -U_WIN64 -std=gnu11 -I$(JS)/compat -Wno-unused-parameter -Wno-sign-compare -Wno-implicit-fallthrough -Wno-unused-function -Wno-missing-field-initializers -Wno-ignored-attributes -Wno-macro-redefined -Wno-microsoft-enum-forward-reference
INITRD := $(OUT)/initrd.cpio
OBJECTS := $(OUT)/efi_main.obj $(OUT)/embedded.obj $(OUT)/jump.obj $(OUT)/chkstk.obj $(OUT)/arm64_platform.obj $(OUT)/arm64_math.obj $(OUT)/display_arm64.obj $(OUT)/framebuffer.obj $(OUT)/ramfs.obj $(OUT)/fs.obj $(OUT)/cdfs.obj $(OUT)/memory.obj $(OUT)/browser.obj $(OUT)/html.obj $(OUT)/css.obj $(OUT)/font.obj $(OUT)/images.obj $(OUT)/ttf.obj $(OUT)/image.obj $(OUT)/image_support.obj $(OUT)/js.obj $(OUT)/json.obj $(OUT)/js_full.obj $(OUT)/quickjs.obj $(OUT)/qjs_cutils.obj $(OUT)/qjs_dtoa.obj $(OUT)/qjs_regexp.obj $(OUT)/qjs_unicode.obj $(OUT)/js_support.obj

.PHONY: all clean
all: $(OUT)/BOOTAA64.EFI $(OUT)/esp.img $(OUT)/vars.fd

$(OUT):
	mkdir -p "$@"

$(INITRD): FORCE $(ROOT)/Tools/mkinitrd.py | $(OUT)
	python3 $(ROOT)/Tools/mkinitrd.py "$(ROOT)" "$@"

$(OUT)/efi_main.obj: efi_main.c $(INITRD) | $(OUT)
	$(CLANG) $(CFLAGS) -I../../ -c $< -o $@

$(OUT)/embedded.obj: embedded.S $(INITRD) $(ROOT)/Kernel/Assets/bootlogo.png $(ROOT)/Assets/fonts/ReadexPanic.bin | $(OUT)
	$(CLANG) $(TARGET) -c $< -o $@

$(OUT)/jump.obj: ../../Arch/arm64/jump.S | $(OUT)
	$(CLANG) $(TARGET) -c $< -o $@

$(OUT)/chkstk.obj: ../../Arch/arm64/chkstk.S | $(OUT)
	$(CLANG) $(TARGET) -c $< -o $@

$(OUT)/arm64_platform.obj: ../../Arch/arm64/platform.c ../../Platform/platform.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/arm64_math.obj: ../../Arch/arm64/js_math.c $(JS)/compat/math.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/display_arm64.obj: ../../Drivers/Video/display_arm64.c ../../Drivers/Video/display_backend.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/framebuffer.obj: ../../Drivers/Video/framebuffer.c ../../Drivers/Video/framebuffer.h ../../Drivers/Video/display_backend.h ../../Platform/platform.h ../../Platform/sections.h | $(OUT)
	$(CLANG) $(HOT_CFLAGS) -c $< -o $@

$(OUT)/ramfs.obj: ../../FS/RamFS/ramfs.c ../../FS/RamFS/ramfs.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/fs.obj: ../../FS/fs.c ../../FS/fs.h ../../FS/RamFS/ramfs.h ../../FS/CDFS/cdfs.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/cdfs.obj: ../../FS/CDFS/cdfs.c ../../FS/CDFS/cdfs.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/memory.obj: ../../Lib/memory.c | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/browser.obj: ../../Browser/browser.c ../../Browser/browser.h ../../Platform/platform.h ../../Boot/bootlog.h | $(OUT)
	$(CLANG) $(HOT_CFLAGS) -I$(JS)/compat -c $< -o $@

$(OUT)/html.obj: ../../Browser/html.c ../../Browser/html.h ../../Browser/css.h ../../Browser/font.h | $(OUT)
	$(CLANG) $(HOT_CFLAGS) -c $< -o $@

$(OUT)/css.obj: ../../Browser/css.c ../../Browser/css.h ../../Browser/font.h ../../Browser/images.h | $(OUT)
	$(CLANG) $(HOT_CFLAGS) -c $< -o $@

$(OUT)/font.obj: ../../Browser/font.c ../../Browser/font.h ../../Runtime/Font/ttf.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/images.obj: ../../Browser/images.c ../../Browser/images.h ../../Browser/css.h ../../Runtime/Image/image.h ../../Platform/sections.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/ttf.obj: ../../Runtime/Font/ttf.c ../../Runtime/Font/ttf.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/image.obj: $(ROOT)/Kernel/Runtime/Image/image.c | $(OUT)
	$(CLANG) $(HOT_CFLAGS) -I$(ROOT)/Kernel/Runtime/Image/compat -c $< -o $@

$(OUT)/image_support.obj: $(ROOT)/Kernel/Runtime/Image/support.c $(ROOT)/Kernel/Platform/sections.h | $(OUT)
	$(CLANG) $(CFLAGS) -I$(ROOT)/Kernel/Runtime/Image/compat -c $< -o $@

$(OUT)/js.obj: $(JS)/js.c $(JS)/js.h $(JS)/full.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/json.obj: $(JS)/json.c $(JS)/js.h | $(OUT)
	$(CLANG) $(CFLAGS) -c $< -o $@

$(OUT)/js_full.obj: $(JS)/full.c $(JS)/full.h $(JS)/js.h $(QJS_HEADERS) | $(OUT)
	$(CLANG) $(CFLAGS) -U_WIN32 -U_WIN64 -I$(JS)/compat -Wno-unused-parameter -Wno-ignored-attributes -Wno-microsoft-enum-forward-reference -c $< -o $@

$(OUT)/quickjs.obj: $(JS)/quickjs.c $(QJS)/quickjs.c $(QJS_HEADERS) | $(OUT)
	$(CLANG) $(QJS_FLAGS) -c $< -o $@

$(OUT)/qjs_cutils.obj: $(QJS)/cutils.c $(QJS_HEADERS) | $(OUT)
	$(CLANG) $(QJS_FLAGS) -c $< -o $@

$(OUT)/qjs_dtoa.obj: $(QJS)/dtoa.c $(QJS_HEADERS) | $(OUT)
	$(CLANG) $(QJS_FLAGS) -c $< -o $@

$(OUT)/qjs_regexp.obj: $(QJS)/libregexp.c $(QJS_HEADERS) | $(OUT)
	$(CLANG) $(QJS_FLAGS) -c $< -o $@

$(OUT)/qjs_unicode.obj: $(QJS)/libunicode.c $(QJS_HEADERS) | $(OUT)
	$(CLANG) $(QJS_FLAGS) -c $< -o $@

$(OUT)/js_support.obj: $(JS)/support.c $(JS_HEADERS) | $(OUT)
	$(CLANG) $(CFLAGS) -I$(JS)/compat -c $< -o $@

$(OUT)/BOOTAA64.EFI: $(OBJECTS)
	$(LLD_LINK) /machine:arm64 /subsystem:efi_application /entry:efi_main /nodefaultlib /opt:ref /opt:icf /out:$@ $(OBJECTS)

$(OUT)/esp.img: $(OUT)/BOOTAA64.EFI Makefile
	rm -f $@
	dd if=/dev/zero of=$@ bs=1M count=48 status=none
	mformat -i $@ -c 2 -v ENVYARM64 ::
	mmd -i $@ ::/EFI
	mmd -i $@ ::/EFI/BOOT
	mcopy -i $@ $(OUT)/BOOTAA64.EFI ::/EFI/BOOT/BOOTAA64.EFI

$(OUT)/vars.fd: $(AAVMF_VARS) | $(OUT)
	cp $(AAVMF_VARS) $@

.PHONY: FORCE
FORCE:
