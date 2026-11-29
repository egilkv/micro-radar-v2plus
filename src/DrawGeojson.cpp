
#include "Geojson.h"

void DrawGeojson(FeatureCollection *fcp,
                 LGFX_Sprite& tft,
                 float ox, float oy, float scaleX, float scaleY,
                 uint32_t color) {

    //printf("Drawing %zu features:\n", fcp->count);
    for (size_t i = 0; i < fcp->count; i++) {
        const Feature *f = &fcp->features[i];
        const char *label = f->name ? f->name : "";

        switch (f->geometry.type) {
        case GEOM_POINT:
            {
                float x = f->geometry.data.point.lon * scaleX + ox;
                float y = f->geometry.data.point.lat * scaleY + oy;
                tft.fillCircle(x, y, 2, color);
                if (label && strlen(label) > 0) {
                    tft.setTextColor(color);
                    tft.drawString(label, x+5, y - tft.fontHeight()/2);
                }

                //printf("[Point] %s: Lon=%.4f Lat=%.4f x=%.4f y=%.4f\n",
                //       label?label:"", f->geometry.data.point.lon, f->geometry.data.point.lat, x, y);
            }
            break;
        case GEOM_LINESTRING: 
            {
                const LineString *line = &f->geometry.data.line_string;
                float startX, startY;
                //printf("- %s [LineString]: %zu vertices\n", label, line->count);
                for (size_t j = 0; j < line->count; j++) {
                    float x = f->geometry.data.line_string.points[j].lon * scaleX + ox;
                    float y = f->geometry.data.line_string.points[j].lat * scaleY + oy;
                    if (j > 0) tft.drawLine(startX, startY, x, y, color);
                    startX = x;
                    startY = y;
                    // printf(" [%zu] Lon=%.6f Lat=%.6f x=%.4f y=%.4f\n",
                    //        j, line->points[j].lon, line->points[j].lat, x, y);
                }
            }
            break;
        default:
            printf("- %s [Null/Unknown Geometry %d]\n", label, f->geometry.type);
            break;
        }
    }
}
