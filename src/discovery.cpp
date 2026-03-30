#include <Arduino.h>
#include <WiFiUdp.h>
#include <ETH.h>
#include <cstring>
#include <esp_system.h>

#include "discovery.h"
#include "config.h"
#include "config_manager.h"
#include "network.h"

static WiFiUDP discoveryUdp;
static bool discoveryActive = false;
static bool discoveryScanInProgress = false;

static uint64_t lastReqId = 0;
static unsigned long lastReqIdMs = 0;
static unsigned long lastResponseMs = 0;

static bool parseHexU64(const String& hexStr, uint64_t& out) {
  // Accept only [0-9a-fA-F], no 0x prefix.
  if (hexStr.length() == 0 || hexStr.length() > 16) return false;

  uint64_t value = 0;
  for (size_t i = 0; i < hexStr.length(); i++) {
    char c = hexStr[i];
    uint8_t digit;
    if (c >= '0' && c <= '9') digit = c - '0';
    else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
    else return false;

    value = (value << 4) | digit;
  }

  out = value;
  return true;
}

void initDiscovery() {
  if (discoveryActive) return;

  if (discoveryUdp.begin(E131_DISCOVERY_PORT)) {
    discoveryActive = true;
    Serial.printf("[DISCOVERY] UDP listener started on port %u\n", (unsigned)E131_DISCOVERY_PORT);
  } else {
    Serial.println("[DISCOVERY] ERROR: Failed to start UDP listener");
  }
}

void processDiscovery() {
  if (!discoveryActive) return;
  if (!eth_connected) return;

  int packetSize = discoveryUdp.parsePacket();
  if (packetSize <= 0) return;

  // Requests are tiny ASCII strings; keep a hard cap.
  if (packetSize > 300) {
    // Drain packet
    while (discoveryUdp.available()) {
      discoveryUdp.read();
    }
    return;
  }

  char buf[301];
  int len = discoveryUdp.read(buf, min(packetSize, (int)sizeof(buf) - 1));
  if (len <= 0) return;
  buf[len] = '\0';

  String payload(buf);
  payload.trim();

  if (!payload.startsWith(E131_DISCOVERY_MAGIC)) return;

  // Ignore discovery *responses*; the response payload also starts with the
  // same magic, but it contains "|mac=" and should not trigger another response.
  if (payload.indexOf("|mac=") >= 0) {
    return;
  }

  const String reqTag = String("|reqId=");
  int reqPos = payload.indexOf(reqTag);
  if (reqPos < 0) return;

  String reqIdStr = payload.substring(reqPos + reqTag.length());
  // If the client ever appends extra fields, only parse until the next '|'
  int nextSep = reqIdStr.indexOf('|');
  if (nextSep >= 0) reqIdStr = reqIdStr.substring(0, nextSep);
  reqIdStr.trim();

  uint64_t reqId = 0;
  if (!parseHexU64(reqIdStr, reqId)) return;

  const unsigned long nowMs = millis();

  // Avoid responding multiple times to the same scan request id.
  if (reqId == lastReqId && (nowMs - lastReqIdMs) <= E131_DISCOVERY_REQ_DEDUP_WINDOW_MS) {
    return;
  }

  // Rate limit responses to keep the network calm.
  if ((nowMs - lastResponseMs) < E131_DISCOVERY_MIN_RESP_INTERVAL_MS) {
    return;
  }

  lastReqId = reqId;
  lastReqIdMs = nowMs;
  lastResponseMs = nowMs;

  IPAddress remoteIp = discoveryUdp.remoteIP();
  uint16_t remotePort = discoveryUdp.remotePort();

  char reqIdHex[17];
  snprintf(reqIdHex, sizeof(reqIdHex), "%016llx", (unsigned long long)reqId);

  // Ensure hostname is null-terminated even if EEPROM contains older/corrupt data.
  char hostnameBuf[HOSTNAME_MAX_LENGTH];
  strncpy(hostnameBuf, config.hostname, HOSTNAME_MAX_LENGTH - 1);
  hostnameBuf[HOSTNAME_MAX_LENGTH - 1] = '\0';

  String mac = ETH.macAddress();
  String ip = ETH.localIP().toString();

  char resp[300];
  snprintf(
      resp, sizeof(resp),
      "%s|reqId=%s|mac=%s|ip=%s|hostname=%s|dhcp=%u",
      E131_DISCOVERY_MAGIC,
      reqIdHex,
      mac.c_str(),
      ip.c_str(),
      hostnameBuf,
      config.dhcp ? 1u : 0u
  );

  discoveryUdp.beginPacket(remoteIp, remotePort);
  discoveryUdp.write((const uint8_t*)resp, strlen(resp));
  discoveryUdp.endPacket();
}

static bool parseIpToUInt32(const String& ipStr, uint32_t& out) {
  IPAddress ip;
  if (!ip.fromString(ipStr)) return false;
  out = (uint32_t)ip;
  return true;
}

static IPAddress uint32ToIp(uint32_t ipU32) {
  return IPAddress(ipU32);
}

static uint32_t getLocalIPv4U32() {
  return (uint32_t)ETH.localIP();
}

