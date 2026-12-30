# v3.6 • Source map

| File | Role |
|---|---|
| [main.cpp](../firmware/src/main.cpp) | Boot, EEPROM, WiFiManager, NTP, matrix gate, HTTP routes and OTA |
| [greg_web.h](../firmware/include/greg_web.h) | Italian dashboard, JSON polling and canvas preview |
| [greg_config.h](../firmware/include/greg_config.h) | Defaults including 08–18 day window, 100% day and 15% night |
| [BambuPlugin.cpp](../firmware/src/plugins/BambuPlugin.cpp) | MQTT report parsing, weather, calendar, solar math, layout and mode selection |
| [screen.cpp](../firmware/src/screen.cpp) | SPI output, pixel buffers and rotation |
| [signs.cpp](../firmware/src/signs.cpp) | Glyph data |
| [wall_plugin_base.cpp](../firmware/src/wall_plugin_base.cpp) | Minimal plugin base |
| [settings.example.h](../firmware/include/settings.example.h) | Dummy compile settings |

Automatic slots follow the order print (when active), clock/calendar, weather, wind, climate and solar. Missing or stale weather removes the three weather-dependent slots. Solar view selects sunrise before 08 or from 18 onward and sunset otherwise. Those cutoffs are independent of brightness settings. The clock uses a custom POSIX timezone string in main.cpp while the weather request specifies Europe/Rome. Check daylight saving transitions before relying on the clock.

Build verified with Espressif 8266 4.2.1, Arduino core 3.1.2, ArduinoJson 7.4.3, WiFiManager 2.0.17, PubSubClient 2.8.0 and Preferences 2.4.0. The dependency ranges allow later versions. The upstream frontend, inactive plugins and upload utilities are outside this build. No live device test was performed for this export.
