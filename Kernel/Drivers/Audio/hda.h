#ifndef ENVY_HDA_H
#define ENVY_HDA_H
#include <stdint.h>

enum { HDA_STATUS_NOT_FOUND, HDA_STATUS_BAD_BAR, HDA_STATUS_MMIO_INVALID,
       HDA_STATUS_RESET_FAILED, HDA_STATUS_READY };

/* Initialize the PCI HD Audio controller and query directly attached codecs. */
int hda_init(void);
uint16_t hda_codec_mask(void);
uint32_t hda_codec_id(uint8_t address);
uint32_t hda_probe_status(void);

#endif
