
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <WiFiManager.h>
#include "screen.h"
#include "timing.h"
#include "plugins/BambuPlugin.h"
#include "settings.h"
#include "greg_web.h"
#include "greg_config.h"
#include <EEPROM.h>
#include <SPI.h>

GregConfig gregConfig;

uint8_t gregBrightness() {
    struct tm t;
    if (!getSyncedLocalTime(t))
        return gregConfig.night;

    bool day = gregConfig.start < gregConfig.end
        ? (t.tm_hour >= gregConfig.start &&
           t.tm_hour < gregConfig.end)
        : (t.tm_hour >= gregConfig.start ||
           t.tm_hour < gregConfig.end);

    return day ? gregConfig.day : gregConfig.night;
}

bool gregConfigValid(const GregConfig& c) {
    return c.magic == 0x47535708 &&
        c.rotation <= 3 &&
        c.day <= 100 && c.night <= 100 &&
        c.start <= 23 && c.end <= 23 &&
        c.start != c.end &&
        c.seconds >= 3 && c.seconds <= 60 &&
        c.mode <= 11;
}


volatile SYSTEM_STATUS currentStatus = NONE;

ESP8266WebServer web(80);
ESP8266HTTPUpdateServer updater;
WiFiManager wifiManager;
BambuPlugin dashboard;

unsigned long bootTime = 0;

// GREG_V100
bool matrixInitialized = false;
uint8_t matrixMode = 0;
bool matrixAllowed = false;
bool matrixWanted = false;

void stopMatrix() {
    analogWrite(PIN_ENABLE, 0);
    digitalWrite(PIN_ENABLE, LOW);
    matrixMode = 0;
    Screen.setPower(false);
    if(matrixInitialized) {
        analogWrite(PIN_ENABLE, 0);
        SPI.endTransaction();
        SPI.end();
        matrixInitialized = false;
    }
    digitalWrite(PIN_DATA, LOW);
    digitalWrite(PIN_CLOCK, LOW);
    digitalWrite(PIN_LATCH, LOW);
    pinMode(PIN_DATA, INPUT);
    pinMode(PIN_CLOCK, INPUT);
    pinMode(PIN_LATCH, INPUT);
}

void startMatrix() {
    if(matrixInitialized || !matrixWanted) return;
    digitalWrite(PIN_ENABLE, LOW);
    Screen.clear();
    Screen.setPower(true);
    Screen.setup();
    matrixInitialized = true;
    Screen.setCurrentRotation(gregConfig.rotation);
    Screen.setDisplayedBrightness(
        (uint16_t)gregBrightness()*255/100
    );
    Screen.present();
    delay(30);
    matrixMode = 2;
    analogWriteRange(255);
    analogWriteFreq(500);
    analogWrite(PIN_ENABLE, (uint16_t)gregBrightness()*255/100);
}

bool saveMatrixPreference(bool enabled) {
    EEPROM.begin(64);
    EEPROM.write(32, enabled ? 0xA7 : 0x00);
    bool ok = EEPROM.commit();
    EEPROM.end();
    return ok;
}

