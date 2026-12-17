#include "NvsStore.h"

#include <Preferences.h>

namespace {

void copyUChar(Preferences &from, Preferences &to, const char *key) {
  if (from.isKey(key)) to.putUChar(key, from.getUChar(key, 0));
}

void copyString(Preferences &from, Preferences &to, const char *key) {
  if (from.isKey(key)) to.putString(key, from.getString(key, ""));
}

} // namespace

void migrateNvsNamespace() {
  Preferences next;
  if (!next.begin(kNvsNamespace, true)) return;
  bool done = next.isKey("migrated");
  next.end();
  if (done) return;

  Preferences fresh;
  if (!fresh.begin(kNvsNamespace, false)) return;

  Preferences old;
  if (old.begin("paperwake", true)) {
    copyUChar(old, fresh, "frontPct");
    if (old.isKey("utcOffset")) fresh.putChar("utcOffset", old.getChar("utcOffset", 1));
    copyUChar(old, fresh, "dstRule");
    copyUChar(old, fresh, "hour12");
    copyUChar(old, fresh, "frontMode");
    copyUChar(old, fresh, "weatherOn");
    copyUChar(old, fresh, "language");
    copyUChar(old, fresh, "unitsF");
    copyUChar(old, fresh, "invert");
    copyUChar(old, fresh, "hasPos");
    if (old.isKey("lat")) fresh.putFloat("lat", old.getFloat("lat", 0));
    if (old.isKey("lon")) fresh.putFloat("lon", old.getFloat("lon", 0));
    copyString(old, fresh, "city");
    copyString(old, fresh, "wifiSsid");
    copyString(old, fresh, "wifiPass");
    old.end();
  }
  fresh.putUChar("migrated", 1);
  fresh.end();
}
