#include "WifiSetup.h"

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "EpaperDisplay.h"
#include "UiText.h"
#include "TimeSync.h"
#include "Weather.h"
#include "WebPortalStyle.h"

namespace {

constexpr unsigned long kConnectTimeoutMs = 15000; // matches TimeSync.cpp's boot-connect timeout

WebServer server(80);
DNSServer dnsServer;
bool handlersRegistered = false;

String statusLine;
String lastScanHtml; // populated by handleScan(); empty until the user scans at least once
bool connecting = false;
unsigned long connectStartMs = 0;
String pendingSsid;
String pendingPassword;
bool connectedFlag = false;
bool placeSettled = true;
String portalCity;

String jsonEscape(const String &value) {
  String out;
  for (unsigned i = 0; i < value.length(); i++) {
    char c = value[i];
    if (c == '"' || c == '\\') out += '\\';
    if (c == '\n' || c == '\r') continue;
    out += c;
  }
  return out;
}

String htmlEscape(const String &value) {
  String out = value;
  out.replace("&", "&amp;");
  out.replace("\"", "&quot;");
  out.replace("<", "&lt;");
  out.replace("'", "&#39;");
  return out;
}

void sendPlacePage() {
  String cityValue = htmlEscape(portalCity);
  String html = String("<html><head>") + kWebPortalHead + "</head><body><main class='card'>"
      "<h3>" + textUtf8(TextId::Place) + "</h3>"
      "<input type='text' id='q' value='" + cityValue + "'>"
      "<ul id='list'></ul>"
      "<form method='POST' action='/place'>"
      "<input type='hidden' name='raw' id='raw' value='" + cityValue + "'>"
      "<input type='submit' value='" + String(textUtf8(TextId::Done)) + "'>"
      "</form>"
      "<script>"
      "var q=document.getElementById('q'),raw=document.getElementById('raw'),list=document.getElementById('list'),t;"
      "function esc(s){return String(s).replace(/[&<>]/g,function(c){return c=='&'?'&amp;':c=='<'?'&lt;':'&gt;';});}"
      "function pick(label,lat,lon){"
      "fetch('/place',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},"
      "body:'label='+encodeURIComponent(label)+'&lat='+lat+'&lon='+lon})"
      ".then(function(){document.body.innerHTML='<p>OK</p>';});}"
      "function show(rows){var h='';"
      "for(var i=0;i<rows.length;i++){h+='<li><button type=\"button\">'+esc(rows[i].label)+'</button></li>';}"
      "list.innerHTML=h;var b=list.getElementsByTagName('button');"
      "for(var i=0;i<b.length;i++){(function(r,btn){btn.onclick=function(){pick(r.label,r.lat,r.lon);};})(rows[i],b[i]);}}"
      "function ask(){fetch('/suggest?q='+encodeURIComponent(q.value)).then(function(r){return r.json();}).then(function(j){"
      "if(j.pending){setTimeout(ask,400);return;}show(j.results||[]);}).catch(function(){setTimeout(ask,800);});}"
      "q.oninput=function(){raw.value=q.value;clearTimeout(t);t=setTimeout(ask,350);};"
      "ask();"
      "</script></main></body></html>";
  server.send(200, "text/html", html);
}

void handleSuggest() {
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

void handlePlace() {
  if (server.hasArg("label") && server.arg("label").length()) {
    weatherSetPlace(server.arg("label"), server.arg("lat").toFloat(), server.arg("lon").toFloat());
  } else if (server.hasArg("raw")) {
    weatherSetCity(server.arg("raw"));
  }
  placeSettled = true;
  server.send(200, "text/html", String("<html><head>") + kWebPortalHead + "</head><body><main class='card'><p>OK</p></main></body></html>");
}

// The clock shows "scan the code" while idle. That line is for the
// panel, not for a phone that has already opened this page.
bool statusForPhone() {
  return connecting || statusLine == textUtf8(TextId::Connected) || statusLine == textUtf8(TextId::Failed);
}

// Phones decide a network is captive when their probe is not the
// expected success page. Send them straight to this AP's setup page.
void redirectToPortal() {
  String url = String("http://") + WiFi.softAPIP().toString() + "/";
  server.sendHeader("Location", url, true);
  server.sendHeader("Cache-Control", "no-store");
  server.send(302, "text/plain", "");
}

void handleRoot() {
  String html = String("<html><head>") + kWebPortalHead + "</head><body><main class='card'><h3>PaperClock</h3>";
  if (statusForPhone()) html += "<p>" + statusLine + "</p>";
  if (connecting) {
    // No JS polling needed — the browser just reloads itself every 2s
    // until handleWifiSetup()'s state machine (WifiSetup.cpp) resolves
    // the attempt and statusLine changes to "Connected!"/"Connection failed".
    html = String("<html><head><meta http-equiv='refresh' content='2'>") + kWebPortalHead +
           "</head><body><main class='card'>"
           "<h3>PaperClock</h3><p>" +
           statusLine + "</p></main></body></html>";
    server.send(200, "text/html", html);
    return;
  }

  html += String("<p><a href='/scan'>") + textUtf8(TextId::Network) + "</a></p>";
  html += lastScanHtml;
  if (connectedFlag && !placeSettled) {
    sendPlacePage();
    return;
  }

  String cityValue = htmlEscape(weatherCityUtf8());
  html +=
      "<form method='POST' action='/connect'>"
      "<input type='text' name='ssid' id='ssid' placeholder='" + String(textUtf8(TextId::Network)) + "' required>"
      "<input type='password' name='password' placeholder='" + String(textUtf8(TextId::Password)) + "'>"
      "<input type='text' name='city' placeholder='" + String(textUtf8(TextId::Place)) + "' value='" + cityValue + "'>"
      "<input type='submit' value='" + String(textUtf8(TextId::Setup)) + "'>"
      "</form></main></body></html>";
  server.send(200, "text/html", html);
}

// Blocking, like TimeSync.cpp's own connectWifi() — a scan takes a few
// seconds regardless, same accepted tradeoff already used there.
void handleScan() {
  Serial.println("[WifiSetup] Scanning...");
  unsigned long scanStartMs = millis();
  int count = WiFi.scanNetworks();
  Serial.printf("[WifiSetup] Scan done: count=%d, took %lums\n", count, millis() - scanStartMs);
  if (count <= 0) {
    lastScanHtml = String("<p>") + textUtf8(TextId::NoNetworks) + "</p>";
  } else {
    String html = "<ul>";
    for (int i = 0; i < count; i++) {
      // Clicking a result fills the SSID field. The SSID is not escaped;
      // the page is only reachable on the local setup network.
      html += "<li><button type='button' onclick=\"document.getElementById('ssid').value='" + WiFi.SSID(i) +
              "'\">" + WiFi.SSID(i) + "</button><span>" + String(WiFi.RSSI(i)) + " dBm</span></li>";
    }
    html += "</ul>";
    lastScanHtml = html;
  }
  WiFi.scanDelete();
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleConnect() {
  if (!server.hasArg("ssid") || server.arg("ssid").length() == 0) {
    server.sendHeader("Location", "/");
    server.send(303);
    return;
  }
  pendingSsid = server.arg("ssid");
  pendingPassword = server.arg("password");
  portalCity = server.hasArg("city") ? server.arg("city") : String();
  portalCity.trim();
  if (portalCity.length()) {
    weatherSetCity(portalCity);
    placeSettled = false;
  } else {
    placeSettled = true;
  }
  // Non-blocking: WiFi.begin() itself returns immediately, the actual
  // connect result is polled in handleWifiSetup() below. A blocking
  // wait here (like TimeSync.cpp's connectWifi()) would freeze
  // dnsServer/server.handleClient() for the whole attempt, breaking
  // the captive portal for whoever's connected to the AP.
  WiFi.begin(pendingSsid.c_str(), pendingPassword.c_str());
  connecting = true;
  connectStartMs = millis();
  statusLine = String(textUtf8(TextId::Connecting)) + " " + pendingSsid;
  updateWifiSetupStatusPartial();
  server.sendHeader("Location", "/");
  server.send(303);
}

// Diagnostic only — logs where a phone/computer's connection to our AP
// actually gets stuck (never associates at all vs. associates but
// never completes DHCP), since neither the phone's own "Obtaining IP
// address..." spinner nor this module's other logging show that.
void onWifiEvent(WiFiEvent_t event) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
      Serial.println("[WifiSetup] A client associated with the AP");
      break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
      Serial.println("[WifiSetup] A client disassociated from the AP");
      break;
    case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED:
      Serial.println("[WifiSetup] Assigned an IP address to a client (DHCP done)");
      break;
    default:
      break;
  }
}

} // namespace

