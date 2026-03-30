#ifndef NETWORK_H
#define NETWORK_H

#include <Arduino.h>
#include <WiFi.h>
#include <ETH.h>
#include <ESPmDNS.h>

// External reference to connection status
extern bool eth_connected;

// Network functions
void WiFiEvent(WiFiEvent_t event);
void initEthernet();
void initMDNS();

#endif // NETWORK_H

