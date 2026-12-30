# Hardware — prototype record

| Component | Origin / role |
|---|---|
| IKEA OBEGRÄNSAD | Original 256 LED panel |
| ESP-12F / ESP8266 | Recovered miniature weather clock controller |
| STPS30M80CT Schottky diodes | Salvaged power supply components |
| Transistor marked WIA76 | Recovered monitor board, enable interface; exact part unverified |
| 2 kΩ and 10 kΩ resistors | Experimental enable interface |

Recorded prototype signal mapping: DI GPIO13, CLK GPIO14, CLA GPIO4, EN GPIO16 through an experimental transistor interface. Separate USB supplies with common ground were used. Panel supply was measured around 4.4 V. The original U1 was removed. These are historical observations, not validated assembly instructions. Logic thresholds, transistor identification and electrical margins require verification. Disconnect both supplies before hardware work. Some upper-left LEDs remain non-functional; software accommodates this limitation. Original photos and a verified schematic are pending.
