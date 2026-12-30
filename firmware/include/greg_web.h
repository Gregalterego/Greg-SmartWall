
#pragma once
const char GREG_WEB[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="it">
<head>
<meta charset="UTF-8">
<meta name="viewport"
 content="width=device-width,initial-scale=1">
<title>Greg SmartWall</title>
<style>
*{box-sizing:border-box}
body{background:#101113;color:#eee;
font:16px system-ui;margin:0;padding:24px}
main{max-width:760px;margin:auto}
h1{font-size:30px;margin-bottom:4px}
small{color:#999}
.grid{display:grid;
grid-template-columns:repeat(2,1fr);gap:12px}
.card{background:#1d1f23;border:1px solid #333;
border-radius:16px;padding:20px;margin-top:12px}
.value{font-size:34px;font-weight:650;
margin:8px 0}
.track{height:10px;background:#333;
border-radius:10px;overflow:hidden}
#bar{height:100%;background:#61d6a2;width:0}
a{color:#8bc5ff}
.line{display:flex;justify-content:space-between;
padding:8px 0;border-bottom:1px solid #333}

canvas{
 width:100%;max-width:320px;
 aspect-ratio:1;background:#080808;
 border-radius:12px;
}
.controls{
 display:grid;
 grid-template-columns:1fr 1fr;
 gap:12px;
}
label{display:block;color:#bbb;font-size:13px}
input,select,button{
 width:100%;padding:12px;margin:6px 0;
 background:#292b30;color:white;
 border:1px solid #444;border-radius:8px;
 font-size:16px;
}
button{background:#eee;color:#111;cursor:pointer}
</style>
</head>
<body><main>
<h1>Greg SmartWall</h1>
<small>v3.6 | SmartWall Control</small>
<div class="card">
<div class="value" id="clock">--:--</div>
<span id="date">--/--</span><p id="solar">--</p>
</div>

<div class="card" style="text-align:center">
<small>ANTEPRIMA SMARTWALL 16 x 16</small>
<p><canvas id="matrix" width="320" height="320"></canvas></p>
<small>Anteprima grafica del firmware</small>
</div>

<div class="card">
<h2>Configurazione</h2>
<form action="/api/config" method="POST" id="settings">
<div class="controls">
<label>Orientamento
<select name="rotation">
<option value="0">0 gradi</option>
<option value="1">90 gradi</option>
<option value="2">180 gradi</option>
<option value="3">270 gradi</option>
</select></label>

<label>Modalita
<select name="mode">
<option value="0">Automatica</option>
<option value="1">Orologio</option>
<option value="2">Temperatura e umidità</option>
<option value="3">Meteo</option>
<option value="4">Bambu</option>
<option value="5">Test tutti i LED</option>
<option value="6">Test righe</option>
<option value="7">Test colonne</option>
<option value="8">Test scacchiera</option>
<option value="9">Cerchi animati</option>
<option value="10">Onde animate</option>
<option value="11">Stelle animate</option>
</select></label>

<label>Luminosita giorno %
<input name="day" type="number" min="0" max="100" value="100" required>
</label>

<label>Luminosita notte %
<input name="night" type="number" min="0" max="100" value="15" required>
</label>

<label>Inizio giorno
<input name="start" type="number" min="0" max="23" value="8" required>
</label>

<label>Inizio notte
<input name="end" type="number" min="0" max="23" value="18" required>
</label>

<label>Durata schermate (s)
<input name="seconds" type="number" min="3" max="60" value="10" required>
</label>
</div>
<button type="submit">Salva configurazione</button>
</form>
</div>

<div class="grid">
<div class="card">
<small>Temperatura Locale</small>
<div class="value" id="temp">--</div>
</div>
<div class="card">
<small>Umidita esterna</small>
<div class="value" id="hum">--</div>
</div>
</div>
<div class="card">
<small>Bambu A2L</small>
<div class="value" id="percent">--%</div>
<div class="track"><div id="bar"></div></div>
<p id="remaining">Tempo residuo: --</p>
<p id="printer">In attesa di dati</p>
</div>
<div class="card">
<div class="line">Luminosita
<span id="brightness">--</span></div>
<div class="line">RAM libera
<span id="heap">--</span></div>
<div class="line">Flash reale
<span id="flash">--</span></div>
<div class="line">Spazio OTA
<span id="ota">--</span></div>
<div class="line">IP
<span id="ip">--</span></div>
<div class="line">Matrice
<span id="matrixState">--</span></div>
<p id="connection">Connessione in corso...</p>
<details>
<summary>Diagnostica avanzata</summary>
<pre id="diagnostic"
style="white-space:pre-wrap;overflow-wrap:anywhere">
In attesa...
</pre>
</details>
<p><a href="/api/status">Dati JSON</a></p>
<p><a href="/matrix">Controllo matrice</a></p><a href="/update">Aggiornamento firmware</a>
</div>
</main>
<script>
const put=(id,v)=>document.getElementById(id)
.textContent=v;

let loaded=false;
let previewRotation=1;
const canvas=document.getElementById('matrix');
const ctx=canvas.getContext('2d');

async function frame(){
 if(document.hidden){setTimeout(frame,2000);return;}

 try{
  const r=await fetch('/api/frame',{cache:'no-store'});
  const data=await r.text();
  if(data.length!==512)return;
  ctx.fillStyle='#080808';
  ctx.fillRect(0,0,320,320);
  for(let i=0;i<256;i++){
   const v=parseInt(data.slice(i*2,i*2+2),16);
   ctx.fillStyle='rgb('+v+','+v+','+v+')';
   ctx.beginPath();
   let x=i%16,y=Math.floor(i/16);
    for(let k=0;k<previewRotation;k++){
        const oldX=x;
        x=y;
        y=15-oldX;
    }
    ctx.arc(x*20+10,y*20+10,6.5,0,Math.PI*2);
   ctx.fill();
  }
 }catch(e){}finally{setTimeout(frame,750);}
}

frame();

async function refresh(){
try{
const r=await fetch('/api/status',{cache:'no-store'});
if(!r.ok)throw Error();

const d=await r.json();
previewRotation=Number(d.rotation)||0;
if(!loaded){
 const f=document.getElementById('settings');
 for(const k of ['rotation','day','night','start','end','seconds','mode']){
  if(d[k]!==undefined)f.elements[k].value=d[k];
 }
 loaded=true;
}

put('clock',d.clock);
put('matrixState',d.matrix_enabled?'Accesa':'Spenta');
put('solar', 'Alba: '+(d.sunrise||'--')+
    ' | Tramonto: '+(d.sunset||'--'));
put('date',d.date);
put('temp',d.climate_valid?d.temperature+' C':'--');
put('hum',d.climate_valid?d.humidity+'%':'--');
put('percent',d.printer_fresh&&d.percent>=0?
d.percent+'%':'--%');
document.getElementById('bar').style.width=
(d.printer_fresh?Math.max(0,d.percent):0)+'%';
put('remaining','Tempo residuo: '+
(d.printer_fresh&&d.remaining>=0?
Math.floor(d.remaining/60)+'h '+
d.remaining%60+'m':'--'));
put('printer',d.printer_connected?
(d.state==='FINISH'?'Stampa completata':d.state==='IDLE'?'Stampante a riposo':d.printer_fresh?d.state:'In attesa di dati aggiornati'):
'Stampante non collegata');
put('brightness',d.brightness+'%');
put('heap',Math.round(d.heap/1024)+' KiB');
put('flash',(d.flash/1048576).toFixed(2)+' MiB');
put('ota',(d.ota_space/1048576).toFixed(2)+' MiB');
put('ip',d.ip);
put('connection','Dispositivo online');
put('diagnostic',JSON.stringify({
  riavvio:d.reset_reason,
  uptime:d.uptime,
  frammentazione:d.heap_fragmentation,
  blocco_libero:d.max_free_block,
  mqtt:d.mqtt_error,
  tls:d.tls_error,
  errore_tls:d.tls_message,
  meteo_http:d.weather_http,
  meteo_tls:d.weather_tls,
  errore_meteo:d.weather_message,
  fingerprint_valido:d.fingerprint_valid,
  buffer_mqtt:d.mqtt_buffer_valid,
  ram_prima_tls:d.heap_before_tls,
  ram_dopo_tls:d.heap_after_tls,
  tentativi_bambu:d.bambu_attempts,
  tentativi_meteo:d.weather_attempts
},null,2));
}catch(e){
put('connection','Connessione temporaneamente assente');
}
setTimeout(refresh,5000);
}
refresh();
</script>
</body></html>
)HTML";
