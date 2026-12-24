
#define SHOW_VELOCITY 1 // show velocity vector instead of dislaying speed reading
#define HAVE_MAP 1 // background map feature

#include "AircraftManager.h"
#include "Screen.h"
#include <cmath>

#if HAVE_MAP
// Actual GeoJSON map data
static const char map_geojson[] = {
#include "../map/map_geojson.hex"
};
#endif

// layout
const float AC_CIRCLE = 2.8; // radius
const float AC_VDIST = 1.4; // distance from circle to start of velocity vector 
const float AC_VECTOR = 0.8; // width of velocity vector
const float AC_VSCALE = 10.0 / 200.0; // vector scale, 200 m/s is a typical airliner speed

void AircraftManager::Initialise()
{
    // get centre point + radius
    origin = { configServer.GetStoredString("longitude").toFloat(), 
               configServer.GetStoredString("latitude").toFloat() };
    radius = configServer.GetStoredString("radius").toDouble();

    // configuration
    const String renderText = configServer.GetStoredString("infotext");
    const String renderTris = configServer.GetStoredString("triangle");
    const String unitsStr = configServer.GetStoredString("units");
    const String altSize = configServer.GetStoredString("altsize");
    if (!renderText.isEmpty()) displayInfoText = renderText == "true";
    if (!renderTris.isEmpty()) displayTriangles = renderTris == "true";
    const String rangeLabels = configServer.GetStoredString("rangelabels");
    const String showMap = configServer.GetStoredString("showmap");
    if (unitsStr == "metric") units = METRIC;
    else if (unitsStr == "imperial") units = IMPERIAL;
    else units = AVIATION;
    const String pingEffect = configServer.GetStoredString("ping");
    if (!altSize.isEmpty()) useAltitudeScaling = altSize == "true";
    if (!pingEffect.isEmpty()) displayPingEffect = pingEffect == "true";
    const String rotation = configServer.GetStoredString("rotation");
    if (!rotation.isEmpty()) screenRotation = rotation.toFloat();
    if (!rangeLabels.isEmpty()) displayRangeLabels = rangeLabels == "true";
    if (!showMap.isEmpty()) displayMap = showMap == "true";
    const String timeout = configServer.GetStoredString("timeout");
    if (!timeout.isEmpty()) screenTimeout = timeout.toInt();

    network.OpenskyConfig(configServer.GetStoredString("opensky-id"),
                          configServer.GetStoredString("opensky-secret"),
                          {origin.first - radius / LonScale(), origin.second - radius},
                          {origin.first + radius / LonScale(), origin.second + radius});

#if HAVE_MAP
    if (displayMap) {
        float scaleY = -SCREEN_RADIUS / radius;
        float scaleX = -scaleY * LonScale();
        map_fc.Parse(map_geojson, origin, scaleX, scaleY, screenRotation);
    }
#endif // HAVE_MAP

    // start background network task 
    network.Start();
}

void AircraftManager::Update()
{
    Timestamp now = millis();
    if (screenTimeout > 0 && latestKeypress != 0L
     && now-latestKeypress > screenTimeout*60*1000L) {
        currentScreen = SCREEN_CLOCK;
        network.Enable(false); // disable fetch
    }

    // merge new data from background task if available
    if (network.AircraftReady()) {
        bool newPos = false;
        std::map<long, TrackedAircraft> stagedAircraft = network.AircraftGet(&newPos);

        int newones = 0;
        int deleted = 0;

        if (newPos) {
            for (auto& [icao, staged] : stagedAircraft) {
                auto it = trackedAircraft.find(icao);
                if (it == trackedAircraft.end()) {
                    trackedAircraft.emplace(icao, TrackedAircraft{ staged.state, now });
                    stats.CountNew();
                    newones++;
                } else {
                    // existing aircraft, update state and history
                    ScreenXY hist = ProjectCoordinateToScreen({ staged.state.longitude, staged.state.latitude });
                    it->second.Update(staged.state, now, hist);
                    it->second.UpdateRoute(staged.route, staged.fetched); // update route too?   
                }
            }

            // remove planes no longer in staged data
            for (auto it = trackedAircraft.begin(); it != trackedAircraft.end(); ) {
                if (stagedAircraft.find(it->first) == stagedAircraft.end()) {
                    it = trackedAircraft.erase(it);
                    ++deleted;
                } else {
                    ++it;
                } 
            }

            stats.Update(trackedAircraft, now, origin);
                                                     
            // tick all aircraft for position interpolation
            for (auto& [icao, tracked] : trackedAircraft) {
               tracked.Tick();
            }

            Serial.printf("[UPDATE] planes=%d new=%d deleted=%d heap=%lu\n",
                         trackedAircraft.size(), newones, deleted, ESP.getFreeHeap()); 

        } else {
            // update routes only
            for (auto& [icao, staged] : stagedAircraft) {
                auto it = trackedAircraft.find(icao);
                if (it != trackedAircraft.end()) {
                    // existing aircraft, update route 
                    it->second.UpdateRoute(staged.route, staged.fetched); 
                }
            }
        }     
    }
}

#define WR_COL 46 // column width

