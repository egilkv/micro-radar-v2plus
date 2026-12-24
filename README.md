<h1 align=center>
  📡 Micro Radar v2+
</h1>
<h6 align=center>
  A tiny open-source flight radar for your desk
</h6>
<p align=center>
  <img src="radar_latest.png" alt="micro radar v2" width="400"/>
</p>
<p align=center>
  <a href="#prerequisites-for-building-your-own">PREREQUISITES</a> - <a href="#assembly">ASSEMBLY</a> - <a href="#usage">USAGE</a> - <a href="#faq">FAQ</a> - <a href="#change-history">CHANGES</a>
</p>


## What is it?

It is a miniature box for your desk mimicking an old fashioned radar display, showing aircraft in the 
vicinity. A switch on the console switches between various modes:
- A radar display, showing aircraft with velocity vectors and tracks of their previous locations. The screen can be zoomed.
- A screen with current weather and forecasts.
- Screens showing detail about every aircraft, including route information.
- An analogue clock.
The box is powered by any USB-C wall wart, and needs a WiFi connection.

## Prerequisites for building your own

There are two harware variants, A and B.

<b>Variant A</b> is an ESP32-C3 module with an integrated 240x240 IPS screen. No soldering required. The module does all the heavy lifting.

<b>Variant B</b> is an ESP32-C3 Super Mini board connected to a separate screen board. It is essentially the same, with some pro and cons compared to variant A.

The case is 3D printed, so you need a 3D printer or you can have someone print for you. Dark grey PLA filament was used for the print, but any colour will work just fine and other types of filament too.

### Tools needed

- Small screwdriver (for M2 screws)
> - Soldering iron with adjustable temperature (for setting the threaded inserts)

Set up a clean, organised workspace before you start. You'll be handling small components, so a dedicated area helps. Ensure your soldering iron has adequate ventilation.

### Shopping list

Everything you need is below. I've linked products I used and recommend for ease of build, though alternatives exist elsewhere. If you deviate from this hardware, you may need to modify the enclosure and/or code.

