#pragma once

#include <LGFX.h>

namespace Font
{
    constexpr const char* WiFiManagerName = "MicroRadar-Setup";

    const lgfx::U8g2font* find(int size);
};