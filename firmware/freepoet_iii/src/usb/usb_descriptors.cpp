#include <stdio.h>
#include <string.h>

#include "pico/unique_id.h"
#include "tusb.h"

#define USB_VID_III 0xCAFE
#define USB_PID_III 0x1101

// monome mode reuses the RP2040/Pico ids the pre-iii PlatformIO firmware
// enumerated with. serialosc matching itself is id-agnostic, but keeping them
// stable means hosts that already bound a driver (and the Windows instance id
// documented in docs/WINDOWS_SERIALOSC_FIX.md) keep working unchanged.
#define USB_VID_MONOME 0x2E8A
#define USB_PID_MONOME 0x000A

enum {
    STRING_LANGID = 0,
    STRING_MANUFACTURER_III,
    STRING_PRODUCT_III,
    STRING_SERIAL_III,
    STRING_CDC,
    STRING_MIDI,
    STRING_MANUFACTURER_MONOME,
    STRING_PRODUCT_MONOME,
    STRING_SERIAL_MONOME,
    STRING_LAST
};

static char const *string_desc_arr[] = {
    (const char[]){0x09, 0x04},
    "monome",
    "iii",
    "0000000",
    "freepoet cdc",
    "freepoet midi",
    "monome",
    "monome",
    "m0000000"
};

extern uint8_t g_usb_mode;

tusb_desc_device_t const desc_devices[2] = {
    {
        .bLength = sizeof(tusb_desc_device_t),
        .bDescriptorType = TUSB_DESC_DEVICE,
        .bcdUSB = 0x0200,
        .bDeviceClass = TUSB_CLASS_MISC,
        .bDeviceSubClass = MISC_SUBCLASS_COMMON,
        .bDeviceProtocol = MISC_PROTOCOL_IAD,
        .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
        .idVendor = USB_VID_III,
        .idProduct = USB_PID_III,
        .bcdDevice = 0x0100,
        .iManufacturer = STRING_MANUFACTURER_III,
        .iProduct = STRING_PRODUCT_III,
        .iSerialNumber = STRING_SERIAL_III,
        .bNumConfigurations = 0x01,
    },
    {
        .bLength = sizeof(tusb_desc_device_t),
        .bDescriptorType = TUSB_DESC_DEVICE,
        .bcdUSB = 0x0200,
        .bDeviceClass = TUSB_CLASS_CDC,
        .bDeviceSubClass = 0,
        .bDeviceProtocol = 0,
        .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
        .idVendor = USB_VID_MONOME,
        .idProduct = USB_PID_MONOME,
        .bcdDevice = 0x0100,
        .iManufacturer = STRING_MANUFACTURER_MONOME,
        .iProduct = STRING_PRODUCT_MONOME,
        .iSerialNumber = STRING_SERIAL_MONOME,
        .bNumConfigurations = 0x01,
    },
};

uint8_t const *tud_descriptor_device_cb(void) {
    return (uint8_t const *)&desc_devices[g_usb_mode ? 1 : 0];
}

#define TUD_MIDI_IAD_DESCRIPTOR(_itfnum, _stridx) \
    8, TUSB_DESC_INTERFACE_ASSOCIATION, _itfnum, 2, TUSB_CLASS_AUDIO, AUDIO_SUBCLASS_CONTROL, AUDIO_FUNC_PROTOCOL_CODE_UNDEF, _stridx

enum {
    ITF_III_CDC = 0,
    ITF_III_CDC_DATA,
    ITF_III_MIDI,
    ITF_III_MIDI_STREAMING,
    ITF_III_TOTAL
};

enum {
    ITF_MONOME_CDC = 0,
    ITF_MONOME_CDC_DATA,
    ITF_MONOME_TOTAL
};

#define EPNUM_CDC_NOTIF 0x81
#define EPNUM_CDC_OUT 0x02
#define EPNUM_CDC_IN 0x82
#define EPNUM_MIDI_OUT 0x05
#define EPNUM_MIDI_IN 0x85

#define CONFIG_TOTAL_LEN_III (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + 8 + TUD_MIDI_DESC_LEN)
#define CONFIG_TOTAL_LEN_MONOME (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN)

uint8_t const desc_configuration_iii[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_III_TOTAL, 0, CONFIG_TOTAL_LEN_III, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_CDC_DESCRIPTOR(ITF_III_CDC, STRING_CDC, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),
    TUD_MIDI_IAD_DESCRIPTOR(ITF_III_MIDI, STRING_MIDI),
    TUD_MIDI_DESCRIPTOR(ITF_III_MIDI, STRING_MIDI, EPNUM_MIDI_OUT, EPNUM_MIDI_IN, 64),
};

uint8_t const desc_configuration_monome[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_MONOME_TOTAL, 0, CONFIG_TOTAL_LEN_MONOME, 0x00, 100),
    TUD_CDC_DESCRIPTOR(ITF_MONOME_CDC, STRING_CDC, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),
};

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return g_usb_mode ? desc_configuration_monome : desc_configuration_iii;
}

static uint16_t desc_str[33];

static uint8_t fill_serial_str(const char *fmt) {
    pico_unique_board_id_t id;
    pico_get_unique_board_id(&id);
    uint64_t raw = 0;
    memcpy(&raw, id.id, sizeof(raw));
    int serial = (int)((raw + 1u) % 10000000u);
    if (serial < 1000000) {
        serial += 1000000;
    }

    char temp[16];
    uint8_t count = (uint8_t)snprintf(temp, sizeof(temp), fmt, serial);
    for (uint8_t i = 0; i < count; i++) {
        desc_str[1 + i] = temp[i];
    }
    return count;
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    uint8_t chr_count = 0;
    memset(desc_str, 0, sizeof(desc_str));

    if (index == STRING_LANGID) {
        memcpy(&desc_str[1], string_desc_arr[0], 2);
        chr_count = 1;
    } else if (index == STRING_SERIAL_III) {
        chr_count = fill_serial_str("%07d");
    } else if (index == STRING_SERIAL_MONOME) {
        chr_count = fill_serial_str("m%07d");
    } else if (index < STRING_LAST) {
        const char *str = string_desc_arr[index];
        chr_count = (uint8_t)strlen(str);
        if (chr_count > 31) {
            chr_count = 31;
        }
        for (uint8_t i = 0; i < chr_count; i++) {
            desc_str[1 + i] = str[i];
        }
    } else {
        return NULL;
    }

    desc_str[0] = (TUSB_DESC_STRING << 8) | (2 * chr_count + 2);
    return desc_str;
}