void beginWifiSetup() {
  statusLine = textUtf8(TextId::ScanCode);
  connecting = false;
  connectedFlag = false;
  placeSettled = true;
  portalCity = "";
  lastScanHtml = "";

  WiFi.onEvent(onWifiEvent);

  // AP+STA together: the AP must stay up so the phone/computer stays
  // connected to the board while STA attempts the newly-entered
  // network in the background.
  WiFi.mode(WIFI_AP_STA);
  // If this mode was entered right after a failed boot-time connect
  // (TimeSync.cpp's connectWifi()), the underlying WiFi driver keeps
  // silently retrying that (already known-bad) connection in the
  // background — confirmed live: it blocks WiFi.scanNetworks() outright
  // (instant WIFI_SCAN_FAILED) and its channel-hopping visibly delayed
  // a phone's own association with the AP. Cancel it so the radio sits
  // idle, serving only the AP, until the user's own "Connect" submit
  // starts a real STA attempt.
  WiFi.disconnect();
  WiFi.softAP(kWifiSetupApSsid, kWifiSetupApPassword);
  // DHCP option 114 (RFC 8910). Newer phones open this URL after
  // joining, instead of only guessing from a failed internet check.
  // The QR itself only joins the network; it does not contain a link.
  if (!WiFi.AP.enableDhcpCaptivePortal()) {
    Serial.println("[WifiSetup] DHCP captive portal URL was not set");
  }
  dnsServer.start(53, "*", WiFi.softAPIP());

  if (!handlersRegistered) {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/scan", HTTP_GET, handleScan);
    server.on("/connect", HTTP_POST, handleConnect);
    server.on("/suggest", HTTP_GET, handleSuggest);
    server.on("/place", HTTP_POST, handlePlace);
    // Connectivity probes. A redirect (rather than the form itself)
    // is what Android, iOS and Windows treat as "this network wants
    // a sign-in", so the sheet can open on the setup page.
    const char *probes[] = {
        "/generate_204", "/gen_204", "/hotspot-detect.html", "/library/test/success.html",
        "/connecttest.txt", "/ncsi.txt", "/success.txt", "/canonical.html",
        "/kindle-wifi/wifistub.html"};
    for (const char *probe : probes) server.on(probe, HTTP_GET, redirectToPortal);
    server.onNotFound(handleRoot);
    handlersRegistered = true;
  }
  server.begin();
  Serial.printf("[WifiSetup] AP '%s' started at %s\n", kWifiSetupApSsid, WiFi.softAPIP().toString().c_str());
}

