# Hardware — prototype record

| Component | Origin / role |
|---|---|
| IKEA OBEGRÄNSAD | Original 256 LED panel |
| ESP-12F / ESP8266 | Recovered miniature weather clock controller |
| STPS30M80CT Schottky diodes | Salvaged power supply components |
| Transistor marked WIA76 | Recovered monitor board, enable interface; exact part unverified |
| 2 kΩ and 10 kΩ resistors | Experimental enable interface |

Recorded prototype signal mapping: DI GPIO13, CLK GPIO14, CLA GPIO4, EN GPIO16 through an experimental transistor interface. Separate USB supplies with common ground were used. Panel supply was measured around 4.4 V. The original U1 was removed. These are historical observations, not validated assembly instructions. Logic thresholds, transistor identification and electrical margins require verification. Disconnect both supplies before hardware work. Some upper-left LEDs remain non-functional; software accommodates this limitation.

![Signal and supply map](../hardware/prototype.svg)

U1 was removed so the recovered controller could drive the panel. DI carries serial data, CLK shifts it and CLA latches it. GPIO16 controls EN indirectly. The marking alone does not establish transistor type, polarity or pinout. The resistor positions and the number and arrangement of diode junctions are unknown. The Schottky drop reduced the USB panel rail. The reported voltage is a single observation, not a regulated setpoint. Load and temperature can change the drop. Neither guaranteed input thresholds at that rail nor long-term margins have been established. The drawing deliberately stops at functional blocks.

## Limiti del prototipo

Rimosso U1, la scheda dell’orologio pilota dati, clock e latch. GPIO16 comanda EN tramite lo stadio recuperato dal monitor. Mancano piedinatura e tipo certo del transistor, posizione delle resistenze e disposizione delle giunzioni Schottky. La caduta sui diodi riduce la tensione USB del pannello a circa 4,4 V misurati sul prototipo e varia con carico e temperatura. Le soglie per segnali a 3,3 V e l’affidabilità nel tempo restano da verificare. Due alimentazioni USB distinte condividono la massa. Scollegarle entrambe prima di intervenire. Lo schema documenta i segnali e non basta per replicare il circuito.

## Pixels / LED

Some LEDs in the upper left stay dark. The cause is unknown. In logical coordinates, effectPixel skips x 0–1 for y 0–7. The symmetric layout reserves both outer pairs in the upper half, leaving 12 central columns. Dynamic Outline clips icons to x 2–15 and y 0–9. Diagnostic patterns can still address the entire matrix.

Alcuni LED in alto a sinistra restano spenti. Il firmware evita due colonne nelle prime otto righe per gli effetti e riserva dodici colonne centrali nei layout simmetrici. Le icone meteo usano le colonne 2–15 e le righe 0–9. È una compensazione grafica, senza diagnosi o riparazione del guasto.
