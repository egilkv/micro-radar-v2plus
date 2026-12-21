#pragma once

#include "Types.h"

// documentation is here: https://open-meteo.com/en/docs

#define WDAYS 3 // weather forecast days

struct Weather {
    short mday;             // day of month, 0 if invalid
    short code;             // WMO weather code, 0 is sunny etc
    short isDay;            // true if daytime
    float temp_min;         // temperature [degC]
    float temp_max;
    float wind;             // wind speed [km/h], netagtive if no data
    float prec;             // precipitation [mm], negative if no data
};