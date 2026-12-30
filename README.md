# Greg SmartWall

[Italiano](README.it.md) · [Firmware](firmware/) · [Signal map](hardware/prototype.svg) · [MIT](LICENSE)
**From discarded electronics to a smart 16×16 LED wall.**

An independent experimental upcycling project by Gregalterego, based on the excellent [IKEA OBEGRÄNSAD hack by ph1p](https://github.com/ph1p/ikea-led-obegraensad).

## Features — prototype v3.6
- ESP8266 controller recovered from a miniature weather clock.
- Local Bambu Lab print progress and remaining time via MQTT/TLS.
- Open-Meteo weather, humidity, temperature and wind.
- Animated hollow cloud outlines, moving gusts, rain, snow, fog and sunshine.
- Animated calendar with selected observances, Easter and seasonal fallback.
- Sunrise/sunset, scheduled brightness, local web dashboard and OTA updates.

## Build story
The original lamp controller was removed and a salvaged ESP-12F board repurposed. Recovered Schottky diodes and a transistor from a discarded monitor were used in the experimental interface. Development included OTA size constraints, memory pressure during TLS, display refresh troubleshooting and graphical accommodation of an area of non-working LEDs.

See [hardware notes](docs/HARDWARE.md), [development history](CHANGELOG.md), [credits](CREDITS.md) and [Italian documentation](README.it.md).

## Safety
Experimental low-voltage modification, not a certified design. Disconnect both supplies before opening or modifying hardware. Direct 3.3 V signalling to the panel has not been validated against guaranteed logic thresholds; long-term electrical reliability is unverified. Do not copy the prototype as a validated wiring design.

## Attribution
Special thanks to ph1p and all upstream contributors. The upstream project uses MIT; its original copyright and license notices must accompany redistributed source. This project is not affiliated with IKEA or Bambu Lab.

![Prototype wiring overview](hardware/prototype.svg)

## Dynamic Outline

![Moving cloud outlines](animations/clouds.gif) ![Rotating sun rays](animations/sun.gif)

Digital simulations of the icon layer only. The [renderer](animations/render.py) compiles the firmware’s C++ routines with a virtual 16×16 buffer, fixed wind from the west and a 130 ms frame step. Colours and timing are illustrative. Run `python3 animations/render.py` with Pillow and a C++11 compiler to regenerate them. [Photo inventory](photos/README.md).

## Build v3.6

From the repository root with PlatformIO Core on PATH, run the following once in a fresh checkout.

```sh
cd firmware
cp -n include/settings.example.h include/settings.h
pio run -e wall_ultralite
```

The D1 mini build profile targets the recovered ESP-12F. PlatformIO resolves the [dependencies](firmware/platformio.ini). The example is for compilation only. Before deployment, edit the ignored settings.h privately. Choose a unique hostname, setup SSID and strong password (8–63 ASCII characters, shared by setup and web admin). Supply your printer host, serial, LAN access code and independently verified certificate fingerprint (20 hexadecimal byte pairs separated by spaces). Use quoted decimal latitude and longitude for both weather and solar calculations. Time settings assume Italy. Keep builds private because they embed these values.

## Using the panel

WiFiManager handles first connection. Open the device address on a trusted LAN. After each boot the matrix starts **off**. Use `/matrix` → *Accendi matrice* with user `admin` and your configured password. The dashboard previews frames and controls rotation, slot duration and separate day/night brightness levels by hour. The MQTT and weather loop waits one minute after boot.

Automatic rotation adds print progress and minutes remaining during printing. With fresh weather it separates forecast icons, wind, temperature and humidity into weather, wind and climate views. Clock/date and local solar calculations remain available offline once time is set. The animated calendar includes fixed dates, Easter, Easter Monday and seasonal icons. Wind speed affects animation cadence and direction affects travel. Manual modes cover clock, climate, weather, print, four LED tests, circles, waves and stars.

Printer reports use MQTT over fingerprint-checked TLS on port 8883. Open-Meteo receives coordinates over plain HTTP. Dashboard, status and frame reads are public on the LAN. Settings writes, matrix control and OTA at `/update` use HTTP authentication without transport encryption. Keep the device off the public Internet. See [source notes](docs/FIRMWARE.md).
