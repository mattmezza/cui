/* SPDX-License-Identifier: MIT */
#ifndef CUI_SDL3_LINUX_PREFERENCES_H
#define CUI_SDL3_LINUX_PREFERENCES_H
#include "cui/cui_platform.h"
typedef struct cui_sdl3_linux_preferences cui_sdl3_linux_preferences;
cui_sdl3_linux_preferences *cui_sdl3_linux_preferences_open(uint32_t wake_event);
void cui_sdl3_linux_preferences_get(cui_sdl3_linux_preferences *,
                                    cui_platform_accessibility_preferences_v1 *);
void cui_sdl3_linux_preferences_close(cui_sdl3_linux_preferences *);
#endif
