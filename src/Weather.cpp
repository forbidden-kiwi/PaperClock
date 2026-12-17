#include "Weather.h"

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "NvsStore.h"
#include "SettingsMenu.h"
#include "TimeSync.h"

static SemaphoreHandle_t netMutex = nullptr;

namespace {

Preferences prefs;
constexpr unsigned long kForecastIntervalMs = 30UL * 60UL * 1000UL;
constexpr unsigned long kRetryIntervalMs = 60UL * 1000UL;

String city;
bool hasCoords = false;
float latitude = 0;
float longitude = 0;

bool hasReading = false;
float temperatureC = 0;
int weatherCode = 0;
bool isDay = true;
float windKmh = 0;
float gustKmh = 0;
unsigned long lastAttemptMs = 0;
bool force = true;

// The forecast JSON names each field twice: once in current_units
// ("temperature_2m": "°C") and once in current with the number.
// Skip any value that does not start with a digit or a sign.
bool findNumber(const String &body, const char *key, float &out, int from = 0, int limit = -1) {
  if (limit < 0) limit = body.length();
  int keyLen = (int)strlen(key);
  while (from < limit) {
    int at = body.indexOf(key, from);
    if (at < 0 || at >= limit) return false;
    int colon = body.indexOf(':', at + keyLen);
    if (colon < 0 || colon >= limit) return false;
    int i = colon + 1;
    while (i < limit && (body[i] == ' ' || body[i] == '\t' || body[i] == '\r' || body[i] == '\n')) i++;
    char c = i < limit ? body[i] : '\0';
    if (c == '-' || c == '+' || (c >= '0' && c <= '9')) {
      out = body.substring(i).toFloat();
      return true;
    }
    from = colon + 1;
  }
  return false;
}

// Reads a JSON string whose first value character is at `from`.
int readJsonString(const String &body, int from, char *out, int cap) {
  int n = 0;
  while (from < (int)body.length() && body[from] != '"') {
    char c = body[from];
    if (c == '\\' && from + 1 < (int)body.length()) {
      char e = body[from + 1];
      c = (e == 'n' || e == 't') ? ' ' : e;
      from += 2;
      if (e == 'u') {
        from += 4;
        c = '?';
      }
    } else {
      from++;
    }
    if (n < cap - 1) out[n++] = c;
  }
  out[n] = '\0';
  return from < (int)body.length() ? from + 1 : -1;
}

String urlEncode(const String &value) {
  String out;
  const char *hex = "0123456789ABCDEF";
  for (unsigned i = 0; i < value.length(); i++) {
    unsigned char c = value[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') {
      out += (char)c;
    } else if (c == ' ') {
      out += "%20";
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 0x0F];
    }
  }
  return out;
}

String httpGet(const String &url, uint16_t timeoutMs) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(timeoutMs);
  if (!http.begin(client, url)) return "";
  int code = http.GET();
  String body = code == 200 ? http.getString() : "";
  http.end();
  return body;
}

const char *geoLanguage() {
  static const char *codes[] = {
    "en", "de", "fr", "es", "it", "pt", "nl", "pl", "sv", "da", "no", "fi"
  };
  int lang = getLanguage();
  if (lang < 0 || lang >= 12) lang = 0;
  return codes[lang];
}

void buildPlaceLabel(char *out, int cap, const char *name, const char *region) {
  if (region[0] && !strstr(name, region)) snprintf(out, cap, "%s, %s", name, region);
  else snprintf(out, cap, "%s", name);
}

int parsePlaces(const String &body, PlaceHit *out, int cap) {
  int count = 0;
  int from = 0;
  const char *nameKey = "\"name\":\"";
  while (count < cap) {
    int nameAt = body.indexOf(nameKey, from);
    if (nameAt < 0) break;
    char name[40];
    int after = readJsonString(body, nameAt + (int)strlen(nameKey), name, sizeof(name));
    if (after < 0) break;
    int next = body.indexOf(nameKey, after);
    int limit = next < 0 ? body.length() : next;
    float lat = 0, lon = 0;
    char region[32];
    region[0] = '\0';
    if (name[0] && findNumber(body, "\"latitude\"", lat, nameAt, limit) &&
        findNumber(body, "\"longitude\"", lon, nameAt, limit)) {
      int regionAt = body.indexOf("\"admin1\":\"", nameAt);
      if (regionAt < 0 || regionAt >= limit) regionAt = body.indexOf("\"country\":\"", nameAt);
      if (regionAt >= nameAt && regionAt < limit) {
        int value = body.indexOf("\":\"", regionAt);
        if (value > 0) readJsonString(body, value + 3, region, sizeof(region));
      }
      buildPlaceLabel(out[count].label, sizeof(out[count].label), name, region);
      out[count].lat = lat;
      out[count].lon = lon;
      count++;
    }
    from = after;
  }
  return count;
}

