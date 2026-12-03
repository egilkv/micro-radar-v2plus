#pragma once

#include <map>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "Types.h"
#include "models/TrackedAircraft.h"
#include "OpenSkyAuthTokenHandler.h"

class NetworkTask {
  private:
    String openskyId;
    String openskySecret;

    unsigned long fetchInterval = 0;

    LonLat lonlat_min, lonlat_max;

    SemaphoreHandle_t aircraftMutex = nullptr;
    std::map<long, TrackedAircraft> stagedAircraft;
    volatile bool newAircraftReady = false;

    SemaphoreHandle_t routesMutex = nullptr;
    std::map<long, CachedRoute> stagedRoutes;
    volatile bool newRoutesReady = false;

    HttpRequestManager& http;
    OpenSkyAuthTokenHandler& authHandler;

    static void Main(void* param);

  public:
	NetworkTask(HttpRequestManager& httpManager, OpenSkyAuthTokenHandler& auth) 
              : http(httpManager), authHandler(auth) {

    }

	~NetworkTask() {}

    bool AircraftReady() {
        return newAircraftReady && xSemaphoreTake(aircraftMutex, 0) == pdTRUE;
    }

    bool RoutesReady() {
         return newRoutesReady && xSemaphoreTake(routesMutex, 0) == pdTRUE;
    }

    std::map<long, TrackedAircraft> AircraftGet() {
        std::map<long, TrackedAircraft> ac = std::move(stagedAircraft);  
        newAircraftReady = false;
        xSemaphoreGive(aircraftMutex);
        return ac;
    }

    std::map<long, CachedRoute> RoutesGet() {
        std::map<long, CachedRoute> rc = std::move(stagedRoutes);  
        newRoutesReady = false;
        xSemaphoreGive(routesMutex);
        return rc;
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
        routesMutex = xSemaphoreCreateMutex();
        xTaskCreate(Main, "network", 10240, this, 1, nullptr);
    }
};
