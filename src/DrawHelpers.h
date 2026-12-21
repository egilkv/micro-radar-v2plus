#pragma once

#include <LGFX.h>
#include "Screen.h"

void DrawLeadingScanLine(LGFX_Sprite& buf, const int x0, const int y0, const int x1, const int y1)
{
    // bright leading edge
    // buf.drawLine(x0, y0, x1, y1, lgfx::color888(0, 200, 0));
    // antialised, radius 1.0:
    buf.drawWideLine(x0, y0, x1, y1, 1.0, lgfx::color888(0, G6, 0)); // , lgfx::color888(0, 0, 0));
}

void DrawScanLines(LGFX_Sprite& buf, const int x0, const int y0, const int x1, const int y1)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    // perpendicular unit vector
    float len = sqrtf(dx * dx + dy * dy);
    float px = -dy / len;
    float py = dx / len;

    // solid gradient trail using RGB332-friendly levels
    const int numBands = 5;
    const uint8_t levels[] = {  G5, G4, G3, G2, G1 };
    int bandWidth = 2;

    for (int band = numBands-1; band >= 0; band--) {
        uint32_t col = lgfx::color888(0, levels[band], 0);
        int offset = 1 + band * bandWidth;
        for (int i = 0; i < bandWidth; i++) {
            buf.drawLine(
                x0, y0,
                x1 - (int)(px * (offset+i)), y1 - (int)(py * (offset+i)),
                col
            );
        }
    }
}