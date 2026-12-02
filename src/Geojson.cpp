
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

void FeatureCollection::Clear() {
    for (size_t i = 0; i < count; i++) {
	    if (featurep[i].name) {
	        free(featurep[i].name);
	    }
	    free_geometry(&featurep[i].geometry);
    }
    if (featurep) {
        free(featurep);
    }
    featurep = NULL;
    count = 0;
}

static void project_position(Position *pos, LonLat lonlat, 
                             LonLat origin, 
                             float scaleX, float scaleY, float rotation) {
    float dx = (lonlat.first - origin.first) * scaleX;
    float dy = (lonlat.second - origin.second) * scaleY;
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

static bool parse_geometry(JsonObject geom_obj, LonLat origin, 
                           float scaleX, float scaleY, float rotation, Geometry *out) {
    memset(out, 0, sizeof(Geometry));

    const char *geomType = geom_obj["type"] | "";

    if (strcmp(geomType, "Point") == 0) {
        JsonArray coords = geom_obj["coordinates"].as<JsonArray>();
        if (coords.size() < 2) return false;

        // GeoJSON coordinates are always [longitude, latitude]
        LonLat lonlat = { coords[0].as<float>(), coords[1].as<float>() };
        // Serial.printf("[] -> Point Lon: %.6f Lat: %.6f\n", lonlat.first, lonlat.second);
        out->type = GEOM_POINT;
        project_position(&out->data.point, lonlat, 
                         origin, scaleX, scaleY, rotation);
        return is_visible(&out->data.point);

    } else if (strcmp(geomType, "LineString") == 0) {
        JsonArray coords = geom_obj["coordinates"].as<JsonArray>();
        if (!coords) return false;

        size_t n = coords.size();
        out->type = GEOM_LINESTRING;
        out->data.line_string.points = (Position*)calloc(n, sizeof(Position));
        if (!out->data.line_string.points && n > 0) {
            Serial.println("[MAP] Failed to allocate memory for line string points");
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
            LonLat lonlat = { point[0].as<float>(), point[1].as<float>() }; 
            Position newpos;
            
            // Serial.printf("[MAP] -> Waypoint %d Lon: %.6f, Lat: %.6f\n", (int)i, lonlat.first, lonlat.second);
            project_position(&newpos, lonlat, 
                             origin, scaleX, scaleY, rotation);
            bool visible = is_visible(&newpos);
            if (prev_visible || visible) {
                if (!prev_visible && i > 0) {
                    // signify that line restarts
                    out->data.line_string.points[i++] = { POS_SKIP, POS_SKIP };
                }
                out->data.line_string.points[i++] = newpos;
            } else {
                // Serial.printf("[MAP] -> Waypoint %d Lon: %.6f, Lat: %.6f is not visible\n", (int)i, lon, lat);
            }    
            prev_visible = visible;    
        }
        Serial.printf("[MAP] -> LineString %d coords, %d visible\n", (int)n, (int)i);
        out->data.line_string.count = i;
        out->data.line_string.points = (Position*)realloc(out->data.line_string.points, i * sizeof(Position));
        return i > 0;
    } else {
        Serial.printf("[MAP] Unsupported geometry type: %s\n", geomType);
        return false;
    }
}

bool FeatureCollection::Parse(const char *json_str, 
        LonLat origin, float scaleX, float scaleY, float rotation) {
    
    Clear(); // overwrite any earlier map

    // Serial.print("[MAP] Start\n");
    JsonDocument filter;
    filter["type"] = true;
    filter["features"][0]["type"] = true;
    filter["features"][0]["properties"]["abbrev"] = true;
    filter["features"][0]["geometry"]["type"] = true;
    filter["features"][0]["geometry"]["coordinates"] = true;

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, json_str, 
                                    DeserializationOption::Filter(filter));

    if (error) {
        Serial.print("[MAP] DeserializeJson() failed: ");
        Serial.println(error.f_str());
        return false;
    }

    // check that "type" is "FeatureCollection" and that "features" is an array
    if (strcmp(doc["type"].as<const char*>(), "FeatureCollection") != 0) {
        Serial.print("[MAP] Invalid geojson type, expected FeatureCollection: ");
        Serial.println(doc["type"].as<const char*>());
        return false;
    }
    if (!doc["features"].is<JsonArray>()) {
        Serial.println("[MAP] Invalid geojson format, expected features to be an array");  
        return false;
    }

    // Iterate through the "features" array
    JsonArray featuresj = doc["features"].as<JsonArray>();
    originalCount = featuresj.size();
    featurep = (Feature*)calloc(originalCount, sizeof(Feature));
    if (!featurep && originalCount > 0) {
        Serial.println("[MAP] Failed to allocate memory for features");
        return false;
    }
    // Serial.printf("Parsing %d features...\n", (int)count);
    size_t i = 0;
    for (JsonObject feature : featuresj) {
        Feature f = {0};
        // Extract properties
        const char* abbrev = feature["properties"]["abbrev"];
        const char* name = feature["properties"]["name"];

        // Serial.printf("[MAP] Feature: name=%s ", abbrev ? abbrev : (name ? name : "(null)"));

        bool ok = parse_geometry(feature["geometry"], origin, 
                                 scaleX, scaleY, rotation, &(f.geometry)); 
        if (ok) {
            f.name = abbrev ? strdup(abbrev) : (name ? strdup(name) : NULL);
            featurep[i++] = f;
        }
    }
    featurep = (Feature*)realloc(featurep, i * sizeof(Feature));
    count = i;
    Serial.printf("[MAP] -> %d features, %d visible\n", (int)originalCount, (int)i);

    return true;
}

void FeatureCollection::Draw(LGFX_Sprite& tft,
                             int ox, int oy,
                             uint32_t color) const {

    // Serial.printf("Drawing %zu features:\n", fcp->count);
    for (size_t i = 0; i < count; i++) {
        const Feature *f = &featurep[i];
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
                //Serial.printf("[Point] %s: Lon=%.4f Lat=%.4f x=%.4f y=%.4f\n",
                //       label?label:"", f->geometry.data.point.lon, f->geometry.data.point.lat, x, y);
            }
            break;
        case GEOM_LINESTRING: 
            {
                const LineString *line = &f->geometry.data.line_string;
                int startX = POS_SKIP;
                int startY = POS_SKIP;
                // Serial.printf("- %s [LineString]: %zu vertices\n", label, line->count);
                for (size_t j = 0; j < line->count; j++) {
                    int x = f->geometry.data.line_string.points[j].dx;
                    int y = f->geometry.data.line_string.points[j].dy;
                    if (startX != POS_SKIP && x != POS_SKIP) {
                        tft.drawLine(ox+startX, oy+startY, ox+x, oy+y, color);
                    }
                    startX = x;
                    startY = y;
                    // Serial.printf(" [%zu] Lon=%.6f Lat=%.6f x=%d y=%d\n",
                    //        j, line->points[j].lon, line->points[j].lat, x, y);
                }
            }
            break;
        case GEOM_UNKNOWN:
            break;
        }
    }
}