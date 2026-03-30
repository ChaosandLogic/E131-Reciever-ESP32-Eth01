#include <Arduino.h>
#include "config.h"
#include "config_manager.h"
#include "led_control.h"
#include "e131_handler.h"
#include "network.h"
#include "serial_commands.h"
#include "webserver.h"
#include "discovery.h"

void setup() {
  Serial.begin(115200);
  delay(1000);  // Give serial time to initialize
  Serial.println("\n\nE1.31 RGBW Pixel Decoder Starting...");
  Serial.println("====================================");
  Serial.println("Boot sequence initiated...");
  
  // Reset watchdog timer
  yield();
  
  Serial.println("Serial Commands Available:");
  Serial.println("  'debug'  - Toggle debug mode");
  Serial.println("  'status' - Show device info");
  Serial.println("  'help'   - Show all commands");
  Serial.println("====================================\n");
  
  // Load configuration
  loadConfig();
  yield();  // Reset watchdog
  
  // Initialize FastLED with dynamic color order
  Serial.println("Initializing LEDs...");
  initializeLEDs();
  Serial.println("LEDs initialized successfully");
  yield();  // Reset watchdog
  
  // Enhanced startup pattern to verify LEDs work
  Serial.println("Testing LED startup pattern...");
  
  // Test 1: Simple RGB pattern on both outputs
  pixels1.SetPixelColor(0, RgbwColor(255, 0, 0, 0));  // Red - Output 1
  pixels2.SetPixelColor(0, RgbwColor(255, 0, 0, 0));  // Red - Output 2
  pixels1.Show();
  pixels2.Show();
  Serial.println("Test 1: Red on both outputs");
  delay(1000);
  
  pixels1.SetPixelColor(0, RgbwColor(0, 255, 0, 0));  // Green - Output 1
  pixels2.SetPixelColor(0, RgbwColor(0, 255, 0, 0));  // Green - Output 2
  pixels1.Show();
  pixels2.Show();
  Serial.println("Test 2: Green on both outputs");
  delay(1000);
  
  pixels1.SetPixelColor(0, RgbwColor(0, 0, 255, 0));  // Blue - Output 1
  pixels2.SetPixelColor(0, RgbwColor(0, 0, 255, 0));  // Blue - Output 2
  pixels1.Show();
  pixels2.Show();
  Serial.println("Test 3: Blue on both outputs");
  delay(1000);
  
  // Test 4: White pattern
  int maxPixels1 = (config.numPixelsOutput1 < 5) ? config.numPixelsOutput1 : 5;
  int maxPixels2 = (config.numPixelsOutput2 < 5) ? config.numPixelsOutput2 : 5;
  for(int i = 0; i < maxPixels1; i++) {
    pixels1.SetPixelColor(i, RgbwColor(0, 0, 0, 128));  // Dim white
  }
  for(int i = 0; i < maxPixels2; i++) {
    pixels2.SetPixelColor(i, RgbwColor(0, 0, 0, 128));  // Dim white
  }
  pixels1.Show();
  pixels2.Show();
  Serial.println("Test 4: White pattern on both outputs");
  delay(2000);
  
  pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
  pixels2.ClearTo(RgbwColor(0, 0, 0, 0));
  pixels1.Show();
  pixels2.Show();
  Serial.println("LED startup test complete");
  yield();  // Reset watchdog
  
  // Initialize Ethernet
  Serial.println("Starting Ethernet initialization...");
  initEthernet();
  yield();  // Reset watchdog
  
  // Wait for Ethernet connection
  int attempts = 0;
  Serial.print("Connecting");
  while (!eth_connected && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
    yield();  // Reset watchdog during connection attempts
  }
  Serial.println();
  
  if (!eth_connected) {
    Serial.println("\n*** ETHERNET CONNECTION TIMEOUT ***");
    Serial.println("Troubleshooting steps:");
    Serial.println("1. Check Ethernet cable connection");
    Serial.println("2. Verify router/switch is powered on");
    Serial.println("3. Check if DHCP is enabled on your router");
    Serial.println("4. Try a different Ethernet cable");
    Serial.println("5. Check power supply (ESP32-ETH01 needs stable 5V)");
  }
  
  if (eth_connected) {
    Serial.println("\n*** ETHERNET CONNECTED SUCCESSFULLY ***");
    
    // Initialize mDNS
    initMDNS();
    
    // Initialize UDP discovery (for finding DHCP-assigned IPs across VLANs)
    initDiscovery();
    
    // Initialize E1.31 receiver
    initE131();
    
    // Initialize web server
    initWebServer();
    
    Serial.println("\n=== SYSTEM INITIALIZATION COMPLETE ===");
    Serial.println("Device: E1.31 RGBW Pixel Decoder");
    Serial.println("Hardware: ESP32-ETH01 V1.4");
    Serial.println("Firmware: v2.1 - Modular Architecture");
    Serial.println();
    Serial.println("Network Information:");
    Serial.printf("  Hostname: %s.local\n", config.hostname);
    Serial.printf("  IP Address: %s\n", ETH.localIP().toString().c_str());
    Serial.printf("  MAC Address: %s\n", ETH.macAddress().c_str());
    Serial.println();
    Serial.println("E1.31 Configuration:");
    Serial.printf("  Universe: %d\n", config.universe);
    Serial.printf("  Output 1 (Pin 2): %d RGBW pixels\n", config.numPixelsOutput1);
    Serial.printf("  Output 2 (Pin 4): %d RGBW pixels\n", config.numPixelsOutput2);
    Serial.printf("  Total Pixels: %d\n", config.numPixelsOutput1 + config.numPixelsOutput2);
    Serial.printf("  Brightness: %d\n", config.brightness);
    Serial.printf("  Listening Port: 5568\n");
    Serial.println();
    Serial.println("Services:");
    Serial.printf("  Web Interface: http://%s.local (or http://%s)\n", config.hostname, ETH.localIP().toString().c_str());
    Serial.printf("  E1.31 Receiver: Active\n");
    Serial.println();
    Serial.println(">>> READY TO RECEIVE E1.31 DATA <<<");
    Serial.println("=====================================");
  } else {
    Serial.println("\n*** ETHERNET CONNECTION FAILED ***");
    Serial.println("Check cable connection and network settings");
    Serial.println("Device will continue attempting to connect...");
  }
}

void loop() {
  // Process E1.31 data from library buffer
  processE131Data();

  // Respond to UDP discovery requests
  processDiscovery();
  
  // Check for serial commands
  processSerialCommands();
  
  // Main loop - keep it fast for LED updates
  yield();
  
  // Optional: Add watchdog or health checks here
  static unsigned long lastHeartbeat = 0;
  if (millis() - lastHeartbeat > 60000) {  // Reduced frequency
    lastHeartbeat = millis();
    Serial.printf("[SYSTEM] E1.31 packets: %lu\n", packetCount);
    
    // Check if we're receiving data
    if (packetCount > 0 && (millis() - lastPacketTime) > 10000) {
      Serial.println("[WARNING] No E1.31 data received for 10+ seconds");
    }
  }
}
