#pragma once

// Shared NVS namespace. A build that still has the old "paperwake"
// keys copies them once into this namespace.
constexpr const char *kNvsNamespace = "paperclock";

void migrateNvsNamespace();
