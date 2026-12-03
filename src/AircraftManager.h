#pragma once

#include <map>

#include "Types.h"
#include "models/TrackedAircraft.h"
#include "Stats.h"
#include "Geojson.h"
#include "NetworkTask.h"
#include "ConfigurationWebServer.h"
#include "OpenSkyAuthTokenHandler.h"
#include "LGFX.h"


class AircraftManager
{
private:
    // radar origin (centre of screen) in lon/lat and range in degrees
    LonLat origin = { 0.0, 0.0 };
    double radius = 0.2;

    // display-side copy of list held by network task (read by main loop)
    std::map<long, TrackedAircraft> trackedAircraft;

    std::map<long, CachedRoute> routeCache;

    // configuration options
    bool displayInfoText = true;
    bool displayTriangles = true;
    enum Units { IMPERIAL, METRIC, AVIATION };
    Units units = IMPERIAL;
    bool useAltitudeScaling = true;
    bool displayRangeLabels = true;
    bool displayPingEffect = true;
    bool displayMap = true;
    float screenRotation = 0.0f;

    // stats (since last reboot)
    Stats stats;

    // map 
    FeatureCollection map_fc;

    ConfigurationWebServer& configServer;
    NetworkTask& network;
    LGFX& tft;

    void DrawRadarCircles(LGFX_Sprite& backbuffer) const;
    ScreenXY ProjectCoordinateToScreen(LonLat pred) const;
    void DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    std::pair<float, float> ScreenAngle(const TrackedAircraft& tracked) const;
    void DrawAircraftTriangle(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t color, float scaleOverride = 0.0f) const;
    void DrawSquawkAlert(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    void DrawVelocity(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    uint32_t GetProximityColor(const TrackedAircraft& tracked) const;
    float LonScale() const;

public:
    AircraftManager(ConfigurationWebServer& config, NetworkTask& networkTask, LGFX& tftGfx)
                  : configServer(config), network(networkTask), tft(tftGfx)
    {
    }
    ~AircraftManager() = default;

    void Initialise();
    void Update();
    void Draw(LGFX_Sprite& backbuffer, float sweepAngle);
    const Stats& GetStats() const { return stats; }
    const FeatureCollection& GetMap() const { return map_fc; }
};