# FREEPOET GRID

Firmware for a monome-compatible 16 x 8 RGB grid controller built on the Raspberry Pi Pico (RP2040). It speaks the monome serial protocol, so it works with Max/MSP, SuperCollider, norns and other monome-compatible software.

The firmware lives in `firmware/freepoet_iii/`. It is built with the Pico SDK and CMake and derives from monome's `iii-grid-one`. The earlier Arduino/PlatformIO implementation (`src/` and the root `platformio.ini`) has been removed; it remains available in the Git history.

## Where to buy

Available from the FREEPOET store:

- [Grid](https://freepoet.co.uk/products/grid-monome-clone)

## Operating modes

Hold the top-left key while powering up to switch between two modes. The selected mode is stored and persists across power cycles.

- **Mode 0**: iii Lua scripting over USB CDC, plus USB MIDI.
- **Mode 1**: monome serial grid, the default after a fresh flash. The device enumerates as `2E8A:000A` with the device id `FP-Grid`, matching earlier firmware, so existing serialosc setups keep working.

When switching from monome mode back to iii mode, keep holding the key while the status light ramps to skip `init.lua` once. Use this to recover from a broken script.

Hold the two right-hand corner keys at power-up to enter LED colour calibration. Changes are saved about half a second after the last adjustment; power-cycle the grid to leave this mode.

## Building

### Requirements

| Requirement | Notes |
|---|---|
| CMake + Ninja | e.g. `brew install cmake ninja` |
| ARM cross-compiler | `toolchain-rp2040-earlephilhower` (GCC 14.3.0) as shipped with PlatformIO |
| Pico SDK | `framework-arduinopico/pico-sdk` as shipped with PlatformIO |
| elf2uf2 | `tool-rp2040tools/elf2uf2` as shipped with PlatformIO |

> **The cross-compiler must be the earlephilhower build; the upstream Arm GNU Toolchain does not work.**
> `src/newlib_locks.c` needs `struct __lock` to be a complete type. The earlephilhower
> `sys/lock.h` defines it as `struct __lock { long long x; }`; the Arm release leaves it incomplete,
> and the build fails with `storage size of '__lock___arc4random_mutex' isn't known`.
>
> The last three requirements come from PlatformIO. This repository no longer contains a
> `platformio.ini`, so if these packages are not under `~/.platformio/packages/`, install
> PlatformIO's RP2040 platform separately to get them.

### Commands

```bash
cd firmware/freepoet_iii

TOOLCHAIN="$HOME/.platformio/packages/toolchain-rp2040-earlephilhower"
PICO_SDK_PATH="$HOME/.platformio/packages/framework-arduinopico/pico-sdk"
ELF2UF2="$HOME/.platformio/packages/tool-rp2040tools/elf2uf2"

rm -rf build

PICO_SDK_PATH="$PICO_SDK_PATH" cmake -S . -B build -G Ninja \
  -DPICO_BOARD=pico \
  -DPICO_TOOLCHAIN_PATH="$TOOLCHAIN" \
  -DPICO_NO_PICOTOOL=1 \
  -DFREEPOET_ELF2UF2="$ELF2UF2" \
  -DCMAKE_C_COMPILER="$TOOLCHAIN/bin/arm-none-eabi-gcc" \
  -DCMAKE_CXX_COMPILER="$TOOLCHAIN/bin/arm-none-eabi-g++" \
  -DCMAKE_ASM_COMPILER="$TOOLCHAIN/bin/arm-none-eabi-gcc"

cmake --build build
```

The output is `firmware/freepoet_iii/build/freepoet-iii.uf2`.

`-DPICO_NO_PICOTOOL=1` and `-DFREEPOET_ELF2UF2=...` allow an offline build by stopping the Pico SDK from downloading picotool. If a working picotool is installed and you are online, both can be omitted.

## Flashing

Hold the Pico's `BOOTSEL` button while connecting USB. When the `RPI-RP2` drive appears, copy `freepoet-iii.uf2` onto it. The board restarts and runs the new firmware.

### Before upgrading

The mode, LED calibration and Lua scripts are stored in flash directly after the firmware, at the next 64 KB boundary. If a new build crosses that boundary the storage area moves, and saved scripts and calibration are no longer found. Copy your scripts off the grid before flashing a new version.

## Hardware

- Grid: 16 columns x 8 rows, 128 keys and 128 LEDs.
- LEDs: GPIO 12, SK6812 (NeoPixel), GRB order, driven by PIO.
- Key scan: SPI0 at 8 MHz, GPIO 17 as latch/chip select, Pico default SPI pins GPIO 16/18/19. Keys are scanned every 1 ms and debounced over 5 scans.
- LED indexing follows the earlier firmware: `physical_index = x * 8 + y`. The Lua grid API uses 1-based iii coordinates.
- LED calibration data is stored in a reserved flash area, separate from the iii LittleFS script filesystem.

PCB production files (schematic, Gerbers, BOM, pick-and-place) are in `hardware/pcb/`; the enclosure 3D models and drawing are in `hardware/enclosure/`.

## Repository layout

| Path | Contents |
|---|---|
| `firmware/freepoet_iii/src/` | Device logic: `device_freepoet.cpp`, `freepoet_trellis.*`, USB descriptors, newlib lock stubs |
| `firmware/freepoet_iii/iii/` | iii runtime: Lua REPL, flash storage, MIDI, metro, serial |
| `firmware/freepoet_iii/lua/` | Vendored Lua interpreter |
| `firmware/freepoet_iii/littlefs/` | Vendored LittleFS, backing the Lua script filesystem |
| `hardware/` | PCB production files, enclosure and earlier design files |
| `docs/` | Notes, including the Windows/serialosc fix |
| `references/` | Third-party reference material (monome ansible, serialosc protocol notes), not part of the product code; see [`references/README.md`](references/README.md) |

See `firmware/freepoet_iii/README.md` for firmware details and `docs/WINDOWS_SERIALOSC_FIX.md` for serialosc detection on Windows.

## License

- Firmware and software (`firmware/`, `docs/`): GPL-3.0, see [`LICENSE`](LICENSE). The iii runtime in `firmware/freepoet_iii/iii/` comes from monome's iii firmware and keeps its GPL-3.0 licence.
- Hardware design files (`hardware/`): CERN-OHL-S v2, see [`hardware/LICENSE`](hardware/LICENSE).
- Third-party code and models keep their own licences: the vendored Lua interpreter and LittleFS in `firmware/freepoet_iii/`, everything under `references/`, and the Adafruit Trellis 3D model in `hardware/`.

Copyright © 2026 FREEPOET.
