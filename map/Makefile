
map_geojson.hex: map.geojson
	printf '\0' | cat map.geojson - | xxd -i > map_geojson.hex

clean:
	rm -f *.hex
