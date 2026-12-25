#ifndef PNGENC_PORT_H
#define PNGENC_PORT_H

#include "pngenc.h"
#include <stdint.h>

uint32_t pngenc_port_crc32_update(uint32_t crc, const void *data, size_t len);

#endif
