
#include "Geojson.h"
#include "Screen.h"

#if HEAPLESS_JSON
#include "event_source_stream_parser.h"
#include "heapless_json_stream_parser.h"
#else
#include <ArduinoJson.h>
#endif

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

#if HEAPLESS_JSON
#else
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

    } else if (strcmp(geomType, "LineString") == 0 || strcmp(geomType, "Polygon") == 0) {
        JsonArray coords = geom_obj["coordinates"].as<JsonArray>();
        if (!coords) return false;
        bool is_polygon = geomType[0] == 'P';

        size_t n = coords.size() + is_polygon ? 1:0;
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
        if (polygon && i > 0 && prev_visible) {
            // BUG: close only if first point was visible
            out->data.line_string.points[i++] = out->data.line_string.points[0];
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
#endif

/*
Path: /type value: FeatureCollection
Path: /features/[0]/type value: Feature
Path: /features/[0]/properties/abbrev value: OSL
Path: /features/[0]/geometry/type value: Point
Path: /features/[0]/geometry/coordinates/[0] value: 11.0839
Path: /features/[0]/geometry/coordinates/[1] value: 60.2028
...
Path: /features/[11]/type value: Feature
Path: /features/[11]/geometry/type value: LineString
Path: /features/[11]/geometry/coordinates/[0]/[0] value: 11.2200
Path: /features/[11]/geometry/coordinates/[0]/[1] value: 59.0901
Path: /features/[11]/geometry/coordinates/[1]/[0] value: 11.3209
Path: /features/[11]/geometry/coordinates/[1]/[1] value: 59.0995
...
Path: /features/[*]/geometry/coordinates/[*]/[*] value: 9.4503
Path: /features/[*]/geometry/coordinates/[*]/[*] value: 58.8331
Path: /features/[*]/properties/featurecla value: Coastline
Path: /features/[*]/properties/scalerank value: 0
Path: /features/[*]/properties/min_zoom value: 0
...
Multipolygon
path /features/[*]/geometry/coordinates/[*]/[*]/[*]/[*]: 14.408457
path /features/[*]/geometry/coordinates/[*]/[*]/[*]/[*]: 67.425767
*/

bool FeatureCollection::Parse(const char *json_str, 
        LonLat origin, float scaleX, float scaleY, float rotation) {
    
    Clear(); // overwrite any earlier map

#if HEAPLESS_JSON
    json_stream_parser jparser([&](json_path_t jpath, json_key_t key, json_val_t value) {
        // Serial.printf("[MAP] path %s %s: %s\n", jpath.to_str().c_str(), key.to_str().c_str(), value.isEnd() ? "*END*" : value.val.c_str());
        if (jpath.match("properties") && key.match("abbrev")) {
            // store name for point
            save_name = value.val;
        } else if (jpath.match("geometry") && key.match("type")) {
            if (value.val == "Point") {
                new_feature = GEOM_POINT;
            } else if (value.val == "LineString") {
                new_feature = GEOM_LINESTRING;
            } else if (value.val == "Polygon") {
                new_feature = GEOM_POLYGON; // BUG: close the polygon
            } else {
                // ignore
                Serial.printf("[MAP] Ignore type %s\n", value.val.c_str());
            }
            lonlat_index = 0;
        } else if (jpath.match("geometry", "coordinates") && key.match("[*]")) {
            // point coordinates, longitude then latitude
            if (value.isEnd()) { // end of array?
                if (lonlat_index >= 2) {
                    Geometry out;
                    // Serial.printf("[MAP] -> Point Lon: %.6f Lat: %.6f\n", lonlat.first, lonlat.second);
                    out.type = GEOM_POINT;
                    project_position(&out.data.point, lonlat, 
                                    origin, scaleX, scaleY, rotation);
                    if (is_visible(&out.data.point)) {
                        UpdateFeature(out);
                    }
                }
                lonlat_index = 0;

            } else if (lonlat_index == 0) {
                lonlat.first = std::stof(value.val);
                ++lonlat_index;
            } else if (lonlat_index == 1) {
                lonlat.second = std::stof(value.val);
                ++lonlat_index;
            }
        } else if (jpath.match("geometry", "coordinates", "[*]") && key.match("[*]")) {
            // linestring coordinates, pairs of longitude then latitude
            if (value.isEnd()) {
                if (lonlat_index >= 2) {
                    Position newpos;                
                    project_position(&newpos, lonlat, 
                                    origin, scaleX, scaleY, rotation);
                    bool visible = is_visible(&newpos);
                    if (prev_visible || visible) {
                        if (!prev_visible && new_feature != GEOM_LINESTRING) {
                            // signify that line restarts
                            AddStringPoint({POS_SKIP, POS_SKIP });
                        }
                        AddStringPoint(newpos);
                        // Serial.printf("[MAP] -> Waypoint Lon: %.6f, Lat: %.6f\n", lonlat.first, lonlat.second);
                    } else {
                        // Serial.printf("[MAP] -> Invisible Lon: %.6f, Lat: %.6f\n", lonlat.first, lonlat.second);
                    }    
                    prev_visible = visible;
                } 
                lonlat_index = 0;  
            } else if (lonlat_index == 0) {
                lonlat.first = std::stof(value.val);
                ++lonlat_index;
            } else if (lonlat_index == 1) {
                lonlat.second = std::stof(value.val);
                ++lonlat_index;
            }
//        } else if (ends_with(jpath, "/geometry/coordinates/[*]/[*]/[*]") && key.match("[*]")) {
//          Serial.printf("[MAP] Ignore Multi...\n");
            // BUG: MultiLineString and MultPolygon not supported
        } else {
            // ignore
            // Serial.printf("[MAP] Ignore path %s: %s\n", path.c_str(), value.isEnd() ? "*END*" : value.val.c_str());
        }
    });

    // Stream characters into the parser sequentially
    for (const char *s = json_str; *s; s++) {
        jparser.parse(*s);
    }
#else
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
#endif

    return true;
}

void FeatureCollection::Draw(LGFX_Sprite& tft,
                             int ox, int oy, float zoom,
                             uint32_t color) const {

    // Serial.printf("Drawing %zu features:\n", fcp->count);
    for (size_t i = 0; i < count; i++) {
        const Feature *f = &featurep[i];
        const char *label = f->name ? f->name : "";

        switch (f->geometry.type) {
        case GEOM_POINT:
            {
                int x = f->geometry.data.point.dx * zoom + ox;
                int y = f->geometry.data.point.dy * zoom + oy;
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
                    int x = f->geometry.data.line_string.points[j].dx * zoom;
                    int y = f->geometry.data.line_string.points[j].dy * zoom;
                    if (startX != POS_SKIP && x != POS_SKIP) {
                        // NOTE: drawSmoothLine slows down display significantly
                        tft.drawLine(ox+startX, oy+startY, ox+x, oy+y, color);
                    }
                    startX = x;
                    startY = y;
                    // Serial.printf(" [%zu] Lon=%.6f Lat=%.6f x=%d y=%d\n",
                    //        j, line->points[j].lon, line->points[j].lat, x, y);
                }
            }
            break;
        default:
            break;
        }
    }
}