void AircraftManager::DrawStatus(LGFX_Sprite &backbuffer)
{
    backbuffer.fillScreen(TFT_BLACK);

    // Outer circular frame
    //backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, SCREEN_OUTER-1, lgfx::color888(0, 200, 0));

    // digital clock  
    char buf[16];
    short mday, mon, year, wday;
    static const char *days[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    std::pair<short, short> hm = stats.Time2hms(0, nullptr, &mday, &mon, &year, &wday);
    snprintf(buf, sizeof(buf), "%02d:%02d", hm.first, hm.second);
    backbuffer.setTextColor(lgfx::color888(0, G7, 0));
    backbuffer.drawCenterString(buf, SCREEN_CENTRE, SCREEN_CENTRE-110, Font::find(24));
    snprintf(buf, sizeof(buf), "%03s %04d-%02d-%02d", days[wday], year, mon, mday);
    buf[sizeof(buf)-1] = '\0';
    backbuffer.drawCenterString(buf, SCREEN_CENTRE, SCREEN_CENTRE-110+36, Font::find(14));
    // BUG: what about date and so on

    backbuffer.setTextColor(lgfx::color888(0, G7, 0));
    backbuffer.drawCenterString("Aircraft: " + String(trackedAircraft.size()), 
                    SCREEN_CENTRE, SCREEN_CENTRE+94, Font::find(14));
#if 0
    backbuffer.drawCenterString("Total: " + stats.Get("STAT_TOTAL"), 
                    SCREEN_CENTRE, SCREEN_CENTRE, Font::find(8));
    backbuffer.drawCenterString("Closest: " + stats.Get("STAT_CLOSEST"), 
                    SCREEN_CENTRE, SCREEN_CENTRE+15, Font::find(8));
#endif
    for (int d=0; d <= WDAYS; ++d)
        DrawWeatherDay(backbuffer, d, SCREEN_CENTRE+5-WR_COL*(WDAYS+1)/2 + d*WR_COL);
    DrawWeatherDay(backbuffer, -1, SCREEN_CENTRE+5-WR_COL*(WDAYS+1)/2 + (WDAYS+1)*WR_COL); // show units
}

void AircraftManager::DrawWeatherDay(LGFX_Sprite &backbuffer, int day, int x) 
{
    int y0 = SCREEN_CENTRE-46;
    int y = y0;
    volatile struct Weather *wp = nullptr;
    if (day >= 0) { 
        wp = network.getWeather(day);
        if (wp) backbuffer.drawCenterString(day > 0 ? String(wp->mday) : String("Now"), 
                x, y, Font::find(10));
        backbuffer.drawCenterString(Font::glyphToUtf8(Font::weatherGlyph(wp ? wp->code : -1, wp ? wp->isDay : 1)), 
                    x, y+18, Font::weather(18));      
    }
    y += 18+45;
   
    if (wp && wp->temp_max > -274.0f) {
        char buf[16];
        if (wp->temp_min == wp->temp_max) // BUG: not perfect
            snprintf(buf, sizeof(buf), "%.1f", wp->temp_max);
        else 
            snprintf(buf, sizeof(buf), "%.0f/%.0f", roundf(wp->temp_min), roundf(wp->temp_max));
        buf[sizeof(buf)-1] = '\0';
        backbuffer.drawCenterString(buf, x, y, Font::find(14));
    } else if (day < 0) {
        backbuffer.drawString("o", x-WR_COL/2+5, y - 3, Font::find(8)); // degrees; you do what you have to do
        backbuffer.drawString("C", x-WR_COL/2+5 + 7, y, Font::find(14));
    }
    y += 22;
    if (wp && wp->wind >= 0.0f)
        backbuffer.drawCenterString(String(wp->wind/3.6f, 0), x, y, Font::find(10)); // BUG: m/s; units
    if (day < 0)
        backbuffer.drawString("m/s", x-WR_COL/2+5, y, Font::find(10)); // BUG: units == IMPERIAL
    y += 19;   
    if (wp && wp->prec >= 0.0f)
        backbuffer.drawCenterString(String(wp->prec, 1), x, y, Font::find(10)); 
    if (day < 0)
        backbuffer.drawString("mm", x-WR_COL/2+5, y, Font::find(10)); // BUG: units == IMPERIAL
    y += 19;

    if (day >= 0) 
        backbuffer.drawLine(x + WR_COL/2, y0, x + WR_COL/2, y-6);         
}

void AircraftManager::DrawDetails(LGFX_Sprite &backbuffer)
{
    network.needRoutes(); 

    backbuffer.fillScreen(TFT_BLACK);

    // Outer circular frame
    backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, SCREEN_OUTER-1, lgfx::color888(0, 200, 0));
    //drawSmoothCircle(&backbuffer, SCREEN_CENTRE, SCREEN_CENTRE, SCREEN_OUTER-1, 1.0, lgfx::color888(0, 200, 0));
  
    if (trackedAircraft.empty()) {
        if (!Shown.IsEmpty()) {
            Shown.Clear();
        }
        currentScreen = SCREEN_RADAR; // end of list, return to radar view
        return;
    }

    for (;;) {
        long candidate = -1;
        // traverse map
        for (auto& [icao, tracked] : trackedAircraft) {
            if (!Shown.IsCurrent(icao)) {
                if (!Shown.Contains(icao) && candidate < 0) candidate = icao;
                continue;
            }
            int y = 31;
            if (!tracked.visible) {
                Shown.Next(); // not within zoomed radius, so skip
                continue;
            }
            tracked.appeared = true;

            // Aircraft icon
            DrawAircraft(backbuffer, SCREEN_CENTRE, y, tracked, 2.0); // double size
            y += 23;
            backbuffer.setTextColor(lgfx::color888(0, G7, 0));

            // BUG: show ICAO24 if not callsign?
            Callsign callsign = tracked.state.callsign;
            backbuffer.drawCenterString(callsign.string(), SCREEN_CENTRE, y, Font::find(18));
            y += 28;

            constexpr int LINE = 18;         
            backbuffer.drawCenterString(tracked.route, SCREEN_CENTRE, y, Font::find(10));
            y += LINE;
            backbuffer.drawCenterString("ALT " + AircraftAltitude(tracked.state.baroAltitude, true) +
                                        "  " + (tracked.state.verticalRate >= 0 ? "+":"-") +
                                        AircraftAltitude(fabs(tracked.state.verticalRate), true) + "/s",
                                        SCREEN_CENTRE, y, Font::find(10));
            y += LINE;
            backbuffer.drawCenterString("SPD " + AircraftSpeed(tracked), SCREEN_CENTRE, y, Font::find(10));
            y += LINE;                                                          // BUG: degrees in ISO 8859-1
            backbuffer.drawCenterString("HDG " + String((int)tracked.state.trueTrack) + " deg (" + headingLabel(tracked.state.trueTrack) + ")", SCREEN_CENTRE, y, Font::find(10));
            y += LINE;
            float dst = distanceAircraft(tracked) * DEG2KM;;
            backbuffer.drawCenterString("DST " + distanceLabel(dst), SCREEN_CENTRE, y, Font::find(10));
            y += LINE;
            {
                char buf[19+1];
                snprintf(buf,sizeof(buf),"%.4f%c %.4f%c", 
                        fabs(tracked.state.latitude), tracked.state.latitude >= 0 ? 'N':'S',
                        fabs(tracked.state.longitude), tracked.state.longitude >= 0 ? 'E':'W');
                buf[sizeof(buf)-1] = '\0';
                backbuffer.drawCenterString(buf, SCREEN_CENTRE, y, Font::find(10));
                y += LINE;
            }
            backbuffer.drawCenterString("ICAO " + tracked.state.icao24.string(), SCREEN_CENTRE, y, Font::find(10));
            y += LINE;
            {
                char buf[4+1];
                snprintf(buf,sizeof(buf),"%04d", tracked.state.squawk);
                buf[sizeof(buf)-1] = '\0';
                backbuffer.drawCenterString("SQUAWK " + String(buf), SCREEN_CENTRE, y, Font::find(10));
            }
            y += LINE;
            return;         // display only one airplane
        }
        if (candidate < 0) break;
        Shown.Set(candidate);
    }
    // reached end of list, no more candidates to show
    Shown.Clear();
    currentScreen = SCREEN_RADAR;
}

