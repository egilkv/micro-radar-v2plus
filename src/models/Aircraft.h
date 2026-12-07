#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>
#include <string.h>

#include "JsonParser.h"

class Icao24 {
  private:
    long val = -1;

  public:
    void set(String input) {
        val = strtoul(input.c_str(), NULL, 16);
    }

    long get() const {
        return val;
    }

    String string() const {
        char buf[6+1];
        if (val < 0) return String("?");
        snprintf(buf,sizeof(buf),"%06X", val); // upper case HEX
        buf[sizeof(buf)-1] = '\0';
        return String(buf);
    }
};

class Callsign {
  private:
    char data[8+1];     // 8 chars + null terminator
  
  public: 
    Callsign() {
        memset(data, '\0', sizeof(data));
    }

    Callsign(const char * input) {
        set(input);
    }

    void set(const char* input) {
        strncpy(data, input, sizeof(data)-1);
        data[sizeof(data)-1] = '\0'; // ensure NUL-termination
    }

    void set(const Callsign input) {
        set(input.get());
    }

    void set(String input) {
        strncpy(data, input.c_str(), sizeof(data)-1);
        data[sizeof(data)-1] = '\0'; // ensure NUL-termination
    }

    const char *get() const {
        return data;
    }
    
    String string() const {
        return String(data);
    }

    bool startswith(const char* with) const {
        return memcmp(data, with, strlen(with)) == 0;
    }

    bool isempty() const {
        return data[0] == '\0';
    }
};

// Maps to OpenSky /states/all response
// Field indices match the documented state vector array order
struct Aircraft {
    Icao24 icao24;          // [0]  unique ICAO 24-bit transponder address
    Callsign callsign;      // [1]  flight callsign (8 chars), may be empty
    //String originCountry; // [2]  country inferred from ICAO address
    long   timePosition;    // [3]  unix timestamp of last position update, null if >15s ago
    long   lastContact;     // [4]  unix timestamp of last message received from transponder
    float  longitude;       // [5]  WGS-84 longitude in decimal degrees
    float  latitude;        // [6]  WGS-84 latitude in decimal degrees
    float  baroAltitude;    // [7]  barometric altitude in metres
    bool   onGround;        // [8]  true if surface position report
    float  velocity;        // [9]  ground speed in m/s
    float  trueTrack;       // [10] heading in degrees clockwise from north
    float  verticalRate;    // [11] climb/descent rate in m/s (positive = climbing)
    // [12] sensors — null unless filtered by sensor, skipped
    // float  geoAltitude;  // [13] geometric altitude in metres
    int   squawk;           // [14] transponder 4 digit squawk code, -1 if unknown
    // bool   spi;          // [15] special purpose indicator flag
    // int    positionSource;// [16] 0=ADS-B, 1=ASTERIX, 2=MLAT, 3=FLARM
    int    category;        // [17] aircraft category (0=unknown, see docs for full list)
};

namespace JsonParser {

    template<>
    Aircraft Parse<Aircraft>(const JsonVariant& state);

}