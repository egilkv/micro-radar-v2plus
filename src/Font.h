#pragma once

#include <LGFX.h>

class FontManager {
private:
    const lgfx::U8g2font* find(const int size);

public:
    void select(LGFX& buf, const int size) { buf.setFont(find(size)); }
    void select(LGFX_Sprite& buf, const int size) { buf.setFont(find(size)); }
    void select(LGFX& buf) { select(buf, 0); }
    void select(LGFX_Sprite& buf) { select(buf, 0); }
};

