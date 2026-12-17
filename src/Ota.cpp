#include "Ota.h"

#include <string.h>

#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_app_format.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "OtaConfig.h"
#include "Version.h"
#include "Weather.h"

namespace {

SemaphoreHandle_t infoMutex = nullptr;
TaskHandle_t taskHandle = nullptr;
OtaSnapshot info;
esp_ota_handle_t otaHandle = 0;
const esp_partition_t *otaPart = nullptr;
bool otaOpen = false;
int writtenBytes = 0;
int expectedBytes = 0;

enum class Job { None, Check, Download };
Job job = Job::None;
char jobUrl[sizeof(OtaSnapshot::url)];

void copyText(char *dst, int cap, const char *src) {
  if (!dst || cap <= 0) return;
  if (!src) src = "";
  strncpy(dst, src, cap - 1);
  dst[cap - 1] = '\0';
}

void stampIdentity(OtaSnapshot *shot) {
  copyText(shot->current, sizeof(shot->current), kFirmwareVersion);
  copyText(shot->built, sizeof(shot->built), __DATE__);
}

bool lockInfo() { return infoMutex && xSemaphoreTake(infoMutex, portMAX_DELAY) == pdTRUE; }

void unlockInfo() {
  if (infoMutex) xSemaphoreGive(infoMutex);
}

struct SemVer {
  int major = 0;
  int minor = 0;
  int patch = 0;
  bool valid = false;
};

SemVer parseSemver(const char *text) {
  SemVer value;
  if (!text || !text[0]) return value;
  if (text[0] == 'v' || text[0] == 'V') text++;
  int parts[3] = {0, 0, 0};
  int count = 0;
  while (*text && count < 3) {
    if (*text < '0' || *text > '9') break;
    int n = 0;
    while (*text >= '0' && *text <= '9') {
      n = n * 10 + (*text - '0');
      text++;
    }
    parts[count++] = n;
    if (*text == '.') {
      text++;
      continue;
    }
    break;
  }
  if (count == 0) return value;
  value.major = parts[0];
  value.minor = parts[1];
  value.patch = parts[2];
  value.valid = true;
  return value;
}

int compareSemver(SemVer a, SemVer b) {
  if (a.major != b.major) return a.major < b.major ? -1 : 1;
  if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
  if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
  return 0;
}

bool assetNameOk(const String &name) {
  return name.indexOf(kOtaAssetMarker) >= 0 && name.endsWith(".bin");
}

// Value of a JSON string field at or after `from`. `end` is the index
// just past the closing quote.
bool jsonString(const String &body, const char *key, int from, String *out, int *end) {
  String pattern = String("\"") + key + "\"";
  int keyAt = body.indexOf(pattern, from);
  if (keyAt < 0) return false;
  int colon = body.indexOf(':', keyAt + pattern.length());
  if (colon < 0) return false;
  int open = body.indexOf('"', colon + 1);
  if (open < 0) return false;
  String value;
  for (int i = open + 1; i < (int)body.length(); i++) {
    char c = body[i];
    if (c == '\\' && i + 1 < (int)body.length()) {
      value += body[i + 1];
      i++;
      continue;
    }
    if (c == '"') {
      *out = value;
      if (end) *end = i + 1;
      return true;
    }
    value += c;
  }
  return false;
}

void readRelease(const String &body, OtaSnapshot *shot) {
  String tag;
  int end = 0;
  if (!jsonString(body, "tag_name", 0, &tag, &end) || tag.length() == 0) {
    copyText(shot->error, sizeof(shot->error), "no release");
    shot->phase = OtaPhase::Ready;
    return;
  }
  copyText(shot->latest, sizeof(shot->latest), tag.c_str());
  String published;
  if (jsonString(body, "published_at", 0, &published, &end) && published.length() >= 10) {
    published = published.substring(0, 10);
    copyText(shot->published, sizeof(shot->published), published.c_str());
  }
  int from = 0;
  while (from < (int)body.length()) {
    String name;
    int nameEnd = 0;
    if (!jsonString(body, "name", from, &name, &nameEnd)) break;
    if (assetNameOk(name)) {
      String url;
      int urlEnd = 0;
      if (jsonString(body, "browser_download_url", nameEnd, &url, &urlEnd) && url.startsWith("https://")) {
        copyText(shot->url, sizeof(shot->url), url.c_str());
        shot->hasAsset = true;
        break;
      }
    }
    from = nameEnd;
  }
  if (!shot->hasAsset) {
    copyText(shot->error, sizeof(shot->error), "no asset");
    shot->phase = OtaPhase::Ready;
    return;
  }
  SemVer current = parseSemver(shot->current);
  SemVer latest = parseSemver(shot->latest);
  shot->available = current.valid && latest.valid && compareSemver(latest, current) > 0;
  shot->error[0] = '\0';
  shot->phase = OtaPhase::Ready;
}

bool openClient(HTTPClient &http, WiFiClientSecure &client, const char *url, uint16_t timeoutMs) {
  client.useBuiltinCACertBundle();
  http.setTimeout(timeoutMs);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent(String("PaperClock/") + kFirmwareVersion);
  http.setReuse(false);
  return http.begin(client, url);
}

void publish(const OtaSnapshot &shot) {
  // A download can be queued while the check is still on the network.
  // Leave that transfer alone.
  if (!lockInfo()) return;
  if (info.phase == OtaPhase::Checking && job == Job::None) info = shot;
  unlockInfo();
}

void fail(const char *error) {
  OtaSnapshot shot = info;
  if (lockInfo()) {
    shot = info;
    unlockInfo();
  }
  stampIdentity(&shot);
  copyText(shot.error, sizeof(shot.error), error);
  shot.phase = OtaPhase::Failed;
  publish(shot);
}

bool imageHasMarker(const esp_partition_t *part, int size) {
  // Arduino-ESP32 stamps every image with the same project name, so the
  // family check is the marker this firmware embeds for its own releases.
  const char marker[] = "paperclock_ota";
  if (size < (int)sizeof(marker)) return false;
  uint8_t buf[512];
  const int overlap = (int)sizeof(marker) - 1;
  for (int off = 0; off < size;) {
    int n = size - off;
    if (n > (int)sizeof(buf)) n = (int)sizeof(buf);
    if (esp_partition_read(part, off, buf, n) != ESP_OK) return false;
    for (int i = 0; i + overlap < n; i++) {
      if (memcmp(buf + i, marker, overlap) == 0) return true;
    }
    if (off + n >= size) break;
    off += n - overlap;
  }
  return false;
}

bool imageMatches(const esp_partition_t *part) {
  esp_app_desc_t candidate;
  if (esp_ota_get_partition_description(part, &candidate) != ESP_OK) return false;
  const esp_app_desc_t *self = esp_app_get_description();
  if (!self || candidate.project_name[0] == '\0') return false;
  if (strncmp(candidate.project_name, self->project_name, sizeof(candidate.project_name)) != 0) return false;
  return imageHasMarker(part, writtenBytes);
}

bool beginSlot(int total) {
  otaPart = esp_ota_get_next_update_partition(nullptr);
  if (!otaPart) return false;
  if (total > 0 && (size_t)total > otaPart->size) return false;
  size_t imageSize = total > 0 ? (size_t)total : OTA_WITH_SEQUENTIAL_WRITES;
  if (esp_ota_begin(otaPart, imageSize, &otaHandle) != ESP_OK) return false;
  otaOpen = true;
  writtenBytes = 0;
  expectedBytes = total;
  return true;
}

void abortSlot() {
  if (!otaOpen) return;
  esp_ota_abort(otaHandle);
  otaOpen = false;
}

const char *finishSlot() {
  if (!otaOpen) return "write";
  esp_err_t err = esp_ota_end(otaHandle);
  otaOpen = false;
  if (err != ESP_OK) return "write";
  if (!imageMatches(otaPart)) return "mismatch";
  if (esp_ota_set_boot_partition(otaPart) != ESP_OK) return "write";
  return nullptr;
}

void noteProgress(int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  if (!lockInfo()) return;
  info.progress = percent;
  info.phase = OtaPhase::Downloading;
  unlockInfo();
}

void runCheck() {
  OtaSnapshot shot;
  if (lockInfo()) {
    shot = info;
    unlockInfo();
  }
  stampIdentity(&shot);
  shot.latest[0] = '\0';
  shot.published[0] = '\0';
  shot.url[0] = '\0';
  shot.error[0] = '\0';
  shot.available = false;
  shot.hasAsset = false;
  shot.progress = 0;
  if (WiFi.status() != WL_CONNECTED) {
    copyText(shot.error, sizeof(shot.error), "http");
    shot.phase = OtaPhase::Ready;
    publish(shot);
    return;
  }
  if (!weatherNetLock(15000)) {
    copyText(shot.error, sizeof(shot.error), "busy");
    shot.phase = OtaPhase::Ready;
    publish(shot);
    return;
  }
  String url = String("https://api.github.com/repos/") + kOtaGithubOwner + "/" + kOtaGithubRepo + "/releases/latest";
  WiFiClientSecure client;
  HTTPClient http;
  int code = -1;
  String body;
  if (openClient(http, client, url.c_str(), 20000)) {
    http.addHeader("Accept", "application/vnd.github+json");
    code = http.GET();
    if (code == 200) body = http.getString();
    http.end();
  }
  weatherNetUnlock();
  if (code != 200 || body.length() == 0) {
    copyText(shot.error, sizeof(shot.error), "no release");
    shot.phase = OtaPhase::Ready;
    publish(shot);
    return;
  }
  readRelease(body, &shot);
  publish(shot);
}

void runDownload(const char *url) {
  noteProgress(0);
  if (!url || strncmp(url, "https://", 8) != 0) {
    abortSlot();
    fail("https");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    fail("http");
    return;
  }
  if (!weatherNetLock(15000)) {
    fail("busy");
    return;
  }
  WiFiClientSecure client;
  HTTPClient http;
  if (!openClient(http, client, url, 60000)) {
    weatherNetUnlock();
    fail("http");
    return;
  }
  int code = http.GET();
  if (code != 200) {
    http.end();
    weatherNetUnlock();
    fail("http");
    return;
  }
  int total = http.getSize();
  if (!beginSlot(total)) {
    http.end();
    weatherNetUnlock();
    fail("size");
    return;
  }
  WiFiClient *stream = http.getStreamPtr();
  uint8_t buf[4096];
  uint32_t stall = millis();
  bool failed = false;
  while (total < 0 || writtenBytes < total) {
    if (!stream) {
      failed = true;
      break;
    }
    int avail = stream->available();
    if (avail <= 0) {
      if (!http.connected() && writtenBytes > 0 && (total < 0 || writtenBytes >= total)) break;
      if (millis() - stall > 20000) {
        failed = true;
        break;
      }
      delay(2);
      continue;
    }
    int want = avail > (int)sizeof(buf) ? (int)sizeof(buf) : avail;
    int n = stream->readBytes(buf, want);
    if (n <= 0) continue;
    stall = millis();
    if (esp_ota_write(otaHandle, buf, n) != ESP_OK) {
      failed = true;
      break;
    }
    writtenBytes += n;
    int percent = total > 0 ? writtenBytes * 100 / total : 0;
    noteProgress(percent);
  }
  http.end();
  weatherNetUnlock();
  if (failed || (total > 0 && writtenBytes != total)) {
    abortSlot();
    fail("write");
    return;
  }
  const char *error = finishSlot();
  if (error) {
    fail(error);
    return;
  }
  if (!lockInfo()) return;
  info.phase = OtaPhase::Done;
  info.progress = 100;
  info.error[0] = '\0';
  unlockInfo();
}

void otaTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    Job mine = Job::None;
    char url[sizeof(jobUrl)];
    url[0] = '\0';
    if (lockInfo()) {
      mine = job;
      job = Job::None;
      copyText(url, sizeof(url), jobUrl);
      unlockInfo();
    }
    if (mine == Job::Check) runCheck();
    else if (mine == Job::Download) runDownload(url);
  }
}