void AircraftManager::DrawClock(LGFX_Sprite &backbuffer) const
{
    float secs = 0;
    short mday = 0;
    backbuffer.fillScreen(TFT_BLACK);
    std::pair<short, short> hm = stats.Time2hms(0, &secs, &mday);

    float secAngle = secs * 360.0f / 60.0f; 
    float minAngle = (hm.second * 360.0f + secAngle) / 60.0f; 
    float hourAngle = ((hm.first % 12) * 360.0f + minAngle) / 12.0f; 

    // ticks
    for (int m = 0; m < 60; ++m) {
        DrawClockHand(backbuffer, m * 360.0f / 60.0f, 
            m%5 == 0 ? 0.75f : 0.93f, 1.0f, 
            m%5 == 0 ? 2.0f : 0.8f, lgfx::color888(0, G3, B2)); 
    }

    // weather icon
    volatile struct Weather *wp = network.getWeather();
    backbuffer.setTextColor(lgfx::color888(0, G3, B2));
    if (wp) backbuffer.drawCenterString(Font::glyphToUtf8(Font::weatherGlyph(wp->code, wp->isDay)), 
                    SCREEN_CENTRE, SCREEN_CENTRE-75, Font::weather(18));
    // date
    auto tdat = backbuffer.getTextDatum();
    backbuffer.setTextColor(lgfx::color888(0, G4, B2));
    backbuffer.setTextDatum(textdatum_t::middle_right); 
    backbuffer.fillRect(SCREEN_CENTRE + SCREEN_OUTER * 0.87f - 45 + 5,
                        SCREEN_CENTRE - 35/2, 
                        45, 35, lgfx::color888(0, 0, 0)); // lgfx::color888(G1, R1, B1));
    backbuffer.drawString(String(mday), 
            SCREEN_CENTRE + SCREEN_OUTER * 0.87f, SCREEN_CENTRE + 2, Font::find(24));
    backbuffer.setTextDatum(tdat);

    // hands
    DrawClockHand(backbuffer, hourAngle, -0.20f, 0.64f, 2.5f, lgfx::color888(0, G5, 0));
    DrawClockHand(backbuffer, minAngle, -0.20f, 0.92f, 2.0f, lgfx::color888(0, G5, 0)); 
    DrawClockHand(backbuffer, secAngle, 0.0f, 0.92f, 1.0f, lgfx::color888(R7, 0, 0)); 

    backbuffer.fillSmoothCircle(
      SCREEN_CENTRE,
      SCREEN_CENTRE,
      5.0f, lgfx::color888(R7, 0, 0)); 
}

