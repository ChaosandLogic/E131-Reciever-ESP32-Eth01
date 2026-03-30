#include "led_control.h"
#include "config_manager.h"

// NeoPixelBus with separate RMT channels for each output (fixes ESP32 dual output issue)
// Using NeoRgbwFeature (RGB+W base order) - applyColorOrder() handles actual LED color order
NeoPixelBus<NeoRgbwFeature, NeoEsp32Rmt0Ws2812xMethod> pixels1(NUM_LEDS, LED_PIN);
NeoPixelBus<NeoRgbwFeature, NeoEsp32Rmt1Ws2812xMethod> pixels2(NUM_LEDS, LED_PIN2);

// Helper function to apply color order mapping
void applyColorOrder(uint8_t r, uint8_t g, uint8_t b, uint8_t w, uint8_t &red, uint8_t &green, uint8_t &blue, uint8_t &white) {
  switch (config.colorOrder) {
    case COLOR_ORDER_RGB:
      red = r; green = g; blue = b; white = w;
      break;
    case COLOR_ORDER_RBG:
      red = r; green = b; blue = g; white = w;
      break;
    case COLOR_ORDER_GRB:
      red = g; green = r; blue = b; white = w;
      break;
    case COLOR_ORDER_GBR:
      red = g; green = b; blue = r; white = w;
      break;
    case COLOR_ORDER_BRG:
      red = b; green = r; blue = g; white = w;
      break;
    case COLOR_ORDER_BGR:
      red = b; green = g; blue = r; white = w;
      break;
    default:
      red = r; green = g; blue = b; white = w;  // Default to RGB
      break;
  }
}

void initializeLEDs() {
  Serial.println("Initializing LEDs for UCS2904 RGBW chipset...");
  Serial.printf("Output 1 - LED Pin: %d, Pixel Count: %d\n", LED_PIN, config.numPixelsOutput1);
  Serial.printf("Output 2 - LED Pin: %d, Pixel Count: %d\n", LED_PIN2, config.numPixelsOutput2);
  Serial.printf("Total Pixels: %d\n", config.numPixelsOutput1 + config.numPixelsOutput2);
  Serial.printf("Brightness: %d\n", config.brightness);
  
  // Initialize NeoPixelBus objects
  // Note: NeoPixelBus doesn't have updateLength, brightness is handled via color scaling
  // Output 1 (Pin 2) - RMT Channel 0
  pixels1.Begin();
  pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
  pixels1.Show();
  
  // Output 2 (Pin 4) - RMT Channel 1
  pixels2.Begin();
  pixels2.ClearTo(RgbwColor(0, 0, 0, 0));
  pixels2.Show();
  
  Serial.printf("Configured Output 1: %d pixels (RMT0), Output 2: %d pixels (RMT1) - UCS2904 RGBW\n", 
                config.numPixelsOutput1, config.numPixelsOutput2);
  Serial.printf("Brightness scaling: %d (applied in software)\n", config.brightness);
  
  // Display current color order
  const char* colorOrderNames[] = {"RGB", "RBG", "GRB", "GBR", "BRG", "BGR"};
  Serial.printf("LED Color Order: %s + White\n", colorOrderNames[config.colorOrder]);
  
  // Add a small delay to ensure timing is stable
  delay(100);
}

