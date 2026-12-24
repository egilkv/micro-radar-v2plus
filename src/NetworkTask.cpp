
#include "NetworkTask.h"

#define EVENT_FETCH   (1UL << 0)
#define EVENT_ROUTE   (1UL << 1)
#define EVENT_WEATHER (1UL << 2)
static volatile EventGroupHandle_t events;
static volatile TimerHandle_t fetchTimer;
static volatile TimerHandle_t weatherTimer;

void NetworkTask::Main(void* param)
{
    NetworkTask* self = static_cast<NetworkTask*>(param);
    
    events = xEventGroupCreate();
    // schedule initial fetch:
    xEventGroupSetBits(events, EVENT_FETCH | EVENT_WEATHER);
    /* create a one-shot timer for fetchinterval */
    fetchTimer = xTimerCreate(
        "fetchTimer",
        pdMS_TO_TICKS(self->fetchInterval),
        pdFALSE,           // one-shot 
        NULL,              // optional Timer ID
        fetchTimerCallback
    );
    weatherTimer = xTimerCreate(
        "weatherTimer",
        pdMS_TO_TICKS(5*60*1000L), // BUG: next one in 5 minutes
        pdFALSE,           // one-shot 
        NULL,              // optional Timer ID BUG: have common callback 
        weatherTimerCallback
    );


    // local working copies
    std::map<long, TrackedAircraft> localAircraft;

    EventBits_t uxBits;
    for (;;) {
        uxBits = xEventGroupWaitBits(
            events,
            EVENT_FETCH | EVENT_ROUTE | EVENT_WEATHER,    // events to wait for
            pdTRUE,       // clear matched bits
            pdFALSE,      // wait for ANY of the above
            portMAX_DELAY // BUG: review pdMS_TO_TICKS(1000) for 1 sec
        );

        Timestamp now = millis();
        
        if (uxBits & EVENT_FETCH) { 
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
                // BUG: should pause before next attempt
                continue;
            }

            // for debug:
            int existing = 0;
            int onground = 0;
            int newones = 0;
            int disappeared = 0;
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

            Serial.printf("[NET] OK planes=%d new=%d onground=%d disappeared=%d heap=%lu->%lu\n",
                            existing+newones, newones, onground, disappeared, freeheap, ESP.getFreeHeap());

            // stage results for main loop to pick up 
            // before fetching routes, so that the main loop can display aircraft immediately
            self->StageResult(localAircraft, true); // make a copy for main loop to read

            if (self->fetchEnabled) scheduleFetch();
        }

        if (uxBits & EVENT_ROUTE) { 
            int fetched = 0;

            // fetch one route per plane that needs it
            constexpr unsigned long RETRY_INTERVAL = 5*60*1000; // try every 5 minutes
            // BUG: revise this entire mechanism
            for (auto& [icao, tracked] : localAircraft) {
                if (tracked.state.onGround) continue; // should not happen
                if (tracked.fetched != 0) { // fetched earlier?
                    if (tracked.route.length() > 0) continue; // already have a route
                    if (now - tracked.fetched < RETRY_INTERVAL) continue;
                    // BUG: retry instead
                    continue;
                }
                // fetch
                if (tracked.state.callsign.isempty()) {
                    tracked.route = "";
                    tracked.fetched = now;
                    continue;
                }
                String callsign = tracked.state.callsign.string();
                String prefix = callsign.substring(0,2);
#if 1 // simplified lookup, route only, ignores direction of travel
                String url = "https://vrs-standing-data.adsb.lol/routes/" + prefix + "/" + callsign + ".txt";

                HttpResult routeResult = self->http.Get(url, {}, {});

                if (routeResult.success && routeResult.statusCode == 200) {
                    String iata = routeResult.response;
                    tracked.route = iata;
                    tracked.fetched = now;
                    ++fetched;
                } else {
                    tracked.route = "";
                    tracked.fetched = now;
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

                            tracked.route = (dotOrigin > dotDest) ?
                                { to + rightarrow + from, now } :
                                { from + rightarrow + to, now };
                            tracked.fetched = now;
                        } else {
                            iata.replace("-", rightarrow);
                            tracked.route = iata;
                            tracked.fetched = now;

                        }
                        ++fetched;
                    } else {
                        tracked.route = "";
                        tracked.fetched = now;
                    }
                } else {
                    tracked.route = "";
                }
#endif
            }
            if (fetched > 0) {
                Serial.printf("[NET] Fetched routes=%d\n", fetched);
                self->StageResult(localAircraft, false); // allow immediate update 
            }
        } 

        if (uxBits & EVENT_WEATHER) { 
#if 1             
            // example:
            //   https://api.open-meteo.com/v1/forecast?
            //   latitude=60&
            //   longitude=10&
            //   hourly=temperature_2m,weather_code,precipitation&
            //   current=precipitation,rain,is_day
            std::vector<std::pair<String, String>> headers = {};

            HttpResult result = self->http.Get(
                    "https://api.open-meteo.com/v1/forecast",
                    {
                    {"latitude", String((self->lonlat_min.second+self->lonlat_max.second)/2, 4)},
                    {"longitude", String((self->lonlat_min.first+self->lonlat_max.first)/2, 4)},
                    {"timezone", "auto"},
                    {"forecast_days", String(WDAYS)},
                    {"current", "weather_code,temperature_2m,wind_speed_10m,precipitation,rain,is_day"},
                    {"daily", "weather_code,temperature_2m_min,temperature_2m_max,wind_speed_10m_max,precipitation_sum"}
                    },
                    headers
                );
            if (result.success && result.statusCode == 200) {
                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, result.response);
                if (!err) {
                    String ftime = doc["current"]["time"] | ""; 
                    self->weather[0].code = doc["current"]["weather_code"] | -1; // WMO weather code (e.g., 0 = clear, 61 = rain)
                    self->weather[0].temp_min = self->weather[0].temp_max = doc["current"]["temperature_2m"] | -274.0f;
                    self->weather[0].wind = doc["current"]["wind_speed_10m"] | -1.0f;
                    self->weather[0].prec = doc["current"]["precipitation"] | -1.0f;
                    self->weather[0].isDay = doc["current"]["is_day"] | 1;
                    // format "2026-12-20T20:00"
                    self->weather[0].mday = (ftime.length() >= 10) ? atoi(ftime.substring(8,10).c_str()) : 0;
                    for (int d=1; d <= WDAYS; ++d) {
                        String ftime = doc["daily"]["time"][d-1] | ""; 
                        self->weather[d].code = doc["daily"]["weather_code"][d-1] | -1;
                        self->weather[d].temp_min = doc["daily"]["temperature_2m_min"][d-1] | -274.0f;
                        self->weather[d].temp_max = doc["daily"]["temperature_2m_max"][d-1] | -274.0f;
                        self->weather[d].wind = doc["daily"]["wind_speed_10m_max"][d-1] | -1.0f;
                        self->weather[d].prec = doc["daily"]["precipitation_sum"][d-1] | -1.0f;
                        self->weather[d].isDay = 1;
                        // format "2026-12-20"
                        self->weather[d].mday = (ftime.length() >= 10) ? atoi(ftime.c_str()+8) : 0;
                    }
                    String time = doc["current"]["time"] | "n/a";
                    for (int d=0; d <= WDAYS; ++d)
                    Serial.printf("[WR] %s Temp: %.1f C | Wind: %.1f km/h | Rain: %.1f mm | Code: %d\n", 
                        time.c_str(), self->weather[d].temp_min, self->weather[d].wind, self->weather[d].prec, self->weather[d].code);
                } else {
                    Serial.printf("[WR] err %d\n");
                }
            } else {
                Serial.printf("[WR] HTTP error: %d\n", result.statusCode);
            }
