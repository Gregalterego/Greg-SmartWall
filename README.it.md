# Greg SmartWall
Da elettronica recuperata a pannello LED intelligente 16×16.

Il progetto riutilizza un pannello IKEA OBEGRÄNSAD e la scheda ESP8266 di un piccolo orologio meteo. Visualizza avanzamento e tempo residuo della stampa Bambu, meteo, vento, temperatura, umidità, calendario animato, alba e tramonto. La versione 3.6 introduce nuvole vuote con traiettorie indipendenti e raffiche in movimento.

[English](README.md) · [Firmware](firmware/) · [Storia](CHANGELOG.md) · [Ringraziamenti](CREDITS.md) · [MIT](LICENSE)

## Dal recupero alla matrice

Gregalterego ha rimosso U1 e riutilizzato la scheda viola con ESP-12F, diodi Schottky da un alimentatore e un transistor da un monitor. Il lavoro parte dal progetto di [ph1p e di tutti i contributori](https://github.com/ph1p/ikea-led-obegraensad). Sviluppo software assistito dall’intelligenza artificiale.

![Collegamenti del prototipo](hardware/prototype.svg)

Le soglie logiche a 3,3 V, il tipo del transistor e l’affidabilità nel tempo restano da verificare. Scollegare entrambe le alimentazioni prima di intervenire. Le [note hardware](docs/HARDWARE.md) spiegano anche come il layout aggira i LED spenti in alto a sinistra.

## Dynamic Outline

![Nuvole](animations/clouds.gif) ![Sole](animations/sun.gif)

Simulazioni digitali delle sole icone. Lo [script](animations/render.py) compila le routine C++ reali e usa una matrice virtuale, vento da ovest e fotogrammi da 130 ms. Colori e tempi illustrativi. Per rigenerarle eseguire `python3 animations/render.py` con Pillow e un compilatore C++11. [Stato delle fotografie](photos/README.md).

## Compilazione v3.6

Con PlatformIO Core disponibile nel terminale, dalla radice del repository eseguire su una copia nuova

```sh
cd firmware
cp -n include/settings.example.h include/settings.h
pio run -e wall_ultralite
```

Il profilo D1 mini compila per ESP8266. Le [dipendenze](firmware/platformio.ini) vengono risolte da PlatformIO. I dati fittizi servono solo per compilare. Prima dell’uso personalizzare in privato settings.h, escluso da Git. Scegliere hostname, SSID di configurazione e password robusta di 8–63 caratteri ASCII, condivisa tra configurazione e amministrazione. Inserire host, seriale, codice LAN e impronta verificata del certificato della stampante (20 coppie esadecimali separate da spazi). Usare coordinate decimali tra virgolette con il punto per meteo e calcolo solare. Il fuso è italiano. I binari incorporano questi dati e vanno tenuti privati.

## Funzionamento

WiFiManager gestisce la prima connessione. Aprire l’indirizzo del dispositivo sulla LAN fidata. A ogni riavvio la matrice parte **spenta**. In `/matrix` selezionare *Accendi matrice* con utente `admin` e la password scelta. La dashboard mostra l’anteprima e regola rotazione, durata delle schermate, orari e luminosità giorno/notte. Il ciclo MQTT e meteo parte dopo un minuto.

La rotazione automatica aggiunge percentuale e minuti residui durante la stampa. Con dati recenti alterna anche icone meteo, vento e clima. Velocità e direzione del vento influenzano le animazioni. Orologio, data e calcolo solare funzionano anche senza dati meteo dopo la sincronizzazione. Il calendario include ricorrenze fisse, Pasqua, Pasquetta e icone stagionali. In manuale si possono scegliere orologio, clima, meteo, stampa, quattro test LED, cerchi, onde e stelle.

I report Bambu usano MQTT/TLS con verifica dell’impronta sulla porta 8883. Open-Meteo riceve le coordinate via HTTP in chiaro. Dashboard, stato e anteprima sono leggibili dalla LAN senza autenticazione. Scrittura delle impostazioni, controllo matrice e OTA in `/update` usano autenticazione HTTP senza cifratura del trasporto. Non esporre il dispositivo a Internet. [Dettagli del firmware](docs/FIRMWARE.md).
