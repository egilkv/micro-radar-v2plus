
#include "Font.h"

#include "adobex11font.h"

#include "weathericons16pt.h" 

// 08, 10, 12, 14, 18, 24
static const lgfx::U8g2font font08( u8g2_font_helvR08_tr );
static const lgfx::U8g2font font10( u8g2_font_helvR10_tr );
static const lgfx::U8g2font font12( u8g2_font_helvR12_tr );
static const lgfx::U8g2font font18( u8g2_font_helvR18_tr );
static const lgfx::U8g2font font24( u8g2_font_helvR24_tr );

const lgfx::U8g2font* Font::find(int size) { 
    if (size >= 24) {
        return &font24;
    } else if (size >= 18) {
        return &font18;
    } else if (size >= 12) {
        return &font12;
    } else if (size >= 10) {
        return &font10;
    } else if (size >= 8) {
        return &font08;
    } else {
        return nullptr;
    }
}

const lgfx::v1::GFXfont* Font::weather(int size) { 
    return &weathericons_regular_webfont16pt8b;
}

const char32_t Font::weatherGlyph(int wmoCode, bool isDay) {
    // BUG: table instead to save code
    switch (wmoCode) {
        case 0:  return isDay ? 0xF00D : 0xF02E; // Clear sky
        case 1:  return isDay ? 0xF00C : 0xF081; // Mainly clear
        case 2:  return isDay ? 0xF002 : 0xF086; // Partly cloudy
        case 3:  return 0xF013;                  // Overcast
        case 45:
        case 48: return isDay ? 0xF003 : 0xF04A; // Fog
        case 51:
        case 53:
        case 55: return isDay ? 0xF00B : 0xF02B; // Drizzle
        case 56:
        case 57: return isDay ? 0xF006 : 0xF026; // Freezing drizzle
        case 61:
        case 63:
        case 65: return isDay ? 0xF008 : 0xF028; // Rain
        case 66:
        case 67: return isDay ? 0xF0B2 : 0xF0B4; // Freezing rain
        case 71:
        case 73:
        case 75: return isDay ? 0xF00A : 0xF02A; // Snow fall
        case 77: return 0xF076;                  // Snow grains
        case 80:
        case 81:
        case 82: return isDay ? 0xF009 : 0xF029; // Rain showers
        case 85:
        case 86: return isDay ? 0xF00A : 0xF02A; // Snow showers
        case 95: return isDay ? 0xF010 : 0xF02D; // Thunderstorm
        case 96:
        case 99: return isDay ? 0xF00E : 0xF02C; // Thunderstorm with hail
        default: return 0xF07B;                  // N/A fallback
    }
}

String Font::glyphToUtf8(char32_t cp) {
    // assume glyph in the 3-byte UTF-8 range (0x0800 - 0xFFFF)
    char c4[4] = {
        (char)(0xE0 | ((cp >> 12) & 0x0F)),
        (char)(0x80 | ((cp >> 6)  & 0x3F)),
        (char)(0x80 | (cp & 0x3F)),
        '\0'
    };
    return String(c4);
}