bool queueDownload(const char *url) {
  if (!url || strncmp(url, "https://", 8) != 0 || !taskHandle) return false;
  if (!lockInfo()) return false;
  if (info.phase == OtaPhase::Downloading || info.phase == OtaPhase::Done || job != Job::None) {
    unlockInfo();
    return false;
  }
  copyText(jobUrl, sizeof(jobUrl), url);
  job = Job::Download;
  info.phase = OtaPhase::Downloading;
  info.progress = 0;
  info.error[0] = '\0';
  unlockInfo();
  xTaskNotifyGive(taskHandle);
  return true;
}

} // namespace

void initOta() {
  memset(&info, 0, sizeof(info));
  stampIdentity(&info);
  info.phase = OtaPhase::Idle;
  infoMutex = xSemaphoreCreateMutex();
  xTaskCreate(otaTask, "ota", 20480, nullptr, 1, &taskHandle);
}

void otaMarkValid() { esp_ota_mark_app_valid_cancel_rollback(); }

void otaRequestCheck() {
  if (!taskHandle || !lockInfo()) return;
  if (info.phase == OtaPhase::Downloading || info.phase == OtaPhase::Done || job != Job::None) {
    unlockInfo();
    return;
  }
  info.phase = OtaPhase::Checking;
  info.error[0] = '\0';
  info.progress = 0;
  info.available = false;
  info.hasAsset = false;
  info.url[0] = '\0';
  info.latest[0] = '\0';
  info.published[0] = '\0';
  job = Job::Check;
  unlockInfo();
  xTaskNotifyGive(taskHandle);
}

