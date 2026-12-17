#include "UpdatePortal.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "EpaperDisplay.h"
#include "Ota.h"
#include "SettingsMenu.h"
#include "TimeSync.h"
#include "UiText.h"
#include "Version.h"
#include "Weather.h"
#include "WebPortalStyle.h"
#include "WifiSetup.h"

namespace {

WebServer server(80);
DNSServer dnsServer;
bool handlersReady = false;
bool apStarted = false;
bool onLan = false;
String line1;
String line2;
String qrPayload;
int uploadShown = -1;

enum class WifiJob { Idle, Connecting, Ok, Failed };
WifiJob wifiJob = WifiJob::Idle;
String wifiJobSsid;
String wifiJobPass;
unsigned long wifiJobStartMs = 0;
bool timeDirty = false;
bool portalRedraw = false;

const char *kPortalScript = R"js(
function $(id){return document.getElementById(id);}
function applyOta(j){
  var busy=j.phase==='downloading'||j.phase==='done';
  $('prog').className=busy?'on':'';
  if(busy){
    var p=j.progress||0;
    $('bar').style.width=p+'%';
    $('pct').textContent=p+'%';
  }
  var rel;
  if(j.phase==='checking'||j.phase==='idle') rel=T.wait;
  else if(j.error) rel=T.err[j.error]||j.error;
  else if(j.available) rel=(j.latest||'')+'  '+(j.published||'');
  else rel=T.current;
  $('rel').textContent=rel;
  var pill=$('pill-update');
  if(pill) pill.textContent=rel;
  var go=$('install');
  if(go){
    go.classList.toggle('secondary', !j.available);
    go.disabled=busy;
  }
  var again=$('again');
  if(again) again.disabled=busy;
}
function fill(s){
  if(!s||s.front==null) return;
  $('front').value=s.front;
  $('frontOut').textContent=s.front+'%';
  $('mode').value=String(s.frontMode);
  if(s.r!=null && document.activeElement!==$('color')){
    var hex=function(n){var h=(Number(n)&255).toString(16);return h.length<2?'0'+h:h;};
    $('color').value='#'+hex(s.r)+hex(s.g)+hex(s.b);
  }
  $('tz').value=String(s.tz);
  $('dst').value=String(s.dst);
  $('hour').value=String(s.hour12);
  $('weather').value=String(s.weather);
  if(document.activeElement!==$('city')) $('city').value=s.city||'';
  $('lang').value=String(s.language);
  $('units').value=String(s.units);
  $('invert').value=String(s.invert);
  if(document.activeElement!==$('ssid')) $('ssid').value=s.ssid||'';
  $('pill-light').textContent=s.front+'%';
  var tz=s.tz; if(tz==null) tz=0;
  $('pill-time').textContent='UTC'+(tz<0?'':'+')+tz;
  $('pill-weather').textContent=s.city||(s.weather?T.on:T.off);
  $('pill-wifi').textContent=s.ssid||'\u2013';
  var lang=$('lang');
  $('pill-system').textContent=lang.options[lang.selectedIndex]?lang.options[lang.selectedIndex].text:'';
  var msg='';
  if(s.wifi==='connecting') msg=T.connecting;
  else if(s.wifi==='failed') msg=T.failed;
  else if(s.wifi==='ok') msg=T.connected;
  $('wifi-msg').textContent=msg;
}
function save(obj){
  return fetch('/api/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(obj)})
    .then(function(r){return r.json();})
    .then(function(s){ if(obj.language!=null) location.reload(); else fill(s); });
}
function pollOta(){
  fetch('/api/ota/status').then(function(r){return r.json();}).then(applyOta)
    .catch(function(){}).then(function(){setTimeout(pollOta,400);});
}
function pollWifi(){
  fetch('/api/settings').then(function(r){return r.json();}).then(function(s){
    fill(s);
    if(s.wifi==='connecting') setTimeout(pollWifi,500);
  }).catch(function(){setTimeout(pollWifi,800);});
}
$('front').oninput=function(){$('frontOut').textContent=this.value+'%';};
$('front').onchange=function(){save({front:+this.value});};
$('mode').onchange=function(){save({frontMode:+this.value});};
var colorTimer;
$('color').oninput=function(){
  var h=this.value;
  var obj={r:parseInt(h.slice(1,3),16),g:parseInt(h.slice(3,5),16),b:parseInt(h.slice(5,7),16)};
  clearTimeout(colorTimer);
  colorTimer=setTimeout(function(){save(obj);},150);
};
$('tz').onchange=function(){save({tz:+this.value});};
$('dst').onchange=function(){save({dst:+this.value});};
$('hour').onchange=function(){save({hour12:+this.value});};
$('weather').onchange=function(){save({weather:+this.value});};
$('lang').onchange=function(){save({language:+this.value});};
$('units').onchange=function(){save({units:+this.value});};
$('invert').onchange=function(){save({invert:+this.value});};
$('city-go').onclick=function(){save({city:$('city').value});};
var placeTimer;
function askPlaces(){
  var q=$('city').value.trim();
  if(q.length<2){$('places').innerHTML='';return;}
  fetch('/api/places?q='+encodeURIComponent(q)).then(function(r){return r.json();}).then(function(j){
    if($('city').value.trim()!==q) return;
    if(j.pending){setTimeout(askPlaces,400);return;}
    var list=$('places');
    list.innerHTML='';
    (j.results||[]).forEach(function(row){
      var li=document.createElement('li');
      var b=document.createElement('button');
      b.type='button';
      b.textContent=row.label;
      b.onclick=function(){
        fetch('/api/place',{method:'POST',headers:{'Content-Type':'application/json'},
          body:JSON.stringify({label:row.label,lat:row.lat,lon:row.lon})})
          .then(function(res){return res.json();})
          .then(function(s){$('city').value=row.label;$('places').innerHTML='';fill(s);});
      };
      li.appendChild(b);
      list.appendChild(li);
    });
  }).catch(function(){});
}
$('city').oninput=function(){clearTimeout(placeTimer);placeTimer=setTimeout(askPlaces,350);};
$('scan').onclick=function(){
  $('scan').disabled=true;
  fetch('/api/wifi/scan').then(function(r){return r.json();}).then(function(rows){
    var list=$('nets');
    list.innerHTML='';
    if(!rows||!rows.length){
      var li=document.createElement('li');
      var s=document.createElement('span');
      s.textContent=T.none;
      li.appendChild(s);
      list.appendChild(li);
      return;
    }
    rows.forEach(function(row){
      var li=document.createElement('li');
      var b=document.createElement('button');
      b.type='button';
      b.textContent=row.ssid;
      b.onclick=function(){$('ssid').value=row.ssid;};
      var s=document.createElement('span');
      s.className='micro';
      s.textContent=row.rssi+' dBm';
      li.appendChild(b);
      li.appendChild(s);
      list.appendChild(li);
    });
  }).catch(function(){}).then(function(){$('scan').disabled=false;});
};
$('wifi-go').onclick=function(){
  var name=$('ssid').value.trim();
  if(!name) return;
  fetch('/api/wifi',{method:'POST',headers:{'Content-Type':'application/json'},
    body:JSON.stringify({ssid:name,password:$('pass').value})}).then(function(){pollWifi();});
};
$('wifi-reset').onclick=function(){
  if(!confirm(T.reset+'?')) return;
  fetch('/api/wifi/reset',{method:'POST'}).then(function(){pollWifi();}).catch(function(){});
};
function postOta(path){
  fetch(path,{method:'POST'}).then(function(r){return r.json();}).then(applyOta);
}
function rawUrl(u){
  var p='https://github.com/';
  if(u.indexOf(p)!==0) return u;
  var b=u.indexOf('/blob/');
  if(b<0) return u;
  return 'https://raw.githubusercontent.com/'+u.slice(p.length,b)+'/'+u.slice(b+6);
}
$('install').onclick=function(){
  postOta(this.classList.contains('secondary')?'/api/ota/check':'/api/ota/install');
};
$('again').onclick=function(){postOta('/api/ota/install?force=1');};
function arm(btn,on){btn.classList.toggle('secondary',!on);}
$('file').onchange=function(){arm($('upload'),this.files&&this.files.length>0);};
$('url').oninput=function(){arm($('fromurl'),this.value.trim().length>0);};
$('fromurl').onclick=function(){
  if(this.classList.contains('secondary')) return;
  var u=rawUrl($('url').value.trim());
  if(u.indexOf('https://')!==0){$('rel').textContent=T.err.https||'https';return;}
  fetch('/api/ota/url',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({url:u})})
    .then(function(r){return r.json();}).then(applyOta);
};
$('upload').onclick=function(){
  if(this.classList.contains('secondary')) return;
  var f=$('file').files[0];
  if(!f) return;
  var x=new XMLHttpRequest();
  x.open('POST','/update');
  x.upload.onprogress=function(e){
    if(!e.lengthComputable) return;
    var p=Math.round(e.loaded*100/e.total);
    $('prog').className='on';
    $('bar').style.width=p+'%';
    $('pct').textContent=p+'%';
  };
  var fd=new FormData();
  fd.append('firmware',f);
  x.send(fd);
};
fill(boot);
postOta('/api/ota/check');
pollOta();
)js";

