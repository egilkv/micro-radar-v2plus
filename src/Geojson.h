#pragma once

#include <LovyanGFX.hpp>
//#include <ctype.h>
//#include <stdlib.h>


/*  GeoJSON data structures */
typedef struct {
    float lon;
    float lat;
    //float alt;
    //bool has_alt;
} Position;

typedef struct {
    Position *points;
    size_t count;
} LineString;

// BUG: not implemented:
// MultiLineString
// Polygon
// MultiPolygon;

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

bool parse_geojson(const char *json_str, FeatureCollection *out_fc); 

void DrawGeojson(FeatureCollection *fcp,
                 LGFX_Sprite& tft,
                 float ox, float oy, float scaleX, float scaleY,
                 uint32_t color);
