# Credits

Special thanks to [ph1p and contributors](https://github.com/ph1p/ikea-led-obegraensad) for the original MIT-licensed IKEA lamp modification. Thanks also to [Open-Meteo](https://open-meteo.com/), [PlatformIO](https://platformio.org/), [ESP8266 Arduino](https://github.com/esp8266/Arduino), [ArduinoJson](https://arduinojson.org/), [PubSubClient](https://github.com/knolleary/pubsubclient), and [WiFiManager](https://github.com/tzapu/WiFiManager). The [original MIT notice](LICENSE) is preserved in full. Development and physical prototype by Gregalterego, with AI-assisted firmware development and documentation.

Gregalterego authored the SmartWall modifications and built the physical prototype with AI assistance for software and documentation. Thank you to ph1p (Philip Stapelfeldt) and **all contributors** to the original project.

- [Preferences](https://github.com/vshymanskyy/Preferences) is declared by the build. Active settings use EEPROM.
- ESP8266 Arduino supplies BearSSL integration, SPI, Wi-Fi, EEPROM, HTTP client, web server and HTTP updater. Time synchronization uses the [NTP Pool](https://www.pool.ntp.org/).
- The system font in signs.cpp credits Dr. Armin Zink and [Make Magazin](https://github.com/MakeMagazinDE/Obegraensad). That source comment is retained.
- Weather data by [Open-Meteo](https://open-meteo.com/). [Pillow](https://python-pillow.org/) encodes the optional simulations.
