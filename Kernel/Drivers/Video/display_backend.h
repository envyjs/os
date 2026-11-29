#ifndef ENVY_DISPLAY_BACKEND_H
#define ENVY_DISPLAY_BACKEND_H
#include "framebuffer.h"
int display_backend_init(framebuffer *screen);
uint32_t display_backend_resolution_count(void);
int display_backend_resolution_get(uint32_t index,uint32_t *width,uint32_t *height);
int display_backend_set_resolution(framebuffer *screen,uint32_t width,uint32_t height);
uint32_t display_backend_brightness(void);
int display_backend_set_brightness(uint32_t percent);
int display_backend_hardware_brightness_available(void);
#endif
