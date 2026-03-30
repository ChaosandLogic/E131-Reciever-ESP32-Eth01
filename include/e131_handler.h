#ifndef E131_HANDLER_H
#define E131_HANDLER_H

#include <Arduino.h>
#include <ESPAsyncE131.h>

// E1.31 Configuration
#define E131_UNIVERSE_COUNT 1

// External reference to E1.31 object and statistics
extern ESPAsyncE131 e131;
extern unsigned long packetCount;
extern unsigned long lastPacketTime;
extern unsigned long validE131Packets;
extern unsigned long wrongUniversePackets;
extern unsigned long invalidPackets;
extern bool debugMode;

// Smart update statistics
unsigned long getActualLEDUpdates();
unsigned long getSkippedLEDUpdates();
float getLEDUpdateEfficiency();

// E1.31 functions
void initE131();
void processE131Data();

#endif // E131_HANDLER_H

