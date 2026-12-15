#pragma once

#include <stddef.h>
#include <stdint.h>
#include "Wire.h"

constexpr uint8_t SSD1306_DISPLAYOFF = 0xAE;
constexpr uint8_t SSD1306_MEMORYMODE = 0x20;
constexpr uint8_t SSD1306_COLUMNADDR = 0x21;
constexpr uint8_t SSD1306_PAGEADDR = 0x22;
constexpr uint8_t SSD1306_SWITCHCAPVCC = 0x02;
constexpr uint8_t SSD1306_WHITE = 1;

struct GFXfont {};

class Adafruit_SSD1306 {
public:
    Adafruit_SSD1306(uint8_t width, uint8_t height, TwoWire *wire, int8_t reset_pin,
                     uint32_t clock_during, uint32_t clock_after);
    bool begin(uint8_t power_mode, uint8_t address, bool reset, bool begin_wire);
    void setTextSize(uint8_t size);
    void setTextColor(uint16_t color);
    void setTextWrap(bool wrap);
    void setFont(const GFXfont *font);
    void getTextBounds(const char *text, int16_t origin_x, int16_t origin_y,
                       int16_t *bounds_x, int16_t *bounds_y,
                       uint16_t *width, uint16_t *height);
    void setCursor(int16_t position_x, int16_t position_y);
    size_t write(uint8_t character);
    size_t print(const char *text);
    void clearDisplay();
    uint8_t *getBuffer();

    const uint8_t width;
    const uint8_t height;
    TwoWire *const wire;
    const int8_t reset_pin;
    const uint32_t clock_during;
    const uint32_t clock_after;

private:
    uint8_t framebuffer[1024] = {};
    const GFXfont *selected_font = nullptr;
    int16_t cursor_x = 0;
    int16_t cursor_y = 0;
};