Variant A:
- [ ] [1.28" Round GC9A01 240x240 IPS Display Module with ESP32-C3 (no-touch)](https://www.aliexpress.com/item/1005008482665220.html)
- [ ] [USB-C Ribbon Extension Cable (5cm, CMUP-CFPCB-BK)](https://www.aliexpress.com/item/1005005371248824.html)

Variant B:
- [ ] ESP32-C3 Super Mini module with USB-C
- [ ] 1.28" Round GC9A01 240x240 IPS bare Display Module (no-touch)
- [ ] 7 patch wires

Common for both variants:
- [ ] [M2 Heat-set Threaded Inserts (+ soldering iron)](https://www.aliexpress.com/item/1005008493831823.html)
> - [ ] [34.0 x 1.0 mm Round Mineral Glass Lens, domed or flat (optional, recommended)](https://www.aliexpress.com/item/1005011568867516.html)
> - [ ] [Four 6mm rubber or silicone feet (optional, recommended)](https://www.aliexpress.com/item/1005002619943801.html)

### Opensky account

This project uses OpenSky's API for retrieving flight data.

I highly recommend making an account, as it's free, and allows the radar to make many more requests per day (400 -> 4000), which makes the live view much more accurate. However, it isn't necessary if you prefer.

You can sign up [here](https://opensky-network.org), or search "OpenSky".

Further info on what to do with the account is in the usage section.

## Assembly

Once you've got all the parts, assembly typically takes 1-2 hours (excluding print time).

**I strongly recommend reading the [Usage](#usage) section before you start assembly.** It'll help with troubleshooting if anything goes wrong. You might want to test the firmware and your hardware before closing everything up.

### Step 1: 3D print

<img width="400" alt="FFCBBECA-6165-4138-8C84-16AB375511A2_1_105_c" src="https://github.com/user-attachments/assets/21c0753c-7d7c-425c-bdf6-0df037a8fdaa" />

Print all four STLs from `./hardware/stl/`:

- Main enclosure
- Front plate
- Bezel
> - Back plate for the module

Make sure you select the case variant A or B corresponding to your hardware.

### Step 2: Heat-set threaded inserts

**You'll need:** Soldering iron, M2 threaded inserts

> The iron temperature should be set to around 200&deg;C or maybe a tad above. Be patient, don't force it.

Start with the front plate: insert 2mm M2 threaded inserts into the larger holes using the soldering iron. 

<img width="400" alt="IMG_7882" src="https://github.com/user-attachments/assets/defcfb2c-cdff-4bf1-84b9-7fceeefb0caf" />

> Next, the back plate. These might warp slightly, that's fine. Insert 6mm M2 inserts into each.

<img width="400" alt="IMG_7887" src="https://github.com/user-attachments/assets/73b95049-5f12-4e2b-983a-5242c05f9106" />

Finally, the main enclosure. Insert 5mm M2 inserts.

<img width="400" alt="IMG_7891" src="https://github.com/user-attachments/assets/e36f3eec-31b5-468e-8451-9c428eaf9c21" />

Et voilà.

<img width="400" alt="IMG_7896" src="https://github.com/user-attachments/assets/97337223-223c-4531-90e1-f511adfb3d66" />

### Step 3 (Optional): Fitting the lens

The lens drops into the bezel frame, see below.

### Step 4: Bezel

**You'll need:** 2x5mm M2 screws, 2x10mm M2 screws

Secure the bezel to the front plate using 2x5mm M2 screws through the threaded inserts you added earlier.

<img width="400" alt="IMG_7914" src="https://github.com/user-attachments/assets/37a3502a-83e1-4552-a399-9a914e0ec973" />

Screw 2x10mm M2 screws through the remaining two holes. They should protrude from the back.

<img width="400" alt="IMG_7915" src="https://github.com/user-attachments/assets/9ccfe5f2-347d-4563-a2b1-eb5e65e1d83f" />

Peel the protective film off the screen and position it over the lens. The screws you just inserted will guide the display into place.

Before clamping it down with the spacers, **make sure the antenna is attached to the module**. Press it down onto the flat surface until it clicks. Orientation doesn't matter, but you do need this connection otherwise you won't get any WiFi signal.

<img width="400" alt="IMG_7920" src="https://github.com/user-attachments/assets/0d4d7d86-9787-4972-aa55-8ae43c9a078b" />

> Now secure the back plate with the protruding screws to clamp the module in place. 

### Step 5: Final assembly

#### Variant A

**You'll need:** USB-C ribbon extension cable, 4x7mm M2 screws, optional rubber feet

Attach the USB-C ribbon cable to the case with the provided nuts and bolts.

<img width="400" alt="IMG_7921" src="https://github.com/user-attachments/assets/f40a7943-c880-4718-9e69-c87a4f5d33aa" />

<img width="400" alt="IMG_7923" src="https://github.com/user-attachments/assets/2daccb36-421f-4a3e-812a-51dae4444d4e" />

If you like, remove the supports from the bottom and insert rubber feet.

<img width="400" alt="IMG_7924" src="https://github.com/user-attachments/assets/fdeb69f2-ec0d-441e-95ca-abd7523f7c61" />

#### Variant B

Connect the display module to the processor board as follows:
- VCC to 5V
- GND to GND (G on PCB)
- SCL to GPIO6 (6 on PCB, etc)
- SDA to GPIO7
- DC to GPIO2
- CS to GPIO10
- RST to GPIO1
<!-- 
  Boot is 9
  A-backlight is GPIO3
  B-LED (blue) is GPIO8
  A-Pad is GPIO8 
  TP_INT is GPIO0
  TP-RST is GPIO1
  TP-SDA is GPIO4
  TP-SCL is GPIO5
  RX is GPIO20
  TX is GPIO21
-->

Plug in the board, then attach the front plate using 4x7mm M2 screws.

<img width="400" alt="IMG_7925" src="https://github.com/user-attachments/assets/40da22d9-447d-4ad0-a500-02f862050e5c" />

Done!

<img width="400" alt="IMG_7930" src="https://github.com/user-attachments/assets/989fb56f-dacc-4bf5-a9ab-cb1311e534e4" />

## Usage

### Flashing the firmware

You'll need [VS Code](https://code.visualstudio.com/) with the [PlatformIO IDE extension](https://marketplace.visualstudio.com/items?itemName=platformio.platformio-ide) installed. Once installed, restart VS Code, open the repository folder, and dependencies will pull in automatically.

Plug the board in via USB-C, then hit the upload button (→) in the bottom status bar. If the board doesn't reboot with the new firmware automatically, hold the BOOT button on the back and press RESET once, then release BOOT.

The board should auto-detect, but if you hit an upload failure, check that the correct board is selected in the status bar. If it still won't upload, try:

- Disconnect and reconnect the USB cable
- Check that your cable supports data transfer (some USB-C cables are charge-only)
- Try a different USB port on your computer

Read more about PlatformIO [here](https://docs.platformio.org/en/latest/).

### First boot

On first boot, the radar broadcasts a WiFi hotspot called `MicroRadar-Setup`. Connect to it from your phone or laptop and a configuration page will appear automatically (or go to your browser if it doesn't). Enter your WiFi credentials and hit save. The board will restart and connect to your network.

If the hotspot doesn't appear straight away, give it a moment. If it still hasn't appeared after 30 seconds, exit the WiFi settings on your device and go back in to force a refresh. It'll usually show up then.

### Configuration

Once connected to your network, the radar config is accessible at [http://microradar.local](http://microradar.local) from any device on the same network.

Here you can set:

- **Location** (latitude and longitude): the centre point of your radar
- **Radar radius**: how wide the scan extends (in degrees, 2 degrees is the limit to avoid rate limiting)
- **Display options**: toggle visual elements
- **OpenSky credentials**: your client ID and secret (if you've made an account - again, highly recommend!)

<img width="400" alt="image" src="https://github.com/user-attachments/assets/45e6219c-2672-4197-baad-16ae08180b58" />

If you've made an OpenSky account, you can find your credentials under your account settings at opensky-network.org. With authentication, you get 4000 requests per day instead of 400, making the live view much more accurate. Read more about the API [here](https://opensky-network.org).

This configuration page is accessible anytime the device is connected to WiFi, so you can tweak settings whenever you want.

That's it! Once you've configured everything, you should see a live view of all flights over your location. Enjoy :)

<img width="400" alt="IMG_7935" src="https://github.com/user-attachments/assets/118b9a1c-c2c0-488d-b638-d8684a30b1d7" />

## FAQ

> The port is busy or doesn't exist

Restart VS Code *after* plugging in the device. If VS Code was already open, it may default to a stale port from before the device was connected.

If that doesn't work, look for the button with a small "Plug" icon on VS Code's bottom bar (it might say "auto", "cu.usbmodem101", or similar). Click it and select the option that shows your device's name.
<br/><br/>

> The 3D print failed

If you're using a Bambu Lab printer, make sure you're opening the `.3mf` file, since it includes the correct print bed and settings.

Using a different printer? Open an [Issue](../../issues) and I'll try to help where I can.
<br/><br/>

> `ModuleNotFoundError: No module named 'intelhex'` when building

This appears to be a Windows-specific issue. Either of these should fix it:

**Option A:**
1. Open the PlatformIO terminal (PlatformIO sidebar → Miscellaneous → PlatformIO Core CLI)
2. Run `pip install intelhex`
3. Rebuild

**Option B:**
1. Open a new terminal in VS Code (Terminal → New Terminal)
2. Run `python -m pip install intelhex`
3. Rebuild
<br/><br/>

> Planes seem to be in the wrong position compared to FlightRadar24

Make sure your latitude and longitude are as precise as possible. You can get exact coordinates by right-clicking your location in Google Maps. Even a small error (e.g. 53.2 vs 53.294) shifts the centre by several kilometres.
<br/><br/>

> Some planes don't show a route (origin - destination)
  bool button1 = false;
Route data comes from adsb.lol which is a free community database. Not all callsigns are in their system. The device will retry every 5 minutes in case the data appears. Common airlines (easyJet, Ryanair, Lufthansa etc.) usually have good coverage.
<br/><br/>

<!-->
> The route seems to be showing the wrong direction (swapped origin/destination)

The route database stores a fixed direction per callsign. We use the aircraft's heading to determine which way it's actually flying, but this can occasionally be wrong if the plane is turning or on a non-standard routing.
<br/><br/>
-->

> What do the colours mean?

- **Green** — normal aircraft
- **Red** — two planes within 2km of each other (proximity alert)
- **Yellow** — two planes within 5km of each other
- **Blue** — military aircraft (identified by ICAO hex range or callsign prefix)
- **Flashing red ring** — emergency squawk code (7700/7600/7500)
<br/><br/>

> What are the different aircraft shapes?

- **Chevron/arrow** — fixed-wing aircraft, points in direction of travel
- **Circle** — helicopter/rotorcraft (detected by ADS-B category or callsign: SYS, HELIMED, SAR, Coastguard, etc.)
- Size varies by altitude (low = bigger, high = smaller) if altitude sizing is enabled
<br/><br/>

> What unit options are available?

- **Aviation** — knots, flight levels (FL350), nautical miles on range rings
- **Imperial** — mph, feet, miles on range rings
- **Metric** — km/h, metres, km on range rings
<br/><br/>

> How do I correct the screen orientation?

If north doesn't align with the top of your physical display, use the **Screen Rotation** setting in the web config. Use your phone compass to find how many degrees off north your device is pointing, then enter that value.
<br/><br/>

> What's the expanding ring effect on the radar?

When the radar sweep passes over an aircraft, a pulse ring expands outward from the plane — similar to a real radar phosphor display. This can be turned off in settings (Radar Ping).
<br/><br/>

> Where are the stats?

Visit the web config page (http://microradar.local or the device's IP). Stats are shown at the top: total planes tracked, peak simultaneous count with time of day, military sightings, emergency squawks, and closest proximity pass. Stats reset on reboot.
<br/><br/>

> Some planes on FlightRadar24 don't show on the radar

OpenSky relies on volunteer ADS-B receivers and has less coverage than FlightRadar24's proprietary network. Some aircraft that appear on FR24 simply aren't in OpenSky's data. This is a data source limitation, not a bug.
<br/><br/>

> The radar stopped showing planes overnight

The device auto-reboots if memory runs low (heap fragmentation from long-running operation). This is normal — it takes a few seconds and planes reappear on the next fetch cycle. If planes don't return after a reboot, your OpenSky API credits may be exhausted (4000/day with authentication, resets daily).
<br/><br/>

> How often does the radar update?

With OpenSky authentication: every ~22 seconds. Without: every ~3.6 minutes. Authenticated accounts get 4000 API credits per day — enough for continuous 22-second updates.

## Change history 

> Fork by egilk of [NicholasBM/micro-radar-v2](https://github.com/NicholasBM/micro-radar-v2) introduces:
> - **Improved case design** with watch glass support and better support for the LCD module. The design is now in **Openscad**.
> - **Aircraft detail** mode shows additional detail for each aircraft, such as exact altitude and climb rate, ICAO id, squawk and so on.
> - **The BOOT button** is available from the front panel. It can switch to a weather forecast screen, aircraft detail screens as well a clock screen (where updates are disabled).
> - **Zoom mode** - long button presses switches between zooming out or in.
> - **Background map** - showing coastlines and airports, for instance. For now, Geojson maps needs to be made manually for any area.
> - **Colour according to altitude** - using approx. same colour code as adsbexchange.com
> - **Speed vectors** like real displays usually have.
> - **Path indication** in blue shows path traversed by each aircraft.
> - **Sweep reveal**, i.e. new targets appear only when sweep (if enabled) reaches it. Creates a more realistic sweep effect.
> - **Closest aircraft** to origin shown in statistics page.
> - **Quick start** on power up, displays aircraft after just a few seconds.
> - **Screen timeout** function that switches to a clock screen after a certain, confgurable, time of inactivty. Clicking the key will return to radar mode. Fetching of targets is disabled in clock mode.
> - **Current weather** and forecast for next days shown in a status screen, together with a digital clock and a count of aircraft.
> - Shows assigned **IP address** for 2 seconds on power up.
> - Add **larger fonts** for various functions.
> - **Reduced dynamic memory usage** by refactoring. 
> - Show (briefly) assigned IP address after having connected to WiFi.
> - Made networking task entirely event driven. Routes are not fetched until needed.
> - Fixed issues with longitude correction.
> - Units default to Aviation.
> - Made sweep vector thinner and more "realistic".
> - Removed proximity detectiom that really did not make much sense since it did not account for altitude separation.

Nicholas Baron-Morgan did a fork of [AnthonySturdy/micro-radar](https://github.com/AnthonySturdy/micro-radar) with additional features:
 - **Military detection** — shown in blue via ICAO hex ranges (UK 43C block) and callsign prefixes (RAF, NATO, USAF, etc.)
 - **Helicopter detection** — rotorcraft shown as circles, identified by ADS-B category or callsign (SYS, HELIMED, SAR, Coastguard)
 - **Squawk alerts** — flashing red ring + label for emergency codes (7700/7600/7500)
 - **Route display** — shows origin > destination airports (e.g. BCN-MAN) via adsb.lol <!-- , with heading-based direction correction -->
 - **Aviation units** — knots, flight levels (FL350), and nautical miles for a realistic radar feel
 - **Configurable units** — Imperial (mph/ft), Metric (km/h/m), or Aviation (kt/FL/nm) via web settings
 - **Stats dashboard** — web page shows: planes tracked, peak simultaneous (with time), military sightings, emergencies, closest proximity pass
 - **Altitude-based sizing** — low planes appear bigger, cruising planes smaller (configurable)
 - **Radar sweep pulse** — expanding ring + flash when sweep hits a plane (configurable)
 - **Compass rose** — N/S/E/W markers at screen edge, rotates with screen rotation
 - **Range labels** — distance markers on radar rings in km, miles, or nautical miles
 - **Screen rotation** — configurable for physical mounting alignment
 - **Background networking** — all HTTP runs in a FreeRTOS task, zero display freezes
 - **NTP time sync** — real clock time from longitude-derived timezone
 - **Longitude correction** — proper map proportions at any latitude
 - **Rate limit handling** — gracefully handles 429 responses without losing tracked aircraft
 - **Long-running stability** — stale route cleanup, auto-reboot on low heap
<!-- - **Improved triangles** — screen-space heading correction, deeper chevron shape -->

## Notes

> Originally designed and developed by [AnthonySturdy](https://github.com/AnthonySturdy/micro-radar) as part of a wedding present for a mate who loves aviation.

> Inspired by [therealhacksaw](https://www.instagram.com/therealhacksaw/)'s desk radar

> v2 features built with ♥︎ in Bollington, further developed in Oslo

> The airplane detail mode is from https://github.com/TechTalkies/flight-radar, an alternative fork

> Documentation on the integrated module from the manufacturer: https://spotpear.com/index/product/detail/id/1250.html

> JSON heapless parsing from https://github.com/tharushaudana/esp-idf-heapless-json-stream-parser

> Weather icons are from https://github.com/erikflowers/weather-icons/blob/master/font/weathericons-regular-webfont.ttf
