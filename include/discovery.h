#ifndef DISCOVERY_H
#define DISCOVERY_H

// UDP-based device discovery:
// Client -> Device: E131DISC1|reqId=<hex>
// Device -> Client: E131DISC1|reqId=<hex>|mac=<...>|ip=<...>|hostname=<...>|dhcp=<0|1>
void initDiscovery();
void processDiscovery();

// Run a discovery scan from this device and return a text table.
// If fromIp/toIp are invalid (0.0.0.0), scan the local /24 based on the device IP.
// The scan is unicast request/response over E131_DISCOVERY_PORT.
String scanAndCollect(const String& fromIp, const String& toIp, uint32_t listenMs, uint16_t maxTargets);

#endif // DISCOVERY_H

