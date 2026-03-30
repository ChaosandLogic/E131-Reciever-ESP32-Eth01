#ifndef CONFIG_H
#define CONFIG_H

#include <IPAddress.h>
#include <cstring>

// Hardware Configuration
#define LED_PIN 2
#define LED_PIN2 4
#define NUM_LEDS_MAX 170  // Maximum RGBW pixels (680 channels / 4)
#define NUM_LEDS_MAX_PER_OUTPUT 170  // Maximum per output

// E1.31 Configuration
#define E131_DEFAULT_PORT 5568
#define E131_PACKET_SIZE 638
#define E131_UNIVERSE_COUNT 1
#define DMX_CHANNELS_PER_UNIVERSE 512
#define CHANNELS_PER_RGBW_PIXEL 4

// Network Configuration Defaults
#define DEFAULT_IP_ADDR "192.168.1.100"
#define DEFAULT_GATEWAY_ADDR "192.168.1.1"
#define DEFAULT_SUBNET_ADDR "255.255.255.0"
#define DEFAULT_HOSTNAME "node1"
#define HOSTNAME_MAX_LENGTH 32

// UDP Device Discovery (works better than mDNS on VLAN-isolated networks)
// Request  (ASCII): E131DISC1|reqId=<hex>
// Response (ASCII): E131DISC1|reqId=<hex>|mac=<xx:xx:xx:xx:xx:xx>|ip=<a.b.c.d>|hostname=<name>|dhcp=<0|1>
// The client sends one request per candidate IP (unicast). The device replies directly
// so discovery works even when broadcast/mDNS does not cross VLAN boundaries.
#define E131_DISCOVERY_PORT 5569
#define E131_DISCOVERY_MAGIC "E131DISC1"
#define E131_DISCOVERY_MIN_RESP_INTERVAL_MS 250
#define E131_DISCOVERY_REQ_DEDUP_WINDOW_MS 5000

// LED Configuration
#define DEFAULT_BRIGHTNESS 255
#define DEFAULT_NUM_PIXELS_OUTPUT1 36
#define DEFAULT_NUM_PIXELS_OUTPUT2 36
#define DEFAULT_UNIVERSE 1

// LED Color Orders
enum ColorOrder {
    COLOR_ORDER_RGB = 0,
    COLOR_ORDER_RBG = 1,
    COLOR_ORDER_GRB = 2,
    COLOR_ORDER_GBR = 3,
    COLOR_ORDER_BRG = 4,
    COLOR_ORDER_BGR = 5
};

// Configuration Structure
struct DeviceConfig {
    // Network settings
    IPAddress ip;
    IPAddress gateway;
    IPAddress subnet;
    bool dhcp;
    char hostname[HOSTNAME_MAX_LENGTH];  // mDNS hostname (e.g., "node1" for node1.local)
    
    // E1.31 settings
    uint16_t universe;
    uint16_t numPixelsOutput1;  // Number of pixels on output 1 (pin 2)
    uint16_t numPixelsOutput2;  // Number of pixels on output 2 (pin 4)
    uint8_t brightness;
    
    // LED settings
    uint8_t colorOrder;
    
    // Advanced settings
    uint8_t priority;
    bool sequenceCheck;
    uint32_t timeoutMs;
};

// Helper function to create default config (needed because of char array)
inline DeviceConfig createDefaultConfig() {
    DeviceConfig config;
    config.ip = IPAddress(192, 168, 1, 100);
    config.gateway = IPAddress(192, 168, 1, 1);
    config.subnet = IPAddress(255, 255, 255, 0);
    config.dhcp = true;
    strncpy(config.hostname, DEFAULT_HOSTNAME, HOSTNAME_MAX_LENGTH - 1);
    config.hostname[HOSTNAME_MAX_LENGTH - 1] = '\0';
    config.universe = DEFAULT_UNIVERSE;
    config.numPixelsOutput1 = DEFAULT_NUM_PIXELS_OUTPUT1;
    config.numPixelsOutput2 = DEFAULT_NUM_PIXELS_OUTPUT2;
    config.brightness = DEFAULT_BRIGHTNESS;
    config.colorOrder = COLOR_ORDER_GRB;
    config.priority = 100;
    config.sequenceCheck = true;
    config.timeoutMs = 10000;
    return config;
}

#endif // CONFIG_H
