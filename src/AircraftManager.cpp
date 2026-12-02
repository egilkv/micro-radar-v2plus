
#define SHOW_VELOCITY 1 // show velocity vector instead of speed reading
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
    if (!renderText.isEmpty()) displayInfoText = renderText == "true" ? true : false;
    if (!renderTris.isEmpty()) displayTriangles = renderTris == "true" ? true : false;
    const String rangeLabels = configServer.GetStoredString("rangelabels");
    const String showMap = configServer.GetStoredString("showmap");
    if (unitsStr == "metric") units = METRIC;
    else if (unitsStr == "aviation") units = AVIATION;
    const String pingEffect = configServer.GetStoredString("ping");
    if (!altSize.isEmpty()) useAltitudeScaling = altSize == "true";
    if (!pingEffect.isEmpty()) displayPingEffect = pingEffect == "true";
    const String rotation = configServer.GetStoredString("rotation");
    if (!rangeLabels.isEmpty()) displayRangeLabels = rangeLabels == "true";
    if (!rotation.isEmpty()) screenRotation = rotation.toFloat();
    if (!showMap.isEmpty()) displayMap = showMap == "true";

    // calculate how often we can call OpenSky API before being rate limited
    constexpr int MS_PER_DAY = 24 * 60 * 60 * 1000;
    constexpr int ANONYMOUS_TOKENS_PER_DAY = 400;
    constexpr int AUTHED_TOKENS_PER_DAY = 4000;
    constexpr int TOKEN_BUFFER = 3;
    int dailyRequestBudget = ANONYMOUS_TOKENS_PER_DAY - TOKEN_BUFFER;

    openskyId = configServer.GetStoredString("opensky-id");
    openskySecret = configServer.GetStoredString("opensky-secret");
    const String token = authHandler.GetValidToken(openskyId, openskySecret);
    if (!token.isEmpty())
        dailyRequestBudget = AUTHED_TOKENS_PER_DAY - TOKEN_BUFFER;

    fetchInterval = MS_PER_DAY / dailyRequestBudget;

#if HAVE_MAP
    if (displayMap) {
        float scaleY = -SCREEN_RADIUS / radius;
        float scaleX = -scaleY * LonScale();
        map_fc.Parse(map_geojson, origin, scaleX, scaleY, screenRotation);
    }
#endif // HAVE_MAP

    // start background network task with 10KB stack (to handle JSON parsing)
    aircraftMutex = xSemaphoreCreateMutex();
    routesMutex = xSemaphoreCreateMutex();
    xTaskCreate(NetworkTaskFunc, "network", 10240, this, 1, nullptr);
}

void AircraftManager::Update()
{
    // merge new data from background task if available
    if (newAircraftReady && xSemaphoreTake(aircraftMutex, 0) == pdTRUE) {
        Timestamp now = millis();
        int newones = 0;
        int deleted = 0;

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
        stagedAircraft.clear();
        newAircraftReady = false;
        xSemaphoreGive(aircraftMutex);

        stats.Update(trackedAircraft, now);

        Serial.printf("[UPDATE] planes=%d new=%d deleted=%d heap=%lu\n",
                 trackedAircraft.size(), newones, deleted, ESP.getFreeHeap());   
    }

    if (newRoutesReady && xSemaphoreTake(routesMutex, 0) == pdTRUE) {
        routeCache = std::move(stagedRoutes);  
        newRoutesReady = false;
        xSemaphoreGive(routesMutex);
    }

    // tick all aircraft for position interpolation
    for (auto& [icao, tracked] : trackedAircraft) {
        tracked.Tick();
    }
}

