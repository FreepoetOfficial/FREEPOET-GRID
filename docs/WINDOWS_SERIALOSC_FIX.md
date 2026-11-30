# Windows / serialosc compatibility fix

> Goal: make serialosc detect FreePoet Grid on Windows while keeping the existing, working behaviour on macOS.
>
> This report describes the fix as made in the earlier Arduino/PlatformIO firmware (`src/`, `platformio.ini`), which has since been removed from the repository and remains in the Git history. The current `firmware/freepoet_iii` firmware uses a single-interface CDC descriptor for monome mode and keeps the same USB identity.

## 1. Problem

- **macOS**: serialosc detects the device as soon as it is plugged in, and monome clients work normally.
- **Windows**: the device enumerates as a COM port (`USB Serial Device (COM4)`), but serialosc does not detect it and monome clients do not see it.

The initial Device Instance ID shown in Windows Device Manager:

```
USB\VID_2E8A&PID_000A&MI_00\7&2078D409&0&0000
```

serialosc parses the instance id in [`libmonome/src/platform/windows.c`](https://github.com/monome/libmonome/blob/main/src/platform/windows.c) with:

```c
sscanf(instance_id, "USB\\VID_%*x&PID_%*x\\%[a-zA-Z0-9]m", serial)
```

The ID above contains `&MI_00`, and its tail `7&2078D409&0&0000` contains `&`, which does not match `%[a-zA-Z0-9]`. The pattern fails and serialosc skips the device.

## 2. Root cause

There are two independent causes, and both must be fixed **together**.

### Cause A: the USB descriptor makes Windows treat the device as composite

Adafruit TinyUSB (`Adafruit_USBD_Device::begin()`) sets
`bDeviceClass = TUSB_CLASS_MISC (0xEF)` + `MISC_SUBCLASS_COMMON` +
`MISC_PROTOCOL_IAD` (an IAD composite device) by default.

As a result Windows treats a device with a single CDC interface as a composite device, inserts `&MI_00` into the instance id, and uses a system-generated instance id instead of iSerialNumber.

### Cause B: CDC `write()` silently drops data when DTR=0

From `Adafruit_USBD_CDC.cpp`:

```cpp
size_t Adafruit_USBD_CDC::write(const uint8_t *buffer, size_t size) {
    ...
    while (remain && tud_cdc_n_connected(_instance)) {  // <- depends on DTR=1
        ...
    }
}
```

`tud_cdc_n_connected()` depends on whether the host has raised DTR. On Windows, serialosc opens the COM port **without calling `EscapeCommFunction(SETDTR)`**. Host-to-device traffic works (`Serial.read()` on the device receives the bytes), but device-to-host `Serial.write()` **silently writes 0 bytes** because `tud_cdc_n_connected()` returns false, so serialosc never receives a handshake response.

On macOS and in PowerShell DTR defaults to 1, so the bug does not show up there.

## 3. Evidence

### 3.1 PowerShell serial test (DTR=ON)

```powershell
$port = New-Object System.IO.Ports.SerialPort COM4,115200,None,8,one
$port.DtrEnable = $true
$port.RtsEnable = $true
$port.Open()
$port.Write([byte[]]@(0x00), 0, 1)   # mext system query
Start-Sleep -Milliseconds 500
# BytesToRead = 6
# Received 6 bytes: 00 01 02 00 02 02     <- firmware responds correctly
```

This shows the firmware's mext handshake works; the problem is in the USB link / descriptor layer.

### 3.2 PowerShell serial test (DTR=OFF, the default)

```
No response (timeout)
```

This shows device-to-host data is dropped when DTR=0, matching what serialosc sees.

### 3.3 serialosc log (before / after the fix)

Before:

```
[!] running as a non-service
monome_platform_wait_for_input(): failed to restore comm mask (22)
serialosc-device: failed to open device COM4
```

After:

```
[!] running as a non-service
serialosc-device: failed to open device COM4         <- first retry, can be ignored
serialosc [M6000000]: connected, server running on port 19527   <- detected
```

## 4. Fix

Only two firmware files change, and macOS behaviour is **not** affected.

### 4.1 Fix A: `src/main.cpp`

After `Serial.begin()`, use `detach() / attach()` to change `bDeviceClass` to a single-function CDC device (`TUSB_CLASS_CDC = 0x02`):

```cpp
TinyUSBDevice.detach();
delay(50);
tusb_desc_device_t *desc =
    reinterpret_cast<tusb_desc_device_t *>(&TinyUSBDevice);
desc->bDeviceClass    = TUSB_CLASS_CDC; // 0x02
desc->bDeviceSubClass = 0;
desc->bDeviceProtocol = 0;
TinyUSBDevice.attach();
delay(500);   // give Windows time to re-enumerate and rebind usbser.sys
```

The following `while (!TinyUSBDevice.mounted())` loop also gets a 3-second timeout, so the firmware cannot hang in `setup()` if some host/driver combination never sets the mounted state:

```cpp
unsigned long t0 = millis();
while (!TinyUSBDevice.mounted() && (millis() - t0) < 3000) {
    delay(1);
}
```

After the fix the Windows Device Instance ID becomes:

```
USB\VID_2E8A&PID_000A\M6000000
```

which matches the libmonome pattern. Note that Windows SetupAPI upper-cases ASCII letters (`m` becomes `M`), so the libmonome devmap needs the SetupAPI compatibility entry `{"M%d", "mext", ...}`. That entry is included in **serialosc v1.4.5 and later**.

> `Adafruit_USBD_Device` has no public `setDeviceClass()` API, so the code uses
> `reinterpret_cast` to modify the private member `_desc_device` directly. It is the
> first non-static member and the class has no virtual functions, so the layout is
> stable. If a future Adafruit TinyUSB update changes the memory layout, this hack
> needs to be re-checked.

### 4.2 Fix B: `src/MonomeSerialDevice.cpp`

Add a `Serial` shim at the top of the file that applies **only to this translation unit**:

```cpp
namespace {
    inline size_t mWrite(uint8_t b) {
        size_t w = tud_cdc_write(&b, 1);
        tud_cdc_write_flush();
        return w;
    }
    inline size_t mWrite(const uint8_t *buf, size_t len) {
        size_t total = 0;
        uint32_t guard = 0;
        while (total < len && guard < 10000) {
            size_t w = tud_cdc_write(buf + total, len - total);
            total += w;
            tud_cdc_write_flush();
            if (w == 0) { tud_task(); guard++; }
        }
        return total;
    }
}
static auto &_realSerial = ::Serial;
struct _MsdSerialShim {
    size_t write(uint8_t b)                       { return mWrite(b); }
    size_t write(const uint8_t *buf, size_t len)  { return mWrite(buf, len); }
    int    read(void)                             { return _realSerial.read(); }
    int    available(void)                        { return _realSerial.available(); }
};
static _MsdSerialShim _msdSerial;
#define Serial _msdSerial   // only within this .cpp file
```

Effect:
- `Serial.write(...)` calls `tud_cdc_write()` directly and does **not** check `tud_cdc_n_connected()`, so bytes are sent even when DTR=0.
- `Serial.read() / available()` still go through the original `::Serial`, unchanged.
- The `#define` only applies inside this file and does not affect other source files.

> In this file `Serial.print()` / `Serial.println()` only appear in debug blocks that are
> commented out with `/* ... */`, so the shim compiles without implementing them.

## 5. Compatibility

| Platform | Effect |
| --- | --- |
| **macOS** | DTR is raised by default and CDC ACM does not depend on whether the device class is IAD, so behaviour is unchanged. |
| **Windows + serialosc >= 1.4.5** | The instance id becomes `USB\VID_2E8A&PID_000A\M6000000` and the firmware responds with DTR=0, so serialosc detects the device immediately. |
| **Windows + serialosc < 1.4.5** | The libmonome devmap lacks the `{"M%d","mext",...}` entry, so detection may still fail; upgrade serialosc. |

## 6. Related files

These paths refer to the earlier Arduino firmware and are available in the Git history.

- `src/main.cpp`: USB descriptor patch
- `src/MonomeSerialDevice.cpp`: CDC write bypass
- `platformio.ini`: PlatformIO build configuration
- Upstream references: [libmonome `windows.c`](https://github.com/monome/libmonome/blob/main/src/platform/windows.c), [devices.h](https://github.com/monome/libmonome/blob/main/src/private/devices.h), [serialosc releases](https://github.com/monome/serialosc/releases)

## 7. Verification

1. Flash the firmware (`pio run -e pico -t upload` for the earlier Arduino firmware).
2. **macOS**: `ls /dev/tty.usbmodem*` lists the device and monome clients detect it.
3. **Windows**:
   1. Device Manager > Ports (COM & LPT) shows `USB Serial Device (COMx)`.
   2. Device properties > Details > Device instance path should be
      `USB\VID_2E8A&PID_000A\M6000000`.
   3. ```powershell
      Stop-Service serialosc
      cd "C:\Program Files\Monome\serialosc"
      .\serialoscd.exe
      ```
      The fix works if `serialosc [M6000000]: connected, server running on port xxxxx` appears.
   4. Restore the service:
      ```powershell
      Set-Service serialosc -StartupType Automatic
      Start-Service serialosc
      ```
