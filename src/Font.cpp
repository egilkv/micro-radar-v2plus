
#include "Font.h"

#include <adobex11font.h>

// 08, 10, 12, 14, 18, 24
static const lgfx::U8g2font font08( u8g2_font_helvR08_tr );
static const lgfx::U8g2font font10( u8g2_font_helvR10_tr );
static const lgfx::U8g2font font18( u8g2_font_helvR18_tr );
static const lgfx::U8g2font font24( u8g2_font_helvR24_tr );

const lgfx::U8g2font* Font::find(int size) { 
    if (size >= 24) {
        return &font24;
    } else if (size >= 18) {
        return &font18;
    } else if (size >= 10) {
        return &font10;
    } else if (size >= 8) {
        return &font08;
    } else {
        return nullptr;
    }
}