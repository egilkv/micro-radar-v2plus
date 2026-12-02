
#include "Stats.h"

String Stats::Get(const String& var) const {

    if (var == "STAT_TOTAL")       return String(totalPlanesTracked);
    if (var == "STAT_PEAK")        return String(peakPlanes);
    if (var == "STAT_PEAK_TIME")   return Time2str(peakTime);
    if (var == "STAT_REBOOT_TIME") return Time2str(rebootTime);
    if (var == "STAT_MILITARY")    return String(militaryCount);
    if (var == "STAT_LAST_MIL")    return !lastMilitaryCallsign.isempty() ? ("(last: " + String(lastMilitaryCallsign.get()) + ")") : "";
    if (var == "STAT_EMERGENCY")   return String(emergencyCount);
    if (var == "STAT_LAST_EMER")   return !lastEmergencyCallsign.isempty() ? ("(last: " + String(lastEmergencyCallsign.get()) + " sqwk " + String(lastEmergencySquawk) + ")") : "";
    if (var == "STAT_CLOSEST") {
        if (closestProximity > 900000.0f) return "none yet";
        return closestPair1 + " / " + closestPair2 + " (" + String((int)closestProximity) + "m)";
    }
    return "";
}

String Stats::Time2str(Timestamp stamp) const {
    char buf[6];
    if (stamp == 0) {
        strcpy(buf, "n/a");
    } else {
        unsigned long elapsed = millis() - stamp;
        time_t epoch = time(nullptr) - (elapsed / 1000);
        struct tm t;
        localtime_r(&epoch, &t);
        snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    }
    return String(buf);

}

void Stats::Update(std::map<long, TrackedAircraft> &trackedAircraft, unsigned long now)
{
    // update stats
    int airborneCount = 0;
    for (auto& [icao, tracked] : trackedAircraft) {
        if (tracked.state.onGround) continue; // should not happen
            airborneCount++;

        if (IsMilitary(tracked) && !IsHelicopter(tracked)) {
            if (!tracked.state.callsign.isempty() && strcmp(tracked.state.callsign.get(), lastMilitaryCallsign.get()) != 0) {
                militaryCount++;
                lastMilitaryCallsign.set(tracked.state.callsign);
            }
        }

        if (tracked.state.squawk == 7700
         || tracked.state.squawk == 7600 
         || tracked.state.squawk == 7500) {
            if (strcmp(tracked.state.callsign.get(), lastEmergencyCallsign.get()) != 0) {
                emergencyCount++;
                lastEmergencyCallsign.set(tracked.state.callsign);
                lastEmergencySquawk = tracked.state.squawk;
            }   
        }
    }

    if (airborneCount > peakPlanes) {
        peakPlanes = airborneCount;
        peakTime = now;
    }

    // check closest proximity
    for (auto& [icao1, t1] : trackedAircraft) {
        if (t1.state.onGround) continue;
        for (auto& [icao2, t2] : trackedAircraft) {
            if (icao1 >= icao2 || t2.state.onGround) continue;
            float dist = DistanceBetweenAircraft(t1, t2);
            if (dist < closestProximity) {
                closestProximity = dist;
                closestPair1 = t1.state.callsign.isempty() ? String(icao1, HEX) : t1.state.callsign.string();
                closestPair2 = t2.state.callsign.isempty() ? String(icao2, HEX) : t2.state.callsign.string();
            }
        }
    }
}   

float Stats::DistanceBetweenAircraft(const TrackedAircraft& a, const TrackedAircraft& b) const
{
    LonLat posA = a.GetDisplayPosition();
    LonLat posB = b.GetDisplayPosition();

    const float dLat = (posB.second - posA.second) * DEG2KM * 1000.0; // convert to meters
    const float dLon = (posB.first - posA.first) * DEG2KM * 1000.0 * cos(radians(posA.second  + posB.second) / 2);
    const float dAlt = a.state.baroAltitude - b.state.baroAltitude;

    return sqrt(dLat * dLat + dLon * dLon + dAlt * dAlt);
}

bool Stats::IsMilitary(const TrackedAircraft& tracked) const
{
    // check ICAO hex range for military blocks
    long icaoHex = tracked.state.icao24.get();
    if (icaoHex >= 0x3F4000 && icaoHex <= 0x3F7FFF) return true;  // Germany military
    if (icaoHex >= 0x3F8000 && icaoHex <= 0x3FBFFF) return true;  // France military
    if (icaoHex >= 0x43C000 && icaoHex <= 0x43CFFF) return true;  // UK military
    if (icaoHex >= 0x478100 && icaoHex <= 0x4781FF) return true;  // Norway military
    if (icaoHex >= 0xADF7C8 && icaoHex <= 0xAFFFFF) return true;  // US military

    // check callsign prefix
    if (tracked.state.callsign.isempty()) return false;

    static const char* prefixes[] = {
        "AME",   // Spanish Air Force
        "ASCOT", // RAF transport
        "BAF",   // Belgian Air Force
        "BLAZE", // UK military
        "CFR",   // Canadian Forces
        "CHAOS", // UK military
        "CKTL",  // RAF training (civilian-registered)
        "DAF",   // Danish Air Force
        "DUKE",  // US Air Force
        "EVIL",  // US Air Force
        "FAF",   // Finnish Air Force
        "GAF",   // German Air Force
        "HUF",   // Hungarian Air Force
        "IAM",   // Italian Air Force
        "LOSSIE",// RAF Lossiemouth
        "NATO",  // NATO
        "NAF",   // Netherlands Air Force
        "NOW",   // Norwegian Air Force
        "PLF",   // Polish Air Force
        "PRF",   // RAF training
        "RCH",   // US Air Mobility Command
        "REACH", // US Air Mobility Command
        "RFR",   // French Air Force
        "RRR",   // RAF (UK)
        "SVF",   // Swedish Air Force
        "TANGO", // UK military
        "TOPCAT",// UK military
        "VIPER", // UK military
    };

    for (const char* prefix : prefixes) {
        if (prefix[0] && tracked.state.callsign.startswith(prefix))
            return true;
    }

    return false;
}

bool Stats::IsHelicopter(const TrackedAircraft& tracked) const
{
    if (tracked.state.callsign.isempty()) return false;

    static const char* prefixes[] = {
        "CGRD",    // Coastguard        
        "COAST",   // Coastguard
        "DOC",     // Norwegian medical helicopter
        "HELIMED", // Air Ambulance
        "HEM",     // HEMS (Helicopter Emergency Medical)
        "HEP",     // Norwegian police helicopter
        "HKS",     // CHC Helicopter Service
        "HLE",     // NPAS helicopters
        "LIFE",    // Air ambulance
        "LNO",     // Norwegian civilian helicopter
        "LTR",     // Norwegian Lufttransport
        "NPAS",    // National Police Air Service
        "NHE",     // Norwegian Nord Helikopter
        "RESCUE",  // Search and rescue
        "SAR",     // Search and rescue
        "SWV",     // Swedish medical helicopter
        "SYS",     // Police/NPAS helicopters
    };

    for (const char* prefix : prefixes) {
        if (prefix[0] && tracked.state.callsign.startswith(prefix))
            return true;
    }

    return false;
}