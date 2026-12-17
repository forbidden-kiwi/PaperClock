#include "UpdatePortal.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "EpaperDisplay.h"
#include "Ota.h"
#include "Version.h"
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
  String body = server.arg("plain");
  int key = body.indexOf("\"url\"");
  if (key < 0) return server.hasArg("url") ? server.arg("url") : String();
  int open = body.indexOf('"', body.indexOf(':', key) + 1);
  if (open < 0) return "";
  String url;
  for (int i = open + 1; i < (int)body.length(); i++) {
    if (body[i] == '\\' && i + 1 < (int)body.length()) {
      url += body[i + 1];
      i++;
      continue;
    }
    if (body[i] == '"') break;
    url += body[i];
  }
  return url;
}

void sendPage() {
  String html = String("<html><head>") + kWebPortalHead + "</head><body><main class='card'>"
      "<h3>PaperClock</h3>"
      "<p id='cur'>" + String(kFirmwareVersion) + "  " + __DATE__ + "</p>"
      "<p id='rel'></p>"
      "<p class='micro' id='err'></p>"
      "<div class='bar'><div id='bar'></div></div>"
      "<p class='micro' id='pct'>0%</p>"
      "<div class='row'>"
      "<button type='button' id='check'>Check</button>"
      "<button type='button' id='install'>Install</button>"
      "<button type='button' id='again'>Reinstall</button>"
      "</div>"
      "<form id='up'>"
      "<input type='file' id='file' accept='.bin'>"
      "<button type='button' id='upload'>Upload</button>"
      "</form>"
      "<label for='url'>HTTPS URL</label>"
      "<input type='url' id='url' placeholder='https://'>"
      "<button type='button' id='fromurl'>URL</button>"
      "<script>"
      "function raw(u){var p='https://github.com/';if(u.indexOf(p)!==0)return u;"
      "var b=u.indexOf('/blob/');if(b<0)return u;"
      "return 'https://raw.githubusercontent.com/'+u.slice(p.length,b)+'/'+u.slice(b+6);}"
      "function apply(j){document.getElementById('cur').textContent=j.current+'  '+j.built;"
      "document.getElementById('rel').textContent=j.latest?(j.latest+'  '+j.published):'';"
      "document.getElementById('err').textContent=j.error||'';"
      "var p=j.progress||0;document.getElementById('bar').style.width=p+'%';"
      "document.getElementById('pct').textContent=p+'%';}"
      "function poll(){fetch('/api/ota/status').then(function(r){return r.json();}).then(apply)"
      ".catch(function(){}).then(function(){setTimeout(poll,400);});}"
      "function post(path){fetch(path,{method:'POST'}).then(function(r){return r.json();}).then(apply);}"
      "document.getElementById('check').onclick=function(){post('/api/ota/check');};"
      "document.getElementById('install').onclick=function(){post('/api/ota/install');};"
      "document.getElementById('again').onclick=function(){post('/api/ota/install?force=1');};"
      "document.getElementById('fromurl').onclick=function(){var u=raw(document.getElementById('url').value.trim());"
      "if(u.indexOf('https://')!==0){document.getElementById('err').textContent='https';return;}"
      "fetch('/api/ota/url',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({url:u})})"
      ".then(function(r){return r.json();}).then(apply);};"
      "document.getElementById('upload').onclick=function(){var f=document.getElementById('file').files[0];"
      "if(!f)return;var x=new XMLHttpRequest();x.open('POST','/update');"
      "x.upload.onprogress=function(e){if(!e.lengthComputable)return;var p=Math.round(e.loaded*100/e.total);"
      "document.getElementById('bar').style.width=p+'%';document.getElementById('pct').textContent=p+'%';};"
      "var fd=new FormData();fd.append('firmware',f);x.send(fd);};"
      "post('/api/ota/check');poll();"
      "</script></main></body></html>";
  server.send(200, "text/html", html);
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
  server.onNotFound(sendPage);
  handlersReady = true;
}

} // namespace

bool beginUpdatePortal() {
  onLan = WiFi.status() == WL_CONNECTED && (uint32_t)WiFi.localIP() != 0;
  apStarted = false;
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

bool updatePortalOnLan() { return onLan; }
String updatePortalLine1() { return line1; }
String updatePortalLine2() { return line2; }
String updatePortalQrPayload() { return qrPayload; }