bool otaStartUrl(const char *url) { return queueDownload(url); }

bool otaStartInstall() {
  char url[sizeof(info.url)];
  if (!lockInfo()) return false;
  bool ok = info.available && info.url[0];
  copyText(url, sizeof(url), info.url);
  unlockInfo();
  if (!ok) return false;
  return queueDownload(url);
}

bool otaStartReinstall() {
  char url[sizeof(info.url)];
  if (!lockInfo()) return false;
  bool ok = info.hasAsset && info.url[0];
  copyText(url, sizeof(url), info.url);
  unlockInfo();
  if (!ok) return false;
  return queueDownload(url);
}

bool otaBusy() {
  if (!lockInfo()) return false;
  bool busy = info.phase == OtaPhase::Downloading || info.phase == OtaPhase::Done;
  unlockInfo();
  return busy;
}

void otaCopy(OtaSnapshot *out) {
  if (!out) return;
  if (!lockInfo()) {
    memset(out, 0, sizeof(*out));
    stampIdentity(out);
    return;
  }
  *out = info;
  unlockInfo();
}

bool otaUploadBegin(int totalBytes) {
  if (!lockInfo()) return false;
  if (info.phase == OtaPhase::Checking || info.phase == OtaPhase::Downloading || info.phase == OtaPhase::Done ||
      job != Job::None) {
    unlockInfo();
    return false;
  }
  unlockInfo();
  if (!beginSlot(totalBytes)) {
    fail("size");
    return false;
  }
  if (!lockInfo()) {
    abortSlot();
    return false;
  }
  info.phase = OtaPhase::Downloading;
  info.progress = 0;
  info.error[0] = '\0';
  unlockInfo();
  return true;
}

bool otaUploadWrite(const uint8_t *data, int len, int *progress) {
  if (!otaOpen || !data || len <= 0) return false;
  if (esp_ota_write(otaHandle, data, len) != ESP_OK) {
    abortSlot();
    fail("write");
    return false;
  }
  writtenBytes += len;
  int percent = expectedBytes > 0 ? writtenBytes * 100 / expectedBytes : 0;
  if (percent > 99 && expectedBytes > 0 && writtenBytes < expectedBytes) percent = 99;
  noteProgress(percent);
  if (progress) *progress = percent;
  return true;
}

bool otaUploadEnd() {
  if (expectedBytes > 0 && writtenBytes != expectedBytes) {
    abortSlot();
    fail("write");
    return false;
  }
  const char *error = finishSlot();
  if (error) {
    fail(error);
    return false;
  }
  if (!lockInfo()) return false;
  info.phase = OtaPhase::Done;
  info.progress = 100;
  info.error[0] = '\0';
  unlockInfo();
  return true;
}

void otaUploadAbort() {
  abortSlot();
  fail("write");
}
