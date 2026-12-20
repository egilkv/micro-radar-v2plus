#pragma once

#include "Types.h"

struct Weather {
    Timestamp time;         // when fetched, 0 if invalid
    short code;             // WMO weather code, 0 is sunny etc
    short isDay;            // true if daytime
    float temp;             // temperature in [degC]
    float wind;             // wind speed [km/h], netagtive if no data
    float rain;             // rain [mm], netagtive if no data
    float prec;             // precipitation [mm], negative if no data
};