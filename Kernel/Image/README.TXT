Welcome to the from-scratch kernel bootloader.
This text was read from /DOCS/README.TXT on the CDFS boot image.

The x86 boot image supports El Torito optical boot and legacy BIOS USB-HDD
boot. The kernel can read its ISO 9660 filesystem from USB mass-storage devices
through UHCI/OHCI/EHCI or xHCI (USB 3.x). To boot from a USB drive, raw-write
Build/Boot/x86/boot.iso to the drive; copying the ISO file onto a formatted
drive does not install its boot sector. The destination drive is overwritten.
The machine must support legacy BIOS/CSM USB boot; UEFI-only systems are not
supported. Ventoy Legacy BIOS boot is supported through its OS handoff and ISO
extent map. UEFI boot, USB hubs and UASP-only devices are not supported yet.
The boot display selects the highest direct-color VBE mode that fits the
kernel's framebuffer limits, then keeps that resolution for the splash and UI.
