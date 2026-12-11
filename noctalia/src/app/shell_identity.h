#pragma once

#include "core/application_identity.h"

// The shell's library identity: ~/.config/noctalia, noctalia.log, NOCTALIA_* environment variables.
// The reverse-DNS package id is icu.mismiaow.ailunia.
inline ApplicationIdentity shellApplicationIdentity() {
  return {.name = "noctalia", .envPrefix = "NOCTALIA", .appId = "icu.mismiaow.ailunia"};
}