#else // MET.NO is 30 Kbytes and does not work as is
           std::vector<std::pair<String, String>> headers = {};
            HttpResult result = self->http.Get(
                    "https://api.met.no/weatherapi/locationforecast/2.0/compact",
                    {
                    {"lat", String((self->lonlat_min.second+self->lonlat_max.second)/2, 4)},
                    {"lon", String((self->lonlat_min.first+self->lonlat_max.first)/2, 4)}
                    },
                    headers
                );
            if (result.success && result.statusCode == 200) {
                JsonDocument filter; 
                filter["properties"]["timeseries"][0]["time"] = true;
                filter["properties"]["timeseries"][0]["data"]["instant"]["details"]["air_temperature"] = true;
                filter["properties"]["timeseries"][0]["data"]["instant"]["details"]["wind_speed"] = true;
                filter["properties"]["timeseries"][0]["data"]["next_1_hours"]["summary"]["symbol_code"] = true;

                JsonDocument doc;
                DeserializationError err = deserializeJson(doc, result.response, DeserializationOption::Filter(filter));
                if (!err) {
                    auto first = doc["properties"]["timeseries"][0];
                    const char* t = first["time"];
                    float temp = first["data"]["instant"]["details"]["air_temperature"];
                    float wind = first["data"]["instant"]["details"]["wind_speed"];
                    const char* sym = first["data"]["next_1_hours"]["summary"]["symbol_code"];

                    Serial.printf("[WR] %s | %.1f C | wind %.1f m/s | %s\n", t, temp, wind, sym ? sym : "n/a");
                } else {
                    Serial.printf("[WR] err %d\n")
                }
            } else {
                Serial.printf("HTTP error: %d\n", result.statusCode);
            }
#endif
            scheduleWeather();
        }
    }
}

