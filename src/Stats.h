#pragma once

#include <map>
#include "Types.h"
#include "models/TrackedAircraft.h"

// stats (since last reboot)
class Stats {
private:
    int totalPlanesTracked = 0;
    int militaryCount = 0;
    Callsign lastMilitaryCallsign;
    int emergencyCount = 0;
    Callsign lastEmergencyCallsign;
    long lastEmergencySquawk = -1;
    float closestProximity = 999999.0f;
    String closestOne;
    Timestamp closestTime = 0;
    int peakPlanes = 0;
    Timestamp peakTime = 0;
    Timestamp rebootTime;

public:
    Stats() {
        rebootTime = millis();
    }
    void CountNew() {
        totalPlanesTracked++;
    }
    String Get(const String& var) const;
    String Time2str(Timestamp stamp) const;
    std::pair<short, short> Time2hms(unsigned long elapsed_secs, float *secp = nullptr,  short *mdayp = nullptr, short *monp = nullptr, short *yearp = nullptr, short *wdayp = nullptr) const;
    void Update(std::map<long, TrackedAircraft> &trackedAircraft, unsigned long now, LonLat origin);
    float DistanceFromOrigin(const TrackedAircraft& a, const LonLat origin) const;
    bool IsMilitary(const TrackedAircraft& tracked) const;
    bool IsHelicopter(const TrackedAircraft& tracked) const;
};