const char *phaseName(OtaPhase phase) {
  switch (phase) {
    case OtaPhase::Checking: return "checking";
    case OtaPhase::Ready: return "ready";
    case OtaPhase::Downloading: return "downloading";
    case OtaPhase::Failed: return "failed";
    case OtaPhase::Done: return "done";
    default: return "idle";
  }
}

const char *wifiJobName() {
  switch (wifiJob) {
    case WifiJob::Connecting: return "connecting";
    case WifiJob::Ok: return "ok";
    case WifiJob::Failed: return "failed";
    default: return "idle";
  }
}

String jsonEscape(const String &value) {
  String out;
  for (unsigned i = 0; i < value.length(); i++) {
    char c = value[i];
    if (c == '"' || c == '\\') out += '\\';
    if (c == '\n' || c == '\r') continue;
    if (c == '<') {
      out += "\\u003c";
      continue;
    }
    out += c;
  }
  return out;
}

String htmlEscape(const String &value) {
  String out = value;
  out.replace("&", "&amp;");
  out.replace("<", "&lt;");
  out.replace(">", "&gt;");
  out.replace("\"", "&quot;");
  out.replace("'", "&#39;");
  return out;
}

String jsQuote(const char *utf8) {
  String out = "'";
  for (const char *p = utf8 ? utf8 : ""; *p; p++) {
    if (*p == '\\' || *p == '\'') out += '\\';
    if (*p == '\n' || *p == '\r') continue;
    if (*p == '<') {
      out += "\\x3c";
      continue;
    }
    out += *p;
  }
  out += "'";
  return out;
}