constexpr int kPlaceCap = 4;
SemaphoreHandle_t placeMutex = nullptr;
TaskHandle_t placeTaskHandle = nullptr;
char wantedQuery[40];
uint32_t wantedSerial = 0;
char publishedQuery[40];
uint32_t publishedSerial = 0;
bool placeDone = true;
int publishedCount = 0;
PlaceHit publishedHits[kPlaceCap];

void publishPlaces(const char *query, uint32_t serial, const PlaceHit *hits, int count) {
  xSemaphoreTake(placeMutex, portMAX_DELAY);
  if (wantedSerial == serial) {
    strncpy(publishedQuery, query, sizeof(publishedQuery) - 1);
    publishedQuery[sizeof(publishedQuery) - 1] = '\0';
    publishedSerial = serial;
    publishedCount = count;
    for (int i = 0; i < count; i++) publishedHits[i] = hits[i];
    placeDone = true;
  }
  xSemaphoreGive(placeMutex);
}

void placeTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    for (;;) {
      char query[40];
      uint32_t serial = 0;
      xSemaphoreTake(placeMutex, portMAX_DELAY);
      strncpy(query, wantedQuery, sizeof(query) - 1);
      query[sizeof(query) - 1] = '\0';
      serial = wantedSerial;
      bool already = placeDone && publishedSerial == serial && strcmp(publishedQuery, query) == 0;
      xSemaphoreGive(placeMutex);
      if (already) break;

      PlaceHit hits[kPlaceCap];
      int count = 0;
      if (query[0] && strlen(query) >= 2 && isWifiConnected()) {
        String url = String("https://geocoding-api.open-meteo.com/v1/search?count=4&language=") +
                     geoLanguage() + "&name=" + urlEncode(query);
        xSemaphoreTake(netMutex, portMAX_DELAY);
        String body = httpGet(url, 4000);
        xSemaphoreGive(netMutex);
        count = parsePlaces(body, hits, kPlaceCap);
      }
      publishPlaces(query, serial, hits, count);

      xSemaphoreTake(placeMutex, portMAX_DELAY);
      bool stale = wantedSerial != serial;
      xSemaphoreGive(placeMutex);
      if (!stale) break;
    }
  }
}

bool geocode() {
  if (city.length() == 0) return false;
  String url = "https://geocoding-api.open-meteo.com/v1/search?count=1&language=" +
               String(geoLanguage()) + "&name=" + urlEncode(city);
  String body = httpGet(url, 8000);
  float lat = 0, lon = 0;
  if (!findNumber(body, "\"latitude\"", lat) || !findNumber(body, "\"longitude\"", lon)) return false;
  latitude = lat;
  longitude = lon;
  hasCoords = true;
  prefs.putFloat("lat", latitude);
  prefs.putFloat("lon", longitude);
  prefs.putUChar("hasPos", 1);
  return true;
}

bool fetchForecast() {
  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(latitude, 4) +
               "&longitude=" + String(longitude, 4) +
               "&current=temperature_2m,weather_code,is_day,wind_speed_10m,wind_gusts_10m";
  String body = httpGet(url, 8000);
  float temp = 0, code = 0, day = 0, wind = 0, gust = 0;
  if (!findNumber(body, "\"temperature_2m\"", temp)) return false;
  if (!findNumber(body, "\"weather_code\"", code)) return false;
  findNumber(body, "\"is_day\"", day);
  findNumber(body, "\"wind_speed_10m\"", wind);
  findNumber(body, "\"wind_gusts_10m\"", gust);
  temperatureC = temp;
  weatherCode = (int)code;
  isDay = day >= 0.5f;
  windKmh = wind;
  gustKmh = gust;
  hasReading = true;
  return true;
}

int iconFor(int code, bool day, float wind, float gust) {
  float speed = wind > gust ? wind : gust;
  bool dry = code <= 3 || code == 45 || code == 48;
  if (dry && speed >= 90.0f) return 12; // tornado glyph, used for storm-force wind
  if (dry && speed >= 40.0f) return 13;
  switch (code) {
    case 0:
    case 1: return day ? 0 : 2;
    case 2: return day ? 1 : 3;
    case 3: return 16;
    case 45:
    case 48: return 14;
    case 51:
    case 53:
    case 61:
    case 63:
    case 80:
    case 81: return 4;
    case 55:
    case 65:
    case 82: return 5;
    case 56:
    case 57:
    case 66:
    case 67: return 8;
    case 71:
    case 73:
    case 77:
    case 85: return 6;
    case 75:
    case 86: return 7;
    case 95: return 10;
    case 96:
    case 99: return 9;
    default: return 16;
  }
}

} // namespace

