
#include "Geojson.h"

void DrawGeojson(FeatureCollection *fcp,
                 LGFX_Sprite& tft,
                 int ox, int oy,
                 uint32_t color) {

    //printf("Drawing %zu features:\n", fcp->count);
    for (size_t i = 0; i < fcp->count; i++) {
        const Feature *f = &fcp->features[i];
        const char *label = f->name ? f->name : "";

        switch (f->geometry.type) {
        case GEOM_POINT:
            {
                int x = f->geometry.data.point.dx + ox;
                int y = f->geometry.data.point.dy + oy;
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
                int startX = POS_SKIP;
                int startY = POS_SKIP;
                //printf("- %s [LineString]: %zu vertices\n", label, line->count);
                for (size_t j = 0; j < line->count; j++) {
                    int x = f->geometry.data.line_string.points[j].dx;
                    int y = f->geometry.data.line_string.points[j].dy;
                    if (startX != POS_SKIP && x != POS_SKIP) {
                        tft.drawLine(ox+startX, oy+startY, ox+x, oy+y, color);
                    }
                    startX = x;
                    startY = y;
                    // printf(" [%zu] Lon=%.6f Lat=%.6f x=%d y=%d\n",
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