String scanAndCollect(const String& fromIp, const String& toIp, uint32_t listenMs, uint16_t maxTargets) {
  if (!discoveryActive) initDiscovery();
  if (!eth_connected) return String("Device not connected to Ethernet.\n");

  discoveryScanInProgress = true;

  // Generate a per-scan request id.
  uint64_t reqId = ((uint64_t)esp_random() << 32) | (uint64_t)esp_random();
  char reqIdHex[17];
  snprintf(reqIdHex, sizeof(reqIdHex), "%016llx", (unsigned long long)reqId);

  char requestPayload[64];
  snprintf(requestPayload, sizeof(requestPayload), "%s|reqId=%s", E131_DISCOVERY_MAGIC, reqIdHex);

  // Where we accumulate output.
  String output;
  output += "mac\tip\thostname\tdhcp\n";

  // Dedupe storage (small fixed table).
  const uint16_t MAX_FOUND = 16;
  String foundMacs[MAX_FOUND];
  uint16_t foundCount = 0;

  auto handleResponseText = [&](const char* txt) {
    if (txt == nullptr) return;
    if (strncmp(txt, E131_DISCOVERY_MAGIC, strlen(E131_DISCOVERY_MAGIC)) != 0) return;

    // Must be a response.
    const char* macPos = strstr(txt, "|mac=");
    if (!macPos) return;

    // Require matching reqId.
    const char* reqPos = strstr(txt, "|reqId=");
    if (!reqPos) return;
    reqPos += strlen("|reqId=");
    char recvReqHex[17];
    // reqId ends at next '|'
    size_t i = 0;
    while (reqPos[i] != '\0' && reqPos[i] != '|' && i < sizeof(recvReqHex) - 1) {
      recvReqHex[i] = reqPos[i];
      i++;
    }
    recvReqHex[i] = '\0';
    if (strcmp(recvReqHex, reqIdHex) != 0) return;

    // Extract fields.
    auto extractField = [&](const char* key) -> String {
      String result;
      const char* p = strstr(txt, key);
      if (!p) return result;
      p += strlen(key);
      // field ends at next '|', or string end
      const char* end = strchr(p, '|');
      if (!end) end = p + strlen(p);
      size_t n = (size_t)(end - p);
      result.reserve(n);
      for (size_t k = 0; k < n; k++) result += p[k];
      return result;
    };

    String mac = extractField("|mac=");
    String ip = extractField("|ip=");
    String hostname = extractField("|hostname=");
    String dhcpStr = extractField("|dhcp=");

    mac.trim();
    ip.trim();
    hostname.trim();
    dhcpStr.trim();

    if (mac.length() == 0) return;

    // Dedupe by MAC.
    for (uint16_t i = 0; i < foundCount; i++) {
      if (foundMacs[i] == mac) return;
    }
    if (foundCount >= MAX_FOUND) return;

    foundMacs[foundCount++] = mac;
    output += mac + "\t" + ip + "\t" + hostname + "\t" + dhcpStr + "\n";
  };

  const uint32_t scanStartMs = millis();
  const uint32_t scanDeadlineMs = scanStartMs + listenMs;

  auto receiveAvailable = [&]() {
    while (discoveryUdp.parsePacket() > 0) {
      char buf[320];
      int len = discoveryUdp.read(buf, sizeof(buf) - 1);
      if (len <= 0) return;
      buf[len] = '\0';
      handleResponseText(buf);
    }
  };

  // Decide scan targets.
  bool doLocal24 = true;
  uint32_t fromU32 = 0;
  uint32_t toU32 = 0;

  if (fromIp.length() > 0 && toIp.length() > 0 && fromIp != "0.0.0.0" && toIp != "0.0.0.0") {
    if (parseIpToUInt32(fromIp, fromU32) && parseIpToUInt32(toIp, toU32)) {
      doLocal24 = false;
    }
  }

  uint32_t localU32 = getLocalIPv4U32();

  // Scan loop.
  if (doLocal24) {
    // /24 clamp using the first 3 octets.
    String localStr = ETH.localIP().toString();
    unsigned int a = 0, b = 0, c = 0, d = 0;
    if (sscanf(localStr.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d) != 4) {
      discoveryScanInProgress = false;
      return String("Failed to parse local IP for local scan.\n");
    }

    for (uint16_t last = 1; last <= 254; last++) {
      if ((uint32_t)millis() >= scanDeadlineMs) break;
      if (last == d) continue;  // skip self

      IPAddress target((uint8_t)a, (uint8_t)b, (uint8_t)c, (uint8_t)last);

      discoveryUdp.beginPacket(target, E131_DISCOVERY_PORT);
      discoveryUdp.write((const uint8_t*)requestPayload, strlen(requestPayload));
      discoveryUdp.endPacket();

      // Poll for replies briefly to reduce UDP buffer loss.
      const uint32_t pollUntil = millis() + 10;
      while ((uint32_t)millis() < pollUntil) {
        receiveAvailable();
        delay(0);
      }
    }
  } else {
    if (fromU32 > toU32) {
      uint32_t tmp = fromU32;
      fromU32 = toU32;
      toU32 = tmp;
    }

    uint16_t sentCount = 0;
    for (uint32_t cur = fromU32; cur <= toU32; cur++) {
      if ((uint32_t)millis() >= scanDeadlineMs) break;
      if (cur == localU32) continue;
      if (sentCount >= maxTargets) break;

      IPAddress target = uint32ToIp(cur);

      discoveryUdp.beginPacket(target, E131_DISCOVERY_PORT);
      discoveryUdp.write((const uint8_t*)requestPayload, strlen(requestPayload));
      discoveryUdp.endPacket();
      sentCount++;

      const uint32_t pollUntil = millis() + 10;
      while ((uint32_t)millis() < pollUntil) {
        receiveAvailable();
        delay(0);
      }
    }
  }

  // Final drain until deadline.
  while ((uint32_t)millis() < scanDeadlineMs) {
    receiveAvailable();
    delay(0);
  }

  discoveryScanInProgress = false;
  if (foundCount == 0) return output + "No devices responded.\n";
  return output;
}

