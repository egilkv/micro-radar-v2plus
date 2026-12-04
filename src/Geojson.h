#pragma once

#define HEAPLESS_JSON 1

#include "Types.h"
#include <LovyanGFX.hpp>

#define POS_SKIP 0x7FFF // signals a skipped position in a linestring, e.g. when a point is outside the visible area

/* GeoJSON data structures */
typedef struct {
    short dx; // relative to center of radar
    short dy;
    //float alt;
} Position;

typedef struct {
    Position *points;
    size_t count;
} LineString; // shared with polygons

typedef enum {
    GEOM_UNKNOWN = 0,
    GEOM_POINT,
    GEOM_LINESTRING,
    //GEOM_MULTILINESTRING,
    GEOM_POLYGON,
    //GEOM_MULTIPOLYGON
} GeometryType;

typedef struct {
    GeometryType type;
    union {
        Position point;
        LineString line_string;
    } data;
} Geometry;

typedef struct {
    char *name;         /* extracted from properties.name if present */
    Geometry geometry;
} Feature;

class FeatureCollection {
  private:
    Feature *featurep;
    int count;
    int originalCount; // for statistics/debugging

#if HEAPLESS_JSON
    std::string save_name = "";
    LonLat lonlat;
    int lonlat_index = 0;
    bool prev_visible = false;
    GeometryType new_feature = GEOM_UNKNOWN;
    
    bool ends_with(const std::string& str, const char *suffix) {
        int slen = strlen(suffix);
        if (slen > str.size()) return false;
        return memcmp(str.c_str() + str.size() - slen, suffix, slen) == 0;
    }

    void UpdateFeature(Geometry& out) {
        if (new_feature == out.type) {
            // add a feature
            Feature *p = (Feature *)realloc(featurep, (count+1)*sizeof(Feature));
            if (p) {
                featurep = p;
                featurep[count].name = (save_name.length() > 0) ? strdup(save_name.c_str()) : NULL;
                featurep[count].geometry = out;
                ++count;
            }
        }
        new_feature = GEOM_UNKNOWN;
    }

    void AddStringPoint(Position newpos) {
        if (new_feature == GEOM_LINESTRING || new_feature == GEOM_POLYGON) { // need to add a new feature?
            Geometry out;
            out.type = GEOM_LINESTRING;
            out.data.line_string.count = 0;
            out.data.line_string.points = NULL;
            UpdateFeature(out);
        }
        if (count > 0 && featurep[count-1].geometry.type == GEOM_LINESTRING) {
            LineString *ls = &featurep[count-1].geometry.data.line_string;
            Position *p = (Position *)realloc(ls->points, (ls->count+1) * sizeof(Position));
            if (p) {
                ls->points = p;
                ls->points[ls->count] = newpos;
                ++(ls->count);
            }
            // Serial.println("[MAP] Failed to allocate memory for line string points");
        }
    }

#endif

  public:
    FeatureCollection() : featurep(NULL), count(0) {}
    ~FeatureCollection() {
        Clear();
    }
    int GetMapFeatures() const { return count; }
    int GetOriginalMapFeatures() const { return originalCount; }
    void Clear();
    bool Parse(const char *json_str, 
                  LonLat origin, 
                  float scaleX, float scaleY, float rotation);
    void Draw(LGFX_Sprite& tft,
                 int ox, int oy,
                 uint32_t color) const;
   
} ;




