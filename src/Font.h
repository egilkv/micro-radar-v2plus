#pragma once

#include <LGFX.h>

class FontManager {
public:
    const lgfx::U8g2font* find(const int size);
};