void setup() {
    digitalWrite(PIN_ENABLE, LOW);
    pinMode(PIN_ENABLE, OUTPUT);
    Serial.begin(115200);

    EEPROM.begin(64);
    GregConfig stored;
    EEPROM.get(0, stored);
    if (gregConfigValid(stored))
        gregConfig = stored;
    matrixWanted = EEPROM.read(32) == 0xA7;
    EEPROM.end();

    matrixWanted = false;
    matrixAllowed = false;
    dashboard.setup();

    WiFi.mode(WIFI_STA);
    WiFi.hostname(WALL_HOSTNAME);
    WiFi.setAutoReconnect(true);

    wifiManager.setConnectTimeout(20);
    wifiManager.setConfigPortalTimeout(180);
    wifiManager.setConfigPortalBlocking(true);

    if (!wifiManager.autoConnect(
        WALL_SETUP_SSID, WALL_OTA_PASSWORD)) {
        delay(1000);
        ESP.restart();
    }

    configTzTime(
        "CET-1CEST,M3.6.0,M10.5.0/3",
        "it.pool.ntp.org","pool.ntp.org"
    );

    web.on("/",HTTP_GET,[](){
        web.send_P(200,"text/html",GREG_WEB);
    });

    web.on("/api/status",HTTP_GET,[](){
        String status = gregStatusJson();
        status.remove(status.length()-1);
        status += ",\"firmware\":\"3.6\"";
        status += ",\"matrix_enabled\":";
        status += matrixMode == 2 ? "true" : "false";
        status += ",\"matrix_autostart\":";
        status += "false";
        status += ",\"cla_gpio\":4}";
        web.sendHeader("Cache-Control","no-store");
        web.send(200,"application/json",status);
    });

    web.on("/api/frame", HTTP_GET, [](){
        const char hex[] = "0123456789abcdef";
        char frame[513];
        uint8_t* pixels = Screen.getRenderBuffer();

        for(int y=0;y<16;y++){
            for(int x=0;x<16;x++){
                int sx=x, sy=y;
                switch(gregConfig.rotation){
                    case 1: sx=y; sy=15-x; break;
                    case 2: sx=15-x; sy=15-y; break;
                    case 3: sx=15-y; sy=x; break;
                }
                unsigned int v =
                    pixels[sy*16+sx]*gregBrightness()/100;
                int i=(y*16+x)*2;
                frame[i]=hex[v>>4];
                frame[i+1]=hex[v&15];
            }
        }
        frame[512]=0;
        web.sendHeader("Cache-Control","no-store");
        web.send(200,"text/plain",frame);
    });

    web.on("/api/config", HTTP_POST, [](){
        if(!web.authenticate("admin",WALL_OTA_PASSWORD)){
            web.requestAuthentication();
            return;
        }

        GregConfig c=gregConfig;

        const char* names[]={
            "rotation","day","night","start",
            "end","seconds","mode"
        };

        uint8_t* fields[]={
            &c.rotation,&c.day,&c.night,&c.start,
            &c.end,&c.seconds,&c.mode
        };

        for(int i=0;i<7;i++){
            if(!web.hasArg(names[i])){
                web.send(400,"text/plain","Campo mancante");
                return;
            }
            String v=web.arg(names[i]);
            if(!v.length() || v.length()>3){
                web.send(400,"text/plain","Valore non valido");
                return;
            }
            for(unsigned int j=0;j<v.length();j++){
                if(v[j]<'0'||v[j]>'9'){
                    web.send(400,"text/plain","Valore non valido");
                    return;
                }
            }
            long n=v.toInt();
            if(n<0||n>255){
                web.send(400,"text/plain","Valore non valido");
                return;
            }
            *fields[i]=n;
        }

        if(!gregConfigValid(c)){
            web.send(400,"text/plain","Configurazione non valida");
            return;
        }

        stopMatrix();
        EEPROM.begin(64);
        EEPROM.put(0,c);
        bool saved=EEPROM.commit();
        EEPROM.end();

        if(!saved){
            web.send(500,"text/plain","Errore memoria");
            return;
        }

        gregConfig=c;
        web.sendHeader("Location","/");
        web.send(303,"text/plain","Salvato");
    });




    web.on("/matrix", HTTP_GET, [](){
        if(!web.authenticate("admin",WALL_OTA_PASSWORD)){
            web.requestAuthentication();
            return;
        }
        web.send(200,"text/html",R"HTML(
<!doctype html>
<html lang="it">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Greg SmartWall 3.6</title>
<style>
body{background:#101216;color:#eee;font:16px Arial;
max-width:560px;margin:35px auto;padding:20px}
button,a{display:block;padding:16px;margin:12px 0;
border-radius:10px;border:0;text-align:center}
button{width:100%;font-size:16px;cursor:pointer}
a{background:#292d34;color:white;text-decoration:none}
pre{white-space:pre-wrap;background:#20242a;padding:15px;
border-radius:12px}
</style>
<h1>Greg SmartWall 3.6</h1>
<p>Controllo matrice fisica</p>
<button onclick="setMode('on')">Accendi matrice</button>
<button onclick="setMode('off')">Spegni matrice</button>
<pre id="result">Caricamento...</pre>
<a href="/">Dashboard e impostazioni</a>
<a href="/update">Aggiornamento firmware</a>
<script>
async function refresh(){
 try{
  const s=await fetch('/api/status').then(r=>r.json());
  document.getElementById('result').textContent=
   'Firmware: '+s.firmware+
   '\nMatrice: '+(s.matrix_enabled?'ACCESA':'SPENTA')+
   '\nAvvio automatico: '+(s.matrix_autostart?'SI':'NO')+
   '\nCLA: GPIO'+s.cla_gpio+
   '\nOra: '+s.clock+
   '\nMeteo: '+(s.climate_valid?'OK':'In attesa')+
   '\nBambu: '+(s.printer_connected?'Connessa':'Disconnessa')+
   '\nDati Bambu: '+(s.printer_fresh?'Aggiornati':'In attesa')+
   '\nRAM libera: '+s.heap+' byte';
 }catch(e){}
}
async function setMode(mode){
 const r=await fetch('/api/matrix',{
  method:'POST',
  headers:{'Content-Type':'application/x-www-form-urlencoded'},
  body:'mode='+mode
 });
 if(!r.ok) alert(await r.text());
 refresh();
}
refresh();
setInterval(refresh,5000);
</script>
</html>
)HTML");
    });

    web.on("/api/matrix", HTTP_POST, [](){
        if(!web.authenticate("admin",WALL_OTA_PASSWORD)){
            web.requestAuthentication();
            return;
        }

        String mode = web.arg("mode");

        if(mode!="on" && mode!="off"){
            web.send(400,"text/plain","Modalita non valida");
            return;
        }

        stopMatrix();
        matrixWanted = false;
        matrixAllowed = false;

        if(!saveMatrixPreference(false)){
            web.send(500,"text/plain","Errore memoria");
            return;
        }

        matrixWanted = mode=="on";
        matrixAllowed = matrixWanted;
        web.send(200,"text/plain","Configurazione salvata");
    });

    Update.onStart([](){
        matrixAllowed = false;
        stopMatrix();
    });

    updater.setup(
        &web,"/update","admin",WALL_OTA_PASSWORD
    );

    web.begin();
    bootTime=millis();

    matrixAllowed = matrixWanted;
    Serial.println("Greg SmartWall v3.6 pronto");
}



void loop() {
    web.handleClient();

    if(millis()-bootTime>60000UL &&
       WiFi.status()==WL_CONNECTED &&
       !Update.isRunning()){
        wallBambuLoop();
    }

    dashboard.loop();

    if(matrixAllowed && matrixWanted &&
       !Update.isRunning()){
        if(!matrixInitialized) startMatrix();

        Screen.setCurrentRotation(gregConfig.rotation);
        Screen.setDisplayedBrightness(
            (uint16_t)gregBrightness()*255/100
        );
        Screen.present();
        static int lastDuty = -1;
        int duty = (uint16_t)gregBrightness()*255/100;
        if (duty != lastDuty) {
            analogWrite(PIN_ENABLE, duty);
            lastDuty = duty;
        }
    }

    delay(2);
}
