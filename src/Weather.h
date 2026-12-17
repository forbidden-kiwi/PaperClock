#pragma once

#include <WString.h>

// Open-Meteo current conditions. Temperature is stored in Celsius.
// A failed fetch keeps the previous reading.

void initWeather();
void maintainWeather();

// One HTTPS client at a time. The forecast, the place search and an
// update download share this lock.
bool weatherNetLock(uint32_t timeoutMs);
void weatherNetUnlock();

bool weatherHasReading();
int weatherIconId();
// Tenths of a degree in the selected unit, rounded half away from zero.
int weatherDisplayTenths();

void weatherSetCity(const String &cityUtf8);
// Stores the place the user picked, including the coordinates, so a
// later forecast does not geocode the name again and grab a namesake.
void weatherSetPlace(const String &labelUtf8, float lat, float lon);
String weatherCityUtf8();

// One geocoding hit. `label` is UTF-8, "name, region" when the region
// is not already part of the name.
struct PlaceHit {
  char label[48];
  float lat;
  float lon;
};

// Asks for matches in the background. The request does not block the
// caller; placeSearchReady() is true once this exact query has finished
// (including a genuine empty result). At most four hits.
void placeSearchRequest(const String &queryUtf8);
bool placeSearchReady(const String &queryUtf8);
int placeSearchCopy(PlaceHit *out, int cap);
// Blocks the caller until the background search finishes or 2.5s pass.
// Used only after a connect that has already stopped the encoder.
int placeSearchAwait(const String &queryUtf8, PlaceHit *out, int cap);
