#include <stdint.h>

#include "bsp/board_api.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "device_freepoet.h"

extern "C" {
#include "device.h"
#include "flash.h"
#include "iii.h"
}

uint8_t mode = 0;
uint8_t g_usb_mode = 0;

extern "C" void device_monome_loop();

static void core1_entry() {
    multicore_lockout_victim_init();
    multicore_fifo_push_blocking(1);
    while (true) {
        tight_loop_contents();
    }
}

int main() {
    flash_init();
    board_init();
    device_init();

    g_usb_mode = mode;
    tud_init(BOARD_TUD_RHPORT);

    for (uint16_t i = 0; i < 500; i++) {
        tud_task();
        sleep_ms(1);
    }

    multicore_launch_core1(core1_entry);
    multicore_fifo_pop_blocking();

    if (mode == 0) {
        iii_loop(device_run_script_enabled());
    } else {
        device_monome_loop();
    }

    return 0;
}
