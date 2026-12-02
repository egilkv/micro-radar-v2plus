#pragma once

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

typedef struct {
    Feature *features;
    size_t count;
} FeatureCollection;

/* functions*/
void free_feature_collection(FeatureCollection *fc);

bool parse_geojson(const char *json_str, 
                  float origin_lon, float origin_lat, 
                  float scaleX, float scaleY, float rotation,
                  FeatureCollection *out_fc); 

void DrawGeojson(FeatureCollection *fcp,
                 LGFX_Sprite& tft,
                 int ox, int oy,
                 uint32_t color);
