#ifndef LIGHTING_H
#define LIGHTING_H

#include <stdint.h>

void lighting_init(void);
void lighting_set_pixel_rgb(int idx, uint8_t r, uint8_t g, uint8_t b);
void lighting_set_all_rgb(uint8_t r, uint8_t g, uint8_t b);

#endif // LIGHTING_H
