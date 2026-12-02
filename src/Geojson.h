#pragma once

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
} LineString;

typedef enum {
    GEOM_UNKNOWN = 0,
    GEOM_POINT,
    GEOM_LINESTRING
    //GEOM_MULTILINESTRING,
    //GEOM_POLYGON,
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




