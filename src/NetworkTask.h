#pragma once

#include <map>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "Types.h"
#include "models/TrackedAircraft.h"
#include "OpenSkyAuthTokenHandler.h"
#include "models/Weather.h"

#define WDAYS 2 // weather forecast days

class NetworkTask {
  private:
    String openskyId;
    String openskySecret;

    unsigned long fetchInterval = 0;
    volatile bool enabled = true; // fetch enabled

    LonLat lonlat_min, lonlat_max;

    SemaphoreHandle_t aircraftMutex = nullptr;
    std::map<long, TrackedAircraft> stagedAircraft;
    volatile bool newAircraftReady = false;
    volatile bool newUpdatePos = false;

    volatile struct Weather weather[1+WDAYS];
    volatile Timestamp weatherNext; // next request

    HttpRequestManager& http;
    OpenSkyAuthTokenHandler& authHandler;

    static void Main(void* param);

    void StageResult(std::map<long, TrackedAircraft> aircraft, bool isUpdate) {
        // stage results for main loop to pick up 
        // before fetching routes, so that the main loop can display aircraft immediately
        xSemaphoreTake(aircraftMutex, portMAX_DELAY);
        stagedAircraft = std::move(aircraft);
        newAircraftReady = true;
        if (isUpdate) newUpdatePos = true;
        xSemaphoreGive(aircraftMutex);
    }   

  public:
	NetworkTask(HttpRequestManager& httpManager, OpenSkyAuthTokenHandler& auth) 
              : http(httpManager), authHandler(auth) {
        weatherNext = millis()+ 0*1000L; // first request after 0 seconds
    }

	~NetworkTask() {}

    bool AircraftReady() {
        return newAircraftReady && xSemaphoreTake(aircraftMutex, 0) == pdTRUE;
    }

    std::map<long, TrackedAircraft> AircraftGet(bool *newPosData) {
        std::map<long, TrackedAircraft> ac = std::move(stagedAircraft);  
        *newPosData = newUpdatePos;
        newUpdatePos = false;
        newAircraftReady = false;
        xSemaphoreGive(aircraftMutex);
        return ac;
    }

    void Enable(bool yes) {
        enabled = yes;
    }

    volatile struct Weather *getWeather(int day = 0) {
        // BUG: should be protected, and make a copy
        if (weather[day].time == 0) return nullptr;
        return &weather[day];
    }

    // do this before start and when needed
    void OpenskyConfig(const String id, const String secret, LonLat mn, LonLat mx) {
        // calculate how often we can call OpenSky API before being rate limited
        constexpr int MS_PER_DAY = 24 * 60 * 60 * 1000;
        constexpr int ANONYMOUS_TOKENS_PER_DAY = 400;
        constexpr int AUTHED_TOKENS_PER_DAY = 4000;
        constexpr int TOKEN_BUFFER = 3;
        int dailyRequestBudget = ANONYMOUS_TOKENS_PER_DAY - TOKEN_BUFFER;

        openskyId = id;
        openskySecret = secret;
        const String token = authHandler.GetValidToken(openskyId, openskySecret);
        if (!token.isEmpty())
            dailyRequestBudget = AUTHED_TOKENS_PER_DAY - TOKEN_BUFFER;

        fetchInterval = MS_PER_DAY / dailyRequestBudget;

        lonlat_min = mn;
        lonlat_max = mx;

    }

    // do this only once
    void Start() {
        // start background network task with 10KB stack (to handle JSON parsing)
        aircraftMutex = xSemaphoreCreateMutex();
        xTaskCreate(Main, "network", 10240, this, 1, nullptr);
    }
};