void AircraftManager::DrawClockHand(LGFX_Sprite &backbuffer, float angle, float start, float end, float width, unsigned long col) const {
    float sa = sinf(angle * 2.0f*PI/360.0f) * SCREEN_OUTER;
    float ca = -cosf(angle * 2.0f*PI/360.0f) * SCREEN_OUTER;
    backbuffer.drawWideLine(
      SCREEN_CENTRE + (sa * start),
      SCREEN_CENTRE + (ca * start),
      SCREEN_CENTRE + (sa * end),
      SCREEN_CENTRE + (ca * end),
      width, col); 
}

void AircraftManager::KeyClick(enum key k)
{
    if (k == KEY_HIT) latestKeypress = millis();

    switch (currentScreen) {
    case SCREEN_WEATHER:
        switch (k) { 
        case KEY_HIT:
            // ignore
            break;
        case KEY_LONG:
            Shown.Clear();
            currentScreen = SCREEN_CLOCK;
            // network.Enable(false); // disable fetch
            // tft.setBrightness(64); // BUG: LED backlight
            key_ignore = true;
            return;
        case KEY_SHORT:
            currentScreen = SCREEN_DETAILS;
            Shown.Next();
            return;
        case KEY_HELD:  
            break;
        }
        break;

    case SCREEN_DETAILS:
        switch (k) { 
        case KEY_HIT:
            if (!Shown.IsEmpty()) {
                Shown.Next();
                key_ignore = true;
                return;
            } // fall through, there are no aircraft
        case KEY_LONG:
            Shown.Clear();
            currentScreen = SCREEN_RADAR;
            appearImmediately = 1; // do now wait for sweep to reveal
            key_ignore = true;
            return;
        case KEY_SHORT:
        case KEY_HELD:  
            break;
        }
        break;

    case SCREEN_CLOCK:
        switch (k) { 
        case KEY_HIT:
            currentScreen = SCREEN_RADAR;
            tft.setBrightness(255); // LED backlight
            network.Enable(true); // enable fetch again
            appearImmediately = 1; // do now wait for sweep to reveal
            key_ignore = true;
            return;
        case KEY_LONG:
        case KEY_SHORT:
        case KEY_HELD:  
            break;
        }
        break;

    default: // SCREEN_RADAR
        switch (k) {
        case KEY_HIT: // new keystroke
            key_ignore = false;
            break;
        case KEY_SHORT:
            if (!key_ignore) {
                currentScreen = SCREEN_WEATHER;
                Shown.Clear();
            }
            break;
        case KEY_LONG:
            if (key_ignore) break;
            if (currentZoom <= ZOOM_MIN) {
                currentZoom = ZOOM_MIN;
                stepZoom = ZOOM_INC;              
            } else {
                stepZoom = -stepZoom; // switch direction
            }
            break;      
        case KEY_HELD:  
            if (key_ignore) break;
            currentZoom += stepZoom;
            if (currentZoom >= ZOOM_MAX) {
                currentZoom = ZOOM_MAX;
            } else if (currentZoom <= ZOOM_MIN) {
                currentZoom = ZOOM_MIN;
            }
            break; 
        }
        break;
    }
}

bool AircraftManager::DoSweep() const // should we see the sweep line?
{
    return currentScreen == SCREEN_RADAR;
}

