#ifndef CUI_PLATFORM_H
#define CUI_PLATFORM_H
#include "cui.h"
enum { CUI_PLATFORM_CLIPBOARD = 1, CUI_PLATFORM_IME = 2, CUI_PLATFORM_ACCESSIBILITY = 4 };
typedef struct {
    void *user;
    unsigned capabilities;
    bool (*poll)(void *user, cui_event *event);
    bool (*clipboard_set)(void *user, cui_str text);
    cui_str (*clipboard_get)(void *user);
    void (*text_input)(void *user, bool enabled, cui_rect bounds);
} cui_platform;
/* Set the default clipboard for built-in text editors. Call on the context
 * thread between frames. The callback table is copied; userdata must remain
 * valid until replacement, removal or context destruction. Callbacks are
 * synchronous and must not mutate or destroy the context. get returns text
 * readable until the editor finishes the request, set borrows text only during
 * the call. Pass NULL to remove the default. Explicit field providers win. */
#ifdef __cplusplus
extern "C" {
#endif
bool cui_set_edit_clipboard(cui_context *, const cui_platform *);
#ifdef __cplusplus
}
#endif
/* Host appearance observation, independent of optional Theme policies.
 * UNKNOWN is a valid result when the video driver cannot discover appearance. */
typedef enum {
    CUI_SYSTEM_APPEARANCE_UNKNOWN,
    CUI_SYSTEM_APPEARANCE_LIGHT,
    CUI_SYSTEM_APPEARANCE_DARK
} cui_system_appearance;
enum { CUI_APPEARANCE_SYSTEM_THEME = 1 };
typedef struct {
    cui_system_appearance appearance;
    unsigned capabilities;
    uint64_t revision;
} cui_platform_appearance;
/* Each known bit indicates that the platform supplied that preference. */
enum { CUI_SYSTEM_PREFERENCE_HIGH_CONTRAST = 1, CUI_SYSTEM_PREFERENCE_REDUCED_MOTION = 2 };
typedef struct {
    uint32_t known;
    bool high_contrast, reduced_motion;
    uint64_t revision;
} cui_platform_accessibility_preferences_v1;
/* Portable window services; adapters expose only actions they can honor. */
typedef enum {
    CUI_WINDOW_MOVE,
    CUI_WINDOW_MINIMIZE,
    CUI_WINDOW_MAXIMIZE,
    CUI_WINDOW_RESTORE,
    CUI_WINDOW_CLOSE,
    CUI_WINDOW_MENU,
    CUI_WINDOW_TITLEBAR_DOUBLE_CLICK
} cui_window_action;
typedef enum {
    CUI_WINDOW_BROWSER,
    CUI_WINDOW_SERVER_DECORATED,
    CUI_WINDOW_CLIENT_DECORATED,
    CUI_WINDOW_NATIVE_TRAFFIC_LIGHTS
} cui_window_decoration;
typedef struct {
    cui_window_decoration decoration;
    unsigned actions; /* Bit mask: 1u << cui_window_action. */
    bool maximized, fullscreen;
} cui_window_info;
typedef struct {
    void *user;
    cui_window_info (*query)(void *user);
    bool (*perform)(void *user, cui_window_action, float x, float y);
} cui_window_host;
#define CUI_PLATFORM_DECLARATIONS_READY
#endif
#if defined(CUI_IMPLEMENTATION) && !defined(CUI_IMPLEMENTATION_ONCE)
#include "cui.h"
#endif