void AircraftManager::NetworkTaskFunc(void* param)
{
    AircraftManager* self = static_cast<AircraftManager*>(param);

    // local working copies
    std::map<long, TrackedAircraft> localAircraft;
    std::map<long, CachedRoute> localRoutes;

    while (true) {
        unsigned long freeheap = ESP.getFreeHeap(); // for debugging memory issues

        // auth
        const String token = self->authHandler.GetValidToken(
            self->openskyId,
            self->openskySecret
        );

        std::vector<std::pair<String, String>> headers = {};
        if (!token.isEmpty()) headers.push_back({ "Authorization", "Bearer " + token });

        // fetch aircraft
        HttpResult result = self->http.Get(
            "https://opensky-network.org/api/states/all",
            {
              {"lamin", String(self->origin.second - self->radius)},
              {"lamax", String(self->origin.second + self->radius)},
              {"lomin", String(self->origin.first - self->radius / self->LonScale())},
              {"lomax", String(self->origin.first + self->radius / self->LonScale())}
            },
            headers
        );

        if (!result.success || result.statusCode != 200) {
            Serial.printf("[NET] Failed, heap=%lu: ", freeheap);
            Serial.println(result.success ? String(result.statusCode) : result.errorMessage);
            continue;
        }

        Timestamp now = millis();
        // for debug:
        int existing = 0;
        int onground = 0;
        int newones = 0;
        int disappeared = 0;
        int stale = 0;

        {
            JsonDocument doc;
            deserializeJson(doc, result.response);
            auto aircraft = JsonParser::ParseArray<Aircraft>(doc["states"]);

            // update local tracked aircraft
            for (auto& ac : aircraft) {
                auto it = localAircraft.find(ac.icao24.get());
                if (it == localAircraft.end()) {
                    if (ac.onGround) { // not found and on ground, ignore
                    } else { // not found and in air, add new
                        localAircraft.emplace(ac.icao24.get(), TrackedAircraft{ ac, now });
                        ++newones;
                    }
                } else {
                    if (ac.onGround) {
                        it = localAircraft.erase(it);
                        ++onground;
                    } else {
                        it->second.Update(ac, now);
                        ++existing;
                    }
                }
            }

            // remove disappeared planes
            for (auto it = localAircraft.begin(); it != localAircraft.end(); ) {
                bool present = std::any_of(aircraft.begin(), aircraft.end(),
                    [&](const Aircraft& ac) { return ac.icao24.get() == it->first; });
                if (!present) {
                    it = localAircraft.erase(it);
                    ++disappeared;
                } else {
                    ++it;
                }
            }
        }


        // clean stale routes for planes no longer tracked
        for (auto it = localRoutes.begin(); it != localRoutes.end(); ) {
            if (localAircraft.find(it->first) == localAircraft.end()) {
                it = localRoutes.erase(it);
                ++stale;
            } else {
                ++it;
            }
        }

        Serial.printf("[NET] OK planes=%d, new=%d, onground=%d disappeared=%d stale=%d heap=%lu->%lu\n",
                           existing+newones, newones, onground, disappeared, stale, freeheap, ESP.getFreeHeap());

        // stage results for main loop to pick up 
        // before fetching routes, so that the main loop can display aircraft immediately
        xSemaphoreTake(self->aircraftMutex, portMAX_DELAY);
        self->stagedAircraft = localAircraft; // make a copy for main loop to read
        self->newAircraftReady = true;
        xSemaphoreGive(self->aircraftMutex);

        int fetched = 0;

        // fetch one route per plane that needs it
        constexpr unsigned long RETRY_INTERVAL = 300000;
        for (auto& [icao, tracked] : localAircraft) {
            auto it = localRoutes.find(icao);
            if (it != localRoutes.end()) {
                if (it->second.route.length() > 0) continue; // already have a route
                if (now - it->second.fetchedAt < RETRY_INTERVAL) continue;
            }
            if (tracked.state.onGround) {
                // no need to fetch route for planes on the ground
                continue;
            }
            if (tracked.state.callsign.isempty()) {
                localRoutes[icao] = { "", now };
                continue;
            }
            String callsign = tracked.state.callsign.string();
            String prefix = callsign.substring(0,2);
#if 1 // simplified lookup, route only, ignores direction of travel
            String url = "https://vrs-standing-data.adsb.lol/routes/" + prefix + "/" + callsign + ".txt";

            HttpResult routeResult = self->http.Get(url, {}, {});

            if (routeResult.success && routeResult.statusCode == 200) {
                String iata = routeResult.response;
                //iata.replace("-", rightarrow);
                localRoutes[icao] = { iata, now };
                ++fetched;
            } else {
                localRoutes[icao] = { "", now };
            }   
#else
            String url = "https://vrs-standing-data.adsb.lol/routes/" + prefix + "/" + callsign + ".json";

            HttpResult routeResult = self->http.Get(url, {}, {});

            if (routeResult.success && routeResult.statusCode == 200) {
                JsonDocument rdoc;
                deserializeJson(rdoc, routeResult.response);
                String iata = rdoc["_airport_codes_iata"] | "";
                if (iata.length() > 0) {
                    JsonArray airports = rdoc["_airports"];
                    if (airports.size() >= 2) {
                        float originLat = airports[0]["lat"] | 0.0f;
                        float originLon = airports[0]["lon"] | 0.0f;
                        float destLat = airports[airports.size() - 1]["lat"] | 0.0f;
                        float destLon = airports[airports.size() - 1]["lon"] | 0.0f;

                        float headingRad = radians(tracked.state.trueTrack);
                        float hdgX = sin(headingRad);
                        float hdgY = cos(headingRad);

                        float toOriginX = originLon - tracked.state.longitude;
                        float toOriginY = originLat - tracked.state.latitude;
                        float toDestX = destLon - tracked.state.longitude;
                        float toDestY = destLat - tracked.state.latitude;

                        float dotOrigin = hdgX * toOriginX + hdgY * toOriginY;
                        float dotDest = hdgX * toDestX + hdgY * toDestY;

                        int sep = iata.indexOf('-');
                        String from = iata.substring(0, sep);
                        String to = iata.substring(sep + 1);

                        if (dotOrigin > dotDest)
                            localRoutes[icao] = { to + rightarrow + from, now };
                        else
                            localRoutes[icao] = { from + rightarrow + to, now };
                    } else {
                        iata.replace("-", rightarrow);
                        localRoutes[icao] = { iata, now };
                    }
                    ++fetched;
                } else {
                    localRoutes[icao] = { "", now };
                }
            } else {
                localRoutes[icao] = { "", now };
            }
#endif
        }

        if (fetched > 0) {
            Serial.printf("[NET] Fetched routes=%d\n", fetched);

            // stage results for main loop to pick up
            xSemaphoreTake(self->routesMutex, portMAX_DELAY);
            self->stagedRoutes = localRoutes; // make a copy for main loop to read
            self->newRoutesReady = true;
            xSemaphoreGive(self->routesMutex);
        }

        // delay until next fetch
        vTaskDelay(pdMS_TO_TICKS(self->fetchInterval));
    }
}

