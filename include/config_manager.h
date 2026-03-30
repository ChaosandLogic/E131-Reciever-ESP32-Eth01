#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include "config.h"

// Configuration management functions
void loadConfig();
void saveConfig();
void resetToDefaults();

// External reference to the global config
extern DeviceConfig config;

#endif // CONFIG_MANAGER_H

