
#ifdef ESP8266
#include <ESP8266WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include "plugins/BambuPlugin.h"

#include "timing.h"
#include "greg_config.h"
#include <ESP8266HTTPClient.h>
#include "settings.h"

namespace {
BearSSL::WiFiClientSecure tls;
PubSubClient mqtt(tls);

int percent = -1;
int remaining = -1;
String state;
unsigned long lastReport = 0;
unsigned long lastAttempt = 0;
bool initialized = false;

bool attempted = false;

int gregTlsError = 0;
int gregMqttError = 0;
int gregWeatherHttp = 0;
int gregWeatherTls = 0;

char gregTlsMessage[160] = "";
char gregWeatherMessage[160] = "";

bool gregFingerprintValid = false;
bool gregBufferValid = false;

uint32_t gregHeapBefore = 0;
uint32_t gregHeapAfter = 0;
uint32_t gregAttempts = 0;
uint32_t gregWeatherAttempts = 0;
uint32_t gregReports = 0;
uint32_t gregParseErrors = 0;
unsigned int gregLargestReport = 0;


void receive(char*, uint8_t* payload, unsigned int len) {
    gregReports++;
    if(len>gregLargestReport) gregLargestReport=len;
    JsonDocument filter;
    filter["print"]["mc_percent"] = true;
    filter["print"]["mc_remaining_time"] = true;
    filter["print"]["gcode_state"] = true;

    JsonDocument doc;
    if (deserializeJson(doc, payload, len,
        DeserializationOption::Filter(filter))) {
        gregParseErrors++;
        return;
    }

    JsonVariantConst p = doc["print"];
    if (p.isNull()) return;

    bool updated = false;

    if (p["mc_percent"].is<int>()) {
        percent = constrain(p["mc_percent"].as<int>(), 0, 100);
        updated = true;
    }
    if (p["mc_remaining_time"].is<int>()) {
        remaining = max(0, p["mc_remaining_time"].as<int>());
        updated = true;
    }
    if (p["gcode_state"].is<const char*>()) {
        state = p["gcode_state"].as<const char*>();
        updated = true;
    }

    if (updated) lastReport = millis();
}

bool fresh() {
    return mqtt.connected() && lastReport &&
           millis() - lastReport < 120000UL;
}


int temperature = 0;
int humidity = 0;
int weatherIcon = 0;
bool climateValid = false;
unsigned long climateTime = 0;
unsigned long climateAttempt = 0;
bool climateTried = false;

const uint8_t digits[10][5] = {
    {7,5,5,5,7},
    {2,6,2,2,2},
    {7,1,7,4,7},
    {7,1,7,1,7},
    {5,5,7,1,1},
    {7,4,7,1,7},
    {7,4,7,5,7},
    {7,1,2,2,2},
    {7,5,7,5,7},
    {7,5,7,1,7}
};

int glyphWidth(char c) {
    if (c == ':' || c == '.') return 1;
    if (c == '/') return 2;
    if (c == 'o') return 2;
    return 3;
}

void glyph(char c, int x, int y) {
    uint8_t rows[5] = {0,0,0,0,0};
    int w = glyphWidth(c);

    if (c >= '0' && c <= '9') {
        memcpy(rows, digits[c-'0'], 5);
    } else {
        switch(c) {
            case ':': rows[1]=1; rows[3]=1; break;
            case '.': rows[4]=1; break;
            case '-': rows[2]=7; break;
            case 'o': rows[0]=3; rows[1]=3; break;
            case 'C': rows[0]=7; rows[1]=4;
                      rows[2]=4; rows[3]=4; rows[4]=7; break;
            case 'H': rows[0]=5; rows[1]=5;
                      rows[2]=7; rows[3]=5; rows[4]=5; break;
            case '%': rows[0]=5; rows[1]=1;
                      rows[2]=2; rows[3]=4; rows[4]=5; break;
            case '/': rows[0]=1; rows[1]=1;
                      rows[2]=2; rows[3]=2; rows[4]=2; break;
            case '+': rows[1]=2; rows[2]=7; rows[3]=2; break;
        }
    }

    for(int r=0;r<5;r++) {
        for(int k=0;k<w;k++) {
            int px=x+k, py=y+r;
            if(px>=0 && px<16 && py>=0 && py<16 &&
               (rows[r] & (1 << (w-1-k)))) {
                Screen.setPixel(px,py,1);
            }
        }
    }
}


void line(const char* text, int y) {
    int width=0, count=0;

    for(const char* p=text; *p; ++p){
        width+=glyphWidth(*p);
        count++;
    }

    if(!count) return;

    int spaces=max(0,16-width);
    int gap=min(1,spaces/max(1,count-1));
    int total=width+gap*(count-1);
    int x=max(0,(16-total)/2);
    int extra=max(0,16-total);
    bool dateLine=strchr(text,'/')!=nullptr;
    bool clockLine=strchr(text,':')!=nullptr;

    if((dateLine || clockLine) && gap==0)
        x=0;

    for(const char* p=text; *p; ++p){
        if((*p=='/' || *p==':') && gap==0 && extra>=2){
            x++;
            extra--;
        }

        glyph(*p,x,y);
        x+=glyphWidth(*p)+gap;

        if((*p=='/' || *p==':') && gap==0 && extra>=1){
            x++;
            extra--;
        }
    }
}


static int windSpeed=0;
static int gregWmoCode=0;
static int windDirection=0;

void updateClimate(){

    if(WiFi.status()!=WL_CONNECTED) return;

    unsigned long now=millis();

    unsigned long interval=
        climateValid && gregWeatherHttp==200
        ? 900000UL : 300000UL;

    if(climateTried &&
       now-climateAttempt<interval) return;

    // Priorita alla connessione Bambu.
    if(ESP.getFreeHeap()<12000 ||
       ESP.getMaxFreeBlockSize()<8000) return;

    struct tm tmNow;
    if(!getSyncedLocalTime(tmNow)) return;

    climateTried=true;
    climateAttempt=now;
    gregWeatherAttempts++;
    gregWeatherHttp=0;
    gregWeatherTls=0;
    gregWeatherMessage[0]=0;

    WiFiClient client;
    HTTPClient http;

    client.setTimeout(3000);
    http.setTimeout(3000);
    http.useHTTP10(true);

    const char* endpoint=
        "http://api.open-meteo.com/v1/forecast"
        "?latitude=" WALL_LAT "&longitude=" WALL_LON ""
        "&current=temperature_2m,"
        "relative_humidity_2m,weather_code,"
        "wind_speed_10m,wind_direction_10m"
        "&timezone=Europe%2FRome";

    if(!http.begin(client,endpoint)) return;

    int status=http.GET();
    gregWeatherHttp=status;

    if(status==200){

        JsonDocument filter;

        filter["current"]["temperature_2m"]=true;
        filter["current"]["relative_humidity_2m"]=true;
        filter["current"]["weather_code"]=true;
        filter["current"]["wind_speed_10m"]=true;
        filter["current"]["wind_direction_10m"]=true;

        JsonDocument doc;

        auto err=deserializeJson(
            doc,http.getStream(),
            DeserializationOption::Filter(filter)
        );

        if(!err){

            JsonVariantConst c=doc["current"];

            if(c["temperature_2m"].is<float>() &&
               c["relative_humidity_2m"].is<float>() &&
               c["weather_code"].is<int>() &&
               c["wind_speed_10m"].is<float>() &&
               c["wind_direction_10m"].is<float>()){

                float temp=c["temperature_2m"].as<float>();
                float hum=c["relative_humidity_2m"].as<float>();
                float wind=c["wind_speed_10m"].as<float>();
                float dir=c["wind_direction_10m"].as<float>();
                int wc=c["weather_code"].as<int>();

                if(temp>=-80 && temp<=65 &&
                   hum>=0 && hum<=100 &&
                   wind>=0 && wind<=400 &&
                   dir>=0 && dir<=360 &&
                   wc>=0 && wc<=99){

                    temperature=round(temp);
                    humidity=round(hum);
                    windSpeed=round(wind);
                    windDirection=((int)round(dir))%360;

                    weatherIcon=0;
                    gregWmoCode=wc;

                    if(wc==0) weatherIcon=2;
                    else if(wc<=2) weatherIcon=3;
                    else if(wc==45 || wc==48)
                        weatherIcon=6;
                    else if(wc>=95)
                        weatherIcon=1;
                    else if((wc>=71 && wc<=77) ||
                            wc==85 || wc==86)
                        weatherIcon=5;
                    else if((wc>=51 && wc<=67) ||
                            (wc>=80 && wc<=82))
                        weatherIcon=4;

                    climateValid=true;
                    climateTime=millis();

                    Serial.printf(
                        "[GREG] Meteo %d C / %d %% / vento %d kmh\n",
                        temperature,humidity,windSpeed
                    );

                }else{
                    gregWeatherHttp=-2;
                }

            }else{
                gregWeatherHttp=-2;
            }

        }else{
            gregWeatherHttp=-3;
        }
    }

    http.end();
    client.stop();
}


bool climateFresh() {
    return climateValid &&
           millis()-climateTime<7200000UL;
}




void fixedPair(int a,int b,int y,bool date) {
    glyph('0'+a/10,0,y);
    glyph('0'+a%10,4,y);
    glyph('0'+b/10,9,y);
    glyph('0'+b%10,13,y);

    if(date){
        Screen.setPixel(8,y,1);
        Screen.setPixel(8,y+1,1);
        Screen.setPixel(7,y+2,1);
        Screen.setPixel(7,y+3,1);
        Screen.setPixel(7,y+4,1);
    }else{
        Screen.setPixel(7,y+1,1);
        Screen.setPixel(7,y+3,1);
    }
}



void cleanPair(int a,int b,int y,bool date){
    static const uint8_t digits[10][5]={
        {7,5,5,5,7},
        {2,6,2,2,7},
        {7,1,7,4,7},
        {7,1,7,1,7},
        {5,5,7,1,1},
        {7,4,7,1,7},
        {7,4,7,5,7},
        {7,1,2,2,2},
        {7,5,7,5,7},
        {7,5,7,1,7}
    };

    a=constrain(a,0,99);
    b=constrain(b,0,99);

    int nums[4]={a/10,a%10,b/10,b%10};
    int xs[4]={0,4,9,13};

    for(int n=0;n<4;n++){
        for(int row=0;row<5;row++){
            for(int col=0;col<3;col++){
                if(digits[nums[n]][row]&(4>>col))
                    Screen.setPixel(xs[n]+col,y+row,1);
            }
        }
    }

    if(date){
        // Separatore verticale, senza contatti
        // con le cifre.
        Screen.setPixel(7,y+2,1);
        Screen.setPixel(8,y+2,1);
    }else{
        Screen.setPixel(8,y+1,1);
        Screen.setPixel(8,y+3,1);
    }
}



bool printing();


void symmetricMask(){
    uint8_t* pixels=Screen.getRenderBuffer();

    for(int y=0;y<8;y++){
        for(int x=0;x<16;x++){
            if(x<2 || x>=14)
                pixels[y*16+x]=0;
        }
    }
}

static int dynamicEffect=0;
static bool fullWeatherWidth=false;

void effectPixel(int x,int y){
    if(x<0 || x>=16 || y<0 || y>=16)
        return;

    if(x<2 && y<8)
        return;

    Screen.setPixel(x,y,1);
}

void lateralEffects(){
    unsigned long f=millis()/180UL;

    switch(dynamicEffect){

        case 8:{
            effectPixel(14,(f/2)%8);
            effectPixel(15,(f/2+4)%8);
            break;
        }


        // Orologio: indicatore dei secondi.
        case 1:{
            struct tm t;
            if(getSyncedLocalTime(t)){
                
static const uint8_t tiny[10][4]={
    {3,3,3,3},
    {1,1,1,1},
    {3,1,2,3},
    {3,1,3,1},
    {2,3,1,1},
    {3,2,3,1},
    {2,2,3,3},
    {3,1,1,1},
    {3,2,1,3},
    {3,3,1,1}
};

int values[2]={t.tm_sec/10,t.tm_sec%10};

for(int n=0;n<2;n++)
    for(int y=0;y<4;y++)
        for(int x=0;x<2;x++)
            if(tiny[values[n]][y]&(2>>x))
                effectPixel(14+x,n*4+y);

            }
            break;
        }

        // Stampa: indicatore di attivita.
        case 2:{
            if(printing()){
                int p=f%14;
                int y=p<8?p:14-p;
                effectPixel(15,y);
                if(y>0) effectPixel(15,y-1);
            }
            break;
        }

        // Fulmine laterale.
        case 3:{
            int rainY=5+f%3;
            effectPixel(15,rainY);

            if(f%24<5){
                effectPixel(15,0);
                effectPixel(14,1);
                effectPixel(14,2);
                effectPixel(15,2);
                effectPixel(14,3);
                effectPixel(13,4);
                effectPixel(12,5);
            }
            break;
        }

        // Pioggia.
        case 4:{
            for(int i=0;i<2;i++){
                int y=(f+i*4)%8;
                effectPixel(14+i,y);
                if(y<7)
                    effectPixel(14+i,y+1);
            }
            break;
        }

        // Neve.
        case 5:{
            effectPixel(14+(f/3)%2,f%8);
            effectPixel(14+((f/3)+1)%2,(f+4)%8);
            break;
        }

        // Stelle.
        case 6:{
            if(f%9<4) effectPixel(14,1);
            if((f+3)%11<4) effectPixel(15,4);
            if((f+6)%13<4) effectPixel(14,7);
            break;
        }

        // Raggi del sole.
        case 7:{
            if(f%12<6){
                effectPixel(14,2);
                effectPixel(15,1);
                effectPixel(15,5);
            }
            break;
        }
    }
}


void symmetricPixel(int x,int y){
    if(x<0 || x>=16 || y<0 || y>=16) return;
    if(y<8 && (x<2 || x>=14)) return;
    Screen.setPixel(x,y,1);
}

void compactDigit(int n,int x,int y){
    static const uint8_t font[10][5]={
        {3,3,3,3,3},
        {1,3,1,1,1},
        {3,1,3,2,3},
        {3,1,3,1,3},
        {2,2,3,1,1},
        {3,2,3,1,3},
        {2,2,3,3,3},
        {3,1,1,1,1},
        {3,3,3,3,3},
        {3,3,3,1,1}
    };

    if(n<0 || n>9) return;

    for(int j=0;j<5;j++)
        for(int k=0;k<2;k++)
            if(font[n][j] & (2>>k))
                symmetricPixel(x+k,y+j);
}

void symmetricClock(int h,int m){
    // Quattro cifre 3x5 su tutta la zona inferiore.
    cleanPair(h,m,9,false);
}



enum CalendarIcon {FIREWORKS,HEART,TREE,FLOWER,EGG,FLAG,GEAR,SUN,PUMPKIN,GIFT,STOCKING,SLEIGH,RADIO,SMILE,WATER,MUSIC,BEE,CUP,BALL,MOON,CHESS,MOUNTAIN,TV,SNOW,LEAF,BOOK,EARTH,STAR,BIRD,CAMERA};
static const uint16_t calendarArt[][9] PROGMEM={
{128,1168,672,448,4088,452,682,1156,128},
{792,1980,4094,4094,2044,1016,496,224,64},
{64,224,496,224,1016,496,2044,64,224},
{224,272,1884,2274,1884,272,224,76,464},
{224,272,520,680,1364,1028,1364,520,496},
{2040,1036,1028,2044,1024,1024,1024,1024,3840},
{224,680,2044,1820,3870,1820,2044,680,224},
{2114,1028,496,1016,4094,1016,496,1028,2114},
{96,192,1016,2044,3822,4094,3414,2044,1016},
{792,432,224,4094,64,1980,1980,1980,2044},
{252,252,132,132,132,1924,2052,2056,2032},
{8,24,40,1928,1272,1016,272,2046,2},
{16,32,64,4094,2050,3002,2946,2106,4094},
{496,520,1028,1300,1028,1300,1252,520,496},
{64,224,496,496,1016,1016,1016,496,224},
{248,136,136,136,136,904,1976,1912,112},
{792,1188,792,496,1016,1756,1016,496,64},
{272,544,272,4088,2062,2058,1052,992,4094},
{496,584,1252,1820,1300,1252,1092,520,496},
{240,448,896,1792,1792,1920,996,504,240},
{224,496,496,224,496,224,224,496,1016},
{128,448,328,572,548,1090,1090,2177,4095},
{520,272,160,4094,2050,2050,2050,4094,520},
{2114,1092,584,336,4094,336,584,1092,2114},
{30,126,510,1020,1976,1904,736,448,512},
{1980,2114,2114,2906,2114,2906,2114,1980,64},
{496,904,1924,1476,1268,1140,1076,520,496},
{64,224,224,4094,1016,496,952,520,1028},
{6,14,30,1596,892,504,240,64,160},
{480,4094,2050,2274,2322,2322,2274,2050,4094},
};


int easterKey(int year){

    int a=year%19;
    int b=year/100;
    int c=year%100;
    int d=b/4;
    int e=b%4;
    int f=(b+8)/25;
    int g=(b-f+1)/3;
    int h=(19*a+b-d-g+15)%30;
    int i=c/4;
    int k=c%4;
    int l=(32+2*e+2*i-h-k)%7;
    int m=(a+11*h+22*l)/451;
    int month=(h+l-7*m+114)/31;
    int day=(h+l-7*m+114)%31+1;

    return month*100+day;
}

int calendarIcon(const struct tm& t){

    int month=t.tm_mon+1;
    int key=month*100+t.tm_mday;

    int easter=easterKey(t.tm_year+1900);

    if(key==easter) return EGG;

    struct tm previous=t;
    previous.tm_mday--;
    previous.tm_isdst=-1;
    mktime(&previous);

    if((previous.tm_mon+1)*100+
       previous.tm_mday==easter)
        return EGG;

switch(key){
case 101: return FIREWORKS;
case 106: return STOCKING;
case 124: return BOOK;
case 202: return WATER;
case 213: return RADIO;
case 214: return HEART;
case 303: return BIRD;
case 308: return FLOWER;
case 320: return SMILE;
case 321: return SNOW;
case 322: return WATER;
case 407: return HEART;
case 412: return STAR;
case 422: return EARTH;
case 423: return BOOK;
case 425: return FLAG;
case 430: return MUSIC;
case 501: return GEAR;
case 520: return BEE;
case 521: return CUP;
case 522: return LEAF;
case 525: return BALL;
case 602: return FLAG;
case 605: return EARTH;
case 608: return WATER;
case 621: return MUSIC;
case 711: return EARTH;
case 720: return MOON;
case 730: return HEART;
case 812: return STAR;
case 815: return SUN;
case 819: return CAMERA;
case 905: return HEART;
case 908: return BOOK;
case 921: return BIRD;
case 927: return MOUNTAIN;
case 1001: return CUP;
case 1004: return BIRD;
case 1005: return BOOK;
case 1010: return HEART;
case 1016: return LEAF;
case 1031: return PUMPKIN;
case 1101: return FLOWER;
case 1110: return STAR;
case 1114: return HEART;
case 1121: return TV;
case 1205: return LEAF;
case 1208: return TREE;
case 1211: return MOUNTAIN;
case 1224: return SLEIGH;
case 1225: return TREE;
case 1226: return GIFT;
case 1231: return FIREWORKS;
}


    // Giorni senza ricorrenza:
    // simboli stagionali e decorativi.

    static const uint8_t winter[]={
        SNOW,STAR,MOON,CUP,MOUNTAIN,HEART,BIRD
    };

    static const uint8_t spring[]={
        FLOWER,BEE,BIRD,LEAF,WATER,SUN,EARTH
    };

    static const uint8_t summer[]={
        SUN,WATER,BALL,BIRD,MOON,STAR,MOUNTAIN
    };

    static const uint8_t autumn[]={
        LEAF,CUP,BOOK,MOUNTAIN,WATER,MOON,BIRD
    };

    int index=(t.tm_yday+t.tm_wday)%7;

    if(month==12 || month<=2)
        return winter[index];

    if(month<=5) return spring[index];
    if(month<=8) return summer[index];

    return autumn[index];
}

void calendarView(const struct tm& t){

    int icon=calendarIcon(t);

    unsigned long f=millis()/180UL;

    for(int y=0;y<9;y++){

        uint16_t row=pgm_read_word(
            &calendarArt[icon][y]
        );

        for(int x=0;x<12;x++){

            if(!(row&(2048>>x))) continue;

            int px=x+2;
            int py=y;

            // Movimenti specifici per simbolo.

            if(icon==BIRD || icon==BEE){

                px+=(int)((f/3)%3)-1;

            }else if(icon==FLAG){

                if(x>4)
                    py+=(int)((f/3+x/3)%3)-1;

            }else if(icon==MUSIC){

                py+=(int)((f/3)%3)-1;

            }else if(icon==HEART){

                if(f%8==0 &&
                   (x==0 || x==10))
                    continue;

            }else if(icon==FIREWORKS){

                if((x+y+f)%5==0)
                    continue;

            }else if(icon==SNOW){

                if((x+y+f)%9==0)
                    continue;

            }else if(icon==TREE){

                if((x*3+y+f/2)%17==0)
                    continue;

            }else if(icon==CUP && y<3){

                px+=(int)((f/2+y)%3)-1;

            }else{

                if((x*7+y*3+f/2)%31==0)
                    continue;
            }

            if(px>=2 && px<14 &&
               py>=0 && py<=8)
                symmetricPixel(px,py);
        }
    }

    // Riga 9 libera tra icona e data.
    cleanPair(t.tm_mday,t.tm_mon+1,10,true);
}


void clockView(){
    struct tm t;

    if(!getSyncedLocalTime(t)){
        line("--:--",9);
        return;
    }

    bool showDate=(millis()/4000UL)%3==2;

    if(showDate){

        calendarView(t);

    }else{

        dynamicEffect=1;

        for(int y=0;y<8;y++){
            for(int x=3;x<13;x++){
                int dx=2*x-15;
                int dy=2*y-7;
                int r=dx*dx+dy*dy;

                if(r>=36 && r<=58)
                    symmetricPixel(x,y);
            }
        }

        const float pi=3.14159265f;

        float hourAngle=
            ((t.tm_hour%12)+t.tm_min/60.0f)
            *pi/6.0f;

        float minuteAngle=t.tm_min*pi/30.0f;

        for(int r=0;r<=2;r++)
            symmetricPixel(
                round(7.5+r*sin(hourAngle)),
                round(3.5-r*cos(hourAngle))
            );

        for(int r=0;r<=3;r++)
            symmetricPixel(
                round(7.5+r*sin(minuteAngle)),
                round(3.5-r*cos(minuteAngle))
            );

        cleanPair(t.tm_hour,t.tm_min,10,false);
    }
}



// Calcolo astronomico locale - Locale
int solarMinutes(struct tm day,bool rise){
    const double pi=3.141592653589793;
    const double rad=pi/180.0;
    const double lat=atof(WALL_LAT);
    const double lon=atof(WALL_LON);

    day.tm_hour=12;
    day.tm_min=0;
    day.tm_sec=0;
    day.tm_isdst=-1;
    time_t noon=mktime(&day);
    if(noon==(time_t)-1) return -1;

    double gamma=2*pi/365.0*day.tm_yday;

    double eq=229.18*(
        0.000075+0.001868*cos(gamma)
        -0.032077*sin(gamma)
        -0.014615*cos(2*gamma)
        -0.040849*sin(2*gamma));

    double dec=0.006918
        -0.399912*cos(gamma)
        +0.070257*sin(gamma)
        -0.006758*cos(2*gamma)
        +0.000907*sin(2*gamma)
        -0.002697*cos(3*gamma)
        +0.00148*sin(3*gamma);

    double h=cos(90.833*rad)/
        (cos(lat*rad)*cos(dec))
        -tan(lat*rad)*tan(dec);

    if(h < -1 || h > 1) return -1;

    double angle=acos(h)/rad;
    int offset=day.tm_isdst>0 ? 120 : 60;

    double minutes=720-4*lon-eq+offset
        +(rise ? -4*angle : 4*angle);

    return ((int)round(minutes)+1440)%1440;
}


void solarView(){
    struct tm t;

    if(!getSyncedLocalTime(t)){
        line("--:--",11);
        return;
    }

    bool rise=t.tm_hour>=18 || t.tm_hour<8;
    if(rise && t.tm_hour>=18) t.tm_mday++;

    static int cachedDay=-1;
    static int cachedYear=-1;
    static int cachedMinutes=-1;
    static bool cachedRise=false;

    if(cachedDay!=t.tm_mday ||
       cachedYear!=t.tm_year*12+t.tm_mon ||
       cachedRise!=rise){

        cachedMinutes=solarMinutes(t,rise);
        cachedDay=t.tm_mday;
        cachedYear=t.tm_year*12+t.tm_mon;
        cachedRise=rise;
    }

    int phase=(millis()/300UL)%16;
    int step=min(phase,8);
    int cy=rise ? 10-step : 2+step;

    for(int x=2;x<14;x++)
        symmetricPixel(x,8);

    for(int x=3;x<13;x++)
        for(int y=0;y<8;y++){
            int dx=2*x-15;
            int dy=y-cy;

            if(dx*dx+4*dy*dy<=40)
                symmetricPixel(x,y);
        }

    symmetricPixel(3,9);
    symmetricPixel(7,9);
    symmetricPixel(8,9);
    symmetricPixel(12,9);

    if(cachedMinutes>=0)
        cleanPair(
            cachedMinutes/60,
            cachedMinutes%60,11,false
        );
    else
        line("--:--",11);
}



void climateView(){

    if(!climateFresh()){
        line("--oC",1);
        line("--%",11);
        return;
    }

    char a[16];

    // La zona superiore utilizzabile
    // e larga 12 pixel.

    snprintf(a,sizeof(a),"%doC",temperature);

    if(strlen(a)<=4){
        int width=0;
        for(const char* p=a;*p;p++)
            width+=glyphWidth(*p);

        int x=(16-width)/2;

        for(const char* p=a;*p;p++){
            glyph(*p,x,1);
            x+=glyphWidth(*p);
        }
    }else{
        snprintf(a,sizeof(a),"%d",temperature);
        line(a,1);
    }

    // Separazione tra le due letture.
    for(int x=4;x<12;x+=2)
        symmetricPixel(x,8);

    snprintf(a,sizeof(a),"%d%%",humidity);
    line(a,11);
}


void dot(int x,int y) {
    if(x>=0 && x<16 && y>=0 && y<10)
        Screen.setPixel(x,y,1);
}

void cloud(int dx,int dy) {
    const uint16_t shape[6] = {
        0x0380,0x0470,0x1808,
        0x2004,0x2004,0x1FF8
    };
    for(int y=0;y<6;y++)
        for(int x=0;x<16;x++)
            if(shape[y] & (0x8000 >> x))
                dot(x+dx,y+dy);
}

void sun(int cx,int cy,unsigned long f) {
    for(int y=-2;y<=2;y++)
        for(int x=-2;x<=2;x++)
            if(x*x+y*y<=5)
                dot(cx+x,cy+y);

    const int8_t rays[8][2]={
        {0,-1},{1,-1},{1,0},{1,1},
        {0,1},{-1,1},{-1,0},{-1,-1}
    };

    for(int i=0;i<8;i++){
        int r=(i%2)?3:4;
        dot(cx+r*rays[i][0],cy+r*rays[i][1]);
        if((f/3+i)%3==0)
            dot(cx+(r+1)*rays[i][0],
                cy+(r+1)*rays[i][1]);
    }
}



void windLabel(){

    char number[5];

    snprintf(number,sizeof(number),
        "%d",constrain(windSpeed,0,400));

    int n=strlen(number);

    // Numeri 3x5, unita 3x3.
    // Con tre cifre usa due schermate alternate.

    if(n>=3){

        if((millis()/2000UL)%2==0){
            line(number,11);
            return;
        }

        n=0;
    }

    int width=n ? n*4-1+9 : 9;
    int x=(16-width)/2;

    for(int i=0;i<n;i++){

        glyph(number[i],x,11);
        x+=4;
    }

    if(n) x--;
    // KMH in microfont compatto.
    static const uint8_t units[3][4]={
        {5,6,6,5},
        {5,7,7,5},
        {5,5,7,5}
    };

    for(int letter=0;letter<3;letter++){

        for(int y=0;y<4;y++){

            for(int col=0;col<3;col++){

                if(units[letter][y]&(4>>col))
                    symmetricPixel(
                        x+letter*3+col,
                        12+y
                    );
            }
        }
    }
}




// GREG SMARTWALL 3.6
// Motore grafico Dynamic Outline.

void weatherPixel(int x,int y){

    if(x<2 || x>=16 || y<0 || y>9)
        return;

    effectPixel(x,y);
}

void weatherSprite(
    const uint16_t* rows,
    int w,int h,int x,int y,
    bool mirror=false
){

    for(int r=0;r<h;r++){

        uint16_t bits=pgm_read_word(rows+r);

        for(int c=0;c<w;c++){

            if(bits&(1<<(w-1-c))){

                int px=mirror?w-1-c:c;

                weatherPixel(x+px,y+r);
            }
        }
    }
}

static const uint16_t cloudLarge[] PROGMEM={
    0b00011100000,
    0b00100011000,
    0b00100000100,
    0b01000000010,
    0b10000000001,
    0b10000000001,
    0b01111111110
};

static const uint16_t cloudSmall[] PROGMEM={
    0b0011000,
    0b0100100,
    0b1000010,
    0b1000001,
    0b0111110
};

static const uint16_t cloudSlanted[] PROGMEM={
    0b0001100,
    0b0010010,
    0b0100001,
    0b1000010,
    0b0111100
};

int weatherDirection(){

    // Direzione meteorologica di provenienza.
    // Vento da est: movimento verso sinistra.

    return windDirection>0 &&
           windDirection<180 ? -1 : 1;
}

unsigned long weatherFrame(){

    int interval=constrain(
        310-windSpeed*3,90,310
    );

    return millis()/(unsigned long)interval;
}

int travelX(unsigned long f,int width){

    int x=(int)(f%(16+width))-width;

    if(weatherDirection()<0)
        x=16-width-x;

    return x;
}

void outlineClouds(unsigned long f){

    int x=travelX(f,11);

    weatherSprite(
        cloudLarge,11,7,x,0,
        weatherDirection()<0
    );

    unsigned long slow=f*2/3+11;

    int sx=travelX(slow,7);

    int sy=3+(int)round(
        1.5*sin((double)f*0.18)
    );

    bool tilted=(f/7)%2;

    weatherSprite(
        tilted?cloudSlanted:cloudSmall,
        7,5,sx,sy,
        weatherDirection()<0
    );
}

void outlineSun(int cx,int cy,unsigned long f){

    static const int8_t circle[][2]={
        {-1,-2},{0,-2},{1,-2},
        {-2,-1},{2,-1},
        {-2,0},{2,0},
        {-2,1},{2,1},
        {-1,2},{0,2},{1,2}
    };

    for(unsigned int i=0;
        i<sizeof(circle)/sizeof(circle[0]);i++){

        weatherPixel(
            cx+circle[i][0],
            cy+circle[i][1]
        );
    }

    for(int i=0;i<8;i++){

        double angle=i*0.785398+
                     (f%32)*0.0245437;

        int x=cx+round(4*cos(angle));
        int y=cy+round(4*sin(angle));

        weatherPixel(x,y);

        if((f/3+i)%3==0){

            weatherPixel(
                cx+round(5*cos(angle)),
                cy+round(5*sin(angle))
            );
        }
    }
}

void movingRain(unsigned long f,bool thunder){

    int cx=3+(int)round(
        2*sin((double)f*0.14)
    );

    weatherSprite(cloudLarge,11,7,cx,-2);

    int count=4;

    if(gregWmoCode==55 ||
       gregWmoCode==65 ||
       gregWmoCode==67 ||
       gregWmoCode==82 ||
       gregWmoCode==99)
        count=7;

    if(gregWmoCode==51 ||
       gregWmoCode==61 ||
       gregWmoCode==80)
        count=3;

    for(int i=0;i<count;i++){

        int age=(f+i*3)%6;

        int drift=windSpeed>=8?
            age*weatherDirection()/2:0;

        int x=cx+1+(i*3)%9+drift;

        int y=4+age;

        weatherPixel(x,y);

        if(y<9)
            weatherPixel(
                x+(windSpeed>=15?
                   weatherDirection():0),
                y+1
            );
    }

    if(thunder && f%29<4){

        int x=cx+5;

        weatherPixel(x,4);
        weatherPixel(x-1,5);
        weatherPixel(x-2,6);
        weatherPixel(x-1,6);
        weatherPixel(x,6);
        weatherPixel(x-1,7);
        weatherPixel(x-2,8);
        weatherPixel(x-3,9);
    }
}

void movingSnow(unsigned long f){

    int cx=3+(int)round(
        2*sin((double)f*0.1)
    );

    weatherSprite(cloudLarge,11,7,cx,-2);

    for(int i=0;i<6;i++){

        int y=4+(f/2+i*3)%6;

        int x=3+(i*5)%11+
            (int)round(
                2*sin((double)f*0.25+i)
            );

        weatherPixel(x,y);

        if(i%3==0 && y>=5 && y<=8){

            weatherPixel(x-1,y);
            weatherPixel(x+1,y);
            weatherPixel(x,y-1);
            weatherPixel(x,y+1);
        }
    }
}

void movingFog(unsigned long f){

    for(int layer=0;layer<3;layer++){

        int x=travelX(
            f/(layer+1)+layer*7,12
        );

        for(int i=0;i<12;i++){

            int y=2+layer*3+
                (int)round(
                    sin(i*0.45+layer)
                );

            weatherPixel(x+i,y);
        }
    }
}

void movingWind(unsigned long f){

    static const uint16_t gust[] PROGMEM={
        0b00000001100,
        0b00000010010,
        0b11111111110,
        0b00000000000,
        0b00000000110,
        0b11111111001,
        0b00000000110
    };

    int x=travelX(f,11);

    weatherSprite(
        gust,11,7,x,0,
        weatherDirection()<0
    );

    int x2=travelX(f*2/3+12,7);

    for(int i=0;i<7;i++){

        int y=4+(int)round(
            sin(i*0.7+f*0.15)
        );

        weatherPixel(x2+i,y);
    }
}

void dynamicWindLabel(){

    char a[5];

    snprintf(
        a,sizeof(a),"%d",
        constrain(windSpeed,0,400)
    );

    // Numero centrato: righe 7-11.
    // Riga 6 e 12 completamente libere.
    // KMH: righe 13-15.

    line(a,7);

    static const uint8_t units[3][3]={
        {5,6,5},
        {7,7,5},
        {5,7,5}
    };

    for(int n=0;n<3;n++)
        for(int y=0;y<3;y++)
            for(int x=0;x<3;x++)
                if(units[n][y]&(4>>x))
                    Screen.setPixel(
                        2+n*4+x,13+y,1
                    );
}

void weatherView(bool showWind=false){
    fullWeatherWidth=true;

    if(!climateFresh()){

        line("--oC",11);
        return;
    }

    unsigned long f=weatherFrame();

    if(showWind){

        movingWind(f);

        // Rimuove qualsiasi pixel
        // sotto la zona delle raffiche.

        uint8_t* pixels=Screen.getRenderBuffer();

        for(int y=6;y<16;y++)
            for(int x=0;x<16;x++)
                pixels[y*16+x]=0;

        dynamicWindLabel();

        return;
    }

    switch(weatherIcon){

        case 0:
            outlineClouds(f);
            break;

        case 1:
            movingRain(f,true);
            break;

        case 2:
            outlineSun(8,4,f);
            break;

        case 3:{

            outlineSun(10,3,f);

            int x=travelX(f,11);

            // La nuvola oscura il sole
            // anche nella sua parte interna.

            uint8_t* pixels=Screen.getRenderBuffer();

            for(int r=0;r<7;r++){

                uint16_t bits=pgm_read_word(
                    cloudLarge+r
                );

                int left=-1,right=-1;

                for(int c=0;c<11;c++){

                    if(bits&(1<<(10-c))){

                        if(left<0) left=c;
                        right=c;
                    }
                }

                for(int c=left;c<=right;c++){

                    int px=x+c;
                    int py=r+3;

                    if(c>=0 && px>=2 &&
                       px<16 && py<10)
                        pixels[py*16+px]=0;
                }
            }

            weatherSprite(
                cloudLarge,11,7,x,3
            );

            break;
        }

        case 4:
            movingRain(f,false);
            break;

        case 5:
            movingSnow(f);
            break;

        case 6:
            movingFog(f);
            break;
    }

    // Temperatura separata dalla scena.

    char a[16];

    snprintf(
        a,sizeof(a),"%doC",temperature
    );

    line(a,11);
}


void decorativeView(int mode){
    if(mode==11) dynamicEffect=6;

    unsigned long f=millis()/125UL;

    for(int y=0;y<16;y++){
        for(int x=0;x<16;x++){
            bool on=false;

            if(mode==9){
                int dx=2*x-15;
                int dy=2*y-15;
                int r=5+(f/2)%10;
                on=abs(dx*dx+dy*dy-r*r)<18;
            }

            if(mode==10){
                int wave=8+(int)round(
                    4*sin(x*0.55-f*0.35));
                on=y==wave;
            }

            if(mode==11){
                unsigned int v=
                    (x*37+y*71+x*y*13)%31;
                on=(v+f/3)%31<2;
            }

            if(on) Screen.setPixel(x,y,1);
        }
    }
}

bool printing() {
    return fresh() &&
        (state=="RUNNING" || state=="PAUSE" ||
         state=="PREPARE" ||
         (state.length()==0 && remaining>0 &&
          percent>=0 && percent<100));
}



void printView(){
    dynamicEffect=2;

    char a[16];

    if(fresh() && percent>=0)
        snprintf(a,sizeof(a),"%d%%",percent);
    else
        snprintf(a,sizeof(a),"--%%");

    // 100% occupa troppo spazio nella zona superiore.
    // A stampa completa mostriamo una spunta.
    if(fresh() && percent==100){
        symmetricPixel(4,3);
        symmetricPixel(5,4);
        symmetricPixel(6,5);
        symmetricPixel(7,4);
        symmetricPixel(8,3);
        symmetricPixel(9,2);
        symmetricPixel(10,1);
    }else{
        line(a,1);
    }

    if(fresh() && remaining>=0){
        if(remaining<600)
            snprintf(a,sizeof(a),
                "%dH%02d",remaining/60,remaining%60);
        else if(remaining<6000)
            snprintf(a,sizeof(a),
                "%02d:%02d",remaining/60,remaining%60);
        else
            snprintf(a,sizeof(a),"99H+");
    }else{
        snprintf(a,sizeof(a),"--:--");
    }

    line(a,8);

    int filled=fresh() && percent>=0
        ? constrain(percent,0,100)*12/100 : 0;

    for(int x=0;x<12;x++)
        symmetricPixel(x+2,15);

    for(int x=0;x<filled;x++)
        symmetricPixel(x+2,14);

    if(printing() && filled<12 &&
       (millis()/375UL)%2==0)
        symmetricPixel(filled+2,14);
}

}

