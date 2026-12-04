
MAP = map.geojson

map_geojson.hex: ${MAP} Makefile
	{ sed -f strip.sed ${MAP}; printf '\0'; } | xxd -i > map_geojson.hex

clean:
	rm -f *.hex *~