/* static: executes in the RTOS Timer Service (Daemon) Task context */
void NetworkTask::fetchTimerCallback(TimerHandle_t xTimer)
{
    (void)xTimer;
    xEventGroupSetBits(events, EVENT_FETCH);
}

// static:
void NetworkTask::scheduleFetch()
{
    // taskENTER_CRITICAL(); // BUG: undefined?
    // start timer only if not running already
    // NOTE: if doing an xTimerStart always, the timer will be restarted 
    if (fetchTimer && xTimerIsTimerActive(fetchTimer) == pdFALSE)
        xTimerStart(fetchTimer, 0); // NOTE: always 0 for xTicksToWait
    // taskEXIT_CRITICAL();
}

// static:
void NetworkTask::scheduleFetchNow()
{
    // if timer running already, do nothing to prevent over-fetch
    // taskENTER_CRITICAL(); // BUG: undefined?
    if (!fetchTimer || xTimerIsTimerActive(fetchTimer) == pdFALSE) 
        xEventGroupSetBits(events, EVENT_FETCH);
    // taskEXIT_CRITICAL();
}

// static:
void NetworkTask::scheduleRouteNow()
{
    xEventGroupSetBits(events, EVENT_ROUTE);
}

/* static: executes in the RTOS Timer Service (Daemon) Task context */
void NetworkTask::weatherTimerCallback(TimerHandle_t xTimer)
{
    (void)xTimer;
    xEventGroupSetBits(events, EVENT_WEATHER);
}

// static:
void NetworkTask::scheduleWeather()
{
    // taskENTER_CRITICAL(); // BUG: undefined? needed?
    // start timer only if not running already
    // NOTE: if doing an xTimerStart always, the timer will be restarted 
    if (weatherTimer && xTimerIsTimerActive(weatherTimer) == pdFALSE)
        xTimerStart(weatherTimer, 0); // NOTE: always 0 for xTicksToWait   
    // taskEXIT_CRITICAL();
}

#if 0 // how to deal with event bits and timers thereof
// NOTE:
// Enable timers in FreeRTOSConfig.h. Make sure configUSE_TIMERS is set to 1
// and FreeRTOS/Source/timers.c is included in your build.

#include "timers.h"
#include "event_groups.h"

#define BIT_TIMEOUT_EVENT (1UL << 0)

static EventGroupHandle_t xEvents;
static TimerHandle_t xDelayTimer;

/* Executes in the RTOS Timer Service (Daemon) Task context */
static void prvTimerCallback(TimerHandle_t xTimer)
{
    (void)xTimer;
    // optional: (EventBits_t)pvTimerGetTimerID(xTimer)
    xEventGroupSetBits(xEvents, BIT_TIMEOUT_EVENT);
}

void vScheduleFutureBit(void)
{
    xEvents = xEventGroupCreate();

    /* Create a one-shot timer for 500 ms */
    xDelayTimer = xTimerCreate(
        "FutureBitTimer",
        pdMS_TO_TICKS(500),
        pdFALSE,           /* pdFALSE = one-shot, pdTRUE = periodic */
        NULL,              /* Optional Timer ID (can store bit mask here) */
        prvTimerCallback
    );

    // start timer only if not running already
    // NOTE: if doing an xTimerStart always, the timer will be restarted from zero
    if (xDelayTimer != NULL) {
        taskENTER_CRITICAL()
        if (xTimerIsTimerActive(xDelayTimer) == pdFALSE)
            xTimerStart(xDelayTimer, 0); // NOTE: always 0 for xTicksToWait
        taskEXIT_CRITICAL();
    }
}

// How to consume bits:
#define BIT_TIMEOUT_EVENT (1UL << 0)
#define BIT_SENSOR_READY  (1UL << 1)

    EventBits_t uxBits;
    const EventBits_t uxBitsToWaitFor = (BIT_TIMEOUT_EVENT | BIT_SENSOR_READY);

    for (;;)
    {
        uxBits = xEventGroupWaitBits(
            xEvents,            /* The event group being tested */
            uxBitsToWaitFor,    /* The bits within the event group to wait for */
            pdTRUE,             /* xClearOnExit: pdTRUE clears matched bits before returning */
            pdFALSE,            /* xWaitForAllBits: pdFALSE = ANY bit (OR), pdTRUE = ALL bits (AND) */
            pdMS_TO_TICKS(1000) /* Max time to wait (use portMAX_DELAY to wait forever) */
        );

        if ((uxBits & BIT_TIMEOUT_EVENT) != 0)
        {
            /* Handle timeout event */
        }

        if ((uxBits & BIT_SENSOR_READY) != 0)
        {
            /* Handle sensor event */
        }
        
        if ((uxBits & uxBitsToWaitFor) == 0)
        {
            /* xEventGroupWaitBits() returned because the 1000 ms wait timed out */
        }
    }


#endif