void AircraftManager::Draw(LGFX_Sprite& backbuffer, float sweepAngle)
{
    switch (currentScreen) {
    case SCREEN_WEATHER:
        DrawStatus(backbuffer);
        return;
    case SCREEN_DETAILS:
        DrawDetails(backbuffer);
        return;
    case SCREEN_CLOCK:
        DrawClock(backbuffer);
        return;
    default:
        break;
    }

#if HAVE_MAP
    if (displayMap) {
        // draw map below everything else
        map_fc.Draw(backbuffer,
                    SCREEN_CENTRE, SCREEN_CENTRE, currentZoom,
                    lgfx::color888(80, 80, 0)); // brown-ish
    }
#endif // HAVE_MAP

    DrawRadarCircles(backbuffer, currentZoom);

#if HAVE_HISTORY
    for (auto& [icao, tracked] : trackedAircraft) {
        if (!tracked.appeared || !tracked.visible) continue;
        // show history trail first so it does not appear on top of other info
        float x0;
        float y0;
        for (int i = 0; i < tracked.history.size(); i++) {
            auto& entry = tracked.history[i];
            float x1 = SCREEN_CENTRE + (float)(entry.hx - SCREEN_CENTRE) * currentZoom;
            float y1 = SCREEN_CENTRE + (float)(entry.hy - SCREEN_CENTRE) * currentZoom;
            if (i > 0) {
                // drawSmoothLine creates artifacts
                backbuffer.drawLine(x0, y0, x1, y1, lgfx::color888(0, 0, B4)); // dark blue
            }
            x0 = x1;
            y0 = y1;
        }
        // BUG: lacks line to current position
    }
#endif

    if (prevAngle > sweepAngle) { // one sweep completed?
        if (appearImmediately) {
            if (++appearImmediately >= 3) appearImmediately = 0;
        }
    }   
    prevAngle = sweepAngle; 

    for (auto& [icao, tracked] : trackedAircraft) {
        if (tracked.state.onGround) continue; // should not happen

        tracked.Tick();
        LonLat pred = tracked.GetDisplayPosition();
        ScreenXY screen = ProjectCoordinateToScreen(pred, currentZoom);
        float x = screen.first;
        float y = screen.second;

        // pulse ring: expands and fades after sweep hits
        float pdx = x - SCREEN_CENTRE;
        float pdy = y - SCREEN_CENTRE;
        float planeAngle = atan2(pdy, pdx);
        if (planeAngle < 0) planeAngle += 2.0f * PI;

        float pdist = sqrtf(pdx*pdx + pdy*pdy);
        if (pdist > SCREEN_RADIUS + 3) {
            tracked.visible = false;
            continue;
        }
        tracked.visible = true;

        float angleDiff = (sweepAngle + 0.2) - planeAngle; // in radians
        if (angleDiff < 0) angleDiff += 2.*PI;
        if (angleDiff > 2*PI) angleDiff -= 2*PI;

        if (sweepAngle >= 0 && !appearImmediately 
            && !tracked.appeared && !(angleDiff > 0.2 && angleDiff < 0.25)) {
            // remain hidden until "discovered" by sweep
            continue;
        }
        tracked.appeared = true;

        if (displayPingEffect && angleDiff < 1.2f) {
            float t = angleDiff / 1.2f;
            int radius = 4 + (int)(t * 14);
            uint8_t alpha = (uint8_t)((1.0f - t) * 255);
            backbuffer.drawCircle(x, y, radius, lgfx::color888(0, alpha, 0));
            backbuffer.drawCircle(x, y, radius - 1, lgfx::color888(0, alpha / 2, 0));

            if (angleDiff < 0.2f) {
                if (tracked.state.category == 7 || stats.IsHelicopter(tracked))
                    backbuffer.fillCircle(x, y, 3, lgfx::color888(255, 255, 255));
                else
                    DrawAircraftTriangle(backbuffer, x, y, tracked, lgfx::color888(255, 255, 255), 1.3f);
            }
        }

        DrawAircraftInfo(backbuffer, x, y, tracked, displayInfoText);
        uint32_t color = DrawAircraft(backbuffer, x, y, tracked);
        DrawVelocity(backbuffer, x, y, tracked, color);
        DrawSquawkAlert(backbuffer, x, y, tracked);
    }
}

void AircraftManager::DrawRadarCircles(LGFX_Sprite& backbuffer, float zoom) const
{
    backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, zoom * SCREEN_OUTER, lgfx::color888(0, 200, 0));
    //drawSmoothCircle(&backbuffer, SCREEN_CENTRE, SCREEN_CENTRE, zoom * SCREEN_OUTER, 1.0, lgfx::color888(0, 200, 0));
  
    backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, zoom * (SCREEN_OUTER / 3) * 2, lgfx::color888(0, 64, 0));
    backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, zoom * SCREEN_OUTER / 3, lgfx::color888(0, 32, 0));
    backbuffer.drawPixel(SCREEN_CENTRE, SCREEN_CENTRE, lgfx::color888(0, 150, 0));

    // compass labels
    float angle = radians(screenRotation);
    float cosA = cos(angle);
    float sinA = sin(angle);

    struct Compass { const char* label; float dx; float dy; };
    Compass points[] = {
        { "N",  0.0f, -1.0f },
        { "S",  0.0f,  1.0f },
        { "E",  1.0f,  0.0f },
        { "W", -1.0f,  0.0f },
    };

    backbuffer.setTextSize(1);
    backbuffer.setTextColor(lgfx::color888(0, 150, 0));
    for (auto& p : points) {
        float rx = p.dx * cosA - p.dy * sinA;
        float ry = p.dx * sinA + p.dy * cosA;
        int px = SCREEN_CENTRE + (int)(rx * (SCREEN_OUTER - 8));
        int py = SCREEN_CENTRE + (int)(ry * (SCREEN_OUTER - 8));
        backbuffer.drawCentreString(p.label, px, py - tft.fontHeight() / 2, tft.getFont());
    }

    if (displayRangeLabels) {
        float fullDistKm = radius * DEG2KM;
        backbuffer.setTextSize(1);
        backbuffer.setTextColor(lgfx::color888(0, 64, 0));

        float angle = radians(screenRotation);
        float cosA = cos(angle);
        float sinA = sin(angle);

        for (int i = 1; i <= 2; i++) {
            float distKm = fullDistKm * i / 3.0f;
            int ringR = SCREEN_OUTER * i / 3;
            float lx = 2.0f;
            float ly = (float)ringR;
            float rx = lx * cosA - ly * sinA;
            float ry = lx * sinA + ly * cosA;
            backbuffer.drawString(distanceLabel(distKm), SCREEN_CENTRE + zoom * rx, SCREEN_CENTRE + zoom * ry - tft.fontHeight());
        }
    }
}

float AircraftManager::distanceAircraft(const TrackedAircraft& tracked) const { // in degrees, from origin
    LonLat pred = tracked.GetDisplayPosition(); // predicted position
    float dlon = (origin.first - pred.first) * LonScale();
    float dlat = origin.second - pred.second;
    // float dlon = (origin.first - tracked.state.longitude) * LonScale();
    // float dlat = origin.second - tracked.state.latitude;
    return sqrtf(dlon*dlon + dlat*dlat);
}

