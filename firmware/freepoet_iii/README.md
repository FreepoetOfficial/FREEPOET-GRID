# FreePoet iii firmware

This is a Pico SDK firmware for FreePoet Grid based on monome `iii-grid-one`.
The earlier PlatformIO/Arduino firmware has been removed from the repository;
this is now the only firmware here. It supports two persistent modes:

- Mode 0: iii Lua scripting over USB CDC, plus USB MIDI.
- Mode 1: monome serial grid over a single-interface CDC descriptor. This is
  the default mode on a freshly flashed device. It enumerates as
  `2E8A:000A` (the same USB identity as the pre-iii PlatformIO firmware, so
  existing serialosc setups keep working; see `docs/WINDOWS_SERIALOSC_FIX.md`
  for the Windows specifics) and reports device id `FP-Grid`.

Hold the top-left key while powering the device to toggle modes. When switching
from monome mode back to iii mode, keep holding the key during the status ramp to
skip `init.lua` once, which is useful for recovering from a broken script.

Hold the two right-side corner keys while powering the device to enter LED Value
RGB calibration mode. Row 0 previews the 16 brightness levels, rows 1-6 adjust
R/G/B up and down for the selected level in each column, and row 7 selects one
of the 16 built-in color presets. Calibration data is stored in the reserved
flash status area, separate from the iii LittleFS script filesystem.

## Build

```bash
TOOLCHAIN="$HOME/.platformio/packages/toolchain-rp2040-earlephilhower"
PICO_SDK_LOCAL="$HOME/.platformio/packages/framework-arduinopico/pico-sdk"
ELF2UF2="$HOME/.platformio/packages/tool-rp2040tools/elf2uf2"

rm -rf build

PICO_SDK_PATH="$PICO_SDK_LOCAL" cmake -S . -B build -G Ninja \
  -DPICO_BOARD=pico \
  -DPICO_TOOLCHAIN_PATH="$TOOLCHAIN" \
  -DPICO_NO_PICOTOOL=1 \
  -DFREEPOET_ELF2UF2="$ELF2UF2" \
  -DCMAKE_C_COMPILER="$TOOLCHAIN/bin/arm-none-eabi-gcc" \
  -DCMAKE_CXX_COMPILER="$TOOLCHAIN/bin/arm-none-eabi-g++" \
  -DCMAKE_ASM_COMPILER="$TOOLCHAIN/bin/arm-none-eabi-gcc"

cmake --build build
```

The toolchain must be the earlephilhower build shipped with PlatformIO, not the
upstream Arm GNU Toolchain: `src/newlib_locks.c` defines the newlib lock objects
and so needs `struct __lock` to be a complete type, which only the earlephilhower
`sys/lock.h` provides. Building with the Arm release fails at
`storage size of '__lock___arc4random_mutex' isn't known`.

This offline build path uses the Pico SDK and `elf2uf2` installed by
PlatformIO/Arduino-Pico, and disables Pico SDK's automatic `picotool` download.
If you have an installed `picotool` and working GitHub access, you can omit
`-DPICO_NO_PICOTOOL=1` and `-DFREEPOET_ELF2UF2=...`.

## Hardware mapping

- Grid: 16 columns x 8 rows.
- LED data: GPIO 12, SK6812/NeoPixel GRB order via PIO.
- Key scan: SPI0 at 8 MHz, GPIO 17 as latch/select, default Pico SPI pins
  GPIO 16/18/19.

The Lua grid API uses 1-based iii coordinates. Internally FreePoet keeps the
physical LED order from the existing firmware: `physical_index = x * 8 + y`.