String labelText(TextId id) { return htmlEscape(textUtf8(id)); }

// Reads one JSON value, string or bare token, after "key".
bool jsonRaw(const String &body, const char *key, String *out) {
  String token = String("\"") + key + "\"";
  int at = body.indexOf(token);
  if (at < 0) return false;
  int colon = body.indexOf(':', at + token.length());
  if (colon < 0) return false;
  int i = colon + 1;
  while (i < (int)body.length() && (body[i] == ' ' || body[i] == '\n')) i++;
  if (i >= (int)body.length()) return false;
  if (body[i] == '"') {
    String value;
    for (int j = i + 1; j < (int)body.length(); j++) {
      if (body[j] == '\\' && j + 1 < (int)body.length()) {
        value += body[j + 1];
        j++;
        continue;
      }
      if (body[j] == '"') break;
      value += body[j];
    }
    *out = value;
    return true;
  }
  int end = i;
  while (end < (int)body.length() && body[end] != ',' && body[end] != '}' && body[end] != ' ') end++;
  *out = body.substring(i, end);
  return out->length() > 0;
}

bool jsonNumber(const String &body, const char *key, int *out) {
  String raw;
  if (!jsonRaw(body, key, &raw)) return false;
  *out = raw.toInt();
  return true;
}

bool jsonFloat(const String &body, const char *key, float *out) {
  String raw;
  if (!jsonRaw(body, key, &raw)) return false;
  *out = raw.toFloat();
  return true;
}