void wallBambuLoop() {
    if (currentStatus != NONE) return;
    if (!initialized) {
        gregFingerprintValid =
            tls.setFingerprint(WALL_BAMBU_FINGERPRINT);

        tls.setBufferSizes(4096, 512);
        tls.setTimeout(8000);
        mqtt.setServer(WALL_BAMBU_HOST, 8883);
        mqtt.setCallback(receive);
        mqtt.setSocketTimeout(3);
        mqtt.setKeepAlive(30);
        gregBufferValid = mqtt.setBufferSize(4096);
        initialized = true;
    }

    updateClimate();
    if (WiFi.status() == WL_CONNECTED) {
        if (!mqtt.connected()) {
            if (!attempted || millis()-lastAttempt >= 60000UL) {
                attempted = true;
                lastAttempt = millis();

                gregAttempts++;
                gregHeapBefore=ESP.getFreeHeap();

                Serial.printf("[GREG] Heap prima TLS: %u\n",
                              ESP.getFreeHeap());

                String id = "greg-wall-" + String(ESP.getChipId(), HEX);

                if (gregFingerprintValid &&
                    gregBufferValid &&
                    mqtt.connect(id.c_str(), "bblp", WALL_BAMBU_CODE)) {
                    percent = -1;
                    remaining = -1;
                    state = "";
                    lastReport = 0;
                    mqtt.subscribe("device/" WALL_BAMBU_SERIAL "/report");
                    gregMqttError=0;
                    gregTlsError=0;
                    gregTlsMessage[0]=0;
                    Serial.println("[GREG] Bambu collegata");
                } else {
                    gregMqttError=mqtt.state();

                    gregTlsError=tls.getLastSSLError(
                        gregTlsMessage,
                        sizeof(gregTlsMessage)
                    );

                    Serial.printf("[GREG] MQTT errore: %d\n", mqtt.state());
                    tls.stop();
                }

                gregHeapAfter=ESP.getFreeHeap();

                Serial.printf("[GREG] Heap dopo TLS: %u\n",
                              ESP.getFreeHeap());
            }
        } else {
            mqtt.loop();
        }
    }


}

