# Development history

- Early prototypes: ESP8266 adaptation, OTA size reduction, local dashboard and Bambu MQTT/TLS.
- 2.x: matrix refresh and stability investigation, solar animation, diagnostic isolation of weather requests.
- 3.0–3.2: symmetric layout, lateral effects, clock/date typography and compensation for non-working LEDs.
- 3.3: Open-Meteo HTTP integration, wind data and weather recovery.
- 3.4: separate weather and wind slots.
- 3.5: animated calendar, selected fixed observances, Easter and Easter Monday, seasonal fallback, climate display.
- 3.6: Dynamic Outline weather engine, moving hollow clouds, wind gusts, rain intensity, snow, fog and rotating solar rays.

This is a narrative history, not a complete archive of versioned binaries.

## Source export • v3.6

The v3.5 snapshot contains the calendar but lacks outlineClouds and outlineSun. The active v3.6 plugin adds these routines and clips weather sprites to the usable display area. The local build artifact matched the archived v360 binary byte for byte. Neither binary is distributed.

The public build selects the five active translation units. Local identifiers, credentials and both coordinate uses move to settings.h. The unused weather certificate include, dormant static network settings and a filter for a nonexistent timing.cpp were removed. The mode 2 menu label now matches climateView(). No display algorithm was replaced.
