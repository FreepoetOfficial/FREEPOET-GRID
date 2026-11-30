#pragma once

#include <stdint.h>

void device_led_set(int x, int y, int z, int rel);
int device_led_get(int x, int y);
void device_led_all(int z, int rel);
void device_intensity(int z);
void device_mark_dirty(void);
int device_cols(void);
int device_rows(void);
void device_color_set(int r, int g, int b);
void vm_handle_grid_key(uint8_t x, uint8_t y, uint8_t z);
