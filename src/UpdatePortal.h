#pragma once

#include <WString.h>

// Update page. On the home network this is the clock's own address and
// no access point is started. Without Wi-Fi it falls back to the
// PaperClock access point. Call handle while the screen is up, including
// during an upload, so the request can finish.
bool beginUpdatePortal();
void handleUpdatePortal();
void endUpdatePortal();

// True once, after a phone-side language or invert change, so the
// e-paper page can be drawn again with the new setting.
bool updatePortalTakeRedraw();

bool updatePortalOnLan();
String updatePortalLine1();
String updatePortalLine2();
String updatePortalQrPayload();
