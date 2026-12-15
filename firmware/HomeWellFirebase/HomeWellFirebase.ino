#define ENABLE_USER_AUTH
#define ENABLE_ID_TOKEN
#define ENABLE_FIRESTORE
#include <FirebaseClient.h>
#include "ExampleFunctions.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include <Preferences.h>
#include <math.h>
#include <time.h>

// Enter your 2.4 GHz Wi-Fi name and password here. Do not share this file publicly.
#define WIFI_SSID "RealmeP4"
#define WIFI_PASSWORD "12345678"
#define API_KEY "AIzaSyCHjJRp5vnDLe3hUFbSd-k3vh-F7V0r_qI"
#define FIREBASE_PROJECT_ID "homewell-c878b"

#define DHT_PIN 4
#define DHT_TYPE DHT22
#define MQ2_AO_PIN 34
#define FLAME_DO_PIN 27
const float AO_DIVIDER_FACTOR = 2.0f; // Use 2.0 only with a verified 10k/10k divider.
const unsigned long SENSOR_INTERVAL_MS = 2500;
const unsigned long FIRESTORE_INTERVAL_MS = 6000;
const unsigned long HISTORY_INTERVAL_MS = 60000;
const time_t MIN_VALID_EPOCH = 1700000000;

DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);
Preferences firebasePrefs;
FirebaseApp app;
SSL_CLIENT ssl_client;
using AsyncClient = AsyncClientClass;
AsyncClient aClient(ssl_client);
Firestore::Documents Docs;
AsyncResult firestoreResult;