bool weatherNetLock(uint32_t timeoutMs) {
  if (!netMutex) return false;
  TickType_t ticks = timeoutMs == UINT32_MAX ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
  return xSemaphoreTake(netMutex, ticks) == pdTRUE;
}

void weatherNetUnlock() {
  if (netMutex) xSemaphoreGive(netMutex);
}

void initWeather() {
  prefs.begin(kNvsNamespace, false);
  city = prefs.getString("city", "");
  hasCoords = prefs.getUChar("hasPos", 0) != 0;
  latitude = prefs.getFloat("lat", 0);
  longitude = prefs.getFloat("lon", 0);
  force = true;
  netMutex = xSemaphoreCreateMutex();
  placeMutex = xSemaphoreCreateMutex();
  wantedQuery[0] = '\0';
  publishedQuery[0] = '\0';
  xTaskCreate(placeTask, "places", 20480, nullptr, 1, &placeTaskHandle);
}

void weatherSetCity(const String &cityUtf8) {
  city = cityUtf8;
  city.trim();
  prefs.putString("city", city);
  hasCoords = false;
  prefs.putUChar("hasPos", 0);
  hasReading = false;
  force = true;
}

void weatherSetPlace(const String &labelUtf8, float lat, float lon) {
  city = labelUtf8;
  city.trim();
  prefs.putString("city", city);
  latitude = lat;
  longitude = lon;
  hasCoords = true;
  prefs.putFloat("lat", latitude);
  prefs.putFloat("lon", longitude);
  prefs.putUChar("hasPos", 1);
  hasReading = false;
  force = true;
}

String weatherCityUtf8() { return city; }

void placeSearchRequest(const String &queryUtf8) {
  if (!placeMutex || !placeTaskHandle) return;
  String q = queryUtf8;
  q.trim();
  if (q.length() > (int)sizeof(wantedQuery) - 1) q = q.substring(0, sizeof(wantedQuery) - 1);
  xSemaphoreTake(placeMutex, portMAX_DELAY);
  bool same = strcmp(wantedQuery, q.c_str()) == 0;
  bool published = placeDone && strcmp(publishedQuery, q.c_str()) == 0;
  if (same && (published || !placeDone)) {
    xSemaphoreGive(placeMutex);
    return;
  }
  strncpy(wantedQuery, q.c_str(), sizeof(wantedQuery) - 1);
  wantedQuery[sizeof(wantedQuery) - 1] = '\0';
  wantedSerial++;
  placeDone = false;
  xSemaphoreGive(placeMutex);
  xTaskNotifyGive(placeTaskHandle);
}

bool placeSearchReady(const String &queryUtf8) {
  if (!placeMutex || !placeTaskHandle) return true;
  String q = queryUtf8;
  q.trim();
  xSemaphoreTake(placeMutex, portMAX_DELAY);
  bool ready = placeDone && strcmp(publishedQuery, q.c_str()) == 0;
  xSemaphoreGive(placeMutex);
  return ready;
}

int placeSearchCopy(PlaceHit *out, int cap) {
  if (!out || cap <= 0 || !placeMutex) return 0;
  xSemaphoreTake(placeMutex, portMAX_DELAY);
  int n = publishedCount;
  if (n > cap) n = cap;
  for (int i = 0; i < n; i++) out[i] = publishedHits[i];
  xSemaphoreGive(placeMutex);
  return n;
}

int placeSearchAwait(const String &queryUtf8, PlaceHit *out, int cap) {
  placeSearchRequest(queryUtf8);
  unsigned long start = millis();
  while (millis() - start < 4500) {
    if (placeSearchReady(queryUtf8)) return placeSearchCopy(out, cap);
    delay(25);
  }
  return placeSearchReady(queryUtf8) ? placeSearchCopy(out, cap) : 0;
}

void maintainWeather() {
  if (!getWeatherEnabled() || !isWifiConnected() || city.length() == 0) return;
  unsigned long now = millis();
  if (!force && now - lastAttemptMs < (hasReading ? kForecastIntervalMs : kRetryIntervalMs)) return;
  if (!netMutex || xSemaphoreTake(netMutex, 0) != pdTRUE) return;
  force = false;
  lastAttemptMs = now;
  bool located = hasCoords || geocode();
  if (located) fetchForecast();
  xSemaphoreGive(netMutex);
}

bool weatherHasReading() { return hasReading && getWeatherEnabled(); }

int weatherIconId() { return iconFor(weatherCode, isDay, windKmh, gustKmh); }

int weatherDisplayTenths() {
  float shown = temperatureC;
  if (getUseFahrenheit()) shown = shown * 9.0f / 5.0f + 32.0f;
  return (int)(shown * 10.0f + (shown >= 0 ? 0.5f : -0.5f));
}
