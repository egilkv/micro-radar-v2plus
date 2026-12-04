s/"featureclass":"[^"]*",//g
s/"gps_code":"[^"]*",//g
s/"gps_code":null,//g
s/"iata_code":"[^"]*",//g
s/"iata_code":null,//g
s/"location":"[^"]*",//g
s/"name":"[^"]*",//g
s/"scalerank":[0-9]*,//g
s/"natlscale":[0-9]*,//g
s/"wikipedia":"[^"]*",//g
s/"wikipedia":null,//g
s/"type":"major",//g
s/"type":"mid",//g
s/"type":"mid and military",//g
s/"type":"small",//g
s/,"featureclass":"[^"]*"//g
s/,"name":"[^"]*"//g
s/\([0-9][0-9][0-9][0-9][0-9][0-9]\)[0-9]*/\1/g