String currentSsid() {
  if (WiFi.status() == WL_CONNECTED) return WiFi.SSID();
  if (wifiJob == WifiJob::Connecting) return wifiJobSsid;
  return savedWifiSsid();
}

String settingsJson() {
  ClockPrefs prefs;
  readClockPrefs(prefs);
  String json = "{\"front\":";
  json += String(prefs.frontlight);
  json += ",\"frontMode\":";
  json += String(prefs.frontMode);
  json += ",\"r\":";
  json += String(prefs.frontR);
  json += ",\"g\":";
  json += String(prefs.frontG);
  json += ",\"b\":";
  json += String(prefs.frontB);
  json += ",\"tz\":";
  json += String(prefs.timezone);
  json += ",\"dst\":";
  json += String(prefs.dst);
  json += ",\"hour12\":";
  json += String(prefs.hour12);
  json += ",\"weather\":";
  json += String(prefs.weather);
  json += ",\"language\":";
  json += String(prefs.language);
  json += ",\"units\":";
  json += String(prefs.fahrenheit);
  json += ",\"invert\":";
  json += String(prefs.invert);
  json += ",\"city\":\"";
  json += jsonEscape(weatherCityUtf8());
  json += "\",\"ssid\":\"";
  json += jsonEscape(currentSsid());
  json += "\",\"wifi\":\"";
  json += wifiJobName();
  json += "\"}";
  return json;
}

String statusJson() {
  OtaSnapshot shot;
  otaCopy(&shot);
  String json = "{\"phase\":\"";
  json += phaseName(shot.phase);
  json += "\",\"progress\":";
  json += String(shot.progress);
  json += ",\"available\":";
  json += shot.available ? "true" : "false";
  json += ",\"hasAsset\":";
  json += shot.hasAsset ? "true" : "false";
  json += ",\"current\":\"" + String(shot.current) + "\"";
  json += ",\"built\":\"" + String(shot.built) + "\"";
  json += ",\"latest\":\"" + String(shot.latest) + "\"";
  json += ",\"published\":\"" + String(shot.published) + "\"";
  json += ",\"error\":\"" + String(shot.error) + "\"";
  json += ",\"url\":\"" + String(shot.url) + "\"}";
  return json;
}

void sendStatus() { server.send(200, "application/json", statusJson()); }
void sendSettings() { server.send(200, "application/json", settingsJson()); }

String githubToRaw(String url) {
  url.trim();
  const char *prefix = "https://github.com/";
  if (!url.startsWith(prefix)) return url;
  int blob = url.indexOf("/blob/");
  if (blob < 0) return url;
  String repo = url.substring((int)strlen(prefix), blob);
  String tail = url.substring(blob + 6);
  return String("https://raw.githubusercontent.com/") + repo + "/" + tail;
}

String urlFromBody() {
  String url;
  if (!jsonRaw(server.arg("plain"), "url", &url)) {
    return server.hasArg("url") ? server.arg("url") : String();
  }
  return url;
}

String onOffOptions() {
  return String("<option value='0'>") + labelText(TextId::Off) + "</option><option value='1'>" +
         labelText(TextId::On) + "</option>";
}

String sectionOpen(TextId title, TextId hint, const char *pillId, bool open) {
  String html = "<details class='section'";
  if (open) html += " open";
  html += "><summary class='section-summary'><h2>";
  html += labelText(title);
  html += "</h2><p>";
  html += labelText(hint);
  html += "</p><span class='section-summary-side'><span class='summary-pill' id='";
  html += pillId;
  html += "'></span><span class='section-toggle-icon'></span></span></summary><div class='section-body'>";
  return html;
}

