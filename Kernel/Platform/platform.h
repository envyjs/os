#ifndef ENVY_PLATFORM_H
#define ENVY_PLATFORM_H
#include <stdint.h>

typedef struct {
    uint16_t year;
    uint8_t month,day,weekday,hour,minute,second;
} platform_datetime;

/* Small services consumed by architecture-neutral kernel components. */
void platform_debug_write(const char *text);
uint64_t platform_uptime_ms(void);
int64_t platform_epoch_ms(void);
int platform_get_datetime(platform_datetime *datetime);

#endif
