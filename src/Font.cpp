
#include "Font.h"

#include "adobex11font.h"

#include "weathericons14pt.h" 

// 08, 10, 12, 14, 18, 24
static const lgfx::U8g2font font08( u8g2_font_helvR08_tr );
static const lgfx::U8g2font font10( u8g2_font_helvR10_tr );
static const lgfx::U8g2font font12( u8g2_font_helvR12_tr );
static const lgfx::U8g2font font14( u8g2_font_helvR14_tr );
static const lgfx::U8g2font font18( u8g2_font_helvR18_tr );
static const lgfx::U8g2font font24( u8g2_font_helvR24_tr );

const lgfx::U8g2font* Font::find(int size) { 
    if (size >= 24) {
        return &font24;
    } else if (size >= 18) {
        return &font18;
    } else if (size >= 14) {
        return &font14;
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
    return &weathericons_regular_webfont14pt8b;
}

const char32_t Font::weatherGlyph(int wmoCode, bool isDay) {
    // BUG: table instead to save code
    struct Code { 
        int code; 
        unsigned short day; 
        unsigned short night; 
        const char *text;
    };
    static const struct Code table[] = {
        {  0, 0xF00D , 0xF02E, "Clear sky" }, // Clear sky
        {  1, 0xF00C , 0xF081, "Mainly clear" }, // Mainly clear
        {  2, 0xF002 , 0xF086, "Partly cloudy" }, // Partly cloudy
        {  3, 0xF013 , 0xF013, "Overcast" }, // Overcast
        { 45, 0xF003 , 0xF04A, "Fog" },
        { 48, 0xF003 , 0xF04A, "Depositing rime fog" }, // Fog
        { 51, 0xF00B , 0xF02B, "Light drizzle" }, // Light drizzle
        { 53, 0xF00B , 0xF02B, "Moderate drizzle" },
        { 55, 0xF00B , 0xF02B, "Dense drizzle" },
        { 56, 0xF006 , 0xF026, "Light freezing drizzle" },
        { 57, 0xF006 , 0xF026, "Dense freezing drizzle" }, // Drizzle
        { 61, 0xF008 , 0xF028, "Slight rain" },
        { 63, 0xF008 , 0xF028, "Moderate rain" },
        { 65, 0xF008 , 0xF028, "Heavy rain" }, // Rain
        { 66, 0xF0B2 , 0xF0B4, "Light freezing rain" },
        { 67, 0xF0B2 , 0xF0B4, "Heavy freezing rain" }, // Freezing rain
        { 71, 0xF00A , 0xF02A, "Slight snowfall" },
        { 73, 0xF00A , 0xF02A, "Moderate snowfall" },
        { 75, 0xF00A , 0xF02A, "Heavy snowfall" }, // Snow fall
        { 77, 0xF076 , 0xF076, "Snow grains" }, // Snow grains
        { 80, 0xF009 , 0xF029, "Slight rain showers" },
        { 81, 0xF009 , 0xF029, "Moderate rain showers" },
        { 82, 0xF009 , 0xF029, "Violent rain showers" }, // Rain showers
        { 85, 0xF00A , 0xF02A, "Slight snow showers" },
        { 86, 0xF00A , 0xF02A, "Heavy snow showers" }, // Snow showers
        { 95, 0xF010 , 0xF02D, "Thunderstorm" }, // Thunderstorm
        { 96, 0xF00E , 0xF02C, "Thunderstorm with slight hail" },
        { 97, 0xF00E , 0xF02C, "Heavy thunderstorm" },
        { 99, 0xF00E , 0xF02C, "Thunderstorm with heavy hail" }, // Thunderstorm with hail
        { -1, 0xF07B , 0xF07B, nullptr }
    };
    // BUG: binary search would be quicker
    const struct Code *p = table;
    while (p->code >= 0 && p->code != wmoCode) ++p;
    return isDay ? p->day : p->night;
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