void BambuPlugin::setup() {
    Screen.clear();
}

void BambuPlugin::loop() {


    static unsigned long lastDraw=0;

    if(millis()-lastDraw<125UL) return;
    lastDraw=millis();

    struct SymmetricFrameGuard {
        ~SymmetricFrameGuard(){
            if(!fullWeatherWidth)
                symmetricMask();
            lateralEffects();
        }
    } symmetricFrameGuard;


    dynamicEffect=0;
    fullWeatherWidth=false;
    Screen.clear();

    unsigned long slot=millis()/
        (1000UL*gregConfig.seconds);

    switch(gregConfig.mode){
        case 9:
        case 10:
        case 11:
            decorativeView(gregConfig.mode);
            return;
        case 1: clockView(); return;
        case 2: climateView(); return;
        case 3: if(climateFresh()) weatherView(); else clockView(); return;
        case 4: printView(); return;
        case 5:
        case 6:
        case 7:
        case 8:
            for(int y=0;y<16;y++){
                for(int x=0;x<16;x++){
                    bool on =
                        gregConfig.mode==5 ||
                        (gregConfig.mode==6 && y%2==0) ||
                        (gregConfig.mode==7 && x%2==0) ||
                        (gregConfig.mode==8 && (x+y)%2==0);
                    if(on) Screen.setPixel(x,y,1);
                }
            }
            return;
    }


    
    if(climateFresh()){

        if(printing()){

            switch(slot%6){

                case 0:
                    printView();
                    break;

                case 1:
                    clockView();
                    break;

                case 2:
                    weatherView(false);
                    break;

                case 3:
                    weatherView(true);
                    break;

                case 4:
                    climateView();
                    break;

                case 5:
                    solarView();
                    break;
            }

        }else{

            switch(slot%5){

                case 0:
                    clockView();
                    break;

                case 1:
                    weatherView(false);
                    break;

                case 2:
                    weatherView(true);
                    break;

                case 3:
                    climateView();
                    break;

                case 4:
                    solarView();
                    break;
            }
        }

    }else if(printing()){

        switch(slot%3){

            case 0:
                printView();
                break;

            case 1:
                clockView();
                break;

            case 2:
                solarView();
                break;
        }

    }else{

        if(slot%2==0)
            clockView();
        else
            solarView();
    }
}

