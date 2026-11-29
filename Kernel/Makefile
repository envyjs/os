ifeq ($(OS),Windows_NT)
SHELL := cmd.exe
.SHELLFLAGS := /c
endif
.DEFAULT_GOAL := all

.PHONY: all boot arm64
all: boot

boot:
	$(MAKE) -C Boot/x86 all

arm64:
	$(MAKE) -C Boot/arm64 all
