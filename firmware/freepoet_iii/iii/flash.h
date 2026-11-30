#pragma once

#include <stdbool.h>
#include <stdint.h>

extern void flash_init();

extern void flash_write_mode(uint8_t m);
extern uint8_t flash_read_mode();

extern bool flash_read_calibration(uint8_t *data, uint32_t size);
extern bool flash_write_calibration(const uint8_t *data, uint32_t size);

extern uint32_t flash_get_status_offset();
extern uint32_t flash_get_calibration_offset();

extern uint32_t flash_get_fs_start();
extern uint32_t flash_get_fs_offset();
extern uint32_t flash_get_fs_num_blocks();
