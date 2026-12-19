#pragma once

#include <WiFiManager.h>
#include "Screen.h"
#include "Font.h"

namespace WiFiManagerHelpers
{
    constexpr const char* WiFiManagerName = "MicroRadar-Setup";

    static void ConfigureWiFiManager(WiFiManager& wm, LGFX& tft)
    {
        wm.setTitle("Micro Radar - Setup WiFi");
        wm.setCustomHeadElement("<style>body{background:#111;color:#00ff00;font-family:monospace;} div:has(> a){background:#00ff00;} a:hover{color:#111;}</style>");

        wm.setAPCallback([&tft](WiFiManager* wifiManager) {
            tft.fillScreen(lgfx::color888(0, 0, 0));
            tft.setTextColor(lgfx::color888(0, G7, 0));

            tft.drawCenterString("SETUP", SCREEN_CENTRE, SCREEN_CENTRE - 35, Font::find(18));
            tft.drawCentreString("Connect to this WiFi hotspot:", SCREEN_CENTRE, SCREEN_CENTRE, Font::find(12));
            tft.drawCenterString(WiFiManagerName, SCREEN_CENTRE, SCREEN_CENTRE + 25, Font::find(12));
            }
        );
    }
}