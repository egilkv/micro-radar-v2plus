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
#include "Font.h"

const int LED_BACKLIGHT_PIN = 3; // NOTE: only for variant A
const int DEBUG_PIN = 8; // pad on variant A, blue LED for variant B
const int BOOT_BUTTON_PIN = 9;

static Timestamp welcomeSplash;

LGFX tft;
LGFX_Sprite backbuffer(&tft);
FontManager fontManager;
WiFiManager wm;
ConfigurationWebServer configServer;
HttpRequestManager http;
OpenSkyAuthTokenHandler authHandler(http);
NetworkTask network(http, authHandler);
AircraftManager aircraftManager(configServer, network, fontManager, tft);

void setup()
{
  Serial.begin(115200);
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  pinMode(DEBUG_PIN, OUTPUT);
  digitalWrite(DEBUG_PIN, LOW); // blue LED on
  //delay(8*1000); // avoids immediate serial output being cut off - uncomment if needed
  Serial.printf("Begin\n");

  // initialise LGFX + screen
  tft.init();
  tft.invertDisplay(true);
  pinMode(LED_BACKLIGHT_PIN, OUTPUT); // turn on LED backlight for variant A (active high)
  digitalWrite(LED_BACKLIGHT_PIN, HIGH);

  backbuffer.setColorDepth(8); // NOTE: LCD itself is 16, i.e. RGB565, but we run out of memory 16 for the sprite
  backbuffer.createSprite(SCREEN_SIZE, SCREEN_SIZE);

  // establish WiFi connection
  tft.fillScreen(lgfx::color888(0, 0, 0));
  tft.setTextColor(lgfx::color888(0, G7, 0));
  tft.drawCentreString("Connecting to WiFi...", SCREEN_SIZE / 2, SCREEN_SIZE / 2, fontManager.find(12));
  WiFiManagerHelpers::ConfigureWiFiManager(wm, tft);
  wm.autoConnect(WiFiManagerHelpers::WiFiManagerName);

  // show assigned IP address when connected
  tft.fillScreen(lgfx::color888(0, 0, 0));
  // BUG: check MDNS status and do not display if it failed:
  tft.drawCentreString("http://" DNS_MICRORADAR ".local/", SCREEN_SIZE / 2, SCREEN_SIZE / 2 - 10, fontManager.find(12));
  tft.drawCentreString(WiFi.localIP().toString(), SCREEN_SIZE / 2, SCREEN_SIZE / 2 + 10, fontManager.find(18));
  welcomeSplash = millis();

  Serial.printf("LCD=%d sprite=%d\n", tft.getColorDepth(), backbuffer.getColorDepth());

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
      Serial.printf("HEAP reboot\n");
      delay(100);
      ESP.restart();
  }

  Timestamp now = millis();

  static Timestamp button1_pressed = 0;
  static bool was_button1 = false;
  bool button1 = (digitalRead(BOOT_BUTTON_PIN) == LOW);
  if (button1) {
    if (!was_button1) { // button pressed now
      button1_pressed = now;
      aircraftManager.KeyClick(KEY_HIT);
    } else { // button still pressed
      if (button1_pressed != 0) {
        if (now - button1_pressed >= 1000) { // long click
          button1_pressed = 0;
          Serial.printf("LONG click\n");
          aircraftManager.KeyClick(KEY_LONG);
        }
      } else { // button still held down
        aircraftManager.KeyClick(KEY_HELD);
      }
    }
  } else if (was_button1) { // released now
    if (button1_pressed != 0) {
      Serial.printf("SHORT click\n");
      aircraftManager.KeyClick(KEY_SHORT);
    }
  }
  was_button1 = button1;

  aircraftManager.Update();

  if (now - welcomeSplash < 2500L) return; // keep splash screen for 2.5 seconds

  // draw cycle
  backbuffer.fillScreen(lgfx::color888(0, 0, 0));

  float sweepAngle = fmod(now / 3000.0f, 2*PI); // BUG: reconsider sweep time
  if (sweepAngle < 0) sweepAngle += 2*PI; // keep positive

  // sweep lines on top of aircraft
  String renderScanlines = configServer.GetStoredString("scanline");
  bool doSweep = renderScanlines.isEmpty() || renderScanlines == "true";

  if (doSweep && aircraftManager.CanSweep()) {
    DrawScanLines(backbuffer,
      SCREEN_CENTRE, SCREEN_CENTRE,
      SCREEN_CENTRE + (std::cos(sweepAngle) * SCREEN_OUTER),
      SCREEN_CENTRE + (std::sin(sweepAngle) * SCREEN_OUTER));
  }

  aircraftManager.Draw(backbuffer, doSweep ? sweepAngle : -1);

  // leading sweep line on top of aircraft
  if (doSweep && aircraftManager.CanSweep()) {
    DrawLeadingScanLine(backbuffer,
      SCREEN_CENTRE, SCREEN_CENTRE,
      SCREEN_CENTRE + (std::cos(sweepAngle) * SCREEN_OUTER),
      SCREEN_CENTRE + (std::sin(sweepAngle) * SCREEN_OUTER)
    );
  }

  backbuffer.pushSprite(0, 0);
}