void AircraftManager::Draw(LGFX_Sprite& backbuffer, float sweepAngle)
{
    DrawRadarCircles(backbuffer);

#if HAVE_MAP
    if (displayMap) {
        // draw map below everything else
        map_fc.Draw(backbuffer,
                    SCREEN_CENTRE, SCREEN_CENTRE, 
                    lgfx::color888(80, 80, 0)); // brown-ish
    }
#endif // HAVE_MAP

#if HAVE_HISTORY
    for (auto& [icao, tracked] : trackedAircraft) {
        // show history trail first so it does not appear on top of other info
        int x0;
        int y0;
        for (int i = 0; i < tracked.history.size(); i++) {
            auto& entry = tracked.history[i];
            if (i > 0) {
                backbuffer.drawLine(x0, y0, entry.hx, entry.hy, lgfx::color888(0, 0, 120)); // dark blue
            }
            x0 = entry.hx;
            y0 = entry.hy;
        }
    }
#endif
    for (auto& [icao, tracked] : trackedAircraft) {
        if (tracked.state.onGround) continue; // should not happen

        tracked.Tick();
        LonLat pred = tracked.GetDisplayPosition();
        ScreenXY screen = ProjectCoordinateToScreen(pred);
        int x = screen.first;
        int y = screen.second;

        uint32_t color = (stats.IsMilitary(tracked) && !stats.IsHelicopter(tracked))
            ? lgfx::color888(0, 100, 255)
            : GetProximityColor(tracked);

        // pulse ring: expands and fades after sweep hits
        float pdx = x - SCREEN_CENTRE;
        float pdy = y - SCREEN_CENTRE;
        float planeAngle = atan2(pdy, pdx);
        if (planeAngle < 0) planeAngle += 2.0f * PI;

        float angleDiff = (sweepAngle + 0.2f) - planeAngle;
        if (angleDiff < 0) angleDiff += 2.0f * PI;
        if (angleDiff > 2.0f * PI) angleDiff -= 2.0f * PI;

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

        if (displayInfoText)
            DrawAircraftInfo(backbuffer, x, y, tracked);

        if (tracked.state.category == 7 || stats.IsHelicopter(tracked)) {
            float altFactor = 1.0f;
            if (useAltitudeScaling) {
                altFactor = 1.6f - (tracked.state.baroAltitude / 12000.0f) * 0.9f;
                altFactor = max(0.7f, min(1.6f, altFactor));
            }
            int r = (int)(5.0f * altFactor);
            backbuffer.drawCircle(x, y, r, color);
            backbuffer.drawCircle(x, y, r - 1, color);
        } else if (displayTriangles) {
            DrawAircraftTriangle(backbuffer, x, y, tracked, color);
        } else {
            if (SHOW_VELOCITY) backbuffer.drawCircle(x, y, 3, color);
            else backbuffer.fillCircle(x, y, 3, color);
        }
        DrawVelocity(backbuffer, x, y, tracked);
        DrawSquawkAlert(backbuffer, x, y, tracked);
    }
}

