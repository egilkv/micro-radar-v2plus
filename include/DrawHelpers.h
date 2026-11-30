#pragma once

#include "LGFX.h"

void DrawLeadingScanLine(LGFX_Sprite& buf, const int x0, const int y0, const int x1, const int y1)
{
    // bright leading edge
    buf.drawLine(x0, y0, x1, y1, lgfx::color888(0, 200, 0));
}

void DrawScanLines(LGFX_Sprite& buf, const int x0, const int y0, const int x1, const int y1, 
                   const int totalWidth)
{
    if (totalWidth > 1) {
        float dx = x1 - x0;
        float dy = y1 - y0;
        // perpendicular unit vector
        float len = sqrt(dx * dx + dy * dy);
        float px = -dy / len;
        float py = dx / len;

        // solid gradient trail using RGB332-friendly levels
        const int numBands = 6;
        const uint8_t levels[] = { 146, 109, 73, 55, 36, 18 };
        int bandWidth = totalWidth / numBands;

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
}