String AircraftManager::distanceLabel(float distKm) const {
    char buf[12+1];
    if (units == METRIC)
        snprintf(buf,sizeof(buf),"%.1f km", distKm);
    else if (units == IMPERIAL)
        snprintf(buf,sizeof(buf),"%.1f mi", distKm * 0.6214f);
    else
        snprintf(buf,sizeof(buf),"%.1f nm", distKm * 0.5400f);
    buf[sizeof(buf)-1] = '\0';
    return String(buf);
}


const char *AircraftManager::headingLabel(float hdg) const {
    if (hdg < 22.5 || hdg >= 270+45+22.5)
        return "N";
    else if (hdg < 90-22.5)
        return "NE";
    else if (hdg < 90+22.5)
        return "E";
    else if (hdg < 180-22.5)
        return "SE";
    else if (hdg < 180+22.5)
        return "S";
    else if (hdg < 270-22.5)
        return "SW";
    else if (hdg < 270+22.5)
        return "W";
    else 
        return "NW";
}

ScreenXY AircraftManager::ProjectCoordinateToScreen(LonLat pred, float zoom) const
{

    const float dLon = (pred.first - origin.first) * LonScale();
    const float dLat = pred.second - origin.second;

    float normX = dLon / radius;
    float normY = -dLat / radius;

    if (screenRotation != 0.0f) {
        float angle = radians(screenRotation);
        float cosA = cos(angle);
        float sinA = sin(angle);
        float rx = normX * cosA - normY * sinA;
        float ry = normX * sinA + normY * cosA;
        normX = rx;
        normY = ry;
    }

    //const short x = static_cast<short>(SCREEN_CENTRE + normX * zoom * SCREEN_RADIUS);
    //const short y = static_cast<short>(SCREEN_CENTRE + normY * zoom * SCREEN_RADIUS);
    float x = SCREEN_CENTRE + normX * zoom * (float)SCREEN_RADIUS;
    float y = SCREEN_CENTRE + normY * zoom * (float)SCREEN_RADIUS;

    return { x, y };
}

void AircraftManager::DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, 
                    const TrackedAircraft& tracked, bool more) const
{
    Callsign callsign(tracked.state.callsign.get());
    if (callsign.isempty()) callsign.set(tracked.state.icao24.string()); // show ICAO instead of n/a
    int dx = 5, dy = 5;
    auto tdat = backbuffer.getTextDatum();
    int lineHeight = tft.fontHeight() + 1;
    backbuffer.setTextColor(lgfx::color888(0, 200, 0));
    if (tracked.state.trueTrack <= 180) { // clockwise from north
        backbuffer.setTextDatum(textdatum_t::middle_right); 
        dx = -dx;
        if (tracked.state.trueTrack > 90) dy = -dy;
    } else {
        backbuffer.setTextDatum(textdatum_t::middle_left);
        if (tracked.state.trueTrack <= 270) dy = -dy;
    }
    x += dx;
    y += dy;
    if (dy < 0) lineHeight = -lineHeight;
    backbuffer.setTextSize(1);

    backbuffer.drawString(callsign.get(), x, y);
    if (more) {

        backbuffer.setTextColor(lgfx::color888(0, 128, 0));
        y += lineHeight;
        if (tracked.fetched != 0 && tracked.route.length() > 0) {
            backbuffer.drawString(tracked.route, x, y);
            y += lineHeight;
        }
        if (!SHOW_VELOCITY) {
            backbuffer.drawString(AircraftSpeed(tracked), x, y);
            y += lineHeight;
        }
        backbuffer.drawString(AircraftAltitude(tracked.state.baroAltitude), x, y);
    }
    backbuffer.setTextDatum(tdat); 
}

String AircraftManager::AircraftSpeed(const TrackedAircraft& tracked) const
{
    int speed;
    if (units == METRIC) {
        speed = (int)(tracked.state.velocity * 3.6f);
        return String(speed) + " km/h";
    } else if (units == IMPERIAL) {
        speed = (int)(tracked.state.velocity * 2.237f);
        return String(speed) + " mph";
    } else { // AVIATION
        speed = (int)(tracked.state.velocity * 1.944f);
        return String(speed) + " kts";
    }
}

String AircraftManager::AircraftAltitude(const float altitude, bool isStat) const
{
    int alt;
    if (units == METRIC) {
        alt = (int)roundf(altitude);
        return String(alt) + " m";
    } else if (units == IMPERIAL || (units == AVIATION && isStat)) {
        alt = (int)roundf(altitude * METER2FEET);
        return String(alt) + " ft";
    } else { // AVIATION
        alt = max(0, (int)roundf(altitude * METER2FEET));
        return "FL" + String(alt / 100);
    }
}

std::pair<float, float> AircraftManager::ScreenAngle(const TrackedAircraft& tracked) const
{
    // heading in screen-space direction
    float hdgRad = radians(tracked.state.trueTrack);
    float screenAngle = atan2(sin(hdgRad), cos(hdgRad));
    screenAngle += radians(screenRotation);
    return { sin(screenAngle), cos(screenAngle) }; // in radians
}

