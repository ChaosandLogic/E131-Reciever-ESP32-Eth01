#include "config_manager.h"
#include <EEPROM.h>
#include <Arduino.h>

// Global config instance
DeviceConfig config = createDefaultConfig();

void loadConfig() {
  Serial.println("Loading configuration...");
  EEPROM.begin(512);
  
  // Check if config exists (magic number)
  uint32_t magic;
  EEPROM.get(0, magic);
  
  if (magic == 0xDEADBEEF) {
    EEPROM.get(4, config);
    Serial.println("Configuration loaded from EEPROM");
    
    // Validate loaded configuration
    if (config.numPixelsOutput1 == 0 || config.numPixelsOutput1 > NUM_LEDS_MAX_PER_OUTPUT) {
      Serial.printf("WARNING: Invalid pixel count for output 1: %d, using default\n", config.numPixelsOutput1);
      config.numPixelsOutput1 = DEFAULT_NUM_PIXELS_OUTPUT1;
    }
    if (config.numPixelsOutput2 > NUM_LEDS_MAX_PER_OUTPUT) {
      Serial.printf("WARNING: Invalid pixel count for output 2: %d, using default\n", config.numPixelsOutput2);
      config.numPixelsOutput2 = DEFAULT_NUM_PIXELS_OUTPUT2;
    }
    // Ensure at least one output has pixels configured
    if (config.numPixelsOutput1 == 0 && config.numPixelsOutput2 == 0) {
      Serial.println("WARNING: Both outputs set to 0 pixels, setting output 1 to default");
      config.numPixelsOutput1 = DEFAULT_NUM_PIXELS_OUTPUT1;
    }
    if (config.colorOrder > 5) {
      Serial.printf("WARNING: Invalid color order %d, using GRB\n", config.colorOrder);
      config.colorOrder = COLOR_ORDER_GRB;
    }
    if (config.brightness == 0) {
      Serial.println("WARNING: Invalid brightness, using 255");
      config.brightness = 255;
    }
    if (config.universe == 0 || config.universe > 63999) {
      Serial.printf("WARNING: Invalid universe %d, using 1\n", config.universe);
      config.universe = 1;
    }
    // Validate hostname
    if (config.hostname[0] == '\0' || strlen(config.hostname) >= HOSTNAME_MAX_LENGTH) {
      Serial.printf("WARNING: Invalid hostname, using default\n");
      strncpy(config.hostname, DEFAULT_HOSTNAME, HOSTNAME_MAX_LENGTH - 1);
      config.hostname[HOSTNAME_MAX_LENGTH - 1] = '\0';
    }
  } else {
    Serial.println("Using default configuration");
    config = createDefaultConfig();  // Use default from config.h
    saveConfig();
  }
  
  Serial.printf("Config: Universe=%d, Output1 Pixels=%d, Output2 Pixels=%d, Brightness=%d\n", 
               config.universe, config.numPixelsOutput1, config.numPixelsOutput2, config.brightness);
}

void saveConfig() {
  EEPROM.begin(512);
  uint32_t magic = 0xDEADBEEF;
  EEPROM.put(0, magic);
  EEPROM.put(4, config);
  EEPROM.commit();
  Serial.println("Configuration saved to EEPROM");
}

void resetToDefaults() {
  Serial.println("Resetting configuration to defaults...");
  config = createDefaultConfig();  // Use the default config from config.h
  saveConfig();
  Serial.println("Configuration reset complete. Device will reboot in 3 seconds...");
  delay(3000);
  ESP.restart();
}

