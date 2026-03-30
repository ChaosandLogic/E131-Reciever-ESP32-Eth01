#ifndef LED_CONTROL_H
#define LED_CONTROL_H

#include <Arduino.h>
#include <NeoPixelBus.h>
#include "config.h"

// LED Configuration
#define NUM_LEDS 170  // 170 RGBW pixels = 680 channels max per universe

// External references to NeoPixelBus objects (defined in led_control.cpp)
extern NeoPixelBus<NeoRgbwFeature, NeoEsp32Rmt0Ws2812xMethod> pixels1;
extern NeoPixelBus<NeoRgbwFeature, NeoEsp32Rmt1Ws2812xMethod> pixels2;

// LED control functions
void applyColorOrder(uint8_t r, uint8_t g, uint8_t b, uint8_t w, uint8_t &red, uint8_t &green, uint8_t &blue, uint8_t &white);
void initializeLEDs();

#endif // LED_CONTROL_H

