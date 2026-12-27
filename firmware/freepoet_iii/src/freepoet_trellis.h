#pragma once

#include <stdint.h>

#include "hardware/pio.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

class FreePoetTrellis {
public:
    static constexpr uint8_t kRows = 8;
    static constexpr uint8_t kCols = 16;
    static constexpr uint16_t kLedCount = kRows * kCols;
    static constexpr uint8_t kNumPresets = 16;
    static constexpr uint8_t kDefaultPresetIndex = 1;

    bool begin();
    bool scanKeypad();
    void scanKeypadFast();

    bool isKeyPressed(uint8_t keyIndex) const;
    bool wasKeyPressed(uint8_t keyIndex) const;
    bool wasKeyReleased(uint8_t keyIndex) const;

    void setGridLed(uint8_t x, uint8_t y, uint8_t level);
    void setGridRgb(uint8_t x, uint8_t y, uint8_t r, uint8_t g, uint8_t b);
    void setAllLedLevels(uint8_t level);
    void setIntensity(uint8_t level);
    void setGridColor(uint8_t r, uint8_t g, uint8_t b);
    uint8_t getGridLed(uint8_t x, uint8_t y) const;
    uint8_t getLevelRed(uint8_t level) const;
    uint8_t getLevelGreen(uint8_t level) const;
    uint8_t getLevelBlue(uint8_t level) const;
    uint8_t getCurrentPresetIndex() const;
    void adjustLevelColor(uint8_t level, int16_t redDelta, int16_t greenDelta, int16_t blueDelta);
    void loadCalibration();
    void saveCalibration();
    void resetCalibration();
    void loadPreset(uint8_t presetIndex);
    void saveActivePreset();
    static void getPresetColor(uint8_t presetIndex, uint8_t level, uint8_t *r, uint8_t *g, uint8_t *b);
    void clear();
    void refresh();
    bool isDirty() const;
    void markDirty();

private:
    static constexpr uint LED_PIN = 12;
    static constexpr uint KEYPAD_LATCH_PIN = 17;
    static constexpr uint SPI_RX_PIN = 16;
    static constexpr uint SPI_SCK_PIN = 18;
    static constexpr uint SPI_TX_PIN = 19;
    static constexpr uint32_t SPI_BAUD = 8000000;
    // A key change is reported after DEBOUNCE_SAMPLES consecutive identical
    // scans, i.e. about 5 ms after the contact settles.
    static constexpr uint32_t SCAN_INTERVAL_US = 1000;
    static constexpr uint8_t DEBOUNCE_SAMPLES = 5;

    static constexpr uint8_t GAMMA_16[16] =
        {0, 2, 3, 6, 11, 18, 25, 32, 41, 59, 70, 80, 92, 103, 115, 127};
    static const uint8_t PRESET_VALUES_RED[kNumPresets][16];
    static const uint8_t PRESET_VALUES_GREEN[kNumPresets][16];
    static const uint8_t PRESET_VALUES_BLUE[kNumPresets][16];

    uint32_t levelToGrb(uint8_t level) const;
    uint32_t rgbToGrb(uint8_t r, uint8_t g, uint8_t b) const;
    uint8_t applyIntensity(uint8_t value) const;
    static uint16_t gridIndex(uint8_t x, uint8_t y);
    static uint16_t physicalIndex(uint8_t x, uint8_t y);
    void updatePhysicalColor(uint8_t x, uint8_t y);
    void updateAllPhysicalColors();
    bool readKeyBit(const uint8_t *state, uint8_t keyIndex) const;

    spi_inst_t *spiPort = spi0;
    PIO pio = pio0;
    uint sm = 0;
    uint pioOffset = 0;

    uint8_t currentState[16] = {0};
    uint8_t filteredState[16] = {0};
    uint8_t previousFilteredState[16] = {0};
    uint8_t keyPressed[16] = {0};
    uint8_t keyReleased[16] = {0};
    uint8_t debounceCounter[kLedCount] = {0};
    uint8_t ledLevels[kLedCount] = {0};
    uint32_t physicalColors[kLedCount] = {0};
    uint8_t ledValuesRed[16] = {0};
    uint8_t ledValuesGreen[16] = {0};
    uint8_t ledValuesBlue[16] = {0};

    int dmaChannel = -1;
    // Staging copy the DMA reads from, so physicalColors can be modified
    // while a frame is still on the wire without tearing it.
    uint32_t frameBuffer[kLedCount] = {0};

    uint8_t intensity = 8;
    uint8_t currentPresetIndex = kDefaultPresetIndex;
    uint8_t customRed = 255;
    uint8_t customGreen = 255;
    uint8_t customBlue = 255;
    bool customColor = false;
    bool dirty = true;
    uint64_t lastScanUs = 0;
};
