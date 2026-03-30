#include "serial_commands.h"
#include "config_manager.h"
#include "led_control.h"
#include "e131_handler.h"
#include "network.h"
#include <ETH.h>

void processSerialCommands() {
  if (!Serial.available()) {
    return;
  }
  
  String command = Serial.readStringUntil('\n');
  command.trim();
  command.toLowerCase();
  
  if (command == "debug") {
    debugMode = !debugMode;
    Serial.printf("Debug mode: %s\n", debugMode ? "ON" : "OFF");
  } else if (command == "status" || command == "info") {
    Serial.println("\n=== DEVICE STATUS ===");
    Serial.printf("Hostname: %s.local\n", config.hostname);
    Serial.printf("IP Address: %s\n", ETH.localIP().toString().c_str());
    Serial.printf("MAC Address: %s\n", ETH.macAddress().c_str());
    Serial.printf("DHCP Mode: %s\n", config.dhcp ? "Enabled" : "Disabled");
    Serial.printf("Universe: %d\n", config.universe);
    Serial.printf("Output 1 Pixels (Pin 2): %d\n", config.numPixelsOutput1);
    Serial.printf("Output 2 Pixels (Pin 4): %d\n", config.numPixelsOutput2);
    Serial.printf("Total Pixels: %d\n", config.numPixelsOutput1 + config.numPixelsOutput2);
    Serial.printf("Brightness: %d\n", config.brightness);
    Serial.println("\n=== PACKET STATISTICS ===");
    Serial.printf("Total UDP Packets: %lu\n", e131.stats.num_packets);
    Serial.printf("Valid E1.31 Packets: %lu\n", validE131Packets);
    Serial.printf("Wrong Universe: %lu\n", wrongUniversePackets);
    Serial.printf("Packet Errors: %lu\n", e131.stats.packet_errors);
    Serial.printf("Success Rate: %.1f%%\n", e131.stats.num_packets > 0 ? (float)validE131Packets * 100.0 / e131.stats.num_packets : 0.0);
    if (packetCount > 0) {
      Serial.printf("Last Packet: %lu ms ago\n", millis() - lastPacketTime);
    } else {
      Serial.println("Last Packet: Never");
    }
    Serial.println("\n=== LED UPDATE STATISTICS ===");
    Serial.printf("Actual LED Updates: %lu\n", getActualLEDUpdates());
    Serial.printf("Skipped Updates: %lu\n", getSkippedLEDUpdates());
    Serial.printf("Update Efficiency: %.1f%% (higher is better)\n", getLEDUpdateEfficiency());
    unsigned long totalChecks = getActualLEDUpdates() + getSkippedLEDUpdates();
    if (totalChecks > 0) {
      Serial.printf("Average FPS: %.1f\n", getActualLEDUpdates() * 1000.0 / (millis() > 0 ? millis() : 1));
    }
    Serial.println("====================");
  } else if (command == "ledtest" || command == "test") {
    Serial.println("Running LED hardware test on both outputs...");
    
    // Test 1: Clear all
    pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels2.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels1.Show();
    pixels2.Show();
    Serial.println("1. All LEDs OFF");
    delay(1000);
    
    // Test 2: Single red pixel on both outputs
    pixels1.SetPixelColor(0, RgbwColor(255, 0, 0, 0));  // Red
    pixels2.SetPixelColor(0, RgbwColor(255, 0, 0, 0));  // Red
    pixels1.Show();
    pixels2.Show();
    Serial.println("2. First pixel RED on both outputs");
    delay(1000);
    
    // Test 3: Single green pixel on both outputs
    pixels1.SetPixelColor(0, RgbwColor(0, 255, 0, 0));  // Green
    pixels2.SetPixelColor(0, RgbwColor(0, 255, 0, 0));  // Green
    pixels1.Show();
    pixels2.Show();
    Serial.println("3. First pixel GREEN on both outputs");
    delay(1000);
    
    // Test 4: Single blue pixel on both outputs
    pixels1.SetPixelColor(0, RgbwColor(0, 0, 255, 0));  // Blue
    pixels2.SetPixelColor(0, RgbwColor(0, 0, 255, 0));  // Blue
    pixels1.Show();
    pixels2.Show();
    Serial.println("4. First pixel BLUE on both outputs");
    delay(1000);
    
    // Test 5: White pixel on both outputs
    pixels1.SetPixelColor(0, RgbwColor(0, 0, 0, 255));  // Pure White
    pixels2.SetPixelColor(0, RgbwColor(0, 0, 0, 255));  // Pure White
    pixels1.Show();
    pixels2.Show();
    Serial.println("5. First pixel WHITE on both outputs");
    delay(1000);
    
    // Test 6: Multiple pixels
    int testPixels1 = (config.numPixelsOutput1 < 5) ? config.numPixelsOutput1 : 5;
    int testPixels2 = (config.numPixelsOutput2 < 5) ? config.numPixelsOutput2 : 5;
    for(int i = 0; i < testPixels1; i++) {
      pixels1.SetPixelColor(i, RgbwColor(50, 50, 50, 50));  // Dim RGBW
    }
    for(int i = 0; i < testPixels2; i++) {
      pixels2.SetPixelColor(i, RgbwColor(50, 50, 50, 50));  // Dim RGBW
    }
    pixels1.Show();
    pixels2.Show();
    Serial.println("6. First 5 pixels DIM WHITE on both outputs");
    delay(2000);
    
    // Clean up
    pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels2.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels1.Show();
    pixels2.Show();
    Serial.println("LED hardware test complete");
    
  } else if (command == "channeltest" || command == "chtest") {
    Serial.println("Running UCS2904 channel mapping test on Output 1...");
    Serial.println("This will test individual channels to understand the mapping");
    
    // Clear all first
    pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels2.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels1.Show();
    pixels2.Show();
    delay(1000);
    
    // Test each of the first 8 channels individually on output 1
    for(int ch = 0; ch < 8; ch++) {
      Serial.printf("Testing channel %d on Output 1...", ch + 1);
      
      // Clear the array
      for(int i = 0; i < 8; i++) {
        pixels1.SetPixelColor(i, RgbwColor(0, 0, 0, 0));
      }
      
      // Simulate setting only this channel to 255
      uint8_t testData[8] = {0, 0, 0, 0, 0, 0, 0, 0};
      testData[ch] = 255;
      
      // Apply the same logic as our E1.31 processing
      for (int i = 0; i < 2 && (i * 4 + 3) < 8; i++) {
        uint8_t r = testData[i * 4];
        uint8_t g = testData[i * 4 + 1];
        uint8_t b = testData[i * 4 + 2];
        uint8_t w = testData[i * 4 + 3];
        
        pixels1.SetPixelColor(i, RgbwColor(r, g, b, w));
      }
      
      pixels1.Show();
      Serial.printf(" RGBW values: Pixel1[%d,%d,%d,%d] Pixel2[%d,%d,%d,%d]\n", 
                   testData[0], testData[1], testData[2], testData[3],
                   testData[4], testData[5], testData[6], testData[7]);
      delay(2000);
    }
    
    pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels1.Show();
    Serial.println("Channel mapping test complete");
    
  } else if (command == "colortest" || command == "ctest") {
    Serial.println("Testing different color interpretations on both outputs...");
    
    // Test different ways to interpret channels 1-4
    uint8_t testR = 255, testG = 128, testB = 64, testW = 192;
    
    Serial.printf("Test values: R=%d, G=%d, B=%d, W=%d\n", testR, testG, testB, testW);
    
    // Test 1: Direct RGB mapping
    Serial.println("Test 1: Direct RGBW (NeoPixelBus handles color order)");
    pixels1.SetPixelColor(0, RgbwColor(testR, testG, testB, 0));
    pixels2.SetPixelColor(0, RgbwColor(testR, testG, testB, 0));
    pixels1.Show();
    pixels2.Show();
    delay(2000);
    
    // Test 2: Different orders
    Serial.println("Test 2: GRB order");
    pixels1.SetPixelColor(0, RgbwColor(testG, testR, testB, 0));  // Swap R and G
    pixels2.SetPixelColor(0, RgbwColor(testG, testR, testB, 0));
    pixels1.Show();
    pixels2.Show();
    delay(2000);
    
    // Test 3: BRG order
    Serial.println("Test 3: BRG order");
    pixels1.SetPixelColor(0, RgbwColor(testB, testR, testG, 0));
    pixels2.SetPixelColor(0, RgbwColor(testB, testR, testG, 0));
    pixels1.Show();
    pixels2.Show();
    delay(2000);
    
    // Test 4: Add white contribution
    Serial.println("Test 4: RGB with white mixed in");
    pixels1.SetPixelColor(0, RgbwColor(testR, testG, testB, testW));  // All RGBW channels
    pixels2.SetPixelColor(0, RgbwColor(testR, testG, testB, testW));
    pixels1.Show();
    pixels2.Show();
    delay(2000);
    
    pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels2.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels1.Show();
    pixels2.Show();
    Serial.println("Color test complete");
    
  } else if (command.startsWith("offset")) {
    // Command format: "offset 1" to test 1-channel offset
    int offset = command.substring(6).toInt();
    Serial.printf("Testing %d-channel offset on Output 1...\n", offset);
    
    // Test with specified offset
    uint8_t testData[16] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150, 160};
    
    Serial.printf("Test data: ");
    for(int i = 0; i < 16; i++) {
      Serial.printf("%d ", testData[i]);
    }
    Serial.println();
    
    // Apply offset and show first 3 pixels
    for(int pixel = 0; pixel < 3; pixel++) {
      int baseIdx = pixel * 4 + offset;
      if(baseIdx + 3 < 16) {
        Serial.printf("Pixel %d with offset %d: Ch%d=%d(R), Ch%d=%d(G), Ch%d=%d(B), Ch%d=%d(W)\n",
                     pixel + 1, offset,
                     baseIdx + 1, testData[baseIdx],
                     baseIdx + 2, testData[baseIdx + 1], 
                     baseIdx + 3, testData[baseIdx + 2],
                     baseIdx + 4, testData[baseIdx + 3]);
        
        pixels1.SetPixelColor(pixel, RgbwColor(testData[baseIdx], testData[baseIdx + 1], testData[baseIdx + 2], 0));
      }
    }
    
    pixels1.Show();
    delay(3000);
    pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels1.Show();
    
  } else if (command == "help") {
    Serial.println("\n=== SERIAL COMMANDS ===");
    Serial.println("debug      - Toggle debug mode on/off");
    Serial.println("status     - Show device status");
    Serial.println("ledtest    - Run LED hardware test");
    Serial.println("channeltest- Test UCS2904 channel mapping");
    Serial.println("colortest  - Test different color interpretations");
    Serial.println("offset N   - Test N-channel offset (e.g. 'offset 1')");
    Serial.println("help       - Show this help");
    Serial.println("=======================");
  }
}