const char FIREBASE_ROOT_CA[] PROGMEM = R"ROOT(
-----BEGIN CERTIFICATE-----
MIIFVzCCAz+gAwIBAgINAgPlk28xsBNJiGuiFzANBgkqhkiG9w0BAQwFADBHMQsw
CQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEU
MBIGA1UEAxMLR1RTIFJvb3QgUjEwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAw
MDAwWjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZp
Y2VzIExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjEwggIiMA0GCSqGSIb3DQEBAQUA
A4ICDwAwggIKAoICAQC2EQKLHuOhd5s73L+UPreVp0A8of2C+X0yBoJx9vaMf/vo
27xqLpeXo4xL+Sv2sfnOhB2x+cWX3u+58qPpvBKJXqeqUqv4IyfLpLGcY9vXmX7w
Cl7raKb0xlpHDU0QM+NOsROjyBhsS+z8CZDfnWQpJSMHobTSPS5g4M/SCYe7zUjw
TcLCeoiKu7rPWRnWr4+wB7CeMfGCwcDfLqZtbBkOtdh+JhpFAz2weaSUKK0Pfybl
qAj+lug8aJRT7oM6iCsVlgmy4HqMLnXWnOunVmSPlk9orj2XwoSPwLxAwAtcvfaH
szVsrBhQf4TgTM2S0yDpM7xSma8ytSmzJSq0SPly4cpk9+aCEI3oncKKiPo4Zor8
Y/kB+Xj9e1x3+naH+uzfsQ55lVe0vSbv1gHR6xYKu44LtcXFilWr06zqkUspzBmk
MiVOKvFlRNACzqrOSbTqn3yDsEB750Orp2yjj32JgfpMpf/VjsPOS+C12LOORc92
wO1AK/1TD7Cn1TsNsYqiA94xrcx36m97PtbfkSIS5r762DL8EGMUUXLeXdYWk70p
aDPvOmbsB4om3xPXV2V4J95eSRQAogB/mqghtqmxlbCluQ0WEdrHbEg8QOB+DVrN
VjzRlwW5y0vtOUucxD/SVRNuJLDWcfr0wbrM7Rv1/oFB2ACYPTrIrnqYNxgFlQID
AQABo0IwQDAOBgNVHQ8BAf8EBAMCAYYwDwYDVR0TAQH/BAUwAwEB/zAdBgNVHQ4E
FgQU5K8rJnEaK0gnhS9SZizv8IkTcT4wDQYJKoZIhvcNAQEMBQADggIBAJ+qQibb
C5u+/x6Wki4+omVKapi6Ist9wTrYggoGxval3sBOh2Z5ofmmWJyq+bXmYOfg6LEe
QkEzCzc9zolwFcq1JKjPa7XSQCGYzyI0zzvFIoTgxQ6KfF2I5DUkzps+GlQebtuy
h6f88/qBVRRiClmpIgUxPoLW7ttXNLwzldMXG+gnoot7TiYaelpkttGsN/H9oPM4
7HLwEXWdyzRSjeZ2axfG34arJ45JK3VmgRAhpuo+9K4l/3wV3s6MJT/KYnAK9y8J
ZgfIPxz88NtFMN9iiMG1D53Dn0reWVlHxYciNuaCp+0KueIHoI17eko8cdLiA6Ef
MgfdG+RCzgwARWGAtQsgWSl4vflVy2PFPEz0tv/bal8xa5meLMFrUKTX5hgUvYU/
Z6tGn6D/Qqc6f1zLXbBwHSs09dR2CQzreExZBfMzQsNhFRAbd03OIozUhfJFfbdT
6u9AWpQKXCBfTkBdYiJ23//OYb2MI3jSNwLgjt7RETeJ9r/tSQdirpLsQBqvFAnZ
0E6yove+7u7Y/9waLd64NnHi/Hm3lCXRSHNboTXns5lndcEZOitHTtNCjv0xyBZm
2tIMPNuzjsmhDYAPexZ3FL//2wmUspO8IFgV6dtxQ/PeEMMA3KgqlbbC1j+Qa3bb
bP6MvPJwNQzcmRk13NfIRmPVNnGuV/u3gm3c
-----END CERTIFICATE-----
)ROOT";
bool authStarted = false;
bool uidPrinted = false;
float temperatureC = NAN, humidity = NAN, mq2Voltage = 0;
int mq2Raw = 0, flameRaw = HIGH;
bool flameDetected = false;
unsigned long lastReadMs = 0, lastWifiAttemptMs = 0, lastCloudWriteMs = 0, lastHistoryWriteMs = 0;
unsigned long lastClockStatusMs = 0;
unsigned long lastTransportTestMs = 0;
const char PAGE[] PROGMEM = R"HW(
<!doctype html><html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#0f0f1a"><title>HomeWell — Home Safety</title>
<style>
:root{color-scheme:dark;--bg:#0f0f1a;--s:#171824;--s2:#1d1f2d;--s3:#242637;--t:#f2f3f7;--m:#9da3b5;--line:rgba(220,225,245,.09);--a:#46f0d2;--ink:#09221e;--good:#61d9ad;--warn:#f1c879;--bad:#ff777f;--shadow:0 16px 44px #0002;--r:20px}
[data-theme=light]{color-scheme:light;--bg:#f4f3ef;--s:#fffefa;--s2:#f8f7f3;--s3:#eeede7;--t:#202927;--m:#747d79;--line:#1d2b261c;--a:#177d70;--ink:#fff;--good:#177d70;--warn:#956519;--bad:#c43e49;--shadow:0 12px 34px #2127230f}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--t);font:14px/1.5 Inter,system-ui,-apple-system,"Segoe UI",sans-serif}
button,input,select{font:inherit}button{cursor:pointer}.app{max-width:1440px;margin:auto;padding:24px clamp(14px,3vw,38px) 36px}
.top{display:flex;justify-content:space-between;align-items:center;gap:15px;margin-bottom:28px}.brand{display:flex;align-items:center;gap:12px}.mark{width:42px;height:42px;border-radius:14px;background:var(--a);color:var(--ink);display:grid;place-items:center;font-weight:850;font-size:20px}.brandname{font-size:19px;font-weight:750;letter-spacing:-.04em}.tag{font-size:10px;color:var(--m);letter-spacing:.12em;text-transform:uppercase}
.actions,.tools{display:flex;gap:8px;align-items:center;flex-wrap:wrap}.btn{border:1px solid var(--line);background:var(--s);color:var(--t);border-radius:12px;padding:10px 13px;transition:.18s}.btn:hover{border-color:var(--a);transform:translateY(-1px)}.primary{background:var(--a);color:var(--ink);font-weight:700}
.hero{display:flex;justify-content:space-between;align-items:end;gap:18px;margin-bottom:22px}.eyebrow{font-size:11px;color:var(--a);font-weight:750;text-transform:uppercase;letter-spacing:.14em}h1{font-size:clamp(27px,3.3vw,39px);line-height:1.1;letter-spacing:-.055em;margin:7px 0 9px;font-weight:720}.sub{color:var(--m);max-width:620px}
.live{display:inline-flex;align-items:center;gap:8px;border:1px solid var(--line);background:var(--s);border-radius:999px;padding:9px 12px;color:var(--m);font-size:12px;white-space:nowrap}.dot{width:7px;height:7px;border-radius:50%;background:var(--good);box-shadow:0 0 0 4px #61d9ad22}.dot.off{background:var(--bad);box-shadow:0 0 0 4px #ff777f22}
.grid{display:grid;grid-template-columns:repeat(12,minmax(0,1fr));gap:14px}.card{background:var(--s);border:1px solid var(--line);border-radius:var(--r);padding:19px;min-width:0;box-shadow:var(--shadow);animation:rise .4s both}@keyframes rise{from{opacity:0;transform:translateY(6px)}to{opacity:1;transform:translateY(0)}}
.metric{grid-column:span 3;min-height:150px}.mh{display:flex;justify-content:space-between;align-items:center}.ml{color:var(--m);font-size:12px;font-weight:600}.mi{width:34px;height:34px;border-radius:11px;background:var(--s3);display:grid;place-items:center;color:var(--a)}.mv{font-size:clamp(26px,2.6vw,35px);letter-spacing:-.055em;font-weight:680;margin:17px 0 3px;font-variant-numeric:tabular-nums}.unit{font-size:12px;color:var(--m)}.mf{margin-top:12px;color:var(--m);font-size:11px}.bar{height:3px;background:var(--s3);border-radius:8px;margin-top:13px;overflow:hidden}.bar span{display:block;height:100%;width:10%;background:var(--a);transition:width .3s}
.pill{display:inline-flex;align-items:center;border-radius:999px;padding:5px 8px;font-size:10px;font-weight:700;background:#61d9ad1f;color:var(--good);white-space:nowrap}.warn{background:#f1c87920;color:var(--warn)}.bad{background:#ff777f20;color:var(--bad)}
.chartcard{grid-column:span 8}.side{grid-column:span 4}.left{grid-column:span 7}.right{grid-column:span 5}.sh{display:flex;justify-content:space-between;align-items:flex-start;gap:12px;margin-bottom:14px}.st{font-size:15px;font-weight:700;letter-spacing:-.02em}.sd{color:var(--m);font-size:12px;margin-top:4px}.range{border:1px solid transparent;background:transparent;color:var(--m);border-radius:9px;padding:7px 9px;font-size:11px}.range.active{background:var(--s3);color:var(--t);border-color:var(--line)}.field{background:var(--s2);color:var(--t);border:1px solid var(--line);border-radius:10px;padding:9px 10px;max-width:100%}
.chartwrap{position:relative;height:260px;width:100%}canvas{display:block;width:100%;height:100%}.tip{position:absolute;display:none;pointer-events:none;z-index:2;background:var(--s3);border:1px solid var(--line);border-radius:10px;padding:8px 10px;font-size:11px;box-shadow:var(--shadow);white-space:nowrap}.legend{display:flex;gap:14px;flex-wrap:wrap;margin-top:12px;color:var(--m);font-size:11px}.legend i{display:inline-block;width:8px;height:8px;border-radius:50%;background:var(--a);margin-right:6px}
.sensor{display:flex;align-items:center;gap:12px;padding:13px 0;border-bottom:1px solid var(--line)}.sensor:last-child{border-bottom:0}.ico{width:37px;height:37px;border-radius:12px;background:var(--s3);display:grid;place-items:center;color:var(--a);flex:none}.info{flex:1;min-width:0}.sn{font-weight:650;font-size:12px}.desc{color:var(--m);font-size:11px;margin-top:3px}.notice{border:1px solid #f1c87940;background:#f1c8790b;border-radius:14px;padding:12px 14px;color:var(--m);font-size:11px;line-height:1.6;margin-top:14px}
.alerts{display:flex;flex-direction:column;gap:9px;max-height:245px;overflow:auto}.alert{display:flex;gap:10px;padding:11px;border-radius:13px;background:var(--s2);border:1px solid var(--line)}.alertmark{width:28px;height:28px;border-radius:9px;background:#f1c87920;color:var(--warn);display:grid;place-items:center;flex:none}.at{font-size:12px;font-weight:700}.am{font-size:10px;color:var(--m);margin-top:3px}.empty{text-align:center;color:var(--m);padding:22px 10px;font-size:12px}.tablewrap{overflow:auto;max-height:280px}table{width:100%;border-collapse:collapse;font-size:11px;white-space:nowrap}th,td{text-align:left;padding:10px 9px;border-bottom:1px solid var(--line)}th{position:sticky;top:0;background:var(--s);color:var(--m);font-weight:600}td{font-variant-numeric:tabular-nums}.footer{display:flex;justify-content:space-between;gap:12px;flex-wrap:wrap;margin-top:20px;color:var(--m);font-size:10px}.toast{position:fixed;bottom:20px;left:50%;transform:translate(-50%,20px);opacity:0;pointer-events:none;background:var(--t);color:var(--bg);padding:11px 16px;border-radius:12px;font-size:12px;z-index:9;transition:.25s}.toast.show{opacity:1;transform:translate(-50%,0)}
@media(max-width:950px){.metric{grid-column:span 6}.chartcard,.side,.left,.right{grid-column:span 12}}@media(max-width:520px){.app{padding:16px 12px 26px}.top{margin-bottom:23px}.tag{display:none}.hero{align-items:flex-start;flex-direction:column}.metric{padding:15px;min-height:140px}.mv{font-size:28px}.card{padding:15px;border-radius:17px}.chartwrap{height:225px}.btn{padding:9px 10px}}@media(prefers-reduced-motion:reduce){*,*::before,*::after{animation:none!important;transition:none!important}}
</style></head><body><div class="app">
<header class="top"><div class="brand"><div class="mark">H</div><div><div class="brandname">HomeWell</div><div class="tag">Your Home. Your Safety. Always.</div></div></div><div class="actions"><button class="btn" id="theme">☼ <span id="themeText">Light mode</span></button><button class="btn primary" id="export">↓ Export CSV</button></div></header>
<section class="hero"><div><div class="eyebrow">Environment overview</div><h1>Your home, at a glance.</h1><div class="sub">A considered view of your indoor environment and sensor activity.</div></div><div class="live"><span class="dot off" id="dot"></span><span id="liveText">Connecting to device…</span></div></section>
<main class="grid">
<section class="card metric"><div class="mh"><div class="ml">Temperature</div><div class="mi">↗</div></div><div class="mv" id="temp">-- <span class="unit">°C</span></div><div class="mf"><span class="pill" id="tempP">Waiting for sensor</span></div><div class="bar"><span id="tempB"></span></div></section>
<section class="card metric"><div class="mh"><div class="ml">Relative humidity</div><div class="mi">◌</div></div><div class="mv" id="hum">-- <span class="unit">%</span></div><div class="mf"><span class="pill" id="humP">Waiting for sensor</span></div><div class="bar"><span id="humB"></span></div></section>
<section class="card metric"><div class="mh"><div class="ml">MQ-2 gas response</div><div class="mi">⌁</div></div><div class="mv" id="mq">--</div><div class="mf"><span class="pill" id="mqP">Raw ADC · not PPM</span></div><div class="bar"><span id="mqB"></span></div></section>
<section class="card metric"><div class="mh"><div class="ml">Flame sensor</div><div class="mi">◇</div></div><div class="mv" id="flame" style="font-size:23px">Checking…</div><div class="mf"><span class="pill" id="flameP">Digital input</span></div><div class="bar"><span id="flameB"></span></div></section>
<section class="card chartcard"><div class="sh"><div><div class="st">Sensor analytics</div><div class="sd">Readings collected by this browser while the page is open</div></div><div class="tools"><button class="range active" data-range="60">1H</button><button class="range" data-range="360">6H</button><button class="range" data-range="1440">24H</button><button class="range" data-range="0">All</button></div></div><div class="tools" style="margin-bottom:10px"><select class="field" id="metric"><option value="temperature">Temperature · °C</option><option value="humidity">Humidity · %RH</option><option value="mq2Raw">MQ-2 raw ADC</option><option value="mq2Voltage">MQ-2 module voltage · estimated</option></select></div><div class="chartwrap"><canvas id="chart"></canvas><div class="tip" id="tip"></div></div><div class="legend"><span><i></i><b id="legendName" style="font-weight:600">Temperature</b></span><span id="samples">0 samples</span><span>Hover or tap chart for details</span></div></section>
<section class="card side"><div class="sh"><div><div class="st">Sensor nodes</div><div class="sd">Current device status</div></div><span class="pill" id="nodes">0/3 responding</span></div>
<div class="sensor"><div class="ico">°</div><div class="info"><div class="sn">DHT22 climate sensor</div><div class="desc">Temperature and humidity · GPIO4</div></div><span class="pill" id="dhtP">Waiting</span></div>
<div class="sensor"><div class="ico">⌁</div><div class="info"><div class="sn">MQ-2 gas/smoke sensor</div><div class="desc" id="mqDesc">Analog response · GPIO34</div></div><span class="pill" id="mqNodeP">Waiting</span></div>
<div class="sensor"><div class="ico">◇</div><div class="info"><div class="sn">Flame sensor</div><div class="desc">Active-LOW digital · GPIO27</div></div><span class="pill" id="flameNodeP">Waiting</span></div>
<div class="notice">MQ-2 values are raw signal readings, not gas concentration. This prototype is not a certified gas-leak or fire alarm.</div></section>
<section class="card left"><div class="sh"><div><div class="st">Alert activity</div><div class="sd">Alerts generated locally in this browser</div></div><button class="btn" id="clearAlerts">Clear list</button></div><div class="alerts" id="alerts"><div class="empty">No alerts recorded yet.</div></div><div class="notice">The MQ-2 alert is a configurable raw ADC threshold indicator only; it does not confirm an LPG leak. Alerts cannot run while this page is closed.</div></section>
<section class="card right"><div class="sh"><div><div class="st">Reading history</div><div class="sd" id="histDesc">Local browser storage</div></div><button class="btn" id="clearHistory">Clear history</button></div><div class="tools" style="margin-bottom:12px"><input class="field" id="threshold" type="number" min="1" max="4095" value="700" aria-label="MQ-2 raw ADC alert threshold" style="width:145px"><button class="btn" id="saveThreshold">Set ADC alert</button></div><div class="tablewrap"><table><thead><tr><th>Time</th><th>Temp</th><th>Humidity</th><th>MQ-2 ADC</th><th>Flame</th></tr></thead><tbody id="historyBody"><tr><td colspan="5" class="empty">Waiting for readings…</td></tr></tbody></table></div><div class="tools" style="margin-top:12px"><button class="btn" id="download">Download history CSV</button><span class="sd">Saved on this browser only</span></div></section>
</main><div class="footer"><span>HomeWell · Local device dashboard</span><span id="updated">Waiting for first reading</span></div><div class="toast" id="toast" role="status"></div></div>
<script>
(()=>{'use strict';
const $=id=>document.getElementById(id),HK='hw_history_v2',TK='hw_theme_v2',SK='hw_settings_v2',MAX=5000;
let history=[],alerts=[],range=60,lastFlame=null,lastMq=null,lastMqAlert=0,latest=null,toastTimer;
const meta={temperature:['Temperature','°C'],humidity:['Humidity','% RH'],mq2Raw:['MQ-2 raw ADC','ADC'],mq2Voltage:['MQ-2 module voltage (estimated)','V']};
try{const v=JSON.parse(localStorage.getItem(HK)||'[]');history=Array.isArray(v)?v.filter(x=>x&&typeof x.ts==='number').slice(-MAX):[]}catch(e){}
let settings={mqThreshold:700};try{settings=Object.assign(settings,JSON.parse(localStorage.getItem(SK)||'{}'))}catch(e){}
$('threshold').value=settings.mqThreshold;
const fmt=(v,d=1)=>Number.isFinite(Number(v))?Number(v).toFixed(d):'--';
const time=ts=>new Date(ts).toLocaleTimeString([],{hour:'2-digit',minute:'2-digit',second:'2-digit'});
const date=ts=>new Date(ts).toLocaleString();
function pill(id,text,k='good'){$(id).textContent=text;$(id).className='pill'+(k==='warn'?' warn':k==='bad'?' bad':'')}
function toast(t){$('toast').textContent=t;$('toast').classList.add('show');clearTimeout(toastTimer);toastTimer=setTimeout(()=>$('toast').classList.remove('show'),2500)}
function save(){try{localStorage.setItem(HK,JSON.stringify(history))}catch(e){toast('Browser storage full. Export CSV and clear older history.')}}
function alertAdd(title,detail,kind='warn'){alerts.unshift({ts:Date.now(),title,detail,kind});alerts=alerts.slice(0,100);renderAlerts()}
function renderAlerts(){const box=$('alerts');box.replaceChildren();if(!alerts.length){box.innerHTML='<div class="empty">No alerts recorded yet.</div>';return}alerts.forEach(a=>{const row=document.createElement('div');row.className='alert';const mark=document.createElement('div');mark.className='alertmark';mark.textContent=a.kind==='bad'?'!':'•';const body=document.createElement('div');body.style.minWidth='0';const t=document.createElement('div');t.className='at';t.textContent=a.title;const m=document.createElement('div');m.className='am';m.textContent=date(a.ts)+' · '+a.detail;body.append(t,m);row.append(mark,body);box.append(row)})}
function renderHistory(){ $('histDesc').textContent=history.length+' samples · local browser storage';const body=$('historyBody');body.replaceChildren();if(!history.length){body.innerHTML='<tr><td colspan="5" class="empty">No saved readings yet.</td></tr>';return}history.slice(-12).reverse().forEach(p=>{const tr=document.createElement('tr');[time(p.ts),fmt(p.temperature),fmt(p.humidity),p.mq2Raw??'--',p.flameDetected?'Detected':'Clear'].forEach(v=>{const td=document.createElement('td');td.textContent=v;tr.append(td)});body.append(tr)})}
function exportCSV(){if(!history.length){toast('No readings to export yet.');return}const heads=['timestamp_iso','temperature_c','humidity_percent','mq2_raw_adc','mq2_module_voltage_estimated_v','flame_do_raw','flame_detected'];const rows=history.map(p=>[new Date(p.ts).toISOString(),p.temperature??'',p.humidity??'',p.mq2Raw??'',p.mq2Voltage??'',p.flameRaw??'',p.flameDetected?'true':'false']);const csv=[heads,...rows].map(r=>r.map(v=>'"'+String(v).replace(/"/g,'""')+'"').join(',')).join('\r\n');const url=URL.createObjectURL(new Blob([csv],{type:'text/csv;charset=utf-8;'}));const a=document.createElement('a');a.href=url;a.download='homewell-readings-'+new Date().toISOString().slice(0,10)+'.csv';document.body.append(a);a.click();a.remove();URL.revokeObjectURL(url);toast('CSV download started.')}
function metric(id,v,unit,pid,status,kind,bid,pct){$(id).textContent=v; if(unit){const s=document.createElement('span');s.className='unit';s.textContent=' '+unit;$(id).append(s)}pill(pid,status,kind);$(bid).style.width=Math.max(2,Math.min(100,pct))+'%'}
function process(d){const p={ts:Date.now(),temperature:Number.isFinite(d.temperature)?d.temperature:null,humidity:Number.isFinite(d.humidity)?d.humidity:null,mq2Raw:Number.isFinite(Number(d.mq2Raw))?Number(d.mq2Raw):null,mq2Voltage:Number.isFinite(Number(d.mq2Voltage))?Number(d.mq2Voltage):null,flameRaw:Number.isFinite(Number(d.flameRaw))?Number(d.flameRaw):null,flameDetected:d.flameDetected===true};latest=p;
metric('temp',p.temperature===null?'--':fmt(p.temperature),'°C','tempP',p.temperature===null?'Read error':'Sensor responding',p.temperature===null?'bad':'good','tempB',p.temperature===null?0:p.temperature/50*100);
metric('hum',p.humidity===null?'--':fmt(p.humidity),'%','humP',p.humidity===null?'Read error':'Sensor responding',p.humidity===null?'bad':'good','humB',p.humidity||0);
metric('mq',p.mq2Raw===null?'--':String(p.mq2Raw),'','mqP','Raw ADC · not PPM',p.mq2Raw>=settings.mqThreshold?'warn':'good','mqB',p.mq2Raw===null?0:p.mq2Raw/4095*100);
$('flame').textContent=p.flameDetected?'Flame detected':'No flame detected';$('flame').style.color=p.flameDetected?'var(--bad)':'var(--t)';pill('flameP',p.flameDetected?'Active-LOW · LOW':'HIGH · clear',p.flameDetected?'bad':'good');$('flameB').style.width=p.flameDetected?'100%':'8%';
pill('dhtP',p.temperature!==null&&p.humidity!==null?'Online':'Read error',p.temperature!==null&&p.humidity!==null?'good':'bad');pill('mqNodeP',p.mq2Raw===null?'Read error':p.mq2Raw>=settings.mqThreshold?'Signal elevated':'Reading active',p.mq2Raw===null?'bad':p.mq2Raw>=settings.mqThreshold?'warn':'good');$('mqDesc').textContent='Raw ADC '+(p.mq2Raw??'--')+' · GPIO34';pill('flameNodeP',p.flameDetected?'Flame detected':'No flame detected',p.flameDetected?'bad':'good');
const n=(p.temperature!==null&&p.humidity!==null?1:0)+(p.mq2Raw!==null?1:0)+(p.flameRaw!==null?1:0);$('nodes').textContent=n+'/3 responding';
if(lastFlame===null)lastFlame=p.flameDetected;else if(p.flameDetected&&!lastFlame)alertAdd('Flame sensor activated','Digital output changed LOW. Verify safely.','bad');else if(!p.flameDetected&&lastFlame)alertAdd('Flame sensor cleared','Digital output returned HIGH.');lastFlame=p.flameDetected;
if(p.mq2Raw!==null){const high=p.mq2Raw>=settings.mqThreshold;if(high&&lastMq!==true&&Date.now()-lastMqAlert>15000){alertAdd('MQ-2 raw signal elevated','ADC '+p.mq2Raw+' reached configured threshold '+settings.mqThreshold+'. This does not confirm an LPG leak.');lastMqAlert=Date.now()}lastMq=high}
history.push(p);if(history.length>MAX)history=history.slice(-MAX);save();renderHistory();draw();$('updated').textContent='Last updated '+new Date(p.ts).toLocaleTimeString();$('dot').classList.remove('off');$('liveText').textContent='Device connected'}
async function poll(){try{const r=await fetch('/data',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);const d=await r.json();if(!('mq2Raw'in d)||!('flameDetected'in d))throw Error('Unexpected data');process(d)}catch(e){$('dot').classList.add('off');$('liveText').textContent='Device unavailable';$('updated').textContent='Cannot fetch /data · check ESP32 and Wi-Fi'}}
function points(){const cutoff=range?Date.now()-range*60000:0,k=$('metric').value;return history.filter(p=>p.ts>=cutoff&&Number.isFinite(p[k]))}
function draw(){const c=$('chart'),ctx=c.getContext('2d'),r=c.getBoundingClientRect(),dpr=window.devicePixelRatio||1;c.width=Math.max(1,Math.round(r.width*dpr));c.height=Math.max(1,Math.round(r.height*dpr));ctx.setTransform(dpr,0,0,dpr,0,0);const w=r.width,h=r.height,css=getComputedStyle(document.documentElement),muted=css.getPropertyValue('--m').trim(),line=css.getPropertyValue('--line').trim(),accent=css.getPropertyValue('--a').trim(),pts=points(),key=$('metric').value; $('legendName').textContent=meta[key][0];$('samples').textContent=pts.length+' samples';ctx.clearRect(0,0,w,h);ctx.font='10px system-ui';const pad={l:40,r:10,t:14,b:26},cw=Math.max(1,w-pad.l-pad.r),ch=Math.max(1,h-pad.t-pad.b);let vals=pts.map(p=>p[key]),mn=vals.length?Math.min(...vals):0,mx=vals.length?Math.max(...vals):1;if(mn===mx){mn-=1;mx+=1}const spread=mx-mn;mn-=spread*.12;mx+=spread*.12;ctx.strokeStyle=line;ctx.fillStyle=muted;for(let i=0;i<=4;i++){const y=pad.t+ch*i/4;ctx.beginPath();ctx.moveTo(pad.l,y);ctx.lineTo(w-pad.r,y);ctx.stroke();ctx.textAlign='right';ctx.textBaseline='middle';const v=mx-(mx-mn)*i/4;ctx.fillText(v>=100?Math.round(v):v.toFixed(1),pad.l-8,y)}
if(!pts.length){ctx.textAlign='center';ctx.fillText('Waiting for readings…',w/2,h/2);$('tip').style.display='none';c._plot=null;return}const t0=pts[0].ts,t1=pts[pts.length-1].ts,xAt=i=>pad.l+(pts.length===1?cw/2:(pts[i].ts-t0)/Math.max(1,t1-t0))*cw,yAt=v=>pad.t+(mx-v)/(mx-mn)*ch;
const fill=ctx.createLinearGradient(0,pad.t,0,pad.t+ch);fill.addColorStop(0,accent==='rgb(70, 240, 210)'?'rgba(70,240,210,.18)':'rgba(23,125,112,.16)');fill.addColorStop(1,'rgba(70,240,210,0)');ctx.beginPath();pts.forEach((p,i)=>i?ctx.lineTo(xAt(i),yAt(p[key])):ctx.moveTo(xAt(i),yAt(p[key])));ctx.lineTo(xAt(pts.length-1),pad.t+ch);ctx.lineTo(xAt(0),pad.t+ch);ctx.closePath();ctx.fillStyle=fill;ctx.fill();ctx.beginPath();pts.forEach((p,i)=>i?ctx.lineTo(xAt(i),yAt(p[key])):ctx.moveTo(xAt(i),yAt(p[key])));ctx.strokeStyle=accent;ctx.lineWidth=2;ctx.lineJoin='round';ctx.lineCap='round';ctx.stroke();[0,Math.floor((pts.length-1)/2),pts.length-1].forEach(i=>{ctx.fillStyle=muted;ctx.textAlign=i===0?'left':i===pts.length-1?'right':'center';ctx.textBaseline='top';ctx.fillText(time(pts[i].ts),xAt(i),h-18)});c._plot={pts,key,xAt,yAt}}
function showTip(ev){const c=$('chart'),p=c._plot;if(!p)return;const r=c.getBoundingClientRect(),x=ev.clientX-r.left;let best=0,dist=Infinity;p.pts.forEach((v,i)=>{const dd=Math.abs(p.xAt(i)-x);if(dd<dist){dist=dd;best=i}});const v=p.pts[best],tip=$('tip');tip.textContent=date(v.ts)+' · '+meta[p.key][0]+': '+fmt(v[p.key],p.key==='mq2Raw'?0:2)+' '+meta[p.key][1];tip.style.display='block';tip.style.left=Math.max(4,Math.min(r.width-tip.offsetWidth-4,p.xAt(best)+8))+'px';tip.style.top=Math.max(2,Math.min(r.height-tip.offsetHeight-2,p.yAt(v[p.key])-tip.offsetHeight-8))+'px'}
$('chart').addEventListener('mousemove',showTip);$('chart').addEventListener('touchstart',e=>{if(e.touches[0])showTip(e.touches[0])},{passive:true});$('chart').addEventListener('mouseleave',()=>$('tip').style.display='none');$('metric').addEventListener('change',draw);
document.querySelectorAll('[data-range]').forEach(b=>b.addEventListener('click',()=>{document.querySelectorAll('[data-range]').forEach(x=>x.classList.remove('active'));b.classList.add('active');range=Number(b.dataset.range);draw()}));
$('export').onclick=$('download').onclick=exportCSV;
$('clearHistory').onclick=()=>{if(confirm('Delete saved history from this browser? Export a CSV first if needed.')){history=[];save();renderHistory();draw();toast('Local history cleared.')}};
$('clearAlerts').onclick=()=>{alerts=[];renderAlerts();toast('Alert list cleared.')};
$('saveThreshold').onclick=()=>{const n=Number($('threshold').value);if(!Number.isFinite(n)||n<1||n>4095){toast('Enter a threshold from 1 to 4095.');return}settings.mqThreshold=Math.round(n);try{localStorage.setItem(SK,JSON.stringify(settings))}catch(e){}toast('Raw ADC alert threshold saved.')};
$('theme').onclick=()=>{const t=document.documentElement.dataset.theme==='light'?'dark':'light';document.documentElement.dataset.theme=t;$('themeText').textContent=t==='dark'?'Light mode':'Dark mode';try{localStorage.setItem(TK,t)}catch(e){}draw()};
try{const t=localStorage.getItem(TK)||'dark';document.documentElement.dataset.theme=t;$('themeText').textContent=t==='dark'?'Light mode':'Dark mode'}catch(e){}
window.addEventListener('resize',draw);renderAlerts();renderHistory();draw();poll();setInterval(poll,2500);
})();
</script></body></html>
)HW";
void readSensors() {
  temperatureC = dht.readTemperature();
  humidity = dht.readHumidity();
  mq2Raw = analogRead(MQ2_AO_PIN);
  uint32_t pinMilliVolts = analogReadMilliVolts(MQ2_AO_PIN);
  mq2Voltage = (pinMilliVolts / 1000.0f) * AO_DIVIDER_FACTOR;
  flameRaw = digitalRead(FLAME_DO_PIN);
  flameDetected = (flameRaw == LOW);

  Serial.println("----- HomeWell -----");
  if (isnan(temperatureC)) Serial.println("Temperature: DHT read error");
  else Serial.printf("Temperature: %.1f C\n", temperatureC);
  if (isnan(humidity)) Serial.println("Humidity: DHT read error");
  else Serial.printf("Humidity: %.1f %%\n", humidity);
  Serial.printf("MQ-2 raw ADC: %d\n", mq2Raw);
  Serial.printf("MQ-2 module AO voltage (estimated): %.3f V\n", mq2Voltage);
  Serial.printf("Flame DO: %d | Flame detected: %s\n", flameRaw, flameDetected ? "YES" : "NO");
}

void handleData() {
  String json = "{";
  json += "\"temperature\":"; json += isnan(temperatureC) ? "null" : String(temperatureC, 1);
  json += ",\"humidity\":"; json += isnan(humidity) ? "null" : String(humidity, 1);
  json += ",\"mq2Raw\":" + String(mq2Raw);
  json += ",\"mq2Voltage\":" + String(mq2Voltage, 3);
  json += ",\"flameRaw\":" + String(flameRaw);
  json += ",\"flameDetected\":"; json += flameDetected ? "true" : "false";
  json += "}";
  server.sendHeader("Cache-Control", "no-store, max-age=0");
  server.send(200, "application/json", json);
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) { delay(400); Serial.print("."); }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi connected. HomeWell dashboard: http://" + WiFi.localIP().toString());
  } else Serial.println("\nWi-Fi connection failed; will retry.");
}

bool testFirebaseTLS() {
  const char *host = "identitytoolkit.googleapis.com";
  IPAddress address;
  Serial.print("Firebase Auth DNS test: ");
  if (WiFi.hostByName(host, address) != 1) {
    Serial.println("FAILED (hostname did not resolve).");
    return false;
  }
  Serial.println(address);

  ssl_client.useBuiltinCACertBundle();
  ssl_client.setTimeout(15000);
  Serial.println("Firebase Auth TLS test on port 443...");
  if (ssl_client.connect(host, 443, 15000)) {
    Serial.println("Firebase Auth TLS test: PASSED.");
    ssl_client.stop();
    return true;
  }

  char error[160] = {0};
  ssl_client.lastError(error, sizeof(error));
  Serial.printf("Firebase Auth TLS test: FAILED (%s)\n", error[0] ? error : "no TLS error detail");
  ssl_client.stop();
  return false;
}

void beginFirebase() {
  if (WiFi.status() != WL_CONNECTED || authStarted) return;
// Validate Google API TLS certificates using the bundled Google Trust Services root.
  ssl_client.useBuiltinCACertBundle();
  firebasePrefs.begin("homewell", false);
  String refresh = firebasePrefs.getString("refresh", "");
  Serial.println("Starting Firebase authentication...");
  if (refresh.length() > 0) {
    IDToken idToken(API_KEY, "", 3000, refresh);
    initializeApp(aClient, app, getAuth(idToken), auth_debug_print, "homewellAuth");
  } else {
    UserAccount newDevice(API_KEY);
    signup(aClient, app, getAuth(newDevice), auth_debug_print, "homewellAnonymousSignup");
  }
  app.getApp<Firestore::Documents>(Docs);
  authStarted = true;
}

void writeReadingToFirestore(bool addHistory) {
  if (!app.ready()) return;
  const uint64_t nowMs = (uint64_t)time(nullptr) * 1000ULL;
  if (nowMs < 1700000000000ULL) { Serial.println("Waiting for valid NTP time before Firestore write."); return; }

  if (!uidPrinted) {
    uidPrinted = true;
    Serial.print("DEVICE_AUTH_UID="); Serial.println(app.getUid());
    String refresh = app.getRefreshToken();
    if (refresh.length()) firebasePrefs.putString("refresh", refresh);
  }

  Values::IntegerValue gasValue(mq2Raw);
  Values::IntegerValue flameValue(flameDetected ? 1 : 0);
  Values::IntegerValue timeValue((int64_t)nowMs);
  Document<Values::Value> doc("gas", Values::Value(gasValue));
  doc.add("flame", Values::Value(flameValue));
  doc.add("updatedAt", Values::Value(timeValue));
  String updateMask = "gas,flame,updatedAt";
  if (!isnan(temperatureC)) {
    Values::DoubleValue tempValue(temperatureC);
    doc.add("temperature", Values::Value(tempValue));
    updateMask += ",temperature";
  }
  if (!isnan(humidity)) {
    Values::DoubleValue humidityValue(humidity);
    doc.add("humidity", Values::Value(humidityValue));
    updateMask += ",humidity";
  }
  PatchDocumentOptions options{DocumentMask(updateMask), DocumentMask(), Precondition()};
  Docs.patch(aClient, Firestore::Parent(FIREBASE_PROJECT_ID), "homes/primary", options, doc, firestoreResult);
  Serial.println("Sent current readings to Firestore homes/primary.");

  // Write one history point per minute (document IDs are epoch seconds).
  if (addHistory && !isnan(temperatureC) && !isnan(humidity)) {
    Values::DoubleValue tempValue(temperatureC);
    Values::DoubleValue humidityValue(humidity);
    Document<Values::Value> history("temperature", Values::Value(tempValue));
    history.add("humidity", Values::Value(humidityValue));
    history.add("gas", Values::Value(gasValue));
    history.add("flame", Values::Value(flameValue));
    history.add("observedAt", Values::Value(timeValue));
    String historyPath = "sensorHistory/" + String((uint32_t)(nowMs / 1000ULL));
    Docs.createDocument(aClient, Firestore::Parent(FIREBASE_PROJECT_ID), historyPath, DocumentMask(), history);
    if (aClient.lastError().code() != 0) {
      Serial.printf("History write failed: %s (code %d)\n", aClient.lastError().message().c_str(), aClient.lastError().code());
    } else {
      Serial.println("Added one Firestore history sample.");
    }
  }
}

void processData(AsyncResult &result) {
  if (!result.isResult()) return;
  if (result.isError()) {
    Serial.printf("Firestore error: %s (code %d)\n", result.error().message().c_str(), result.error().code());
  }
  if (result.available()) Serial.printf("Firebase response: %s\n", result.c_str());
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(FLAME_DO_PIN, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(MQ2_AO_PIN, ADC_11db);
  dht.begin();
  connectWiFi();
  configTime(19800, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Syncing clock");
    unsigned long start = millis();
    while (time(nullptr) < MIN_VALID_EPOCH && millis() - start < 20000) { delay(300); Serial.print("."); }
    Serial.println();
    if (time(nullptr) >= MIN_VALID_EPOCH) {
      Serial.println("Clock synchronized.");
      lastTransportTestMs = millis();
      if (testFirebaseTLS()) beginFirebase();
      else Serial.println("Firebase auth paused until the DNS/TLS test passes.");
    } else {
      Serial.println("NTP clock sync failed; Firebase auth will wait for a valid clock.");
    }
  }
  server.on("/", HTTP_GET, []() { server.sendHeader("Cache-Control", "no-store"); server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/data", HTTP_GET, handleData);
  server.onNotFound([]() { server.send(404, "text/plain", "HomeWell: route not found"); });
  server.begin();
  readSensors();
  lastReadMs = millis();
}

void loop() {
  server.handleClient();
  app.loop();
  if (WiFi.status() == WL_CONNECTED && !authStarted) {
    if (time(nullptr) >= MIN_VALID_EPOCH && millis() - lastTransportTestMs >= 30000) {
      lastTransportTestMs = millis();
      if (testFirebaseTLS()) beginFirebase();
      else Serial.println("Firebase auth paused until the DNS/TLS test passes.");
    }
    else if (millis() - lastClockStatusMs >= 10000) {
      lastClockStatusMs = millis();
      Serial.println("Waiting for NTP time before Firebase authentication...");
    }
  }
  if (millis() - lastReadMs >= SENSOR_INTERVAL_MS) { lastReadMs = millis(); readSensors(); }
  if (app.ready() && !uidPrinted) writeReadingToFirestore(false);
  if (app.ready() && millis() - lastCloudWriteMs >= FIRESTORE_INTERVAL_MS) {
    lastCloudWriteMs = millis();
    bool historyDue = millis() - lastHistoryWriteMs >= HISTORY_INTERVAL_MS;
    writeReadingToFirestore(historyDue);
    if (historyDue) lastHistoryWriteMs = millis();
  }
  if (WiFi.status() != WL_CONNECTED && millis() - lastWifiAttemptMs >= 10000) {
    lastWifiAttemptMs = millis(); WiFi.disconnect(); WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
  processData(firestoreResult);
}
