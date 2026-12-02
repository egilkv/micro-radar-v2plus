#pragma once

#include <map>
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
    String closestPair1;
    String closestPair2;
    int peakPlanes = 0;
    unsigned long peakTime = 0;
public:
    void CountNew() {
        totalPlanesTracked++;
    }
    String Get(const String& var) const;
    void Update(std::map<long, TrackedAircraft> &trackedAircraft, unsigned long now);
    float DistanceBetweenAircraft(const TrackedAircraft& a, const TrackedAircraft& b) const;
    bool IsMilitary(const TrackedAircraft& tracked) const;
    bool IsHelicopter(const TrackedAircraft& tracked) const;
};
