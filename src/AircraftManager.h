#pragma once

#include <map>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "models/TrackedAircraft.h"
#include "ConfigurationWebServer.h"
#include "OpenSkyAuthTokenHandler.h"
#include "LGFX.h"


class AircraftManager
{
private:
    double lat = 0.0;
    double lon = 0.0;
    double rad = 0.2;

    // display-side copy (read by main loop)
    std::map<long, TrackedAircraft> trackedAircraft;

    struct CachedRoute {
        String route; // e.c. "LHR-OSL"
        unsigned long fetchedAt;
    };
    std::map<long, CachedRoute> routeCache;

    // network task writes here, main loop swaps in
    SemaphoreHandle_t dataMutex = nullptr;
    std::map<long, TrackedAircraft> stagedAircraft;
    std::map<long, CachedRoute> stagedRoutes;
    volatile bool newAircraftReady = false;
    volatile bool newRoutesReady = false;

    bool displayInfoText = true;
    bool displayTriangles = true;
    enum Units { IMPERIAL, METRIC, AVIATION };
    Units units = IMPERIAL;
    bool useAltitudeScaling = true;
    bool displayRangeLabels = true;
    bool displayPingEffect = true;
    bool displayMap = true;
    float screenRotation = 0.0f;

    unsigned long fetchInterval = 0;
    String openskyId;
    String openskySecret;

    // stats (since last reboot)
    struct Stats {
        int totalPlanesTracked = 0;
        int militaryCount = 0;
        Callsign lastMilitaryCallsign;
        int emergencyCount = 0;
        Callsign lastEmergencyCallsign;
        long lastEmergencySquawk = -1;
        float closestProximity = 999999.0f;
        String closestPair1;
        String closestPair2;
        int peakPlanes = 0;
        unsigned long peakTime = 0;
    } stats;

    ConfigurationWebServer& configServer;
    OpenSkyAuthTokenHandler& authHandler;
    HttpRequestManager& http;
    LGFX& tft;

    void DrawRadarCircles(LGFX_Sprite& backbuffer) const;
    std::pair<int, int> ProjectCoordinateToScreen(float predLat, float predLon) const;
    void DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    std::pair<float, float> ScreenAngle(const TrackedAircraft& tracked) const;
    void DrawAircraftTriangle(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t color, float scaleOverride = 0.0f) const;
    void DrawSquawkAlert(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    void DrawVelocity(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    uint32_t GetProximityColor(const TrackedAircraft& tracked) const;
    bool IsMilitary(const TrackedAircraft& tracked) const;
    bool IsHelicopter(const TrackedAircraft& tracked) const;
    float DistanceBetweenAircraft(const TrackedAircraft& a, const TrackedAircraft& b) const;
    float LonScale() const;
    static void NetworkTaskFunc(void* param);

public:
    AircraftManager(ConfigurationWebServer& config, OpenSkyAuthTokenHandler& auth, HttpRequestManager& httpManager, LGFX& tftGfx)
        : configServer(config), authHandler(auth), http(httpManager), tft(tftGfx)
    {
    }
    ~AircraftManager() = default;

    void Initialise();
    void Update();
    void Draw(LGFX_Sprite& backbuffer, float sweepAngle);
    const Stats& GetStats() const { return stats; }
};