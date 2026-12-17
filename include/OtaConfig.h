#pragma once

// Public release the clock can fetch without a token. The asset name
// must contain the marker and end in .bin. The folder name is not the
// identity: the image is accepted only when its project name matches
// the firmware that is already running.
constexpr const char *kOtaGithubOwner = "forbidden-kiwi";
constexpr const char *kOtaGithubRepo = "paperclock";
constexpr const char *kOtaAssetMarker = "paperclock_ota";