uint32_t AircraftManager::DrawAircraft(LGFX_Sprite& backbuffer, int x, int y, 
    const TrackedAircraft& tracked, float scaleOverride) const
{
    uint32_t color = (stats.IsMilitary(tracked) && !stats.IsHelicopter(tracked))
                    ? lgfx::color888(0, 100, 255) // blue for military
                    : GetAltitudeColor(tracked);
    if (tracked.state.category == 7 || stats.IsHelicopter(tracked)) {
        float altFactor = 1.0f;
        if (useAltitudeScaling) {
            altFactor = 1.6f - (tracked.state.baroAltitude / 12000.0f) * 0.9f;
            altFactor = max(0.7f, min(1.6f, altFactor));
        }
        int r = (int)(5.0f * altFactor * scaleOverride);
        backbuffer.drawCircle(x, y, r, color);
        backbuffer.drawCircle(x, y, r - 1, color);
    } else if (displayTriangles || scaleOverride != 1.0f) {
        DrawAircraftTriangle(backbuffer, x, y, tracked, color, scaleOverride);
    } else {
        // if (SHOW_VELOCITY) backbuffer.drawCircle(x, y, 3*scaleOverride, color);
        // else 
        backbuffer.fillSmoothCircle(x, y, AC_CIRCLE*scaleOverride, color);
    }
    return color;
}

void AircraftManager::DrawAircraftTriangle(LGFX_Sprite& backbuffer, int x, int y, 
    const TrackedAircraft& tracked, uint32_t color, float scaleOverride) const
{
    float altFactor = 1.0f;
    if (useAltitudeScaling) {
        altFactor = 1.6f - (tracked.state.baroAltitude / 12000.0f) * 0.9f;
        altFactor = max(0.7f, min(1.6f, altFactor));
    }
    altFactor *= scaleOverride;
#if 1
    // adjust heading for longitude scaling so chevron points in screen-space direction
    auto [sinA, cosA] = ScreenAngle(tracked);

    struct Pt { float lx, ly; };
    const Pt nose  = {  0.0f, -5.0f * altFactor };
    const Pt wingL = { -4.0f * altFactor,  2.0f * altFactor };
    const Pt wingR = {  4.0f * altFactor,  2.0f * altFactor };
    const Pt tail  = {  0.0f, -1.0f * altFactor };

    auto rotate = [&](const Pt& p) -> std::pair<float, float> {
        return { x + p.lx * cosA - p.ly * sinA,
                 y + p.lx * sinA + p.ly * cosA };
    };

    auto [nx, ny] = rotate(nose);
    auto [wlx, wly] = rotate(wingL);
    auto [wrx, wry] = rotate(wingR);
    auto [tx, ty] = rotate(tail);

    backbuffer.fillTriangle(nx, ny, wlx, wly, tx, ty, color);
    backbuffer.fillTriangle(nx, ny, wrx, wry, tx, ty, color);

#else
    // Airplane style from https://github.com/TechTalkies/flight-radar/
    // BUG: ignores scale

    const float dx = sinf(radians(tracked.state.trueTrack));
    const float dy = -cosf(radians(tracked.state.trueTrack));

    const float px = -dy;
    const float py = dx;

    constexpr float BODY_FRONT = 8.0f;
    constexpr float BODY_REAR = 6.0f;

    constexpr float WING_SPAN = 8.0f;
    constexpr float WING_SWEEP = 4.0f;

    // Fuselage endpoints
    const float noseX = x + dx * BODY_FRONT;
    const float noseY = y + dy * BODY_FRONT;

    const float tailX = x - dx * BODY_REAR;
    const float tailY = y - dy * BODY_REAR;

    // Rounded fuselage (implemented as 3 parallel lines)
    for (int i = -1; i <= 1; i++) {
        backbuffer.drawLine(
            noseX + px * i,
            noseY + py * i,
            tailX + px * i,
            tailY + py * i,
            color);
    }

    // Rounded ends
    backbuffer.fillCircle(noseX, noseY, 1, color);
    backbuffer.fillCircle(tailX, tailY, 1, color);

    // Wing triangle
    const float wingCenterX = x + dx * 2.5f;
    const float wingCenterY = y + dy * 2.5f;

    const float leftWingX =
        wingCenterX + px * WING_SPAN - dx * WING_SWEEP;

    const float leftWingY =
        wingCenterY + py * WING_SPAN - dy * WING_SWEEP;

    const float rightWingX =
        wingCenterX - px * WING_SPAN - dx * WING_SWEEP;

    const float rightWingY =
        wingCenterY - py * WING_SPAN - dy * WING_SWEEP;

    backbuffer.fillTriangle(
        wingCenterX,
        wingCenterY,
        leftWingX,
        leftWingY,
        rightWingX,
        rightWingY,
        color);
#endif
}

void AircraftManager::DrawVelocity(LGFX_Sprite& backbuffer, float x, float y, 
                                   const TrackedAircraft& tracked, uint32_t color) const
{
    auto [sinA, cosA] = ScreenAngle(tracked);

    float speed = tracked.state.velocity; // m/s
    // AC_VDIST is spacing between circle and start of velocity vector
    float v0 = AC_CIRCLE + AC_VDIST; 
    float v1 = AC_CIRCLE + AC_VDIST + speed * AC_VSCALE;
    backbuffer.drawWideLine(x + v0*sinA, y - v0*cosA,
                            x + v1*sinA, y - v1*cosA, AC_VECTOR, color);
    //backbuffer.drawSmoothLine(x + v0*sinA, y - v0*cosA,
    //                        x + v1*sinA, y - v1*cosA, color);
}   

