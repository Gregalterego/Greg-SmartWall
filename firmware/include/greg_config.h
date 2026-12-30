
#pragma once
#include <Arduino.h>

struct GregConfig {
    uint32_t magic = 0x47535708;
    uint8_t rotation = 1;
    uint8_t day = 100;
    uint8_t night = 15;
    uint8_t start = 8;
    uint8_t end = 18;
    uint8_t seconds = 10;
    uint8_t mode = 0;
};

extern GregConfig gregConfig;
uint8_t gregBrightness();
