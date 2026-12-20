#pragma once

#include <LGFX.h>

namespace Font
{
    const lgfx::U8g2font* find(int size);
    const lgfx::v1::GFXfont* weather(int size);
    const char32_t weatherGlyph(int wmoCode, bool isDay);

    String glyphToUtf8(char32_t cp);
};