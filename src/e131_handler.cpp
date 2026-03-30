#include "e131_handler.h"
#include "config_manager.h"
#include "led_control.h"

// E1.31 using ESPAsyncE131 library
ESPAsyncE131 e131(10);  // 10 universe buffer

// Global variables for packet statistics
unsigned long lastPacketTime = 0;  // Exported for status display
unsigned long packetCount = 0;
static unsigned long lastStatsTime = 0;
static unsigned long lastLEDUpdate = 0;

// Debug counters
static unsigned long totalPackets = 0;
unsigned long validE131Packets = 0;
unsigned long wrongUniversePackets = 0;
unsigned long invalidPackets = 0;
bool debugMode = false;

// Smart LED update optimization
static uint32_t lastDataHash = 0;
static unsigned long skippedUpdates = 0;
static unsigned long actualUpdates = 0;
#define MIN_UPDATE_INTERVAL_MS 16  // Minimum 60 FPS for smooth animation
#define MAX_UPDATE_INTERVAL_MS 100  // Maximum 10 FPS to ensure responsiveness

void processE131Data() {
  // Process all available packets from the ESPAsyncE131 library buffer
  while (!e131.isEmpty()) {
    e131_packet_t packet;
    e131.pull(&packet);
    
    // Validate universe
    uint16_t universe = htons(packet.universe);
    if (universe != config.universe) {
      wrongUniversePackets++;
      if (debugMode) {
        Serial.printf("[DEBUG] Wrong universe: got %d, expecting %d\n", universe, config.universe);
      }
      return;
    }
    
    // Valid E1.31 packet for our universe!
    validE131Packets++;
    packetCount++;
    lastPacketTime = millis();
    
    // Print debug info for first packet
    if (packetCount == 1) {
      Serial.printf("\n[E1.31] *** FIRST VALID PACKET RECEIVED! ***\n");
      Serial.printf("[E1.31] Universe: %d\n", universe);
      Serial.printf("[E1.31] Using ESPAsyncE131 library\n");
      Serial.println();
    } else if (packetCount % 1000 == 0) {
      Serial.printf("[E1.31] Packet #%lu received\n", packetCount);
    }
    
    // Get DMX data from the library packet
    uint8_t* dmx_data = packet.property_values + 1;  // Skip start code
    int dmx_length = htons(packet.property_value_count) - 1;
    
    // Minimal debug output for first packet only
    if (packetCount == 1) {
      Serial.printf("[E1.31] Total DMX channels available: %d\n", dmx_length);
    }
    
    // Update RGBW pixels - optimized for performance
    // Distribute pixels sequentially: first numPixelsOutput1 go to output1, rest go to output2
    
    // Safety cap: ensure we don't exceed hardware buffer limits
    uint16_t totalPixels = config.numPixelsOutput1 + config.numPixelsOutput2;
    if (totalPixels > NUM_LEDS * 2) {
      totalPixels = NUM_LEDS * 2;
    }
    
    // RGBW with NeoPixelBus library - proper 4-channel support with color order!
    // Calculate brightness scaling factor (0.0 to 1.0)
    float brightnessScale = config.brightness / 255.0f;
    
    for (int i = 0; i < totalPixels && (i * 4 + 3) < dmx_length; i++) {
      uint8_t r = dmx_data[i * 4];         // Channel 1, 5, 9, etc.
      uint8_t g = dmx_data[i * 4 + 1];     // Channel 2, 6, 10, etc.
      uint8_t b = dmx_data[i * 4 + 2];     // Channel 3, 7, 11, etc.
      uint8_t w = dmx_data[i * 4 + 3];     // Channel 4, 8, 12, etc.
      
      // Apply color order mapping
      uint8_t red, green, blue, white;
      applyColorOrder(r, g, b, w, red, green, blue, white);
      
      // Apply brightness scaling
      red = (uint8_t)(red * brightnessScale);
      green = (uint8_t)(green * brightnessScale);
      blue = (uint8_t)(blue * brightnessScale);
      white = (uint8_t)(white * brightnessScale);
      
      // Distribute to outputs sequentially with bounds checking
      if (i < config.numPixelsOutput1 && i < NUM_LEDS) {
        // First N pixels go to output 1 (pin 2)
        pixels1.SetPixelColor(i, RgbwColor(red, green, blue, white));
      } else if (i >= config.numPixelsOutput1) {
        // Remaining pixels go to output 2 (pin 4)
        uint16_t idx2 = i - config.numPixelsOutput1;
        if (idx2 < NUM_LEDS) {  // Bounds check for output 2
          pixels2.SetPixelColor(idx2, RgbwColor(red, green, blue, white));
        }
      }
    }
    
    // Smart LED update - only update if data changed OR minimum interval reached
    // Calculate fast hash of DMX data to detect changes
    uint32_t dataHash = 0;
    int hashLength = (totalPixels * 4 < dmx_length) ? totalPixels * 4 : dmx_length;
    for (int i = 0; i < hashLength; i += 4) {  // Sample every 4th byte for speed
      dataHash = dataHash * 31 + dmx_data[i];
    }
    
    unsigned long currentTime = millis();
    unsigned long timeSinceLastUpdate = currentTime - lastLEDUpdate;
    bool dataChanged = (dataHash != lastDataHash);
    bool minIntervalReached = (timeSinceLastUpdate >= MIN_UPDATE_INTERVAL_MS);
    bool maxIntervalReached = (timeSinceLastUpdate >= MAX_UPDATE_INTERVAL_MS);
    
    // Update LEDs if:
    // 1. Data changed AND minimum interval reached (smooth 60 FPS max)
    // 2. Maximum interval reached (ensure responsiveness even with no changes)
    if ((dataChanged && minIntervalReached) || maxIntervalReached) {
      pixels1.Show();
      pixels2.Show();
      lastLEDUpdate = currentTime;
      lastDataHash = dataHash;
      actualUpdates++;
      
      // First packet confirmation only
      if (packetCount == 1) {
        Serial.println("[E1.31] LED updates started - smart update enabled!");
      }
      
      // Debug mode: show update reason
      if (debugMode && actualUpdates % 100 == 0) {
        Serial.printf("[DEBUG] LED Update #%lu (Skipped: %lu, Efficiency: %.1f%%)\n", 
                      actualUpdates, skippedUpdates, 
                      (float)skippedUpdates * 100.0 / (actualUpdates + skippedUpdates));
      }
    } else {
      // Data unchanged and within update window - skip this update
      skippedUpdates++;
      
      if (debugMode && skippedUpdates % 500 == 0) {
        Serial.printf("[DEBUG] Skipped update #%lu (data unchanged)\n", skippedUpdates);
      }
    }
    
    // Update total packets counter
    totalPackets = e131.stats.num_packets;
  }
}

void initE131() {
  // Initialize ESPAsyncE131 library
  if (e131.begin(E131_MULTICAST, config.universe)) {
    Serial.printf("[E1.31] ESPAsyncE131 receiver started\n");
    Serial.printf("[E1.31] Listening for universe %d (multicast)\n", config.universe);
    Serial.printf("[E1.31] Ready to receive sACN data\n");
  } else {
    Serial.println("[ERROR] Failed to start ESPAsyncE131 receiver!");
  }
}

// Smart update statistics accessor functions
unsigned long getActualLEDUpdates() {
  return actualUpdates;
}

unsigned long getSkippedLEDUpdates() {
  return skippedUpdates;
}

float getLEDUpdateEfficiency() {
  unsigned long total = actualUpdates + skippedUpdates;
  if (total == 0) return 0.0;
  return (float)skippedUpdates * 100.0 / total;
}