String translationObject() {
  String js = "{wait:" + jsQuote(textUtf8(TextId::Waiting));
  js += ",current:" + jsQuote(textUtf8(TextId::UpToDate));
  js += ",on:" + jsQuote(textUtf8(TextId::On));
  js += ",off:" + jsQuote(textUtf8(TextId::Off));
  js += ",connecting:" + jsQuote(textUtf8(TextId::Connecting));
  js += ",failed:" + jsQuote(textUtf8(TextId::Failed));
  js += ",connected:" + jsQuote(textUtf8(TextId::Connected));
  js += ",none:" + jsQuote(textUtf8(TextId::NoNetworks));
  js += ",reset:" + jsQuote(textUtf8(TextId::Reset));
  js += ",err:{'no release':" + jsQuote(textUtf8(TextId::NoRelease));
  js += ",'no asset':" + jsQuote(textUtf8(TextId::NoAsset));
  js += ",'http':" + jsQuote(textUtf8(TextId::NetError));
  js += ",'https':" + jsQuote(textUtf8(TextId::HttpsOnly));
  js += ",'busy':" + jsQuote(textUtf8(TextId::Busy));
  js += ",'size':" + jsQuote(textUtf8(TextId::TooBig));
  js += ",'write':" + jsQuote(textUtf8(TextId::WriteFail));
  js += ",'mismatch':" + jsQuote(textUtf8(TextId::WrongFile));
  js += "}}";
  return js;
}

void sendPage() {
  String tzOptions;
  for (int hour = -12; hour <= 14; hour++) {
    tzOptions += "<option value='" + String(hour) + "'>UTC";
    if (hour >= 0) tzOptions += '+';
    tzOptions += String(hour) + "</option>";
  }
  const char *dstNames[] = {"Europe", "USA", "Australia", "New Zealand", "Chile"};
  String dstOptions = String("<option value='0'>") + labelText(TextId::Off) + "</option>";
  for (int i = 0; i < 5; i++) {
    dstOptions += "<option value='" + String(i + 1) + "'>" + dstNames[i] + "</option>";
  }
  String languageOptions;
  for (int i = 0; i < kLanguageCount; i++) {
    languageOptions += "<option value='" + String(i) + "'>" + htmlEscape(languageNameUtf8(i)) + "</option>";
  }

  String html;
  html.reserve(16384);
  html += String("<html><head><title>PaperClock</title>") + kWebPortalHead + "</head><body><main>";
  html += "<section class='hero'><div class='hero-top'><h1 class='title'>PaperClock</h1>";
  html += "<span class='hero-version'>v";
  html += kFirmwareVersion;
  html += "<span>";
  html += __DATE__;
  html += "</span></span></div><p class='subtitle' id='rel'>";
  html += labelText(TextId::Waiting);
  html += "</p><div id='prog'><div class='bar'><div id='bar'></div></div><p class='micro' id='pct'></p></div></section>";

  html += sectionOpen(TextId::Light, TextId::Frontlight, "pill-light", false);
  html += "<div class='field-head'><label for='front'>";
  html += labelText(TextId::Frontlight);
  html += "</label><span id='frontOut'></span></div>";
  html += "<input id='front' type='range' min='10' max='100' step='10'>";
  html += "<label for='color'>";
  html += labelText(TextId::Red);
  html += " / ";
  html += labelText(TextId::Green);
  html += " / ";
  html += labelText(TextId::Blue);
  html += "</label><input id='color' type='color' value='#ffaa3c'>";
  html += "<label for='mode'>";
  html += labelText(TextId::FrontMode);
  html += "</label><select id='mode'><option value='0'>";
  html += labelText(TextId::Auto);
  html += "</option><option value='1'>";
  html += labelText(TextId::Manual);
  html += "</option></select></div></details>";

  html += sectionOpen(TextId::Time, TextId::Timezone, "pill-time", false);
  html += "<label for='tz'>";
  html += labelText(TextId::Timezone);
  html += "</label><select id='tz'>";
  html += tzOptions;
  html += "</select><label for='dst'>";
  html += labelText(TextId::Dst);
  html += "</label><select id='dst'>";
  html += dstOptions;
  html += "</select><label for='hour'>";
  html += labelText(TextId::Clock);
  html += "</label><select id='hour'><option value='0'>24h</option><option value='1'>12h</option></select>";
  html += "</div></details>";

  html += sectionOpen(TextId::Weather, TextId::City, "pill-weather", false);
  html += "<label for='weather'>";
  html += labelText(TextId::Weather);
  html += "</label><select id='weather'>";
  html += onOffOptions();
  html += "</select><label for='city'>";
  html += labelText(TextId::Place);
  html += "</label><input id='city' type='text' autocomplete='off' autocapitalize='off'>";
  html += "<div class='row'><button type='button' id='city-go'>";
  html += labelText(TextId::Done);
  html += "</button></div><ul id='places'></ul></div></details>";

  html += sectionOpen(TextId::WiFi, TextId::Network, "pill-wifi", false);
  html += "<p class='micro' id='wifi-msg'></p><label for='ssid'>";
  html += labelText(TextId::Network);
  html += "</label><input id='ssid' type='text' autocomplete='off'><label for='pass'>";
  html += labelText(TextId::Password);
  html += "</label><input id='pass' type='password' autocomplete='off'>";
  html += "<div class='row'><button type='button' class='secondary' id='scan'>";
  html += labelText(TextId::Network);
  html += "</button><button type='button' id='wifi-go'>";
  html += labelText(TextId::Setup);
  html += "</button><button type='button' class='danger' id='wifi-reset'>";
  html += labelText(TextId::Reset);
  html += "</button></div><ul id='nets'></ul></div></details>";

  html += sectionOpen(TextId::System, TextId::Language, "pill-system", false);
  html += "<label for='lang'>";
  html += labelText(TextId::Language);
  html += "</label><select id='lang'>";
  html += languageOptions;
  html += "</select><label for='units'>";
  html += labelText(TextId::Units);
  html += "</label><select id='units'><option value='0'>°C</option><option value='1'>°F</option></select>";
  html += "<label for='invert'>";
  html += labelText(TextId::Invert);
  html += "</label><select id='invert'>";
  html += onOffOptions();
  html += "</select></div></details>";

  html += sectionOpen(TextId::Update, TextId::UpdateOta, "pill-update", true);
  html += "<div class='row'><button type='button' class='secondary' id='install'>";
  html += labelText(TextId::Update);
  html += "</button><button type='button' class='secondary' id='again'>";
  html += labelText(TextId::Reinstall);
  html += "</button></div><div class='tray'><div class='tray-part'><input id='file' type='file' accept='.bin'>";
  html += "<div class='row'><button type='button' class='secondary' id='upload'>";
  html += labelText(TextId::Update);
  html += "</button></div></div>";
  html += "<div class='tray-part'><label for='url'>Link</label>";
  html += "<input id='url' type='url' placeholder='https://' autocomplete='off'>";
  html += "<div class='row'><button type='button' class='secondary' id='fromurl'>";
  html += labelText(TextId::Update);
  html += "</button></div></div></div></div></details>";

  html += "<script>var T=";
  html += translationObject();
  html += ";var boot=";
  html += settingsJson();
  html += ";";
  html += kPortalScript;
  html += "</script></main></body></html>";
  server.send(200, "text/html", html);
}

