#pragma once

#include <utility>

typedef std::pair<float, float> LonLat;
typedef std::pair<float, float> ScreenXY; // float to avoid accumulating rounding errors
typedef unsigned long Timestamp; // milliseconds since boot

#define DEG2KM 111.132f // degrees to km conversion factor
#define METER2FEET 3.281f

enum key {
    KEY_SHORT, // release
    KEY_LONG,  // detected
    KEY_HELD,  // long key held
    KEY_HIT    // key pressed
} ;