void AircraftManager::DrawSquawkAlert(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const
{
    if (tracked.state.squawk == 7700 
     || tracked.state.squawk == 7600 
     || tracked.state.squawk == 7500) {
        bool blink = (millis() / 500) % 2 == 0;
        if (blink) {
            backbuffer.drawCircle(x, y, 10, lgfx::color888(255, 0, 0));
            backbuffer.drawCircle(x, y, 11, lgfx::color888(255, 0, 0));
        }

        const char* label = "EMER";
        if (tracked.state.squawk == 7600) label = "NOCOMM";
        if (tracked.state.squawk == 7500) label = "HIJACK";

        backbuffer.setTextSize(1);
        backbuffer.setTextColor(lgfx::color888(R7, 0, 0));
        backbuffer.drawString(label, x - 12, y - 16); // BUG: check placement
    }
}

uint32_t AircraftManager::GetAltitudeColor(const TrackedAircraft& tracked) const
{
    const float ft = tracked.state.baroAltitude * METER2FEET;
    const float d = 100;

    // approx same colours as adsbexchange.com
    if (ft < 1000+d)
        return lgfx::color888(R7, G3, 0);    // yellow/amber
    else if (ft < 2500+d)
        return lgfx::color888(R7, G5, 0);  
    else if (ft < 5000+d)
        return lgfx::color888(R7, G7, 0);      // yellow
    else if (ft < 7500+d)
        return lgfx::color888(R5, G7, 0);   
    else if (ft < 10000+d)
        return lgfx::color888(R3, G7, 0);  
    else if (ft < 15000+d)
        return lgfx::color888(0, G7, 0);      // green
    else if (ft < 20000+d)
        return lgfx::color888(0, G7, B2);   
    else
        return lgfx::color888(0, G7, B4);    // blueish green
}

float AircraftManager::LonScale() const {
    // at latitudes outside the equator, longitudes scale differently
    float cs = cos(radians(origin.second));
    if (cs <= 0.01) cs = 0.01; // safety valve for extreme latitudes
    return cs; 
}

// BUG: works only for sprites that are RGB332
// BUG: doesn't really look better
#if 0
void AircraftManager::drawSmoothCircle(LGFX_Sprite* spr, float cx, float cy, float r, float thickness, uint32_t color888) const {
  uint8_t* buf = (uint8_t*)spr->getBuffer();
  if (!buf) return;

  int32_t w = spr->width();
  int32_t h = spr->height();

  float half_t = thickness * 0.5f;
  float r_outer = r + half_t + 1.0f;
  float r_inner = r - half_t - 1.0f;
  if (r_inner < 0.0f) r_inner = 0.0f;

  int32_t x0 = std::max<int32_t>(0, floorf(cx - r_outer));
  int32_t x1 = std::min<int32_t>(w - 1, ceilf(cx + r_outer));
  int32_t y0 = std::max<int32_t>(0, floorf(cy - r_outer));
  int32_t y1 = std::min<int32_t>(h - 1, ceilf(cy + r_outer));

  // Extract foreground RGB888 components
  uint8_t fg_r = (color888 >> 16) & 0xFF;
  uint8_t fg_g = (color888 >> 8) & 0xFF;
  uint8_t fg_b = color888 & 0xFF;

  // Pre-pack solid RGB332 byte for fully opaque inner pixels
  uint8_t fg332 = (fg_r & 0xE0) | ((fg_g >> 3) & 0x1C) | (fg_b >> 6);

  float r_outer_sq = r_outer * r_outer;
  float r_inner_sq = r_inner * r_inner;

  for (int32_t y = y0; y <= y1; y++) {
    float dy = y - cy;
    float dy2 = dy * dy;
    uint8_t* row = buf + (y * w);

    for (int32_t x = x0; x <= x1; x++) {
      float dx = x - cx;
      float d2 = dx * dx + dy2;

      if (d2 > r_outer_sq || d2 < r_inner_sq) continue;

      float dist = fabsf(sqrtf(d2) - r);
      float alpha = (half_t + 0.5f) - dist;
      if (alpha <= 0.0f) continue;

      if (alpha >= 1.0f) {
        row[x] = fg332;
      } else {
        // Unpack existing RGB332 byte (3-bit R, 3-bit G, 2-bit B) to 8-bit channels
        uint8_t bg332 = row[x];
        uint8_t bg_r = ((bg332 >> 5) & 0x07) * 255 / 7;
        uint8_t bg_g = ((bg332 >> 2) & 0x07) * 255 / 7;
        uint8_t bg_b = (bg332 & 0x03) * 255 / 3;

        // Blend in 8-bit space
        uint8_t out_r = bg_r + (fg_r - bg_r) * alpha;
        uint8_t out_g = bg_g + (fg_g - bg_g) * alpha;
        uint8_t out_b = bg_b + (fg_b - bg_b) * alpha;

        // Repack back into RGB332
        row[x] = (out_r & 0xE0) | ((out_g >> 3) & 0x1C) | (out_b >> 6);
      }
    }
  }
}
#endif