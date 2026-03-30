#ifndef WEB_SERVER_INIT_H
#define WEB_SERVER_INIT_H

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>

// External reference to web server
extern AsyncWebServer server;

// Web server functions
void initWebServer();

#endif // WEB_SERVER_INIT_H

