#include "models/Aircraft.h"

namespace JsonParser {
    template<>
    Aircraft Parse<Aircraft>(const JsonVariant& state) {
        Aircraft a;
        String ic, cs;

        ic = state[0].isNull() ? "" : state[0].as<String>();
        cs = state[1].isNull() ? "" : state[1].as<String>();
        // a.originCountry = state[2].isNull() ? "" : state[2].as<String>();
        a.timePosition = state[3].isNull() ? 0 : state[3].as<long>();
        a.lastContact = state[4].isNull() ? 0 : state[4].as<long>();
        a.longitude = state[5].isNull() ? 0.0f : state[5].as<float>();
        a.latitude = state[6].isNull() ? 0.0f : state[6].as<float>();
        a.baroAltitude = state[7].isNull() ? 0.0f : state[7].as<float>();
        a.onGround = state[8].as<bool>();
        a.velocity = state[9].isNull() ? 0.0f : state[9].as<float>();
        a.trueTrack = state[10].isNull() ? 0.0f : state[10].as<float>();
        a.verticalRate = state[11].isNull() ? 0.0f : state[11].as<float>();
        // state[12] = sensors, skipped
        a.geoAltitude = state[13].isNull() ? 0.0f : state[13].as<float>();
        a.squawk = state[14].isNull() ? -1 : state[14].as<int>();
        // a.spi = state[15].isNull() ? false : state[15].as<bool>();
        // a.positionSource = state[16].isNull() ? 0 : state[16].as<int>();
        a.category = state[17].isNull() ? 0 : state[17].as<int>();

        ic.trim();
        strcpy(a.icao24, ic.substring(0, sizeof(a.icao24) - 1).c_str());
        cs.trim();
        strcpy(a.callsign, cs.substring(0, sizeof(a.callsign) - 1).c_str());

        return a;
    }

}