String gregStatusJson() {
    JsonDocument doc;

    doc["printer_connected"] = mqtt.connected();
    doc["printer_fresh"] = fresh();
    doc["printing"] = printing();
    doc["state"] = state;
    doc["percent"] = percent;
    doc["remaining"] = remaining;

    doc["climate_valid"] = climateFresh();
    doc["temperature"] = temperature;
    doc["humidity"] = humidity;
    doc["weather_icon"] = weatherIcon;
    doc["weather_code"]=gregWmoCode;
    doc["wind_speed"]=windSpeed;
    doc["wind_direction"]=windDirection;


    doc["heap"] = ESP.getFreeHeap();
    doc["flash"] = ESP.getFlashChipRealSize();
    doc["ota_space"] = ESP.getFreeSketchSpace();
    doc["ip"] = WiFi.localIP().toString();
    doc["uptime"] = millis()/1000;

    doc["reset_reason"] = ESP.getResetReason();
    doc["heap_fragmentation"] =
        ESP.getHeapFragmentation();

    doc["max_free_block"] =
        ESP.getMaxFreeBlockSize();

    doc["mqtt_error"] = gregMqttError;
    doc["tls_error"] = gregTlsError;
    doc["tls_message"] = gregTlsMessage;

    doc["weather_http"] = gregWeatherHttp;
    doc["weather_tls"] = gregWeatherTls;
    doc["weather_message"] = gregWeatherMessage;

    doc["fingerprint_valid"] = gregFingerprintValid;
    doc["mqtt_buffer_valid"] = gregBufferValid;

    doc["heap_before_tls"] = gregHeapBefore;
    doc["heap_after_tls"] = gregHeapAfter;

    doc["bambu_attempts"] = gregAttempts;
    doc["bambu_reports"] = gregReports;
    doc["bambu_parse_errors"] = gregParseErrors;
    doc["bambu_largest_report"] = gregLargestReport;
    doc["weather_attempts"] = gregWeatherAttempts;

    struct tm t;
    char clockText[16] = "--:--";
    char dateText[16] = "--/--";
    bool synced = getSyncedLocalTime(t);

    if (synced) {
        snprintf(clockText,sizeof(clockText),
                 "%02d:%02d",t.tm_hour,t.tm_min);
        snprintf(dateText,sizeof(dateText),
                 "%02d/%02d",t.tm_mday,t.tm_mon+1);
    }

    
    if(synced){
        struct tm next=t;
        if(t.tm_hour>=18) next.tm_mday++;
        int a=solarMinutes(next,true);
        int b=solarMinutes(t,false);
        char sunrise[16]="--:--";
        char sunset[16]="--:--";
        if(a>=0) snprintf(sunrise,sizeof(sunrise),
                          "%02d:%02d",a/60,a%60);
        if(b>=0) snprintf(sunset,sizeof(sunset),
                          "%02d:%02d",b/60,b%60);
        doc["sunrise"]=sunrise;
        doc["sunset"]=sunset;
    }
    doc["clock"] = clockText;

    doc["date"] = dateText;
    doc["brightness"] = gregBrightness();
    doc["rotation"] = gregConfig.rotation;
    doc["day"] = gregConfig.day;
    doc["night"] = gregConfig.night;
    doc["start"] = gregConfig.start;
    doc["end"] = gregConfig.end;
    doc["seconds"] = gregConfig.seconds;
    doc["mode"] = gregConfig.mode;

    String result;
    serializeJson(doc,result);
    return result;
}
#endif
