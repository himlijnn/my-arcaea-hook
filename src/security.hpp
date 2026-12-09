#pragma once

#include "game.hpp"

#if enableSecurityHook

extern "C" int g_security_force_not_saved = 0;

static inline bool shouldForceNotSaved()
{
    if (settingsIsAutoPlay())
        return true;
#if enableKonzetsuSecurityHook
    if (settingsIsKonzetsuAny())
        return true;
#endif
    return false;
}

void securityApply(int on)
{
    (void)on;
    g_security_force_not_saved = shouldForceNotSaved() ? 1 : 0;
}

int securityIsNotSaved(void)
{
    return g_security_force_not_saved ? 1 : 0;
}

#else

inline void securityApply(int on) { (void)on; }
inline int securityIsNotSaved(void) { return 0; }

#endif
