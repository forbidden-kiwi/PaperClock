#pragma once

#include <stddef.h>
#include <stdint.h>

enum class OtaPhase : uint8_t { Idle, Checking, Ready, Downloading, Failed, Done };

struct OtaSnapshot {
  OtaPhase phase;
  int progress;
  bool available;
  bool hasAsset;
  char current[16];
  char built[16];
  char latest[24];
  char published[16];
  char error[48];
  char url[320];
};

void initOta();
// Confirms the running image so a crash before the display comes up
// still rolls back to the previous slot.
void otaMarkValid();

void otaRequestCheck();
// Downloads an https URL into the inactive slot. False when a transfer
// is already running or the URL is empty.
bool otaStartUrl(const char *url);
// The GitHub asset, only when the release is newer.
bool otaStartInstall();
// The same asset again, including when the version did not change.
bool otaStartReinstall();
bool otaBusy();
void otaCopy(OtaSnapshot *out);

// File upload, called on the loop task while the HTTP body is read.
bool otaUploadBegin(int totalBytes);
bool otaUploadWrite(const uint8_t *data, int len, int *progress);
bool otaUploadEnd();
void otaUploadAbort();
