
// find vector maps on for instance https://www.naturalearthdata.com/
// then use https://mapshaper.org/ to simplify and limit the size of the map, 
// and export as geojson
// features can also be added in mapshaper, such as points for airfields

#include "Geojson.h"
#include <ArduinoJson.h>

#include "Screen.h"

/* memory cleanup helpers */
static void free_linestring(LineString *r) {
    free(r->points);
    r->points = NULL;
    r->count = 0;
}

static void free_geometry(Geometry *g) {
    switch (g->type) {
	case GEOM_LINESTRING:
	    free_linestring(&g->data.line_string);
	    break;
	default:
	    break;
    }
    g->type = GEOM_UNKNOWN;
}

void free_feature_collection(FeatureCollection *fc) {
    if (!fc) return;
    for (size_t i = 0; i < fc->count; i++) {
	    free(fc->features[i].name);
	    free_geometry(&fc->features[i].geometry);
    }
    free(fc->features);
    fc->features = NULL;
    fc->count = 0;
}

static void project_position(Position *pos, float lon, float lat, 
                             float origin_lon, float origin_lat, 
                             float scaleX, float scaleY, float rotation) {
    float dx = (lon - origin_lon) * scaleX;
    float dy = (lat - origin_lat) * scaleY;
    if (rotation != 0.0f) {
        float angle = radians(rotation);
        float cosA = cos(angle);
        float sinA = sin(angle);
        float rx = dx * cosA - dy * sinA;
        float ry = dx * sinA + dy * cosA;
        dx = rx;
        dy = ry;
    }
    pos->dx = dx;
    pos->dy = dy;
}

static bool is_visible(Position *pos) {
    return pos->dx >= -SCREEN_RADIUS && pos->dx < SCREEN_RADIUS &&
           pos->dy >= -SCREEN_RADIUS && pos->dy < SCREEN_RADIUS;
}

static bool parse_geometry(JsonObject geom_obj, float origin_lon, float origin_lat, 
                           float scaleX, float scaleY, float rotation, Geometry *out) {
    memset(out, 0, sizeof(Geometry));

    const char *geomType = geom_obj["type"] | "";

    if (strcmp(geomType, "Point") == 0) {
        JsonArray coords = geom_obj["coordinates"].as<JsonArray>();
        if (coords.size() < 2) return false;

        // GeoJSON coordinates are always [longitude, latitude]
        float lon = coords[0].as<float>();
        float lat = coords[1].as<float>();
        //Serial.printf(" -> Point Lon: %.6f Lat: %.6f\n", lon, lat);
        out->type = GEOM_POINT;
        project_position(&out->data.point, lon, lat, 
                         origin_lon, origin_lat, scaleX, scaleY, rotation);
        return true;

    } else if (strcmp(geomType, "LineString") == 0) {
        JsonArray coords = geom_obj["coordinates"].as<JsonArray>();
        if (!coords) return false;

        size_t n = coords.size();
        out->type = GEOM_LINESTRING;
        out->data.line_string.points = (Position*)calloc(n, sizeof(Position));
        if (!out->data.line_string.points && n > 0) {
            Serial.println("Failed to allocate memory for line string points");
            return false;
        }
        out->data.line_string.count = n;

        size_t i = 0;
        bool prev_visible = false;
        for (JsonArray point : coords) {
            if (point.size() < 2) {
                free_geometry(out);
                return false;
            }
            float lon = point[0].as<float>();
            float lat = point[1].as<float>();
            Position newpos;
            
            //Serial.printf("  -> Waypoint %d Lon: %.6f, Lat: %.6f\n", (int)i, lon, lat);
            project_position(&newpos, lon, lat, 
                             origin_lon, origin_lat, scaleX, scaleY, rotation);
            bool visible = is_visible(&newpos);
            if (prev_visible || visible) {
                if (!prev_visible && i > 0) {
                    // signify that line restarts
                    out->data.line_string.points[i++] = { POS_SKIP, POS_SKIP };
                }
                out->data.line_string.points[i++] = newpos;
            } else {
                //Serial.printf("  -> Waypoint %d Lon: %.6f, Lat: %.6f is not visible\n", (int)i, lon, lat);
            }    
            prev_visible = visible;    
        }
        Serial.printf(" -> LineString %d coords, %d visible\n", (int)n, (int)i);
        out->data.line_string.count = i;
        out->data.line_string.points = (Position*)realloc(out->data.line_string.points, i * sizeof(Position));
        return true;
    } else {
        Serial.printf("Unsupported geometry type: %s\n", geomType);
        return false;
    }
}

bool parse_geojson(const char *json_str, 
        float origin_lon, float origin_lat, float scaleX, float scaleY, float rotation,
        FeatureCollection *out_fc) {
    
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, json_str);

    memset(out_fc, 0, sizeof(FeatureCollection));
    //Serial.print("parse_geojson() start\n");

    if (error) {
        Serial.print("deserializeJson() failed: ");
        Serial.println(error.f_str());
        return false;
    }

    // check that "type" is "FeatureCollection" and that "features" is an array
    if (strcmp(doc["type"].as<const char*>(), "FeatureCollection") != 0) {
        Serial.print("Invalid geojson type, expected FeatureCollection: ");
        Serial.println(doc["type"].as<const char*>());
        return false;
    }
    if (!doc["features"].is<JsonArray>()) {
        Serial.println("Invalid geojson format, expected features to be an array");  
        return false;
    }

    // Iterate through the "features" array
    JsonArray features = doc["features"].as<JsonArray>();
    size_t count = features.size();
    out_fc->features = (Feature*)calloc(count, sizeof(Feature));
    if (!out_fc->features && count > 0) {
        Serial.println("Failed to allocate memory for features");
        return false;
    }
    out_fc->count = count;
    // Serial.printf("Parsing %d features...\n", (int)count);
    size_t i = 0;
    for (JsonObject feature : features) {
        // Extract properties
        const char* name = feature["properties"]["name"];

        // Serial.printf("Feature: name=%s ", name ? name : "(null)");
        out_fc->features[i].name = name ? strdup(name) : NULL;
        bool ok = parse_geometry(feature["geometry"], origin_lon, origin_lat, 
                                 scaleX, scaleY, rotation, &(out_fc->features[i].geometry)); 
        if (!ok) {
            Serial.println("Failed to parse geometry for feature");
            free_feature_collection(out_fc);
            return false;
        }
        ++i;
    }
    return true;
}
