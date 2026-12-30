# Greg SmartWall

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

## Status
The owner reports completing installation of v3.6. This repository currently documents the prototype; the exact local firmware and original photographs are pending export and privacy review. It is not yet a reproducible firmware release.

## Safety
Experimental low-voltage modification, not a certified design. Disconnect both supplies before opening or modifying hardware. Direct 3.3 V signalling to the panel has not been validated against guaranteed logic thresholds; long-term electrical reliability is unverified. Do not copy the prototype as a validated wiring design.

## Attribution
Special thanks to ph1p and all upstream contributors. The upstream project uses MIT; its original copyright and license notices must accompany redistributed source. This project is not affiliated with IKEA or Bambu Lab.
