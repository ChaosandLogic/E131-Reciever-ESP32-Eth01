#include "network.h"
#include "config_manager.h"

bool eth_connected = false;

void WiFiEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_ETH_START: {
      Serial.println("ETH Started");
      // Set hostname from config
      String hostnameStr = String(config.hostname);
      ETH.setHostname(hostnameStr.c_str());
      break;
    }
    case ARDUINO_EVENT_ETH_CONNECTED:
      Serial.println("ETH Connected");
      break;
    case ARDUINO_EVENT_ETH_GOT_IP:
      Serial.println("\n=== ETHERNET CONNECTION ESTABLISHED ===");
      Serial.print("MAC Address: ");
      Serial.println(ETH.macAddress());
      Serial.print("IP Address: ");
      Serial.println(ETH.localIP());
      Serial.print("Subnet Mask: ");
      Serial.println(ETH.subnetMask());
      Serial.print("Gateway: ");
      Serial.println(ETH.gatewayIP());
      Serial.print("DNS: ");
      Serial.println(ETH.dnsIP());
      Serial.print("Link Speed: ");
      Serial.print(ETH.linkSpeed());
      Serial.println(" Mbps");
      Serial.print("Full Duplex: ");
      Serial.println(ETH.fullDuplex() ? "Yes" : "No");
      Serial.println("========================================");
      Serial.println();
      Serial.printf(">>> Web interface available at: http://%s.local (or http://%s)\n", config.hostname, ETH.localIP().toString().c_str());
      Serial.println(">>> E1.31 receiver listening on port 5568");
      Serial.println();
      eth_connected = true;
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      Serial.println("ETH Disconnected");
      eth_connected = false;
      break;
    case ARDUINO_EVENT_ETH_STOP:
      Serial.println("ETH Stopped");
      eth_connected = false;
      break;
    default:
      break;
  }
}

void initMDNS() {
  // Initialize mDNS
  if (MDNS.begin(config.hostname)) {
    Serial.printf("[mDNS] Responder started: %s.local\n", config.hostname);
    
    // Add service to MDNS-SD
    MDNS.addService("http", "tcp", 80);
    MDNS.addService("e131", "udp", 5568);
    
    Serial.printf("[mDNS] Services advertised:\n");
    Serial.printf("  - HTTP: http://%s.local\n", config.hostname);
    Serial.printf("  - E1.31: %s.local:5568\n", config.hostname);
  } else {
    Serial.println("[mDNS] ERROR: Failed to start mDNS responder!");
  }
}

void initEthernet() {
  WiFi.onEvent(WiFiEvent);
  
  Serial.println("\n=== INITIALIZING ETHERNET ===");
  Serial.printf("Hostname: %s.local\n", config.hostname);
  if (config.dhcp) {
    Serial.println("Network Mode: DHCP (automatic IP assignment)");
  } else {
    Serial.println("Network Mode: Static IP");
    Serial.printf("Static IP: %s\n", config.ip.toString().c_str());
    Serial.printf("Gateway: %s\n", config.gateway.toString().c_str());
    Serial.printf("Subnet: %s\n", config.subnet.toString().c_str());
  }
  
  // Initialize Ethernet with LAN8720 PHY
  ETH.begin(ETH_ADDR, ETH_POWER_PIN, ETH_MDC_PIN, ETH_MDIO_PIN, ETH_TYPE, ETH_CLK_MODE);
  
  if (!config.dhcp) {
    Serial.println("Configuring static IP...");
    ETH.config(config.ip, config.gateway, config.subnet);
  }
  Serial.println("Waiting for Ethernet connection...");
}

