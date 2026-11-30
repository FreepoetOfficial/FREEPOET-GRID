# Ansible USB Protocol and libavr32 Analysis

## Contents
1. [Overview](#overview)
2. [USB Device Layer Architecture](#usb-device-layer-architecture)
3. [monome Serial Protocol in Detail](#monome-serial-protocol-in-detail)
4. [libavr32 Implementation Details](#libavr32-implementation-details)
5. [neotrellis_monome_rp2040 Modification Guide](#neotrellis_monome_rp2040-modification-guide)

---

## Overview

Ansible is a modular synthesizer module from monome. It supports several kinds of USB devices:
- **Grid**: button matrix controller (64/128/256)
- **Arc**: rotary encoder controller
- **MIDI**: standard MIDI devices
- **USB Disk**: storage devices

This report examines how Ansible talks to external devices over USB, and how to modify the neotrellis_monome_rp2040 code so it is compatible with libavr32.

---

## USB Device Layer Architecture

### 2.1 USB Host Mode

Ansible uses an AVR32 UC3B microcontroller as the USB host. The attached monome device acts as the USB device.

```
┌─────────────────────┐       USB        ┌──────────────────────┐
│    Ansible          │◄───────────────►│   monome Grid/Arc    │
│   (USB Host)        │                  │   (USB Device)       │
│   AVR32 UC3B        │                  │   FTDI/CDC Serial    │
└─────────────────────┘                  └──────────────────────┘
```

### 2.2 Supported USB Device Types

#### FTDI Devices (legacy monome)
- **VID/PID**: FTDI standard (0x0403)
- **Interface**: USB-to-serial bridge chip
- **Used by**: older monome devices (40h, series, mext)
- **Source**: `libavr32/src/usb/ftdi/ftdi.c`

#### CDC Devices (modern monome)
- **Device class**: USB CDC (Communications Device Class)
- **Interface**: virtual serial port
- **Used by**: newer monome devices, DIY devices
- **Source**: `libavr32/src/usb/cdc/cdc.c`

### 2.3 USB Callbacks

```c
// Callback interface defined in usb.h
void usb_mode_change(bool b_host_mode);    // Mode change
void usb_vbus_change(bool b_vbus_present); // VBUS detect
void usb_vbus_error(void);                  // VBUS error
void usb_connection(uhc_device_t *dev, bool b_present); // Connection state
void usb_wakeup(void);                      // Wakeup event
void usb_sof(void);                         // Start of frame
void usb_enum(uhc_device_t *dev, uhc_enum_status_t status); // Enumeration done
```

---

## monome Serial Protocol in Detail

### 3.1 Protocol Versions

libavr32 supports three monome protocols:

| Protocol | Enum value | Era | Devices |
|---------|-------|------|---------|
| 40h | `eProtocol40h` | Pre-2007 | 40h, Arduinome |
| Series | `eProtocolSeries` | 2007-2011 | 64, 128, 256 |
| Mext (Extended) | `eProtocolMext` | 2011+ | All modern devices |

### 3.2 Packet Format

All protocols share the same packet format:

```
First byte: [(section << 4) | command]

section = functional area (system, LED-Grid, Key-Grid, encoder, etc.)
command = specific command
```

### 3.3 System Commands (Section 0x0)

#### Input Commands (Host → Device)

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x00` | 1 | `[0x00]` | Query device info |
| `0x01` | 1 | `[0x01]` | Query device ID |
| `0x02` | 33 | `[0x02, d0..31]` | Write device ID |
| `0x03` | 1 | `[0x03]` | Query grid offset |
| `0x04` | 4 | `[0x04, n, x, y]` | Set grid offset |
| `0x05` | 1 | `[0x05]` | Query grid size |
| `0x06` | 3 | `[0x06, x, y]` | Set grid size |
| `0x0F` | 1 | `[0x0F]` | Query firmware version |

#### Responses (Device → Host)

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x00` | 3 | `[0x00, type, count]` | Device info response |
| `0x01` | 33 | `[0x01, d0..31]` | Device ID response |
| `0x03` | 3 | `[0x03, x, y]` | Grid size response |
| `0x0F` | 9 | `[0x0F, v0..7]` | Firmware version response |

**Device type enum** (`type` field):
```
0 = null
1 = led-grid
2 = key-grid
3 = digital-out
4 = digital-in
5 = encoder
6 = analog-in
7 = analog-out
8 = tilt
9 = led-ring
```

### 3.4 LED-Grid Commands (Section 0x1)

#### Basic LED Control

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x10` | 3 | `[0x10, x, y]` | LED off |
| `0x11` | 3 | `[0x11, x, y]` | LED on |
| `0x12` | 1 | `[0x12]` | All off |
| `0x13` | 1 | `[0x13]` | All on |

#### Map/Frame Control (8x8 blocks)

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x14` | 11 | `[0x14, x, y, d0..7]` | 8x8 binary block (8 bytes = 64 bits) |
| `0x15` | 4 | `[0x15, x, y, d]` | Set row (8 bits) |
| `0x16` | 4 | `[0x16, x, y, d]` | Set column (8 bits) |
| `0x17` | 2 | `[0x17, i]` | Set global intensity |

#### Variable Brightness (Varibright) Control

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x18` | 4 | `[0x18, x, y, i]` | Set single LED level (0-15) |
| `0x19` | 2 | `[0x19, i]` | Set level of all LEDs |
| `0x1A` | 35 | `[0x1A, x, y, d0..31]` | 8x8 varibright block |
| `0x1B` | 11 | `[0x1B, x, y, d0..7]` | Row levels |
| `0x1C` | 11 | `[0x1C, x, y, d0..7]` | Column levels |

**0x1A data format**:
```
d[32] = 4-bit levels for 64 LEDs, 2 LEDs per byte
d[0] high nibble = LED[0] level
d[0] low nibble  = LED[1] level
d[1] high nibble = LED[2] level
...
d[31] low nibble = LED[63] level
```

### 3.5 Key-Grid Commands (Section 0x2)

#### Key Events (Device → Host)

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x20` | 3 | `[0x20, x, y]` | Key released (Key Up) |
| `0x21` | 3 | `[0x21, x, y]` | Key pressed (Key Down) |

### 3.6 Encoder Commands (Section 0x5)

#### Encoder Events (Device → Host)

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x50` | 3 | `[0x50, n, d]` | Encoder turned (d = signed delta) |
| `0x51` | 2 | `[0x51, n]` | Encoder switch released |
| `0x52` | 2 | `[0x52, n]` | Encoder switch pressed |

### 3.7 LED-Ring Commands (Section 0x9)

#### Ring LED Control (Host → Device)

| Command | Bytes | Format | Description |
|-----|------|------|------|
| `0x90` | 4 | `[0x90, n, x, a]` | Set LED x of ring n to level a |
| `0x91` | 3 | `[0x91, n, a]` | Set all LEDs of ring n to level a |
| `0x92` | 34 | `[0x92, n, d0..31]` | Set all 64 LEDs of ring n |
| `0x93` | 5 | `[0x93, n, x1, x2, a]` | Set range x1-x2 of ring n to level a |

---

## libavr32 Implementation Details

### 4.1 Core Module Layout

```
libavr32/src/
├── monome.c/.h      # monome protocol core
├── events.c/.h      # event queue
├── usb/
│   ├── ftdi/        # FTDI driver
│   │   ├── ftdi.c
│   │   └── ftdi.h
│   └── cdc/         # CDC driver
│       ├── cdc.c
│       └── cdc.h
└── usb.c/.h         # USB host callbacks
```

### 4.2 Event System

libavr32 handles USB communication with an event-driven architecture:

```c
// Key event types (events.h)
typedef enum {
    kEventFtdiConnect,       // FTDI device connected
    kEventFtdiDisconnect,    // FTDI device disconnected
    kEventMonomeConnect,     // monome device identified
    kEventMonomeDisconnect,  // monome device disconnected
    kEventMonomeGridKey,     // Grid key event
    kEventMonomeRingEnc,     // Arc encoder event
    kEventSerialConnect,     // CDC device connected
    kEventSerialDisconnect,  // CDC device disconnected
    // ...
} etype;
```

### 4.3 Device Identification Flow

```
USB device plugged in
      │
      ▼
┌─────────────────┐
│ FTDI/CDC connect│ ──────► fires kEventFtdiConnect / kEventSerialConnect
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Read descriptors│ ──────► check_monome_device_desc() / monome_setup_mext()
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Detect protocol │ ──────► 40h / Series / Mext
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Set up func ptrs│ ──────► set_funcs()
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Post connect evt│ ──────► fires kEventMonomeConnect
└─────────────────┘
```

### 4.4 Serial I/O Function Pointers

monome.c uses function pointers to keep serial I/O independent of the transport:

```c
// Generic serial interface
void (*serial_read)(void);                    // Read data
void (*serial_write)(u8*, u32);               // Write data
volatile u8 (*tx_busy)(void);                 // TX busy flag
volatile u8 (*rx_busy)(void);                 // RX busy flag
volatile u8 (*rx_bytes)(void);                // RX byte count
u8* (*rx_buf)(void);                          // RX buffer
u8 (*serial_connected)(void);                 // Connection state

// FTDI implementation
serial_read = &ftdi_read;
serial_write = &ftdi_write;
// ...

// CDC implementation
serial_read = &cdc_read;
serial_write = &cdc_write;
// ...
```

### 4.5 Protocol Handlers

```c
// Protocol-specific function pointers
read_serial_t monome_read_serial;     // Parse received data
set_intense_t monome_set_intense;     // Set intensity
grid_map_t monome_grid_map;           // Send grid LED data
ring_map_t monome_ring_map;           // Send ring LED data
refresh_t monome_refresh;             // Refresh display

// Example: Mext protocol implementation
static void grid_map_mext(u8 x, u8 y, const u8* data) {
    txBuf[0] = 0x1A;  // varibright map command
    txBuf[1] = x;
    txBuf[2] = y;
    
    // Pack 4-bit levels of 64 LEDs into 32 bytes
    for(i = 0; i < 8; i++) {
        for(j = 0; j < 4; j++) {
            *ptx = (*data) << 4;
            data++;
            *ptx |= *data;
            data++;
            ptx++;
        }
        data += 8; // skip to next row
    }
    serial_write(txBuf, 35);
}
```

### 4.6 LED Buffer Management

```c
// Global LED buffer
#define MONOME_MAX_LED_BYTES 256
u8 defaultLedBuffer[MONOME_MAX_LED_BYTES];
u8 *monomeLedBuffer = defaultLedBuffer;

// Buffer layout (16x16 grid)
// index = x | (y << 4)
// i.e. index = x + y * 16

// Dirty flags (per quadrant)
u8 monomeFrameDirty = 0;
// bit 0: quadrant 0 (0,0)-(7,7)
// bit 1: quadrant 1 (8,0)-(15,7)
// bit 2: quadrant 2 (0,8)-(7,15)
// bit 3: quadrant 3 (8,8)-(15,15)
```

---

## neotrellis_monome_rp2040 Modification Guide

### 5.1 Current Implementation

neotrellis_monome_rp2040 already implements the device side of the mext protocol. The main differences:

| Aspect | libavr32 (Host) | neotrellis_monome_rp2040 (Device) |
|-----|-----------------|-----------------------------------|
| Role | USB host | USB device (CDC) |
| Protocol | Multiple protocols | mext only |
| Interface | Function pointer abstraction | Arduino Serial directly |
| Events | Event queue | Simple callbacks |

### 5.2 Compatibility Changes

#### 5.2.1 System Query Response (0x00)

**Current implementation**:
```cpp
case 0x00:
    Serial.write((uint8_t)0x00);
    Serial.write((uint8_t)0x01);     // led-grid
    Serial.write((uint8_t)numQuads);
    Serial.write((uint8_t)0x00);
    Serial.write((uint8_t)0x02);     // key-grid
    Serial.write((uint8_t)numQuads);
    break;
```

**Recommendation**: the response format is correct, but make sure `numQuads` is computed correctly:
```cpp
uint8_t numQuads = (columns / 8) * (rows / 8);  // 8x8 = 1, 16x8 = 2, 16x16 = 4
```

#### 5.2.2 Size Query Response (0x05)

**Current implementation is correct**:
```cpp
case 0x05:
    Serial.write((uint8_t)0x03);  // SIZE response
    Serial.write((uint8_t)gridX); // columns
    Serial.write((uint8_t)gridY); // rows
    break;
```

**Note**: libavr32's `monome_setup_mext()` expects the response as `[0x03, cols, rows]`.

#### 5.2.3 Sending Key Events (0x20/0x21)

**Current implementation**:
```cpp
void MonomeEventQueue::sendGridKey(uint8_t x, uint8_t y, uint8_t pressed) {
    uint8_t buf[2];
    if (pressed == 1) {
        buf[0] = 0x21;  // Key Down
    } else {
        buf[0] = 0x20;  // Key Up
    }
    Serial.write((uint8_t)buf[0]);
    Serial.write((uint8_t)x);
    Serial.write((uint8_t)y);
}
```

**Compared with libavr32** (`read_serial_mext`):
```c
case 0x20:
    monome_grid_key_write_event(*prx, *(prx+1), 0);  // key up
    break;
case 0x21:
    monome_grid_key_write_event(*prx, *(prx+1), 1);  // key down
    break;
```

**Conclusion**: the format is compatible; no change needed.

#### 5.2.4 Receiving LED Levels (0x1A)

**Current implementation has a problem**:
```cpp
case 0x1A:
    // ... currently parses 4-bit levels
    if ( ((intensity >> 4) & 0x0F) > variMonoThresh) {
        setGridLed(readX + x, readY + y, (intensity >> 4) & 0x0F);
    }
```

**Problem**: libavr32 sends a 35-byte packet `[0x1A, x, y, d0..31]`, not 67 bytes.

**libavr32 send format** (`grid_map_mext`):
```c
txBuf[0] = 0x1A;
txBuf[1] = x;
txBuf[2] = y;
// 32 bytes = 64 LEDs × 4 bits / 8
```

**Recommended change**:
```cpp
case 0x1A:
    readX = Serial.read() & 0xF8;
    readY = Serial.read() & 0xF8;
    
    for (uint8_t row = 0; row < 8; row++) {
        for (uint8_t col = 0; col < 8; col += 2) {
            uint8_t packed = Serial.read();
            uint8_t level0 = (packed >> 4) & 0x0F;
            uint8_t level1 = packed & 0x0F;
            setGridLed(readX + col, readY + row, level0);
            setGridLed(readX + col + 1, readY + row, level1);
        }
    }
    break;
```

#### 5.2.5 Arc Encoder Events (0x50)

**Current implementation**:
```cpp
void MonomeEventQueue::sendArcDelta(uint8_t index, int8_t delta) {
    Serial.write((uint8_t)0x50);
    Serial.write((uint8_t)index);
    Serial.write((int8_t)delta);
}
```

**Format expected by libavr32**:
```c
case 0x50:
    monome_ring_enc_write_event(*prx, *(prx+1));
    // prx[0] = n (encoder number), prx[1] = d (signed delta)
    break;
```

**Conclusion**: the format is compatible.

### 5.3 Adding a libavr32 Compatibility Layer

For neotrellis_monome_rp2040 to be recognized as a device by a libavr32 host, add the following:

#### 5.3.1 Device ID Response

```cpp
// Device ID constant
const char DEVICE_ID[] = "m128-000";  // emulate a 128 device

case 0x01:
    Serial.write((uint8_t)0x01);
    for (int i = 0; i < 32; i++) {
        if (i < strlen(DEVICE_ID)) {
            Serial.write(DEVICE_ID[i]);
        } else {
            Serial.write((uint8_t)0x00);
        }
    }
    break;
```

#### 5.3.2 Firmware Version Response

```cpp
case 0x0F:
    Serial.write((uint8_t)0x0F);
    Serial.write("NEOTRLS");  // 8 characters
    Serial.write((uint8_t)0x00);
    break;
```

### 5.4 USB Descriptor Configuration

For FTDI-mode compatibility, set the following in the USB descriptors:

```cpp
// platformio.ini (RP2040)
build_flags = 
    -DUSB_MANUFACTURER="monome"
    -DUSB_PRODUCT="monome"
    -DUSB_SERIAL="m128-001"
```

Or in code:
```cpp
// For Adafruit TinyUSB
Adafruit_USBD_CDC USBSerial;
// Set manufacturer, product name and serial number
```

### 5.5 Full Protocol Compatibility Checklist

| Command | Direction | neotrellis support | libavr32 compatible | Notes |
|-----|------|----------------|---------------|------|
| 0x00 | In | ✅ | ✅ | System query |
| 0x01 | In | ✅ | ✅ | ID query |
| 0x02 | In | ✅ | ✅ | ID write |
| 0x03 | In | ✅ | ✅ | Offset query |
| 0x05 | In | ✅ | ✅ | Size query |
| 0x10-0x13 | In | ✅ | ✅ | Basic LED |
| 0x14 | In | ✅ | ✅ | 8x8 Map |
| 0x15-0x16 | In | ✅ | ✅ | Row/column |
| 0x17 | In | ✅ | ⚠️ | Intensity logic needs verification |
| 0x18-0x19 | In | ✅ | ✅ | Single LED/all levels |
| 0x1A | In | ✅ | ⚠️ | See recommended change above |
| 0x1B-0x1C | In | ✅ | ⚠️ | Row/column level parsing |
| 0x20-0x21 | Out | ✅ | ✅ | Key events |
| 0x50-0x52 | Out | ✅ | ✅ | Encoder events |
| 0x90-0x93 | In | ✅ | ✅ | Arc LED |

---

## Appendix

### A. Event Data Format

```c
// Grid key event data (32 bits)
// data[0] = x
// data[1] = y
// data[2] = val (0=up, 1=down)

// Connect event data (32 bits)
// data[0] = device type (eMonomeDevice)
// data[1] = cols/width
// data[2] = rows/height
```

### B. Key Data Structures

```c
// Device descriptor
typedef struct e_monomeDesc {
    eMonomeProtocol protocol;  // protocol type
    eMonomeDevice device;      // device type
    u8 cols;                   // number of columns
    u8 rows;                   // number of rows
    u8 encs;                   // number of encoders
    u8 tilt;                   // tilt supported
    u8 vari;                   // varibright supported
} monomeDesc;
```

### C. Reference File Paths

```
libavr32/src/monome.c      - protocol core implementation
libavr32/src/monome.h      - protocol definitions
libavr32/src/events.h      - event type definitions
libavr32/src/usb/ftdi/*    - FTDI driver
libavr32/src/usb/cdc/*     - CDC driver
references/SerialOSC/SerialProtocol.txt - official protocol documentation
```

### D. USB Class Details (from source)

- FTDI: the first 2 bytes of each RX packet are status bytes (FTDI_STATUS_BYTES=2); payload starts at the 3rd byte. RX buffer is 64 bytes.
- CDC: RX buffer is 64 bytes; monome_read_serial is called to parse once a packet has been received.
- MIDI: a USB MIDI Event Packet is 4 bytes; RX is parsed in 4-byte units (rxBytes >> 2).
- HID: a dirty bitmap records which bytes changed within a frame, for the upper layer to poll.
- MSC: USB drives are mounted via UHI_MSC with FAT filesystem read/write; the default block buffer is 1024 bytes.

### E. CDC Compatibility Notes for neotrellis_monome_rp2040 and libavr32

- On the CDC path, libavr32 requests the size with 0x05 and expects a 0x03 x y response; no extra bytes may be inserted.
- Any Serial debug output corrupts the protocol stream and must be removed or moved to another channel.
- Key events must stay 0x20/0x21 (mext); do not change them to 0x00/0x01.

---

## F. FREEPOET-GRID and Ansible Communication Issue

### F.1 Problem Description

**Symptoms**:
- ✅ FREEPOET-GRID (RP2040) correctly receives and displays LED data from Ansible
- ❌ Ansible does not receive/parse key data sent by FREEPOET-GRID

### F.2 Hardware Compatibility

**USB communication between the RP2040 and libavr32/Ansible is feasible**:
- The RP2040 implements the USB CDC device class via TinyUSB
- Ansible (AVR32 UC3B) supports CDC devices as a USB host
- libavr32's `uhi_cdc.c` already implements CDC class enumeration and bulk endpoint allocation

### F.3 Root Cause Analysis

Reviewing the source turned up the following **potential issues**:

#### Issue 1: CDC Polling Mechanism - Primary Cause ⚠️

**libavr32 CDC read path**:
```c
// cdc.c
void cdc_read(void) {
  if (rxBusy == false) {
    rxBytes = 0;
    rxBusy = true;
    if (!uhi_cdc_in_run((uint8_t*)rxBuf, CDC_RX_BUF_SIZE, &cdc_rx_done)) {
      rxBusy = false;
    }
  }
}

// Data is parsed in the callback
static void cdc_rx_done(...) {
  rxBytes = nb;
  if (rxBytes != CDC_RX_BUF_SIZE) {  // ⚠️ Key point: only parsed when the buffer is not full
    if(monome_read_serial != NULL) {
      (*monome_read_serial)();
    }
  }
  rxBusy = false;
}
```

**Poll timer**:
```c
// main.c
static void monome_poll_timer_callback(void* obj) {
    serial_read();  // calls cdc_read() every 20ms
}

void timers_set_monome(void) {
    timer_add(&monomePollTimer, 20, &monome_poll_timer_callback, NULL);
}
```

**Problem**: `cdc_read()` uses an asynchronous bulk IN transfer with a 20ms timeout (`UHI_MCDC_TIMEOUT = 20`). If the RP2040 sends data out of step with the host's poll cycle, the data may be dropped or the transfer may time out.

#### Issue 2: USB Bulk Transfer Behavior

CDC bulk endpoint transfers have these properties:
- The host must **initiate an IN request** to receive data
- On the device side, `Serial.write()` only places data in the TX buffer
- Data is only pulled when the host issues an IN request

**Timing problem**:
```
FREEPOET-GRID (Device)          Ansible (Host)
       │                              │
       │ Key pressed                  │
       ├─── Serial.write([0x21,x,y]) ─┤ Data sits in device TX buffer
       │                              │
       │                              │ ← 20ms poll interval →
       │                              │
       │                              ├─── cdc_read() issues IN request
       │                              │
       │ If TinyUSB buffer is drained │
       └──────────────────────────────┘ → data may be lost!
```

#### Issue 3: FREEPOET-GRID Send Logic ⚠️

**Current implementation** (`MonomeSerialDevice.cpp`):
```cpp
void MonomeEventQueue::sendGridKey(uint8_t x, uint8_t y, uint8_t pressed) {    
    uint8_t buf[3];
    if (pressed == 1){
      buf[0] = 0x21;
    }else{
      buf[0] = 0x20;
    }
    buf[1] = x;
    buf[2] = y;
    Serial.write(buf, 3);  // ⚠️ only writes to the buffer, no guarantee of immediate transmission
}
```

**Analysis**:
1. `Serial.write()` is non-blocking; data goes into the USB TX FIFO
2. TinyUSB may not send the data until the next USB frame (1ms) or later
3. If the host's IN request does not line up with the send, the data can get stuck

#### Issue 4: TinyUSB CDC Buffer Flushing

The RP2040 uses TinyUSB. Default CDC behavior:
- The TX buffer may not be flushed immediately
- It requires an explicit `Serial.flush()` call or a full buffer

### F.4 Solutions

#### Option 1: Force a USB Buffer Flush (recommended)

Modify `sendGridKey()`:
```cpp
void MonomeEventQueue::sendGridKey(uint8_t x, uint8_t y, uint8_t pressed) {    
    uint8_t buf[3];
    if (pressed == 1){
      buf[0] = 0x21;
    }else{
      buf[0] = 0x20;
    }
    buf[1] = x;
    buf[2] = y;
    Serial.write(buf, 3);
    Serial.flush();  // ⬅️ force a USB buffer flush
}
```

Or use the TinyUSB API directly:
```cpp
#include <Adafruit_TinyUSB.h>

void MonomeEventQueue::sendGridKey(uint8_t x, uint8_t y, uint8_t pressed) {    
    uint8_t buf[3];
    buf[0] = (pressed == 1) ? 0x21 : 0x20;
    buf[1] = x;
    buf[2] = y;
    Serial.write(buf, 3);
    tud_cdc_write_flush();  // ⬅️ flush directly via TinyUSB
}
```

#### Option 2: Check USB Connection State

Confirm USB is connected before sending:
```cpp
void MonomeEventQueue::sendGridKey(uint8_t x, uint8_t y, uint8_t pressed) {
    if (!Serial || !Serial.availableForWrite()) {
        return;  // USB not ready; drop or defer
    }
    
    uint8_t buf[3];
    buf[0] = (pressed == 1) ? 0x21 : 0x20;
    buf[1] = x;
    buf[2] = y;
    Serial.write(buf, 3);
    Serial.flush();
}
```

#### Option 3: Adjust USB Descriptor Settings

Make sure the RP2040 enumerates correctly as a CDC device:
```cpp
// main.cpp setup()
TinyUSBDevice.setManufacturerDescriptor("monome");
TinyUSBDevice.setProductDescriptor("monome");  // ⚠️ some hosts may rely on this string
TinyUSBDevice.setSerialDescriptor("m4008208");

// Make sure CDC is initialized correctly
Serial.begin(115200);
while (!TinyUSBDevice.mounted()) {
    delay(1);  // wait for USB enumeration to finish
}
```

#### Option 4: Shorten the Interval Between Key Scan and Send

In `loop()` in `main.cpp`, make sure keys are scanned often enough:
```cpp
void loop() {
    // Make sure USB tasks are serviced
    #if defined(USE_TINYUSB)
    tud_task();  // TinyUSB device task
    #endif
    
    // Scan and send keys
    trellis.scanKeypad();
    processKeyInput();
    
    // ... other logic
}
```

### F.5 Debugging Tips

#### Add Debugging on the FREEPOET-GRID Side

Temporarily use LED feedback to confirm keys are being sent:
```cpp
void processKeyInput() {
    for (uint8_t i = 0; i < trellis.getTotalKeys(); i++) {
        if (trellis.wasKeyPressed(i)) {
            uint8_t x = i / NUM_ROWS;
            uint8_t y = i % NUM_ROWS;
            
            // Temporary: light the LED to confirm the key was detected
            trellis.setPixelColor(i, 15);
            trellis.update();
            
            mdp.sendGridKey(x, y, 1);
            Serial.flush();  // make sure it is sent immediately
        }
    }
}
```

#### Check Reception on the Ansible Side

If you can modify the Ansible firmware, add debugging to `read_serial_mext()`:
```c
static void read_serial_mext(void) {
  rxBytes = rx_bytes();
  if(rxBytes) {
    print_dbg("\r\nrx bytes: ");
    print_dbg_ulong(rxBytes);
    // ... parsing logic
  }
}
```

### F.6 Verification Checklist

| Check | Status | Notes |
|-------|------|------|
| USB enumeration succeeds | ❓ | Check `TinyUSBDevice.mounted()` |
| CDC class correctly recognized | ❓ | Host should see a CDC Data Class (0x0A) |
| Data format correct | ✅ | `[0x21, x, y]` conforms to the mext protocol |
| Buffer flushed after send | ❌ | Need to add `Serial.flush()` |
| Key scanning works | ❓ | Verify with LED feedback |
| Coordinate mapping correct | ❓ | Confirm x, y are computed correctly |

### F.7 Summary

**Most likely cause**: FREEPOET-GRID's `Serial.write()` does not flush the USB buffer immediately, so the data sits on the device side and misses the host's IN request cycle.

**Recommended fix**:
1. Add `Serial.flush()` after `sendGridKey()`
2. Make sure `loop()` calls TinyUSB's `tud_task()` (when using native TinyUSB)
3. Verify that the key scan logic actually detects key events

---

*Report updated: 2026-01-20*
*Based on analysis of the ansible, libavr32 and FREEPOET-GRID source code*