void handleSettingsPost() {
  String body = server.arg("plain");
  ClockPrefs prefs;
  readClockPrefs(prefs);
  int number = 0;
  if (jsonNumber(body, "front", &number)) prefs.frontlight = number;
  if (jsonNumber(body, "frontMode", &number)) prefs.frontMode = number;
  if (jsonNumber(body, "r", &number)) prefs.frontR = number;
  if (jsonNumber(body, "g", &number)) prefs.frontG = number;
  if (jsonNumber(body, "b", &number)) prefs.frontB = number;
  if (jsonNumber(body, "tz", &number)) prefs.timezone = number;
  if (jsonNumber(body, "dst", &number)) prefs.dst = number;
  if (jsonNumber(body, "hour12", &number)) prefs.hour12 = number;
  if (jsonNumber(body, "weather", &number)) prefs.weather = number;
  if (jsonNumber(body, "language", &number)) prefs.language = number;
  if (jsonNumber(body, "units", &number)) prefs.fahrenheit = number;
  if (jsonNumber(body, "invert", &number)) prefs.invert = number;
  bool redraw = false;
  if (writeClockPrefs(prefs, &redraw)) timeDirty = true;
  if (redraw) portalRedraw = true;
  String city;
  if (jsonRaw(body, "city", &city)) {
    city.trim();
    if (city != weatherCityUtf8()) weatherSetCity(city);
  }
  sendSettings();
}