void AircraftManager::DrawRadarCircles(LGFX_Sprite& backbuffer) const
{
    backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, SCREEN_OUTER, lgfx::color888(0, 200, 0));
    backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, (SCREEN_OUTER / 3) * 2, lgfx::color888(0, 64, 0));
    backbuffer.drawCircle(SCREEN_CENTRE, SCREEN_CENTRE, SCREEN_OUTER / 3, lgfx::color888(0, 32, 0));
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
            String label;
            if (units == METRIC)
                label = String((int)distKm) + " km";
            else if (units == AVIATION)
                label = String((int)(distKm * 0.5400f)) + " nm";
            else
                label = String((int)(distKm * 0.6214f)) + " mi";

            int ringR = SCREEN_OUTER * i / 3;
            float lx = 2.0f;
            float ly = (float)ringR;
            float rx = lx * cosA - ly * sinA;
            float ry = lx * sinA + ly * cosA;
            backbuffer.drawString(label, SCREEN_CENTRE + (int)rx, SCREEN_CENTRE + (int)ry - tft.fontHeight());
        }
    }
}

ScreenXY AircraftManager::ProjectCoordinateToScreen(LonLat pred) const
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

    const short x = static_cast<short>(SCREEN_CENTRE + normX * SCREEN_RADIUS);
    const short y = static_cast<short>(SCREEN_CENTRE + normY * SCREEN_RADIUS);

    return { x, y };
}

