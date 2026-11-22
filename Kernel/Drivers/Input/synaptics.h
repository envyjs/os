#ifndef ENVY_SYNAPTICS_H
#define ENVY_SYNAPTICS_H
#include <stdint.h>

typedef int (*synaptics_command_fn)(uint8_t command);
typedef int (*synaptics_read_fn)(uint8_t *value);
typedef void (*synaptics_pointer_fn)(int32_t dx, int32_t dy, uint8_t buttons, int32_t wheel);

void synaptics_reset(void);
int synaptics_init(synaptics_command_fn command, synaptics_read_fn read_response);
int synaptics_active(void);
int synaptics_feed(uint8_t byte, int32_t max_x, int32_t max_y, synaptics_pointer_fn report);

#endif
