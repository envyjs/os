ifeq ($(OS),Windows_NT)
SHELL := cmd.exe
.SHELLFLAGS := /c
endif
.DEFAULT_GOAL := all

.PHONY: all boot
all: boot

boot:
	$(MAKE) -C Boot/x86 all
