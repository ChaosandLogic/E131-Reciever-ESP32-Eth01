#include "webserver.h"
#include "config_manager.h"
#include "led_control.h"
#include "e131_handler.h"
#include "discovery.h"
#include <ETH.h>
#include <ESP.h>
#include <Arduino.h>
#include <WiFi.h>

AsyncWebServer server(80);

void initWebServer() {
  // Serve configuration page
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    String html = "<!DOCTYPE html><html><head><title>E1.31 RGBW Decoder</title>";
    html += "<style>";
    html += "body { font-family: Arial; margin: 40px; background: #f5f5f5; }";
    html += ".container { background: white; padding: 30px; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); }";
    html += "h1 { color: #333; border-bottom: 2px solid #007bff; padding-bottom: 10px; }";
    html += ".form-group { margin: 15px 0; }";
    html += "label { display: block; margin-bottom: 5px; font-weight: bold; color: #555; }";
    html += "input, select { width: 100%; padding: 10px; border: 1px solid #ddd; border-radius: 5px; font-size: 16px; }";
    html += "button { background: #007bff; color: white; padding: 12px 30px; border: none; border-radius: 5px; cursor: pointer; font-size: 16px; margin: 10px 5px; }";
    html += "button:hover { background: #0056b3; }";
    html += ".status { padding: 10px; margin: 10px 0; border-radius: 5px; }";
    html += ".status.connected { background: #d4edda; color: #155724; border: 1px solid #c3e6cb; }";
    html += ".status.disconnected { background: #f8d7da; color: #721c24; border: 1px solid #f5c6cb; }";
    html += ".info-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 20px; margin: 20px 0; }";
    html += ".info-box { background: #f8f9fa; padding: 15px; border-radius: 5px; border-left: 4px solid #007bff; }";
    html += "</style></head><body>";
    html += "<div class=\"container\">";
    html += "<h1>E1.31 RGBW Pixel Decoder</h1>";
    html += "<div class=\"status connected\">";
    html += "<strong>Status:</strong> Connected and receiving E1.31 data";
    html += "</div>";
    html += "<div class=\"info-grid\">";
    html += "<div class=\"info-box\">";
    html += "<strong>Current IP:</strong> " + ETH.localIP().toString() + "<br>";
    html += "<strong>Hostname:</strong> " + String(config.hostname) + ".local<br>";
    html += "<strong>MAC Address:</strong> " + ETH.macAddress();
    html += "</div>";
    html += "<div class=\"info-box\">";
    html += "<strong>Universe:</strong> " + String(config.universe) + "<br>";
    html += "<strong>Output 1 (Pin 2):</strong> " + String(config.numPixelsOutput1) + " pixels<br>";
    html += "<strong>Output 2 (Pin 4):</strong> " + String(config.numPixelsOutput2) + " pixels<br>";
    html += "<strong>Total Pixels:</strong> " + String(config.numPixelsOutput1 + config.numPixelsOutput2) + "<br>";
    html += "<strong>E1.31 Packets:</strong> " + String(packetCount);
    html += "</div></div>";
    html += "<form id=\"config-form\">";
    html += "<h2>Network Configuration</h2>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"hostname\">Hostname (for mDNS):</label>";
    html += "<input type=\"text\" id=\"hostname\" value=\"" + String(config.hostname) + "\" maxlength=\"31\" pattern=\"[a-zA-Z0-9-]+\">";
    html += "<p style=\"font-size:12px;color:#666;\">Access device at: http://" + String(config.hostname) + ".local (letters, numbers, and hyphens only)</p>";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label><input type=\"checkbox\" id=\"dhcp\"" + String(config.dhcp ? " checked" : "") + "> Use DHCP</label>";
    html += "</div>";
    html += "<div id=\"static-config\" style=\"" + String(config.dhcp ? "display:none" : "") + "\">";
    html += "<div class=\"form-group\">";
    html += "<label for=\"ip\">IP Address:</label>";
    html += "<input type=\"text\" id=\"ip\" value=\"" + config.ip.toString() + "\">";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"gateway\">Gateway:</label>";
    html += "<input type=\"text\" id=\"gateway\" value=\"" + config.gateway.toString() + "\">";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"subnet\">Subnet Mask:</label>";
    html += "<input type=\"text\" id=\"subnet\" value=\"" + config.subnet.toString() + "\">";
    html += "</div></div>";
    html += "<h2>E1.31 Configuration</h2>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"universe\">Universe (1-63999):</label>";
    html += "<input type=\"number\" id=\"universe\" value=\"" + String(config.universe) + "\" min=\"1\" max=\"63999\">";
    html += "</div>";
    html += "<h2>Pixel Output Configuration</h2>";
    html += "<p style=\"font-size:14px;color:#666;margin-bottom:15px;\">Configure how many pixels are connected to each output. Pixels are distributed sequentially from the E1.31 data stream.</p>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"pixelsOutput1\">Output 1 Pixels (Pin 2, 0-170):</label>";
    html += "<input type=\"number\" id=\"pixelsOutput1\" value=\"" + String(config.numPixelsOutput1) + "\" min=\"0\" max=\"170\">";
    html += "<p style=\"font-size:12px;color:#666;\">First N pixels from E1.31 data (channels 1-" + String(config.numPixelsOutput1 * 4) + ")</p>";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"pixelsOutput2\">Output 2 Pixels (Pin 4, 0-170):</label>";
    html += "<input type=\"number\" id=\"pixelsOutput2\" value=\"" + String(config.numPixelsOutput2) + "\" min=\"0\" max=\"170\">";
    html += "<p style=\"font-size:12px;color:#666;\">Next M pixels from E1.31 data (channels " + String(config.numPixelsOutput1 * 4 + 1) + "-" + String((config.numPixelsOutput1 + config.numPixelsOutput2) * 4) + ")</p>";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<p style=\"font-size:13px;color:#333;background:#f0f0f0;padding:10px;border-radius:5px;\"><strong>Total:</strong> " + String(config.numPixelsOutput1 + config.numPixelsOutput2) + " pixels using " + String((config.numPixelsOutput1 + config.numPixelsOutput2) * 4) + " DMX channels (RGBW)</p>";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"brightness\">Brightness (1-255):</label>";
    html += "<input type=\"number\" id=\"brightness\" value=\"" + String(config.brightness) + "\" min=\"1\" max=\"255\">";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"colorOrder\">LED Color Order:</label>";
    html += "<select id=\"colorOrder\">";
    html += "<option value=\"0\"" + String(config.colorOrder == 0 ? " selected" : "") + ">RGB</option>";
    html += "<option value=\"1\"" + String(config.colorOrder == 1 ? " selected" : "") + ">RBG</option>";
    html += "<option value=\"2\"" + String(config.colorOrder == 2 ? " selected" : "") + ">GRB</option>";
    html += "<option value=\"3\"" + String(config.colorOrder == 3 ? " selected" : "") + ">GBR</option>";
    html += "<option value=\"4\"" + String(config.colorOrder == 4 ? " selected" : "") + ">BRG</option>";
    html += "<option value=\"5\"" + String(config.colorOrder == 5 ? " selected" : "") + ">BGR</option>";
    html += "</select>";
    html += "</div>";
    html += "<h2>Device Discovery (UDP)</h2>";
    html += "<p style=\"font-size:12px;color:#666;margin-top:-5px;\">mDNS/broadcast may not work across VLANs. Use discovery to query devices and display their DHCP IP.</p>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"fromIp\">From IP (optional; leave blank for local /24 scan)</label>";
    html += "<input type=\"text\" id=\"fromIp\" value=\"\">";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"toIp\">To IP (optional; used with From IP)</label>";
    html += "<input type=\"text\" id=\"toIp\" value=\"\">";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"listenMs\">Listen time (ms)</label>";
    html += "<input type=\"number\" id=\"listenMs\" value=\"2000\" min=\"200\" max=\"10000\">";
    html += "</div>";
    html += "<div class=\"form-group\">";
    html += "<label for=\"maxTargets\">Max targets</label>";
    html += "<input type=\"number\" id=\"maxTargets\" value=\"512\" min=\"1\" max=\"5000\">";
    html += "</div>";
    html += "<button type=\"button\" onclick=\"discoverDevices()\">Discover Devices</button>";
    html += "<pre id=\"discover-output\" style=\"background:#0b0b0b;color:#25ff6a;padding:12px;border-radius:8px;max-height:260px;overflow:auto;\">Click \"Discover Devices\" to begin.</pre>";
    html += "<button type=\"submit\">Save Configuration</button>";
    html += "<button type=\"button\" onclick=\"testPixels()\">Test Pixels</button>";
    html += "<button type=\"button\" onclick=\"reboot()\">Reboot Device</button>";
    html += "</form></div>";
    html += "<script>";
    html += "document.getElementById('dhcp').addEventListener('change', function() {";
    html += "document.getElementById('static-config').style.display = this.checked ? 'none' : 'block';";
    html += "});";
    html += "document.getElementById('config-form').addEventListener('submit', function(e) {";
    html += "e.preventDefault();";
    html += "const formData = new FormData();";
    html += "formData.append('hostname', document.getElementById('hostname').value);";
    html += "formData.append('dhcp', document.getElementById('dhcp').checked);";
    html += "formData.append('ip', document.getElementById('ip').value);";
    html += "formData.append('gateway', document.getElementById('gateway').value);";
    html += "formData.append('subnet', document.getElementById('subnet').value);";
    html += "formData.append('universe', document.getElementById('universe').value);";
    html += "formData.append('pixelsOutput1', document.getElementById('pixelsOutput1').value);";
    html += "formData.append('pixelsOutput2', document.getElementById('pixelsOutput2').value);";
    html += "formData.append('brightness', document.getElementById('brightness').value);";
    html += "formData.append('colorOrder', document.getElementById('colorOrder').value);";
    html += "fetch('/config', { method: 'POST', body: formData })";
    html += ".then(response => {";
    html += "if (response.ok) {";
    html += "alert('Configuration saved successfully!'); location.reload();";
    html += "} else { alert('Error saving configuration'); }";
    html += "});";
    html += "});";
    html += "function testPixels() {";
    html += "fetch('/test', { method: 'POST' })";
    html += ".then(response => { if (response.ok) alert('Test pattern sent to pixels'); });";
    html += "}";
    html += "function reboot() {";
    html += "if (confirm('Are you sure you want to reboot the device?')) {";
    html += "fetch('/reboot', { method: 'POST' })";
    html += ".then(() => { alert('Device rebooting...'); });";
    html += "}}";
    html += "function discoverDevices() {";
    html += "const fromIp = document.getElementById('fromIp').value.trim();";
    html += "const toIp = document.getElementById('toIp').value.trim();";
    html += "const listenMs = document.getElementById('listenMs').value;";
    html += "const maxTargets = document.getElementById('maxTargets').value;";
    html += "document.getElementById('discover-output').textContent = 'Scanning...';";
    html += "const formData = new FormData();";
    html += "formData.append('fromIp', fromIp);";
    html += "formData.append('toIp', toIp);";
    html += "formData.append('listenMs', listenMs);";
    html += "formData.append('maxTargets', maxTargets);";
    html += "fetch('/discover', { method: 'POST', body: formData })";
    html += ".then(r => r.text())";
    html += ".then(t => { document.getElementById('discover-output').textContent = t; });";
    html += "}";
    html += "</script></body></html>";
    
    request->send(200, "text/html", html);
  });
  
  // Handle configuration updates
  server.on("/config", HTTP_POST, [](AsyncWebServerRequest *request){
    bool needsLEDReinit = false;
    bool needsReboot = false;
    
    // Check if hostname changed (requires reboot for mDNS)
    if (request->hasParam("hostname", true)) {
      String newHostname = request->getParam("hostname", true)->value();
      newHostname.trim();
      if (newHostname.length() > 0 && newHostname.length() < HOSTNAME_MAX_LENGTH) {
        if (strcmp(config.hostname, newHostname.c_str()) != 0) {
          strncpy(config.hostname, newHostname.c_str(), HOSTNAME_MAX_LENGTH - 1);
          config.hostname[HOSTNAME_MAX_LENGTH - 1] = '\0';
          needsReboot = true;
          Serial.printf("Hostname changed to: %s (reboot required)\n", config.hostname);
        }
      }
    }
    
    if (request->hasParam("dhcp", true)) {
      config.dhcp = request->getParam("dhcp", true)->value() == "true";
    }
    if (request->hasParam("ip", true)) {
      config.ip.fromString(request->getParam("ip", true)->value());
    }
    if (request->hasParam("gateway", true)) {
      config.gateway.fromString(request->getParam("gateway", true)->value());
    }
    if (request->hasParam("subnet", true)) {
      config.subnet.fromString(request->getParam("subnet", true)->value());
    }
    if (request->hasParam("universe", true)) {
      config.universe = request->getParam("universe", true)->value().toInt();
    }
    if (request->hasParam("pixelsOutput1", true)) {
      int newPixels = request->getParam("pixelsOutput1", true)->value().toInt();
      if (newPixels != config.numPixelsOutput1) {
        config.numPixelsOutput1 = newPixels;
        needsLEDReinit = true;
      }
    }
    if (request->hasParam("pixelsOutput2", true)) {
      int newPixels = request->getParam("pixelsOutput2", true)->value().toInt();
      if (newPixels != config.numPixelsOutput2) {
        config.numPixelsOutput2 = newPixels;
        needsLEDReinit = true;
      }
    }
    if (request->hasParam("brightness", true)) {
      config.brightness = request->getParam("brightness", true)->value().toInt();
      // NeoPixelBus doesn't have setBrightness - brightness is applied during color setting
    }
    if (request->hasParam("colorOrder", true)) {
      int newColorOrder = request->getParam("colorOrder", true)->value().toInt();
      if (newColorOrder != config.colorOrder) {
        config.colorOrder = (ColorOrder)newColorOrder;
        needsLEDReinit = true;
      }
    }
    
    saveConfig();
    
    // Reinitialize LEDs if pixel count or color order changed
    if (needsLEDReinit) {
      Serial.println("Reinitializing LEDs due to configuration change...");
      initializeLEDs();
      Serial.println("LED reinitialization complete");
    }
    
    // Handle reboot if hostname changed
    if (needsReboot) {
      request->send(200, "text/plain", "Configuration saved! Device will reboot to apply hostname change...");
      delay(2000);
      ESP.restart();
    } else {
      request->send(200, "text/plain", "Configuration saved successfully!");
    }
  });

  // UDP discovery endpoint (for finding devices + their current IPs)
  server.on("/discover", HTTP_POST, [](AsyncWebServerRequest *request){
    String fromIp = "";
    String toIp = "";
    uint32_t listenMs = 2000;
    uint16_t maxTargets = 512;

    if (request->hasParam("fromIp", true)) {
      fromIp = request->getParam("fromIp", true)->value();
      fromIp.trim();
    }
    if (request->hasParam("toIp", true)) {
      toIp = request->getParam("toIp", true)->value();
      toIp.trim();
    }
    if (request->hasParam("listenMs", true)) {
      listenMs = request->getParam("listenMs", true)->value().toInt();
      if (listenMs < 200) listenMs = 200;
      if (listenMs > 10000) listenMs = 10000;
    }
    if (request->hasParam("maxTargets", true)) {
      maxTargets = request->getParam("maxTargets", true)->value().toInt();
      if (maxTargets < 1) maxTargets = 1;
      if (maxTargets > 5000) maxTargets = 5000;
    }

    // Empty inputs mean: auto local /24 scan.
    if (fromIp.length() == 0) fromIp = "0.0.0.0";
    if (toIp.length() == 0) toIp = "0.0.0.0";

    String result = scanAndCollect(fromIp, toIp, listenMs, maxTargets);
    request->send(200, "text/plain", result);
  });
  
  // Test pixels endpoint
  server.on("/test", HTTP_POST, [](AsyncWebServerRequest *request){
    // Create a simple RGBW test pattern with color order applied for both outputs
    float brightnessScale = config.brightness / 255.0f;
    
    // Test Output 1
    for (int i = 0; i < config.numPixelsOutput1; i++) {
      uint8_t r = 0, g = 0, b = 0, w = 0;
      
      // Set source colors
      if (i % 4 == 0) r = 255;      // Red
      else if (i % 4 == 1) g = 255; // Green
      else if (i % 4 == 2) b = 255; // Blue
      else w = 255;                 // White
      
      // Apply color order mapping
      uint8_t red, green, blue, white;
      applyColorOrder(r, g, b, w, red, green, blue, white);
      
      // Apply brightness
      red = (uint8_t)(red * brightnessScale);
      green = (uint8_t)(green * brightnessScale);
      blue = (uint8_t)(blue * brightnessScale);
      white = (uint8_t)(white * brightnessScale);
      
      pixels1.SetPixelColor(i, RgbwColor(red, green, blue, white));
    }
    
    // Test Output 2
    for (int i = 0; i < config.numPixelsOutput2; i++) {
      uint8_t r = 0, g = 0, b = 0, w = 0;
      
      // Set source colors (continue pattern from output 1)
      int patternIndex = (config.numPixelsOutput1 + i) % 4;
      if (patternIndex == 0) r = 255;      // Red
      else if (patternIndex == 1) g = 255; // Green
      else if (patternIndex == 2) b = 255; // Blue
      else w = 255;                        // White
      
      // Apply color order mapping
      uint8_t red, green, blue, white;
      applyColorOrder(r, g, b, w, red, green, blue, white);
      
      // Apply brightness
      red = (uint8_t)(red * brightnessScale);
      green = (uint8_t)(green * brightnessScale);
      blue = (uint8_t)(blue * brightnessScale);
      white = (uint8_t)(white * brightnessScale);
      
      pixels2.SetPixelColor(i, RgbwColor(red, green, blue, white));
    }
    
    pixels1.Show();
    pixels2.Show();
    
    // Turn off after 2 seconds
    delay(2000);
    pixels1.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels2.ClearTo(RgbwColor(0, 0, 0, 0));
    pixels1.Show();
    pixels2.Show();
    
    request->send(200, "text/plain", "Test completed");
  });
  
  // Reboot endpoint
  server.on("/reboot", HTTP_POST, [](AsyncWebServerRequest *request){
    request->send(200, "text/plain", "Rebooting...");
    delay(1000);
    ESP.restart();
  });
  
  server.begin();
  Serial.println("Web server started");
}

