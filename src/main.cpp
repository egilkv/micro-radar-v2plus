#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFiManager.h>
#include <time.h>

#include "LGFX.h"
#include "WiFiManagerHelpers.h"
#include "ConfigurationWebServer.h"
#include "HttpRequestManager.h"
#include "OpenSkyAuthTokenHandler.h"
#include "AircraftManager.h"
#include "NetworkTask.h"
#include "DrawHelpers.h"

#include "models/Aircraft.h"
#include "models/TrackedAircraft.h"

#include "Screen.h"

const int SIDE_BUTTON_PIN = 8; // NOTE: requires a strap
const int BOOT_BUTTON_PIN = 9;

LGFX tft;
LGFX_Sprite backbuffer(&tft);

WiFiManager wm;
ConfigurationWebServer configServer;
HttpRequestManager http;
OpenSkyAuthTokenHandler authHandler(http);
NetworkTask network(http, authHandler);
AircraftManager aircraftManager(configServer, network, tft);

void setup()
{
  Serial.begin(115200);
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  pinMode(SIDE_BUTTON_PIN, INPUT_PULLUP);
  // delay(1*1000); // avoids immediate serial output being cut off - uncomment if needed

  // initialise LGFX + screen
  tft.init();
  tft.invertDisplay(true);
  pinMode(3, OUTPUT);
  digitalWrite(3, HIGH);

  backbuffer.setColorDepth(8);
  backbuffer.createSprite(SCREEN_SIZE, SCREEN_SIZE);

  // establish WiFi connection
  tft.fillScreen(lgfx::color888(0, 0, 0));
  tft.setTextColor(lgfx::color888(0, 255, 0));
  tft.drawCentreString("Connecting to WiFi...", SCREEN_SIZE / 2, SCREEN_SIZE / 2);

  WiFiManagerHelpers::ConfigureWiFiManager(wm, tft);
  wm.autoConnect(WiFiManagerHelpers::WiFiManagerName);

  // sync time via NTP — estimate timezone from longitude
  double cfgLon = configServer.GetStoredString("longitude").toDouble();
  int utcOffset = (int)round(cfgLon / 15.0) * 3600;
  String tz = "UTC" + String(utcOffset >= 0 ? "-" : "+") + String(abs(utcOffset) / 3600);
  configTzTime(tz.c_str(), "pool.ntp.org", "time.google.com");

  // provide data for background server status reporting
  configServer.statsProvider = [](const String& var) -> String {
    if (var == "STAT_MAP_FEATURES") return String(aircraftManager.GetMap().GetMapFeatures());
    if (var == "STAT_MAP_ORIGINAL") return String(aircraftManager.GetMap().GetOriginalMapFeatures());
    return aircraftManager.GetStats().Get(var);
  };
  // begin background server for configuration and status reporting
  configServer.Initialise();

  // initialise aircraft manager
  aircraftManager.Initialise();
}

void loop()
{
  // reboot if heap is critically low (prevents silent crashes from fragmentation)
  // BUG: tune this, and also report somehow
  if (ESP.getFreeHeap() < 30000) {
      ESP.restart();
  }

  bool button1 = (digitalRead(BOOT_BUTTON_PIN) == LOW);

  aircraftManager.Update();

  // draw cycle
  backbuffer.fillScreen(lgfx::color888(0, 0, 0));

  float sweepAngle = fmod(millis() / 3000.0f, 2.0f * PI); // BUG: reconsider sweep time
  if (sweepAngle < 0) sweepAngle += 2*PI; // keep positive

  // sweep lines on top of aircraft
  String renderScanlines = configServer.GetStoredString("scanline");
  bool doSweep = renderScanlines.isEmpty() || renderScanlines == "true";

  if (doSweep) {
    DrawScanLines(backbuffer,
      SCREEN_CENTRE, SCREEN_CENTRE,
      SCREEN_CENTRE + (std::cos(sweepAngle) * SCREEN_OUTER),
      SCREEN_CENTRE + (std::sin(sweepAngle) * SCREEN_OUTER));
  }

  aircraftManager.Draw(backbuffer, doSweep ? sweepAngle : -1, button1);

  // leading sweep line on top of aircraft
  if (doSweep) {
    DrawLeadingScanLine(backbuffer,
      SCREEN_CENTRE, SCREEN_CENTRE,
      SCREEN_CENTRE + (std::cos(sweepAngle) * SCREEN_OUTER),
      SCREEN_CENTRE + (std::sin(sweepAngle) * SCREEN_OUTER)
    );
  }

  backbuffer.pushSprite(0, 0);
}