void handlePlaces() {
  String query = server.hasArg("q") ? server.arg("q") : String();
  query.trim();
  if (query.length() < 2 || WiFi.status() != WL_CONNECTED) {
    server.send(200, "application/json", "{\"pending\":false,\"results\":[]}");
    return;
  }
  placeSearchRequest(query);
  if (!placeSearchReady(query)) {
    server.send(200, "application/json", "{\"pending\":true}");
    return;
  }
  PlaceHit hits[4];
  int found = placeSearchCopy(hits, 4);
  String json = "{\"pending\":false,\"results\":[";
  for (int i = 0; i < found; i++) {
    if (i) json += ',';
    json += "{\"label\":\"" + jsonEscape(hits[i].label) + "\",\"lat\":" + String(hits[i].lat, 5) +
            ",\"lon\":" + String(hits[i].lon, 5) + "}";
  }
  json += "]}";
  server.send(200, "application/json", json);
}

void handlePlacePick() {
  String body = server.arg("plain");
  String label;
  float lat = 0;
  float lon = 0;
  if (!jsonRaw(body, "label", &label) || !jsonFloat(body, "lat", &lat) || !jsonFloat(body, "lon", &lon)) {
    server.send(200, "application/json", "{\"ok\":false}");
    return;
  }
  weatherSetPlace(label, lat, lon);
  sendSettings();
}

void handleWifiScan() {
  if (otaBusy()) {
    server.send(200, "application/json", "[]");
    return;
  }
  int count = WiFi.scanNetworks();
  String seen[20];
  int seenCount = 0;
  String json = "[";
  if (count > 0) {
    for (int i = 0; i < count && seenCount < 20; i++) {
      String ssid = WiFi.SSID(i);
      if (!ssid.length()) continue;
      bool duplicate = false;
      for (int j = 0; j < seenCount; j++) {
        if (seen[j] == ssid) duplicate = true;
      }
      if (duplicate) continue;
      if (seenCount) json += ',';
      seen[seenCount++] = ssid;
      json += "{\"ssid\":\"" + jsonEscape(ssid) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
    }
  }
  json += "]";
  WiFi.scanDelete();
  server.send(200, "application/json", json);
}

void handleWifiConnect() {
  if (otaBusy()) {
    server.send(200, "application/json", "{\"ok\":false,\"error\":\"busy\"}");
    return;
  }
  String body = server.arg("plain");
  String ssid;
  String password;
  jsonRaw(body, "ssid", &ssid);
  jsonRaw(body, "password", &password);
  ssid.trim();
  if (!ssid.length()) {
    server.send(200, "application/json", "{\"ok\":false}");
    return;
  }
  wifiJobSsid = ssid;
  wifiJobPass = password;
  wifiJob = WifiJob::Connecting;
  wifiJobStartMs = millis();
  WiFi.begin(ssid.c_str(), password.c_str());
  server.send(200, "application/json", "{\"wifi\":\"connecting\"}");
}

void handleWifiReset() {
  server.send(200, "application/json", "{\"ok\":true}");
  clearWifiCredentials();
  wifiJob = WifiJob::Idle;
  if (apStarted) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(kWifiSetupApSsid, kWifiSetupApPassword);
    dnsServer.start(53, "*", WiFi.softAPIP());
  }
}

void handleInstall() {
  bool force = server.hasArg("force") && server.arg("force") == "1";
  bool ok = force ? otaStartReinstall() : otaStartInstall();
  if (!ok) {
    server.send(200, "application/json", "{\"ok\":false,\"error\":\"no asset\"}");
    return;
  }
  sendStatus();
}

void handleUrl() {
  String url = githubToRaw(urlFromBody());
  if (!url.startsWith("https://")) {
    server.send(200, "application/json", "{\"ok\":false,\"error\":\"https\"}");
    return;
  }
  if (!otaStartUrl(url.c_str())) {
    server.send(200, "application/json", "{\"ok\":false,\"error\":\"busy\"}");
    return;
  }
  sendStatus();
}

