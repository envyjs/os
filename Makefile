ifeq ($(OS),Windows_NT)
SHELL := cmd.exe
.SHELLFLAGS := /c
else
SHELL := /bin/sh
.SHELLFLAGS := -c
endif
.DEFAULT_GOAL := all

NASM ?= nasm
# Support NASM's standard Windows installer location without a PATH edit.
ifeq ($(NASM),nasm)
ifneq ($(wildcard C:/Program\ Files/NASM/nasm.exe),)
NASM := "C:/Program Files/NASM/nasm.exe"
endif
endif
CLANG ?= clang
ifeq ($(OS),Windows_NT)
LLD ?= ld.lld
else
LLD ?= ld
endif
QEMU ?= qemu-system-i386
QEMU_ARM64 ?= qemu-system-aarch64
AAVMF_CODE ?= /usr/share/AAVMF/AAVMF_CODE.fd
QEMU_DISPLAY ?= sdl
QEMU_FLAGS ?=
export NASM CLANG LLD
ifeq ($(OS),Windows_NT)
TEST_CDFS = cmd.exe /c Tools\test-cdfs.bat
POWERSHELL ?= powershell.exe
else
TEST_CDFS = sh Tools/test-cdfs.sh
POWERSHELL ?= pwsh
endif

.PHONY: all kernel run run-arm64 arm64 test font-test image-test storage-test
all: kernel

kernel:
	$(MAKE) -C Kernel all

run: all
	"$(QEMU)" -name "Envy NuKernel x86-32" -m 256 -display $(QEMU_DISPLAY) -drive file=Build/Boot/x86/boot.iso,format=raw,media=cdrom,readonly=on -boot d $(QEMU_FLAGS)

arm64:
	$(MAKE) -C Kernel arm64

run-arm64: arm64
	"$(QEMU_ARM64)" -machine virt -cpu cortex-a57 -m 512M -device ramfb -device qemu-xhci -device usb-kbd -device usb-tablet -display $(QEMU_DISPLAY) -serial stdio -monitor none -drive if=pflash,format=raw,unit=0,readonly=on,file="$(AAVMF_CODE)" -drive if=pflash,format=raw,unit=1,file=Build/Boot/arm64/vars.fd -drive if=none,id=arm64esp,format=raw,file=Build/Boot/arm64/esp.img -device virtio-blk-device,drive=arm64esp,bootindex=0 $(QEMU_FLAGS)

test:
	$(MAKE) -C Kernel/Boot/x86 OUT=../../../Build/Tests/CDFS TESTS=1 all
	$(TEST_CDFS) "$(QEMU)" "Build/Tests/CDFS/boot.iso"

font-test:
	$(MAKE) -C Kernel/Boot/x86 OUT=../../../Build/Tests/Font FONT_TESTS=1 all
	$(TEST_CDFS) "$(QEMU)" "Build/Tests/Font/boot.iso"

image-test:
	$(MAKE) -C Kernel/Boot/x86 OUT=../../../Build/Tests/Image IMAGE_TESTS=1 all
	$(TEST_CDFS) "$(QEMU)" "Build/Tests/Image/boot.iso"

storage-test:
	$(MAKE) -C Kernel/Boot/x86 OUT=../../../Build/Tests/Storage STORAGE_TESTS=1 all
	$(POWERSHELL) -NoProfile -ExecutionPolicy Bypass -File Tools/test-storage.ps1 -Qemu "$(QEMU)"
