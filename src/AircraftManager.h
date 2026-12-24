#pragma once

#include <map>

#include "Types.h"
#include "models/TrackedAircraft.h"
#include "Stats.h"
#include "Geojson.h"
#include "NetworkTask.h"
#include "ConfigurationWebServer.h"
#include "OpenSkyAuthTokenHandler.h"
#include <LGFX.h>
#include "Font.h"

class AircraftManager
{
private:
    // radar origin (centre of screen) in lon/lat and range in degrees
    LonLat origin = { 0.0, 0.0 };
    double radius = 0.2;

    // display-side copy of list held by network task (read by main loop)
    std::map<long, TrackedAircraft> trackedAircraft;

    // configuration options
    bool displayInfoText = true;
    bool displayTriangles = true;
    enum Units { IMPERIAL, METRIC, AVIATION };
    Units units = AVIATION; // default to aviation
    bool useAltitudeScaling = true;
    bool displayRangeLabels = true;
    bool displayPingEffect = true;
    bool displayMap = true;
    float screenRotation = 0.0f;
    long screenTimeout = 0L;

    // dealing with screen modes
    enum ScreenMode {
        SCREEN_RADAR,
        SCREEN_WEATHER,
        SCREEN_DETAILS,
        SCREEN_CLOCK
    };

    ScreenMode currentScreen = SCREEN_RADAR;
    AircraftList Shown; // list of aircraft showing and already shown
    float prevAngle = 0.0f;
    short appearImmediately = 0; 
    bool key_ignore = false;
    Timestamp latestKeypress = 0L;

    const float ZOOM_INC = 0.05;
    const float ZOOM_MAX = 3.0;
    const float ZOOM_MIN = 1.0;
    float currentZoom = ZOOM_MIN;
    float stepZoom = ZOOM_INC;

    // stats (since last reboot)
    Stats stats;

    // map 
    FeatureCollection map_fc;

    ConfigurationWebServer& configServer;
    NetworkTask& network;
    LGFX& tft;

    void DrawStatus(LGFX_Sprite &backbuffer); // page showing status
    void DrawWeatherDay(LGFX_Sprite &backbuffer, int day, int x);
    void DrawDetails(LGFX_Sprite &backbuffer); // page showing aircraft details
    void DrawClockHand(LGFX_Sprite &backbuffer, float angle, float start, float end, float width, unsigned long col) const;
    void DrawClock(LGFX_Sprite &backbuffer) const;
    void DrawRadarCircles(LGFX_Sprite& backbuffer, float zoom) const;
    ScreenXY ProjectCoordinateToScreen(LonLat pred, float zoom = 1.0) const;
    void DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, bool show) const;
    std::pair<float, float> ScreenAngle(const TrackedAircraft& tracked) const;
    uint32_t DrawAircraft(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, float scaleOverride = 1.0f) const;
    void DrawAircraftTriangle(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t color, float scaleOverride = 1.0f) const;
    void DrawSquawkAlert(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked) const;
    void DrawVelocity(LGFX_Sprite& backbuffer, float x, float y, const TrackedAircraft& tracked, uint32_t color) const;
    float distanceAircraft(const TrackedAircraft& tracked) const;
    String distanceLabel(float distKm) const;
    const char *headingLabel(float hdg) const;
    uint32_t GetAltitudeColor(const TrackedAircraft& tracked) const;
    String AircraftSpeed(const TrackedAircraft& tracked) const;
    String AircraftAltitude(const float altitude, bool isStat = false) const;
    float LonScale() const;
#if 0
    void drawSmoothCircle(LGFX_Sprite* spr, float cx, float cy, float r, float thickness, uint32_t color) const;
#endif
public:
    AircraftManager(ConfigurationWebServer& config, NetworkTask& networkTask, LGFX& tftGfx)
                  : configServer(config), network(networkTask), tft(tftGfx)
    {
    }
    ~AircraftManager() = default;

    void Initialise();
    void Update();
    void KeyClick(enum key k);
    bool DoSweep() const;
    void Draw(LGFX_Sprite& backbuffer, float sweepAngle);
    const Stats& GetStats() const { return stats; }
    const FeatureCollection& GetMap() const { return map_fc; }
};