void handleWifiSetup() {
  dnsServer.processNextRequest();
  server.handleClient();

  if (!connecting) return;

  if (WiFi.status() == WL_CONNECTED) {
    saveWifiCredentials(pendingSsid, pendingPassword);
    statusLine = textUtf8(TextId::Connected);
    connecting = false;
    connectedFlag = true;
    updateWifiSetupStatusPartial();
    Serial.printf("[WifiSetup] Connected to %s\n", pendingSsid.c_str());
  } else if (millis() - connectStartMs >= kConnectTimeoutMs) {
    statusLine = textUtf8(TextId::Failed);
    connecting = false;
    WiFi.disconnect(); // stop the failed STA attempt; the AP itself stays up
    updateWifiSetupStatusPartial();
    Serial.printf("[WifiSetup] Failed to connect to %s\n", pendingSsid.c_str());
  }
}

void endWifiSetup() {
  server.stop();
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
}

String getWifiSetupStatusLine() { return statusLine; }

bool isWifiSetupConnected() { return connectedFlag; }

bool isWifiSetupPlaceSettled() { return placeSettled; }

bool wifiSetupHasCity() { return portalCity.length() > 0; }

int scanWifiSsids(String *out, int maxCount) {
  WiFi.mode(WIFI_STA);
  int found = WiFi.scanNetworks();
  int written = 0;
  for (int i = 0; i < found && written < maxCount; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;
    bool duplicate = false;
    for (int j = 0; j < written; j++) {
      if (out[j] == ssid) duplicate = true;
    }
    if (!duplicate) out[written++] = ssid;
  }
  WiFi.scanDelete();
  return written;
}

String getWifiSetupApQrPayload() {
  return String("WIFI:T:WPA;S:") + kWifiSetupApSsid + ";P:" + kWifiSetupApPassword + ";;";
}
