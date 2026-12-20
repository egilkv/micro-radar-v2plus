#pragma once

#include "Aircraft.h"
#include <vector>
#include <set>
//#include <cstddef>

#define HAVE_HISTORY 1 // show track history of aircraft
#define TRACKED_AIRCRAFT_HISTORY 50 // max size of history of observed positions
#if SCREEN_SIZE <= 255
    typedef unsigned char h_coord; // 8-bit screen coordinates
#else
    typedef short h_coord; // 16-bit screen coordinates
#endif

struct TrackedAircraft {
    Aircraft state;
    Timestamp lastSeen;

    String route; // e.g. "LHR-OSL"
    Timestamp fetched;

    bool appeared = false; // false if not yet "discovered" by 
    bool visible = false; // false if not visible on screen

    #if HAVE_HISTORY
    typedef struct {
        h_coord hx; // screen coordinates of historical position
        h_coord hy;
    } PositionHistory;

    std::vector<PositionHistory> history;
    #endif

    // blending state
    LonLat blendFrom = { 0.0f, 0.0f };
    float blendAlpha = 1.0f;  // 1.0 = blend complete, no interpolation active

    Timestamp lastTick = 0;

    // first appearance, no blend needed
    TrackedAircraft(const Aircraft& ac, Timestamp now)
        : state(ac), lastSeen(now), fetched(0),
        blendFrom({ ac.longitude, ac.latitude }),
        blendAlpha(1.0f) {
    }

    // destructor
    ~TrackedAircraft() {
    }

    // subsequent update — blend from current visual position
    void Update(const Aircraft& newState, Timestamp now) {
        // capture visual position at moment of update before switching state
        blendFrom = GetDisplayPosition();;
        blendAlpha = 0.0f;  // restart blend

        state = newState;
        lastSeen = now;
    }

    // there may be a new route
    void UpdateRoute(String &newroute, Timestamp latest) {
        if (latest > fetched) { // update route too?
            route = newroute;
            fetched = latest;
        }
    }

    // update with screen coordinates for history tracking
    void Update(const Aircraft& newState, Timestamp now, ScreenXY hxy) {
        #if HAVE_HISTORY
            // update history, new entries are added to the end of the vector
            if (history.size() < TRACKED_AIRCRAFT_HISTORY) {
                history.resize(history.size()+1);
            } else {
                // shift history down to make room for new entry at end
                memmove(&history[0], &history[1], (TRACKED_AIRCRAFT_HISTORY-1) * sizeof(PositionHistory));
            }
            history[history.size() - 1] = { (h_coord)hxy.first, (h_coord)hxy.second };
        #endif
        Update(newState, now);
    }

    void Tick() {
        Timestamp now = millis();
        float deltaSeconds = (now - lastTick) / 1000.0f;
        lastTick = now;

        const float blendSpeed = 0.15f; // lower = slower, higher = faster
        blendAlpha = min(blendAlpha + deltaSeconds * blendSpeed, 1.0f);
    }

    LonLat GetDisplayPosition() const {
        LonLat predict = PredictPosition();

        if (blendAlpha >= 1.0f)
            return predict;

        // ease-in-out for smoother feel
        float t = blendAlpha * blendAlpha * (3.0f - 2.0f * blendAlpha);

        return {
            blendFrom.first + t * (predict.first - blendFrom.first),
            blendFrom.second + t * (predict.second - blendFrom.second)
        };
    }

    LonLat PredictPosition() const {
        float dataAgeOnArrival = 0.0f;
        if (state.timePosition > 0 && state.lastContact > 0)
            dataAgeOnArrival = (float)(state.lastContact - state.timePosition);

        float localElapsed = (millis() - lastSeen) / 1000.0f;
        float dt = localElapsed + dataAgeOnArrival;

        float headingRad = radians(state.trueTrack);
        const float latMetersPerDeg = 111320.0f;
        float deltaLon = (state.velocity * dt * sin(headingRad)) / (latMetersPerDeg * cos(radians(state.latitude)));
        float deltaLat = (state.velocity * dt * cos(headingRad)) / latMetersPerDeg;

        return { state.longitude + deltaLon, state.latitude + deltaLat };
    }
};

struct AircraftList {
  private:
    long current = -1;
    std::set<long> list;

  public:
    void Clear() {
        current = -1;
        list.clear();
    }

    bool Contains(const long icao) {
        // Serial.printf("Current is %ld, list contains %06lx: %c\n", current, icao, list.find(icao) != list.end() ? 'Y':'N');
        return list.find(icao) != list.end();
    }

    bool IsEmpty() {
        return current < 0 && list.empty();
    }

    int Size() {
        return list.size();
    }

    bool IsCurrent(const long icao) {
        return current == icao;
    }
    
    void Set(const long icao) {
        if (current != icao) {
            if (current >= 0) list.insert(current);
            current = icao;
        }
    }
     
    void Next() {
        // Serial.printf("Current is %06lx\n", current);
        if (current >= 0) {
            list.insert(current);
            Contains(current);
        }
        current = -1;
    }
};