void AircraftManager::DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const
{
    const int lineHeight = tft.fontHeight() + 1;
    Callsign callsign(tracked.state.callsign.get());
    if (callsign.isempty()) callsign.set("n/a")    ;

    backbuffer.setTextSize(1);
    backbuffer.setTextColor(lgfx::color888(0, 200, 0));
    backbuffer.drawString(callsign.get(), x + 5, y + 5);

    backbuffer.setTextColor(lgfx::color888(0, 128, 0));
    int line = 1;
    auto it = routeCache.find(tracked.state.icao24.get());
    if (it != routeCache.end() && it->second.route.length() > 0) {
        backbuffer.drawString(it->second.route, x + 5, y + 5 + lineHeight * line);
        line++;
    }

    int speed, alt;
    if (units == METRIC) {
        speed = (int)(tracked.state.velocity * 3.6f);
        alt = max(0, (int)tracked.state.baroAltitude);
        if (!SHOW_VELOCITY) {
            backbuffer.drawString(String(speed) + " km/h", x + 5, y + 5 + lineHeight * line);
            line++;
        }
        backbuffer.drawString(String(alt) + " m", x + 5, y + 5 + lineHeight * line);
    } else if (units == AVIATION) {
        speed = (int)(tracked.state.velocity * 1.944f);
        alt = max(0, (int)(tracked.state.baroAltitude * 3.281f));
        if (!SHOW_VELOCITY) {
            backbuffer.drawString(String(speed) + " kt", x + 5, y + 5 + lineHeight * line);
            line++;
        }
        backbuffer.drawString("FL" + String(alt / 100), x + 5, y + 5 + lineHeight * line);
    } else {
        speed = (int)(tracked.state.velocity * 2.237f);
        alt = max(0, (int)(tracked.state.baroAltitude * 3.281f));
        if (!SHOW_VELOCITY) {
            backbuffer.drawString(String(speed) + " mph", x + 5, y + 5 + lineHeight * line);
            line++;
        }
        backbuffer.drawString(String(alt) + " ft", x + 5, y + 5 + lineHeight * line);
    }
}

std::pair<float, float> AircraftManager::ScreenAngle(const TrackedAircraft& tracked) const
{
    // heading in screen-space direction
    float hdgRad = radians(tracked.state.trueTrack);
    float screenAngle = atan2(sin(hdgRad) * LonScale(), cos(hdgRad));
    screenAngle += radians(screenRotation);
    return { sin(screenAngle), cos(screenAngle) }; // in radians
}

void AircraftManager::DrawAircraftTriangle(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t color, float scaleOverride) const
{
    float altFactor = 1.0f;
    if (useAltitudeScaling) {
        altFactor = 1.6f - (tracked.state.baroAltitude / 12000.0f) * 0.9f;
        altFactor = max(0.7f, min(1.6f, altFactor));
    }
    if (scaleOverride > 0.0f) altFactor *= scaleOverride;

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
}

void AircraftManager::DrawVelocity(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const
{
    auto [sinA, cosA] = ScreenAngle(tracked);

    float speed = tracked.state.velocity; // m/s, 200 is typical for a jet 
    int v0 = 0; // circle radius is 3
    int v1 = 3 + 1 + (speed * 8.0 / 200.0); // typical length is 8 outside circle 
    backbuffer.drawLine(x + v0*sinA, y - v0*cosA,
                        x + v1*sinA, y - v1*cosA, lgfx::color888(0, 255, 0));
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
        backbuffer.setTextColor(lgfx::color888(255, 0, 0));
        backbuffer.drawString(label, x - 12, y - 16);
    }
}

uint32_t AircraftManager::GetProximityColor(const TrackedAircraft& tracked) const
{
    constexpr float CLOSE_THRESHOLD = 2000.0f;   // 2km — red
    constexpr float MEDIUM_THRESHOLD = 5000.0f;  // 5km — yellow

    float minDist = 999999.0f;

    for (const auto& [icao, other] : trackedAircraft) {
        if (other.state.icao24.get() == tracked.state.icao24.get()) continue;
        if (other.state.onGround) continue;

        float dist = stats.DistanceBetweenAircraft(tracked, other);
        if (dist < minDist) minDist = dist;
    }

    if (minDist < CLOSE_THRESHOLD)
        return lgfx::color888(255, 0, 0);      // red
    if (minDist < MEDIUM_THRESHOLD)
        return lgfx::color888(255, 200, 0);    // yellow/amber
    return lgfx::color888(0, 255, 0);          // green (default)
}

float AircraftManager::LonScale() const {
    // at latitudes outside the equator, longitudes scale differently
    float cs = cos(radians(origin.second));
    if (cs <= 0.01) cs = 0.01; // safety valve for extreme latitudes
    return cs; 
}