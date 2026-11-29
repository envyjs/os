#ifndef ENVY_PLATFORM_SECTIONS_H
#define ENVY_PLATFORM_SECTIONS_H
#if defined(ENVY_NOINIT_SECTION)
#define ENVY_NOINIT __attribute__((section(".bss.noinit")))
#else
#define ENVY_NOINIT
#endif
#endif