void handleUploadDone() {
  bool ok = otaUploadEnd();
  server.send(ok ? 200 : 400, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"write\"}");
}

void handleUploadBody() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    uploadShown = 0;
    drawUpdateProgress(0, true);
    if (!otaUploadBegin((int)up.totalSize)) uploadShown = -2;
  } else if (up.status == UPLOAD_FILE_WRITE && uploadShown != -2) {
    int percent = 0;
    if (!otaUploadWrite(up.buf, up.currentSize, &percent)) {
      uploadShown = -2;
      return;
    }
    int bucket = percent / 5 * 5;
    if (bucket != uploadShown) {
      drawUpdateProgress(bucket, false);
      uploadShown = bucket;
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    otaUploadAbort();
  }
}

void serviceWifiJob() {
  if (wifiJob != WifiJob::Connecting) return;
  if (WiFi.status() == WL_CONNECTED && WiFi.SSID() == wifiJobSsid) {
    saveWifiCredentials(wifiJobSsid, wifiJobPass);
    wifiJob = WifiJob::Ok;
    timeDirty = true;
    return;
  }
  if (millis() - wifiJobStartMs >= 15000) {
    wifiJob = WifiJob::Failed;
    WiFi.disconnect();
  }
}

void registerHandlers() {
  server.on("/", HTTP_GET, sendPage);
  server.on("/api/ota/status", HTTP_GET, sendStatus);
  server.on("/api/ota/check", HTTP_POST, []() {
    otaRequestCheck();
    sendStatus();
  });
  server.on("/api/ota/install", HTTP_POST, handleInstall);
  server.on("/api/ota/url", HTTP_POST, handleUrl);
  server.on("/update", HTTP_POST, handleUploadDone, handleUploadBody);
  server.on("/api/settings", HTTP_GET, sendSettings);
  server.on("/api/settings", HTTP_POST, handleSettingsPost);
  server.on("/api/places", HTTP_GET, handlePlaces);
  server.on("/api/place", HTTP_POST, handlePlacePick);
  server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
  server.on("/api/wifi", HTTP_POST, handleWifiConnect);
  server.on("/api/wifi/reset", HTTP_POST, handleWifiReset);
  server.onNotFound(sendPage);
  handlersReady = true;
}

}  // namespace

bool beginUpdatePortal() {
  onLan = WiFi.status() == WL_CONNECTED && (uint32_t)WiFi.localIP() != 0;
  apStarted = false;
  wifiJob = WifiJob::Idle;
  timeDirty = false;
  portalRedraw = false;
  if (onLan) {
    line1 = String("http://") + WiFi.localIP().toString();
    line2 = "";
    qrPayload = line1;
  } else {
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect();
    WiFi.softAP(kWifiSetupApSsid, kWifiSetupApPassword);
    dnsServer.start(53, "*", WiFi.softAPIP());
    apStarted = true;
    line1 = String("SSID: ") + kWifiSetupApSsid;
    line2 = String("Password: ") + kWifiSetupApPassword;
    qrPayload = String("WIFI:T:WPA;S:") + kWifiSetupApSsid + ";P:" + kWifiSetupApPassword + ";;";
  }
  if (!handlersReady) registerHandlers();
  server.begin();
  return onLan;
}

void handleUpdatePortal() {
  serviceWifiJob();
  if (timeDirty) {
    timeDirty = false;
    if (WiFi.status() == WL_CONNECTED) syncTime();
  }
  if (apStarted) dnsServer.processNextRequest();
  server.handleClient();
}

void endUpdatePortal() {
  server.stop();
  if (!apStarted) return;
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apStarted = false;
}

bool updatePortalTakeRedraw() {
  bool ready = portalRedraw;
  portalRedraw = false;
  return ready;
}

bool updatePortalOnLan() { return onLan; }
String updatePortalLine1() { return line1; }
String updatePortalLine2() { return line2; }
String updatePortalQrPayload() { return qrPayload; }
