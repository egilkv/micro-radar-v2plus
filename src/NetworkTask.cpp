
#include "NetworkTask.h"

void NetworkTask::Main(void* param)
{
    NetworkTask* self = static_cast<NetworkTask*>(param);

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
              {"lamin", String(self->lonlat_min.second)},
              {"lamax", String(self->lonlat_max.second)},
              {"lomin", String(self->lonlat_min.first)},
              {"lomax", String(self->lonlat_max.first)}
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
            if (tracked.state.onGround) { // should not happen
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