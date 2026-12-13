#pragma once
#include <stdint.h>

namespace OtaGuard {
#ifdef KNOMI_OTA_GUARD
void begin();
void tick(bool ready, uint32_t frames);
bool canUpdate();
bool canRecover(bool configured);
#else
inline void tick(bool, uint32_t) {}
inline bool canUpdate() { return true; }
#endif
}
