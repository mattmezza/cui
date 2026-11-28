package cui

/*
#cgo CFLAGS: -std=c11 -Wall -Wextra -Werror -Wno-error=unused-parameter -I${SRCDIR}/../sdk/source/include
// Go 1.23 generates an empty export stub with an unused parameter in _cgo_main.c.
// Keep that diagnostic visible without failing generated code; canonical C sources
// are compiled independently with all warnings fatal by the CMake checks.
#cgo linux LDFLAGS: -ldl -pthread
#include "cui/cui_bridge.h"
#if defined(_WIN32)
#include <windows.h>
typedef DWORD bridge_thread_token;
#else
#include <dlfcn.h>
#include <pthread.h>
typedef pthread_t bridge_thread_token;
#endif
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>

static void *bridge_lib;
#if defined(_WIN32)
static DWORD bridge_last_error;
static char bridge_error_buf[80];
#endif
#define API(X, V) X(abi_version, uint32_t, (void), ()) \
 X(options_size, uint32_t, (void), ()) \
 X(status_message, const char *, (cui_bridge_status s), (s)) \
 X(create, cui_bridge_app *, (const cui_bridge_options *o, cui_bridge_status *s), (o,s)) \
 V(destroy, void, (cui_bridge_app *a), (a)) \
 X(node_create, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node p, cui_bridge_kind k, const char *key, cui_bridge_node *out), (a,p,k,key,out)) \
 X(node_remove, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n), (a,n)) \
 X(set_text, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, const char *v), (a,n,v)) \
 X(set_checked, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t v), (a,n,v)) \
 X(set_disabled, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t v), (a,n,v)) \
 X(set_value, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, double v), (a,n,v)) \
 X(set_range, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, double min, double max, double step), (a,n,min,max,step)) \
 X(get_checked, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t *out), (a,n,out)) \
 X(get_value, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, double *out), (a,n,out)) \
 X(get_text, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, char *dst, uint32_t cap, uint32_t *required), (a,n,dst,cap,required)) \
 X(queue_text, cui_bridge_status, (cui_bridge_app *a, const char *text), (a,text)) \
 X(poll_event_ex, cui_bridge_status, (cui_bridge_app *a, cui_bridge_event_ex *e, char *dst, uint32_t cap, uint32_t *required), (a,e,dst,cap,required)) \
 X(set_detail_text, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, const char *v), (a,n,v)) \
 X(get_open, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t *out), (a,n,out)) \
 X(set_anchor, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_node anchor), (a,n,anchor)) \
 X(set_open, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t v), (a,n,v)) \
 X(set_selected, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node group, cui_bridge_node item), (a,group,item)) \
 X(get_selected, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node group, cui_bridge_node *out), (a,group,out)) \
 X(set_scroll_extent, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, float w, float h), (a,n,w,h)) \
 X(queue_scroll, cui_bridge_status, (cui_bridge_app *a, float x, float y, float dx, float dy), (a,x,y,dx,dy)) \
 X(set_image_rgba, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, const uint8_t *pixels, uint32_t w, uint32_t h, uint32_t stride, uint32_t count), (a,n,pixels,w,h,stride,count)) \
 X(set_time, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_time v), (a,n,v)) \
 X(get_time, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_time *out), (a,n,out)) \
 X(set_color_rgba, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t v), (a,n,v)) \
 X(get_color_rgba, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t *out), (a,n,out)) \
 X(color_part_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t part, cui_bridge_rect *r), (a,n,part,r)) \
 X(set_date, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_date v), (a,n,v)) \
 X(get_date, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_date *out), (a,n,out)) \
 X(calendar_day_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_date day, cui_bridge_rect *r), (a,n,day,r)) \
 X(set_attachment_status, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_attachment_status v), (a,n,v)) \
 X(set_total, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t v), (a,n,v)) \
 X(set_step_status, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t v), (a,n,v)) \
 X(numeric_part_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t part, cui_bridge_rect *r), (a,n,part,r)) \
 X(set_visual_size, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, float w, float h), (a,n,w,h)) \
 X(set_gap, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, float v), (a,n,v)) \
 X(set_button_variant, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_button_variant v), (a,n,v)) \
 X(set_stepper_visual, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t enabled, uint32_t vertical, uint32_t density), (a,n,enabled,vertical,density)) \
 X(set_design_size, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_button_size v), (a,n,v)) \
 X(set_avatar_identity, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t enabled, uint32_t custom, uint32_t hue), (a,n,enabled,custom,hue)) \
 X(set_avatar_placeholder, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t enabled, const char *name), (a,n,enabled,name)) \
 X(set_button_size, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_button_size v), (a,n,v)) \
 X(set_button_rounding, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_button_rounding v, float radius), (a,n,v,radius)) \
 X(set_button_disabled, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t v), (a,n,v)) \
 X(set_button_hover_rgba, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha), (a,n,r,g,b,alpha)) \
 X(queue_pointer, cui_bridge_status, (cui_bridge_app *a, cui_bridge_pointer_phase p, float x, float y), (a,p,x,y)) \
 X(queue_key, cui_bridge_status, (cui_bridge_app *a, cui_bridge_key_phase p, cui_bridge_key k, uint32_t m, uint32_t r), (a,p,k,m,r)) \
 X(set_font_fallbacks, cui_bridge_status, (cui_bridge_app *a, const char *const *paths, uint32_t count), (a,paths,count)) \
 X(resizable_handle_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node group, cui_bridge_node before, cui_bridge_rect *r), (a,group,before,r)) \
 X(set_text_view_format, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t format), (a,n,format)) \
 X(text_view_select, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t anchor, uint32_t cursor), (a,n,anchor,cursor)) \
 X(text_view_copy_selection, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, char *dst, uint32_t cap, uint32_t *required), (a,n,dst,cap,required)) \
 X(chart_set_data, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, const cui_bridge_chart_datum *data, uint32_t count), (a,n,data,count)) \
 X(chart_set_kind, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t kind), (a,n,kind)) \
 X(chart_get_datum, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t index, char *label, uint32_t cap, uint32_t *required, double *value), (a,n,index,label,cap,required,value)) \
 X(data_table_set, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, const char *const *headers, uint32_t columns, const char *const *cells, uint32_t rows), (a,n,headers,columns,cells,rows)) \
 X(data_table_get_cell, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t row, uint32_t col, char *dst, uint32_t cap, uint32_t *required), (a,n,row,col,dst,cap,required)) \
 X(data_table_get_state, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t *row, uint32_t *col, uint32_t *sort_col, uint32_t *sort_dir), (a,n,row,col,sort_col,sort_dir)) \
 X(data_table_cell_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t row, uint32_t col, cui_bridge_rect *r), (a,n,row,col,r)) \
 X(data_table_header_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t col, cui_bridge_rect *r), (a,n,col,r)) \
 X(plot_set_points, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, const cui_bridge_plot_point *points, uint32_t count), (a,n,points,count)) \
 X(plot_get_point, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t index, cui_bridge_plot_point *out), (a,n,index,out)) \
 X(command_item_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node command, cui_bridge_node item, cui_bridge_rect *r), (a,command,item,r)) \
 X(virtual_list_item_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node list, cui_bridge_node item, cui_bridge_rect *r), (a,list,item,r)) \
 X(data_table_set_selection_mode, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t mode), (a,n,mode)) \
 X(set_root_padding, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, float padding), (a,n,padding)) \
 X(clipboard_set, cui_bridge_status, (cui_bridge_app *a, const char *text), (a,text)) \
 X(clipboard_get, cui_bridge_status, (cui_bridge_app *a, char *dst, uint32_t capacity, uint32_t *length), (a,dst,capacity,length)) \
 X(speech_start, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n), (a,n)) \
 X(speech_report, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, const char *text, uint32_t final_phrase), (a,n,text,final_phrase)) \
 X(speech_finish, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n), (a,n)) \
 X(speech_transcript, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, char *dst, uint32_t capacity, uint32_t *length), (a,n,dst,capacity,length)) \
 X(questionnaire_set_question, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t required, uint32_t multiple), (a,n,required,multiple)) \
 X(questionnaire_get_state, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_node *current, uint32_t *complete), (a,n,current,complete)) \
 X(questionnaire_choice_selected, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t *selected), (a,n,selected)) \
 X(questionnaire_next, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n), (a,n)) \
 X(questionnaire_previous, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n), (a,n)) \
 X(questionnaire_submit, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n), (a,n)) \
 X(dock_activate, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node dock, cui_bridge_node panel), (a,dock,panel)) \
 X(dock_move_split, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node dock, cui_bridge_node panel, cui_bridge_node reference, uint32_t axis, double ratio, uint32_t before), (a,dock,panel,reference,axis,ratio,before)) \
 X(dock_get_active, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node dock, cui_bridge_node *panel), (a,dock,panel)) \
 X(dock_panel_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node dock, cui_bridge_node panel, cui_bridge_rect *bounds), (a,dock,panel,bounds)) \
 X(dock_serialize, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node dock, char *dst, uint32_t capacity, uint32_t *required), (a,dock,dst,capacity,required)) \
 X(settings_set_query, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node settings, const char *query), (a,settings,query)) \
 X(settings_get_page, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node settings, cui_bridge_node *page), (a,settings,page)) \
 X(settings_set_page, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node settings, cui_bridge_node page), (a,settings,page)) \
 X(settings_reset_page, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node settings, cui_bridge_node page), (a,settings,page)) \
 X(settings_field_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node settings, cui_bridge_node field, cui_bridge_rect *bounds), (a,settings,field,bounds)) \
 X(theme_preset_count, uint32_t, (void), ()) \
 X(theme_preset_name, cui_bridge_status, (uint32_t index, char *dst, uint32_t capacity, uint32_t *length), (index,dst,capacity,length)) \
 X(set_theme_preset, cui_bridge_status, (cui_bridge_app *a, uint32_t index), (a,index)) \
 X(get_theme_preset, cui_bridge_status, (const cui_bridge_app *a, uint32_t *index), (a,index)) \
 X(step, cui_bridge_status, (cui_bridge_app *a, float dt), (a,dt)) \
 X(dropdown_part_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, uint32_t menu, cui_bridge_rect *r), (a,n,menu,r)) \
 X(node_bounds, cui_bridge_status, (cui_bridge_app *a, cui_bridge_node n, cui_bridge_rect *r), (a,n,r)) \
 X(request_close, cui_bridge_status, (cui_bridge_app *a), (a))
#define DECL(name, ret, params, args) static ret (*fp_##name) params; static ret go_##name params { return fp_##name args; }
#define DECL_VOID(name, ret, params, args) static void (*fp_##name) params; static void go_##name params { fp_##name args; }
API(DECL, DECL_VOID)
#undef DECL
typedef cui_bridge_app *(*window_create_fn)(const cui_bridge_options *, const cui_bridge_window_options *, cui_bridge_status *);
typedef cui_bridge_status (*window_set_fn)(cui_bridge_app *, uint32_t);
typedef cui_bridge_status (*window_get_fn)(cui_bridge_app *, uint32_t *);
#if defined(CUI_GO_STATIC)
extern cui_bridge_app *cui_bridge_create_with_window_options(const cui_bridge_options *, const cui_bridge_window_options *, cui_bridge_status *) __attribute__((weak));
extern cui_bridge_status cui_bridge_set_window_visible(cui_bridge_app *, uint32_t) __attribute__((weak));
extern cui_bridge_status cui_bridge_get_window_visible(cui_bridge_app *, uint32_t *) __attribute__((weak));
#endif
static cui_bridge_app *go_create_window(const cui_bridge_options *o, uint32_t hidden, cui_bridge_status *status) {
 window_create_fn fn = NULL;
#if defined(CUI_GO_STATIC)
 if (!bridge_lib) fn = cui_bridge_create_with_window_options;
#endif
 if (bridge_lib) {
#if defined(_WIN32)
  FARPROC sym = GetProcAddress((HMODULE)bridge_lib, "cui_bridge_create_with_window_options");
#else
  void *sym = dlsym(bridge_lib, "cui_bridge_create_with_window_options");
#endif
  if (sym) memcpy(&fn, &sym, sizeof fn);
 }
 if (!fn) { *status = CUI_BRIDGE_BACKEND_UNAVAILABLE; return NULL; }
 cui_bridge_window_options w = {sizeof(w), 1, hidden};
 return fn(o, &w, status);
}
static cui_bridge_status go_window_visible(cui_bridge_app *app, uint32_t value, uint32_t *out) {
 window_set_fn set = NULL; window_get_fn get = NULL;
#if defined(CUI_GO_STATIC)
 if (!bridge_lib) { set = cui_bridge_set_window_visible; get = cui_bridge_get_window_visible; }
#endif
 if (bridge_lib) {
#if defined(_WIN32)
  FARPROC ss = GetProcAddress((HMODULE)bridge_lib, "cui_bridge_set_window_visible");
  FARPROC gs = GetProcAddress((HMODULE)bridge_lib, "cui_bridge_get_window_visible");
#else
  void *ss = dlsym(bridge_lib, "cui_bridge_set_window_visible");
  void *gs = dlsym(bridge_lib, "cui_bridge_get_window_visible");
#endif
  if (ss) memcpy(&set, &ss, sizeof set);
  if (gs) memcpy(&get, &gs, sizeof get);
 }
 if (out) return get ? get(app, out) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
 return set ? set(app, value) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
typedef cui_bridge_status (*run_after_fn)(void *);
typedef cui_bridge_status (*run_fn)(cui_bridge_app *, run_after_fn, void *);
extern int goBridgeAfterFrame(uintptr_t user);
#if defined(CUI_GO_STATIC)
extern uint32_t cui_bridge_notification_v1_size(void) __attribute__((weak));
extern uint32_t cui_bridge_notification_versions(void) __attribute__((weak));
extern cui_bridge_status cui_bridge_poll_notification_v1(cui_bridge_app *, uint32_t, cui_bridge_notification_v1 *, char *, uint32_t, uint32_t *) __attribute__((weak));
extern uint32_t cui_bridge_notification_value_payloads_v1(void) __attribute__((weak));
extern cui_bridge_status cui_bridge_poll_value_notification_v1(cui_bridge_app *, uint32_t, uint32_t, cui_bridge_notification_v1 *, char *, uint32_t, uint32_t *) __attribute__((weak));
extern cui_bridge_status cui_bridge_run(cui_bridge_app *, run_after_fn, void *) __attribute__((weak));
#endif
static cui_bridge_status go_after_frame(void *user) {
 return (cui_bridge_status)goBridgeAfterFrame((uintptr_t)user);
}
static cui_bridge_status go_run(cui_bridge_app *app, uintptr_t user) {
 run_fn runner = NULL;
#if defined(CUI_GO_STATIC)
 if (!bridge_lib) runner = cui_bridge_run;
#endif
 if (bridge_lib) {
#if defined(_WIN32)
  FARPROC symbol = GetProcAddress((HMODULE)bridge_lib, "cui_bridge_run");
#else
  void *symbol = dlsym(bridge_lib, "cui_bridge_run");
#endif
  if (symbol) memcpy(&runner, &symbol, sizeof runner);
 }
 if (!runner) return CUI_BRIDGE_BACKEND_UNAVAILABLE;
 return runner(app, go_after_frame, (void *)user);
}
typedef uint32_t (*notification_query_fn)(void);
typedef cui_bridge_status (*notification_poll_fn)(cui_bridge_app *, uint32_t,
    cui_bridge_notification_v1 *, char *, uint32_t, uint32_t *);
static cui_bridge_status go_notification_v1_setup(notification_poll_fn *out) {
 notification_query_fn size = NULL, versions = NULL;
 notification_poll_fn poll = NULL;
#if defined(CUI_GO_STATIC)
 if (!bridge_lib) {
  size = cui_bridge_notification_v1_size;
  versions = cui_bridge_notification_versions;
  poll = cui_bridge_poll_notification_v1;
 }
#endif
 if (bridge_lib) {
#if defined(_WIN32)
#define NOTIFY_LOAD(dst, name) do { FARPROC sym = GetProcAddress((HMODULE)bridge_lib, name); if (sym) memcpy(&dst, &sym, sizeof dst); } while (0)
#else
#define NOTIFY_LOAD(dst, name) do { void *sym = dlsym(bridge_lib, name); if (sym) memcpy(&dst, &sym, sizeof dst); } while (0)
#endif
  NOTIFY_LOAD(size, "cui_bridge_notification_v1_size");
  NOTIFY_LOAD(versions, "cui_bridge_notification_versions");
  NOTIFY_LOAD(poll, "cui_bridge_poll_notification_v1");
#undef NOTIFY_LOAD
 }
 if (!size || !versions || !poll || !(versions() & 1u))
  return CUI_BRIDGE_BACKEND_UNAVAILABLE;
 if (size() != sizeof(cui_bridge_notification_v1)) return CUI_BRIDGE_INVALID_ARGUMENT;
 if (out) *out = poll;
 return CUI_BRIDGE_OK;
}
static cui_bridge_status go_poll_notification_v1(cui_bridge_app *app,
    cui_bridge_notification_v1 *out, char *text, uint32_t capacity, uint32_t *required) {
 notification_poll_fn poll = NULL;
 cui_bridge_status code = go_notification_v1_setup(&poll);
 if (code != CUI_BRIDGE_OK) return code;
 return poll(app, (uint32_t)sizeof(*out), out, text, capacity, required);
}
typedef cui_bridge_status (*notification_value_poll_fn)(cui_bridge_app *, uint32_t, uint32_t,
    cui_bridge_notification_v1 *, char *, uint32_t, uint32_t *);
static cui_bridge_status go_value_notification_setup(uint32_t wanted, uint32_t required_mask,
    int allow_empty, notification_value_poll_fn *out_poll, uint32_t *enabled_out) {
 notification_query_fn size = NULL, versions = NULL, payloads = NULL;
 notification_value_poll_fn poll = NULL;
#if defined(CUI_GO_STATIC)
 if (!bridge_lib) {
  size = cui_bridge_notification_v1_size;
  versions = cui_bridge_notification_versions;
  poll = cui_bridge_poll_value_notification_v1;
  payloads = cui_bridge_notification_value_payloads_v1;
 }
#endif
 if (bridge_lib) {
#if defined(_WIN32)
#define NOTIFY_LOAD(dst, name) do { FARPROC sym = GetProcAddress((HMODULE)bridge_lib, name); if (sym) memcpy(&dst, &sym, sizeof dst); } while (0)
#else
#define NOTIFY_LOAD(dst, name) do { void *sym = dlsym(bridge_lib, name); if (sym) memcpy(&dst, &sym, sizeof dst); } while (0)
#endif
  NOTIFY_LOAD(size, "cui_bridge_notification_v1_size");
  NOTIFY_LOAD(versions, "cui_bridge_notification_versions");
  NOTIFY_LOAD(payloads, "cui_bridge_notification_value_payloads_v1");
  NOTIFY_LOAD(poll, "cui_bridge_poll_value_notification_v1");
#undef NOTIFY_LOAD
 }
 if (!size || !versions || !payloads || !poll || !(versions() & 1u))
  return CUI_BRIDGE_BACKEND_UNAVAILABLE;
 if (size() != sizeof(cui_bridge_notification_v1)) return CUI_BRIDGE_INVALID_ARGUMENT;
 uint32_t enabled = payloads() & wanted;
 if ((!allow_empty && !enabled) || (enabled & required_mask) != required_mask) return CUI_BRIDGE_BACKEND_UNAVAILABLE;
 *out_poll = poll;
 *enabled_out = enabled;
 return CUI_BRIDGE_OK;
}
static cui_bridge_status go_poll_value_notification_v1(cui_bridge_app *app,
    cui_bridge_notification_v1 *out, char *text, uint32_t capacity, uint32_t *required,
    uint32_t wanted, uint32_t required_mask, int allow_empty, uint32_t *enabled_out) {
 notification_value_poll_fn poll;
 cui_bridge_status status = go_value_notification_setup(wanted, required_mask, allow_empty, &poll, enabled_out);
 if (status != CUI_BRIDGE_OK) return status;
 return poll(app, (uint32_t)sizeof(*out), *enabled_out, out, text, capacity, required);
}
static double go_notification_scalar(const cui_bridge_notification_v1 *n) { return n->payload.scalar_value; }
static cui_bridge_node go_notification_selected(const cui_bridge_notification_v1 *n) { return n->payload.selected; }
static uint32_t go_notification_boolean(const cui_bridge_notification_v1 *n) { return n->payload.boolean_value; }
static cui_bridge_table_notification_v1 go_notification_table(const cui_bridge_notification_v1 *n) { return n->payload.table; }
static uint32_t go_notification_surface(const cui_bridge_notification_v1 *n) { return n->payload.surface_result; }
static cui_bridge_attachment_action_v1 go_notification_attachment(const cui_bridge_notification_v1 *n) {
 return n->payload.attachment_action;
}
static cui_bridge_dialog_action_notice_v1 go_notification_dialog_action(const cui_bridge_notification_v1 *n) {
 return n->payload.dialog_action;
}
static cui_bridge_dialog_close_notice_v1 go_notification_dialog_close(const cui_bridge_notification_v1 *n) {
 return n->payload.dialog_close;
}
static cui_bridge_combobox_notice_v1 go_notification_combobox(const cui_bridge_notification_v1 *n) {
 return n->payload.combobox;
}
static cui_bridge_menu_command_notice_v1 go_notification_menu_command(const cui_bridge_notification_v1 *n) {
 return n->payload.menu_command;
}
static cui_bridge_date go_notification_date(const cui_bridge_notification_v1 *n) { return n->payload.date; }
static cui_bridge_time go_notification_time(const cui_bridge_notification_v1 *n) { return n->payload.time; }
static uint32_t go_notification_color(const cui_bridge_notification_v1 *n) { return n->payload.color_rgba; }
static cui_bridge_command_notice_v1 go_notification_command(const cui_bridge_notification_v1 *n) {
 return n->payload.command;
}
static cui_bridge_tree_notice_v1 go_notification_tree(const cui_bridge_notification_v1 *n) {
    return n->payload.tree;
}
static cui_bridge_tree_activation_notice_v1 go_notification_tree_activation(const cui_bridge_notification_v1 *n) {
 return n->payload.tree_activation;
}
static cui_bridge_input_submit_notice_v1 go_notification_input_submit(const cui_bridge_notification_v1 *n) {
 return n->payload.input_submit;
}
static cui_bridge_disclosure_notice_v1 go_notification_disclosure(const cui_bridge_notification_v1 *n) {
 return n->payload.disclosure;
}
typedef struct {
 uint32_t event_index, previous_row, row;
 uint8_t reason, source, flags, reserved, previous_column, column, mode;
 uint8_t previous_direction, direction, area;
 uint16_t value_reserved;
} go_data_table_interaction_v1;

static go_data_table_interaction_v1 go_notification_data_table_interaction(const cui_bridge_notification_v1 *n) {
 const cui_bridge_data_table_interaction_v1 *p = &n->payload.data_table_interaction;
 go_data_table_interaction_v1 out = {
  .event_index = p->event_index, .reason = p->reason, .source = p->source,
  .flags = p->flags, .reserved = p->reserved,
 };
 switch (p->reason) {
 case CUI_BRIDGE_DATA_TABLE_SELECTION_V1:
  out.previous_row = p->value.selection.previous_row;
  out.row = p->value.selection.row;
  out.previous_column = p->value.selection.previous_column;
  out.column = p->value.selection.column;
  out.mode = p->value.selection.mode;
  out.value_reserved = p->value.selection.reserved;
  break;
 case CUI_BRIDGE_DATA_TABLE_SORT_V1:
  out.previous_column = p->value.sort.previous_column;
  out.column = p->value.sort.column;
  out.previous_direction = p->value.sort.previous_direction;
  out.direction = p->value.sort.direction;
  break;
 case CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1:
 case CUI_BRIDGE_DATA_TABLE_CONTEXT_V1:
  out.row = p->value.target.row;
  out.column = p->value.target.column;
  out.area = p->value.target.area;
  out.value_reserved = p->value.target.reserved;
  break;
 }
 return out;
}

static int go_value_notification_category_supported(uint32_t mask) {
 notification_value_poll_fn poll;
 uint32_t enabled;
 return go_value_notification_setup(mask, mask, 0, &poll, &enabled) == CUI_BRIDGE_OK;
}
static cui_bridge_status go_interaction_value_categories(uint32_t mask, uint32_t *enabled) {
 notification_value_poll_fn poll;
 return go_value_notification_setup(mask, 0, 1, &poll, enabled);
}
static int bridge_initialized;
_Static_assert(sizeof(cui_bridge_box_shadow_v1)==24, "shadow V1 layer size");
_Static_assert(sizeof(cui_bridge_box_shadows_v1)==224, "shadow V1 style size");
_Static_assert(offsetof(cui_bridge_box_shadows_v1,layers)==32, "shadow V1 layers offset");
_Static_assert(offsetof(cui_bridge_box_shadow_v1,rgba)==20, "shadow V1 color offset");
typedef uint32_t (*shadow_size_fn)(void);
typedef cui_bridge_status (*shadow_set_fn)(cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_box_shadows_v1 *);
typedef cui_bridge_status (*shadow_reset_fn)(cui_bridge_app *, cui_bridge_node);
typedef cui_bridge_status (*shadow_css_fn)(float,float,float,float,uint32_t,uint32_t,uint32_t,cui_bridge_box_shadow_v1 *);
typedef cui_bridge_status (*shadow_preset_fn)(uint32_t,float,float,float,float,uint32_t,cui_bridge_box_shadows_v1 *);
#if defined(CUI_GO_STATIC)
extern uint32_t cui_bridge_box_shadows_v1_size(void) __attribute__((weak));
extern cui_bridge_status cui_bridge_set_box_shadows_v1(cui_bridge_app *,cui_bridge_node,uint32_t,const cui_bridge_box_shadows_v1 *) __attribute__((weak));
extern cui_bridge_status cui_bridge_reset_box_shadows(cui_bridge_app *,cui_bridge_node) __attribute__((weak));
extern cui_bridge_status cui_bridge_box_shadow_from_css_v1(float,float,float,float,uint32_t,uint32_t,uint32_t,cui_bridge_box_shadow_v1 *) __attribute__((weak));
extern cui_bridge_status cui_bridge_shadow_preset_v1(uint32_t,float,float,float,float,uint32_t,cui_bridge_box_shadows_v1 *) __attribute__((weak));
#define SHADOW_STATIC(dst,name) if (!bridge_lib) dst=cui_bridge_##name
#else
#define SHADOW_STATIC(dst,name)
#endif
#if defined(_WIN32)
#define SHADOW_DYNAMIC(dst,name) do { if (bridge_lib) { FARPROC sym=GetProcAddress((HMODULE)bridge_lib,"cui_bridge_" #name); if(sym)memcpy(&dst,&sym,sizeof dst); } } while(0)
#else
#define SHADOW_DYNAMIC(dst,name) do { if (bridge_lib) { void *sym=dlsym(bridge_lib,"cui_bridge_" #name); if(sym)memcpy(&dst,&sym,sizeof dst); } } while(0)
#endif
#define SHADOW_RESOLVE(dst,name) do { SHADOW_STATIC(dst,name); SHADOW_DYNAMIC(dst,name); } while(0)
static cui_bridge_status go_shadow_ready(void) {
 shadow_size_fn size=NULL;SHADOW_RESOLVE(size,box_shadows_v1_size);
 return size && size()==sizeof(cui_bridge_box_shadows_v1) ? CUI_BRIDGE_OK : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_shadow_set(cui_bridge_app *a,cui_bridge_node n,const cui_bridge_box_shadows_v1 *v) {
 shadow_set_fn fn=NULL;SHADOW_RESOLVE(fn,set_box_shadows_v1);
 return fn && go_shadow_ready()==CUI_BRIDGE_OK ? fn(a,n,sizeof(*v),v) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_shadow_reset(cui_bridge_app *a,cui_bridge_node n) {
 shadow_reset_fn fn=NULL;SHADOW_RESOLVE(fn,reset_box_shadows);
 return fn && go_shadow_ready()==CUI_BRIDGE_OK ? fn(a,n) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_shadow_css(float x,float y,float radius,float spread,uint32_t rgba,uint32_t kind,cui_bridge_box_shadow_v1 *v) {
 shadow_css_fn fn=NULL;SHADOW_RESOLVE(fn,box_shadow_from_css_v1);
 return fn && go_shadow_ready()==CUI_BRIDGE_OK ? fn(x,y,radius,spread,rgba,kind,sizeof(*v),v) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_shadow_preset(uint32_t p,float tl,float tr,float bl,float br,cui_bridge_box_shadows_v1 *v) {
 shadow_preset_fn fn=NULL;SHADOW_RESOLVE(fn,shadow_preset_v1);
 return fn && go_shadow_ready()==CUI_BRIDGE_OK ? fn(p,tl,tr,bl,br,sizeof(*v),v) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
_Static_assert(sizeof(cui_bridge_shadow_target_v1)==16 && offsetof(cui_bridge_shadow_target_v1,role)==8,"part target V1");
_Static_assert(sizeof(cui_bridge_shadow_target_info_v1)==16 && offsetof(cui_bridge_shadow_target_info_v1,flags)==12,"part info V1");
typedef cui_bridge_status (*part_set_fn)(cui_bridge_app *,cui_bridge_node,uint32_t,const cui_bridge_shadow_target_v1 *,uint32_t,const cui_bridge_box_shadows_v1 *);
typedef cui_bridge_status (*part_reset_fn)(cui_bridge_app *,cui_bridge_node,uint32_t,const cui_bridge_shadow_target_v1 *);
typedef cui_bridge_status (*part_query_fn)(cui_bridge_app *,cui_bridge_node,uint32_t,const cui_bridge_shadow_target_v1 *,uint32_t,cui_bridge_shadow_target_info_v1 *);
#if defined(CUI_GO_STATIC)
extern cui_bridge_status cui_bridge_set_target_box_shadows_v1(cui_bridge_app *,cui_bridge_node,uint32_t,const cui_bridge_shadow_target_v1 *,uint32_t,const cui_bridge_box_shadows_v1 *) __attribute__((weak));
extern cui_bridge_status cui_bridge_reset_target_box_shadows_v1(cui_bridge_app *,cui_bridge_node,uint32_t,const cui_bridge_shadow_target_v1 *) __attribute__((weak));
extern cui_bridge_status cui_bridge_shadow_target_query_v1(cui_bridge_app *,cui_bridge_node,uint32_t,const cui_bridge_shadow_target_v1 *,uint32_t,cui_bridge_shadow_target_info_v1 *) __attribute__((weak));
#endif
static cui_bridge_status go_part_set(cui_bridge_app *a,cui_bridge_node n,uint32_t role,const cui_bridge_box_shadows_v1 *style) {
 part_set_fn fn=NULL;SHADOW_RESOLVE(fn,set_target_box_shadows_v1);cui_bridge_shadow_target_v1 target={16,1,role,0};
 return fn?fn(a,n,16,&target,224,style):CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_part_reset(cui_bridge_app *a,cui_bridge_node n,uint32_t role) {
 part_reset_fn fn=NULL;SHADOW_RESOLVE(fn,reset_target_box_shadows_v1);cui_bridge_shadow_target_v1 target={16,1,role,0};
 return fn?fn(a,n,16,&target):CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_part_query(cui_bridge_app *a,cui_bridge_node n,uint32_t role,cui_bridge_shadow_target_info_v1 *out) {
 part_query_fn fn=NULL;SHADOW_RESOLVE(fn,shadow_target_query_v1);cui_bridge_shadow_target_v1 target={16,1,role,0};
 return fn?fn(a,n,16,&target,16,out):CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
#undef SHADOW_RESOLVE
#undef SHADOW_DYNAMIC
#undef SHADOW_STATIC

#include "skeleton_presentation_ffi.h"
#include "spinner_presentation_ffi.h"
#include "icon_resources_ffi.h"
#include "icon_badge_ffi.h"

typedef cui_bridge_status (*data_table_keyed_fn)(cui_bridge_app *, cui_bridge_node,
 const char *const *, uint32_t, const char *const *, const uint32_t *, uint32_t);
static data_table_keyed_fn table_keyed;
static struct {
 uint32_t (*maximum)(void);
 cui_bridge_status (*set)(cui_bridge_app *, cui_bridge_node, const char *const *,
                          uint32_t, const char *const *, const uint32_t *, uint32_t, uint32_t);
} table_capacity;

_Static_assert(sizeof(cui_bridge_data_table_load_more_v1) == 32, "DataTable paging V1 wire size");
static struct {
 uint32_t (*size)(void);
 cui_bridge_status (*configure)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t);
 cui_bridge_status (*poll)(cui_bridge_app *, cui_bridge_node, uint32_t,
                          cui_bridge_data_table_load_more_v1 *);
} table_paging;
static int table_paging_supported;

static void go_load_optional_symbol(void *destination, size_t size, const char *name) {
#if defined(_WIN32)
 FARPROC symbol = GetProcAddress((HMODULE)bridge_lib, name);
#else
 void *symbol = dlsym(bridge_lib, name);
#endif
 if (symbol && sizeof symbol == size)
  memcpy(destination, &symbol, size);
}
typedef cui_bridge_status (*tree_row_activation_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);
static tree_row_activation_fn go_tree_row_activation_setter(void) {
 tree_row_activation_fn set = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&set, sizeof set, "cui_bridge_tree_set_row_activation_v1");
#if defined(CUI_GO_STATIC)
 else
  set = cui_bridge_tree_set_row_activation_v1;
#endif
 return set && go_value_notification_category_supported(CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1)
     ? set : NULL;
}
static int go_tree_row_activation_supported(void) { return go_tree_row_activation_setter() != NULL; }
static cui_bridge_status go_tree_row_activation(cui_bridge_app *app, cui_bridge_node tree, uint32_t enabled) {
 tree_row_activation_fn set = go_tree_row_activation_setter();
 return set ? set(app, tree, enabled) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
typedef struct {
 uint32_t event_index, previous_index, index;
 float previous_width, width;
 uint8_t reason, source, flags, column;
} go_data_table_geometry_v1;

static go_data_table_geometry_v1 go_notification_data_table_geometry(const cui_bridge_notification_v1 *n) {
 const cui_bridge_data_table_geometry_v1 *p = &n->payload.data_table_geometry;
 go_data_table_geometry_v1 out = {
  .event_index = p->event_index, .reason = p->reason, .source = p->source,
  .flags = p->flags, .column = p->column,
 };
 if (p->reason == CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1) {
  out.previous_width = p->value.resize.previous_width;
  out.width = p->value.resize.width;
 } else if (p->reason == CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1) {
  out.previous_index = p->value.move.previous_index;
  out.index = p->value.move.index;
 }
 return out;
}
typedef cui_bridge_status (*data_table_configure_columns_fn)(
 cui_bridge_app *, cui_bridge_node, const cui_bridge_data_table_column_layout_v1 *, uint32_t, uint32_t);
typedef cui_bridge_status (*data_table_get_column_layout_fn)(
 cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, cui_bridge_data_table_column_layout_v1 *, uint32_t *);
typedef cui_bridge_status (*data_table_set_uint32_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);
typedef struct {
 data_table_configure_columns_fn configure;
 data_table_get_column_layout_fn get;
} go_data_table_columns_api;

static go_data_table_columns_api go_data_table_columns(void) {
 go_data_table_columns_api api = {0};
 if (bridge_lib) {
  go_load_optional_symbol(&api.configure, sizeof api.configure, "cui_bridge_data_table_configure_columns_v1");
  go_load_optional_symbol(&api.get, sizeof api.get, "cui_bridge_data_table_get_column_layout_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  api.configure = cui_bridge_data_table_configure_columns_v1;
  api.get = cui_bridge_data_table_get_column_layout_v1;
 }
#endif
 return api;
}
static int go_data_table_columns_supported(void) {
 go_data_table_columns_api api = go_data_table_columns();
 return api.configure && api.get;
}
static cui_bridge_status go_configure_table_columns(
 cui_bridge_app *app, cui_bridge_node table, const cui_bridge_data_table_column_layout_v1 *columns, uint32_t count) {
 go_data_table_columns_api api = go_data_table_columns();
 return api.configure && api.get
     ? api.configure(app, table, columns, count, sizeof *columns)
     : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_get_table_column_layout(
 cui_bridge_app *app, cui_bridge_node table, uint32_t source, cui_bridge_data_table_column_layout_v1 *out, uint32_t *display) {
 go_data_table_columns_api api = go_data_table_columns();
 return api.configure && api.get
     ? api.get(app, table, source, sizeof *out, out, display)
     : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static data_table_set_uint32_fn go_data_table_column_event_setter(void) {
 data_table_set_uint32_fn set = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&set, sizeof set, "cui_bridge_data_table_set_column_events_v1");
#if defined(CUI_GO_STATIC)
 else
  set = cui_bridge_data_table_set_column_events_v1;
#endif
 return set && go_value_notification_category_supported(CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1)
     ? set : NULL;
}
static int go_data_table_column_events_supported(void) { return go_data_table_column_event_setter() != NULL; }
static cui_bridge_status go_set_data_table_column_events(cui_bridge_app *app, cui_bridge_node table, uint32_t enabled) {
 data_table_set_uint32_fn set = go_data_table_column_event_setter();
 return set ? set(app, table, enabled) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
typedef cui_bridge_status (*data_table_get_pinned_count_fn)(cui_bridge_app *, cui_bridge_node, uint32_t *);
typedef struct {
 data_table_set_uint32_fn set;
 data_table_get_pinned_count_fn get;
} go_column_pinning_api;

static go_column_pinning_api go_column_pinning(void) {
 go_column_pinning_api api = {0};
 if (bridge_lib) {
  go_load_optional_symbol(&api.set, sizeof api.set, "cui_bridge_data_table_set_pinned_column_count_v1");
  go_load_optional_symbol(&api.get, sizeof api.get, "cui_bridge_data_table_get_pinned_column_count_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  api.set = cui_bridge_data_table_set_pinned_column_count_v1;
  api.get = cui_bridge_data_table_get_pinned_column_count_v1;
 }
#endif
 return api;
}

static int go_column_pinning_supported(void) {
 go_column_pinning_api api = go_column_pinning();
 return api.set && api.get;
}
static cui_bridge_status go_pin_table_columns(cui_bridge_app *app, cui_bridge_node table, uint32_t count) {
 go_column_pinning_api api = go_column_pinning();
 return api.set && api.get ? api.set(app, table, count) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_pinned_column_count(cui_bridge_app *app, cui_bridge_node table, uint32_t *count) {
 go_column_pinning_api api = go_column_pinning();
 return api.set && api.get ? api.get(app, table, count) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static data_table_set_uint32_fn go_table_loading_setter(void) {
 data_table_set_uint32_fn set = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&set, sizeof set, "cui_bridge_data_table_set_loading_v1");
#if defined(CUI_GO_STATIC)
 else
  set = cui_bridge_data_table_set_loading_v1;
#endif
 return set;
}
static int go_table_loading_supported(void) { return go_table_loading_setter() != NULL; }
static cui_bridge_status go_set_table_loading(cui_bridge_app *app, cui_bridge_node table, uint32_t loading) {
 data_table_set_uint32_fn set = go_table_loading_setter();
 return set ? set(app, table, loading) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

typedef cui_bridge_status (*data_table_create_content_fn)(
 cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, const char *, cui_bridge_node *);
static data_table_create_content_fn go_table_content_factory(void) {
 data_table_create_content_fn create = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&create, sizeof create, "cui_bridge_data_table_content_create_v1");
#if defined(CUI_GO_STATIC)
 else
  create = cui_bridge_data_table_content_create_v1;
#endif
 return create;
}
static int go_table_content_supported(void) { return go_table_content_factory() != NULL; }
static cui_bridge_status go_create_table_content(cui_bridge_app *app, cui_bridge_node table,
 uint32_t row, uint32_t column, const char *key, cui_bridge_node *out) {
 data_table_create_content_fn create = go_table_content_factory();
 return create ? create(app, table, row, column, key, out) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

typedef cui_bridge_status (*data_table_configure_row_headers_fn)(
 cui_bridge_app *, cui_bridge_node, uint32_t, float);
typedef cui_bridge_status (*data_table_row_header_bounds_fn)(
 cui_bridge_app *, cui_bridge_node, uint32_t, cui_bridge_rect *);
typedef struct {
 data_table_configure_row_headers_fn configure;
 data_table_row_header_bounds_fn bounds;
} go_row_header_layout_api;

static go_row_header_layout_api go_row_header_layout(void) {
 go_row_header_layout_api api = {0};
 if (bridge_lib) {
  go_load_optional_symbol(&api.configure, sizeof api.configure, "cui_bridge_data_table_configure_row_headers_v1");
  go_load_optional_symbol(&api.bounds, sizeof api.bounds, "cui_bridge_data_table_row_header_bounds_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  api.configure = cui_bridge_data_table_configure_row_headers_v1;
  api.bounds = cui_bridge_data_table_row_header_bounds_v1;
 }
#endif
 return api;
}

static int go_row_header_layout_supported(void) {
 go_row_header_layout_api api = go_row_header_layout();
 return api.configure && api.bounds;
}

static cui_bridge_status go_configure_table_row_headers(
 cui_bridge_app *app, cui_bridge_node table, uint32_t enabled, float width) {
 go_row_header_layout_api api = go_row_header_layout();
 return api.configure && api.bounds ? api.configure(app, table, enabled, width) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_status go_table_row_header_bounds(
 cui_bridge_app *app, cui_bridge_node table, uint32_t key, cui_bridge_rect *out) {
 go_row_header_layout_api api = go_row_header_layout();
 return api.configure && api.bounds ? api.bounds(app, table, key, out) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static data_table_set_uint32_fn go_row_header_event_setter(void) {
 data_table_set_uint32_fn set = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&set, sizeof set, "cui_bridge_data_table_set_row_header_events_v1");
#if defined(CUI_GO_STATIC)
 else
  set = cui_bridge_data_table_set_row_header_events_v1;
#endif
 return set && go_value_notification_category_supported(CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1)
     ? set : NULL;
}

static int go_row_header_events_supported(void) { return go_row_header_event_setter() != NULL; }
static cui_bridge_status go_set_row_header_events(cui_bridge_app *app, cui_bridge_node table, uint32_t enabled) {
 data_table_set_uint32_fn set = go_row_header_event_setter();
 return set ? set(app, table, enabled) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_data_table_row_header_notice_v1 go_notification_row_header(
 const cui_bridge_notification_v1 *event) {
 return event->payload.data_table_row_header;
}

typedef cui_bridge_status (*data_table_interaction_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);
static data_table_interaction_fn go_data_table_interaction_setter(void) {
 data_table_interaction_fn set = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&set, sizeof set, "cui_bridge_data_table_set_interactions_v1");
#if defined(CUI_GO_STATIC)
 else
  set = cui_bridge_data_table_set_interactions_v1;
#endif
 return set && go_value_notification_category_supported(CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1)
     ? set : NULL;
}
static int go_data_table_interactions_supported(void) { return go_data_table_interaction_setter() != NULL; }
static cui_bridge_status go_set_data_table_interactions(cui_bridge_app *app, cui_bridge_node table, uint32_t enabled) {
 data_table_interaction_fn set = go_data_table_interaction_setter();
 return set ? set(app, table, enabled) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
typedef cui_bridge_status (*input_submit_fn)(cui_bridge_app *, cui_bridge_node, uint32_t);
static input_submit_fn go_input_submit_setter(void) {
 input_submit_fn set = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&set, sizeof set, "cui_bridge_input_set_submit_notifications_v1");
#if defined(CUI_GO_STATIC)
 else
  set = cui_bridge_input_set_submit_notifications_v1;
#endif
 return set && go_value_notification_category_supported(CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1)
     ? set : NULL;
}
static int go_input_submit_supported(void) { return go_input_submit_setter() != NULL; }
static cui_bridge_status go_input_submit(cui_bridge_app *app, cui_bridge_node field, uint32_t enabled) {
 input_submit_fn set = go_input_submit_setter();
 return set ? set(app, field, enabled) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
typedef cui_bridge_status (*edit_shortcuts_fn)(cui_bridge_app *, cui_bridge_node,
                                               const cui_bridge_key_chord_v1 *, uint32_t);
static edit_shortcuts_fn go_edit_shortcuts_setter(void) {
 edit_shortcuts_fn set = NULL;
 if (bridge_lib)
  go_load_optional_symbol(&set, sizeof set, "cui_bridge_set_suppressed_edit_keys_v1");
#if defined(CUI_GO_STATIC)
 else
  set = cui_bridge_set_suppressed_edit_keys_v1;
#endif
 return set;
}
static int go_edit_shortcuts_supported(void) { return go_edit_shortcuts_setter() != NULL; }
static cui_bridge_status go_set_suppressed_edit_keys(cui_bridge_app *app, cui_bridge_node node,
                                                     const cui_bridge_key_chord_v1 *keys, uint32_t count) {
 edit_shortcuts_fn set = go_edit_shortcuts_setter();
 return set ? set(app, node, keys, count) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

#include "spinner_icon_ffi.h"

#include "pagination_ffi.h"
#include "rating_ffi.h"

// Optional symbol: admission of older providers remains unchanged.
#if defined(CUI_GO_STATIC)
extern cui_bridge_status cui_bridge_set_stepper_fill(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, float, float);
#pragma weak cui_bridge_set_stepper_fill
#endif
static cui_bridge_status (*stepper_fill_set)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, float, float);
static void go_stepper_fill_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&stepper_fill_set, sizeof stepper_fill_set, "cui_bridge_set_stepper_fill");
 }
#if defined(CUI_GO_STATIC)
 else { stepper_fill_set = cui_bridge_set_stepper_fill; }
#endif
}
static int go_stepper_fill_supported(void) { return stepper_fill_set != NULL; }
static cui_bridge_status go_stepper_fill(cui_bridge_app *a, cui_bridge_node n, uint32_t vertical, uint32_t density, float width, float height) {
 return stepper_fill_set ? stepper_fill_set(a,n,vertical,density,width,height) : CUI_BRIDGE_INVALID_ARGUMENT;
}

// Optional symbol: admission of older providers remains unchanged.
#if defined(CUI_GO_STATIC)
extern cui_bridge_status cui_bridge_set_stepper_wrapped_fill_v1(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, float, float);
#pragma weak cui_bridge_set_stepper_wrapped_fill_v1
#endif
static cui_bridge_status (*stepper_wrapped_fill_set)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, float, float);
static void go_stepper_wrapped_fill_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&stepper_wrapped_fill_set, sizeof stepper_wrapped_fill_set, "cui_bridge_set_stepper_wrapped_fill_v1");
 }
#if defined(CUI_GO_STATIC)
 else { stepper_wrapped_fill_set = cui_bridge_set_stepper_wrapped_fill_v1; }
#endif
}
static int go_stepper_wrapped_fill_supported(void) { return stepper_wrapped_fill_set != NULL; }
static cui_bridge_status go_stepper_wrapped_fill(cui_bridge_app *a, cui_bridge_node n, uint32_t vertical, uint32_t density, float width, float height) {
 return stepper_wrapped_fill_set ? stepper_wrapped_fill_set(a,n,vertical,density,width,height) : CUI_BRIDGE_INVALID_ARGUMENT;
}

// Optional symbol: admission of older providers remains unchanged.
#if defined(CUI_GO_STATIC)
extern cui_bridge_status cui_bridge_set_stepper_centered_fill_v1(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, float, float);
#pragma weak cui_bridge_set_stepper_centered_fill_v1
#endif
static cui_bridge_status (*stepper_centered_fill_set)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t, float, float);
static void go_stepper_centered_fill_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&stepper_centered_fill_set, sizeof stepper_centered_fill_set, "cui_bridge_set_stepper_centered_fill_v1");
 }
#if defined(CUI_GO_STATIC)
 else { stepper_centered_fill_set = cui_bridge_set_stepper_centered_fill_v1; }
#endif
}
static int go_stepper_centered_fill_supported(void) { return stepper_centered_fill_set != NULL; }
static cui_bridge_status go_stepper_centered_fill(cui_bridge_app *a, cui_bridge_node n, uint32_t vertical, uint32_t density, float width, float height) {
 return stepper_centered_fill_set ? stepper_centered_fill_set(a,n,vertical,density,width,height) : CUI_BRIDGE_INVALID_ARGUMENT;
}


#if defined(CUI_GO_STATIC)
#pragma weak cui_bridge_popover_configure_v1
#pragma weak cui_bridge_queue_pointer_button_v1
#endif
static cui_bridge_status (*popover_configure)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                              const cui_bridge_popover_config_v1 *);
static cui_bridge_status (*pointer_button)(cui_bridge_app *, cui_bridge_pointer_phase,
                                           cui_bridge_pointer_button, float, float);
static void go_popover_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&popover_configure, sizeof popover_configure,
                          "cui_bridge_popover_configure_v1");
  go_load_optional_symbol(&pointer_button, sizeof pointer_button,
                          "cui_bridge_queue_pointer_button_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  popover_configure = cui_bridge_popover_configure_v1;
  pointer_button = cui_bridge_queue_pointer_button_v1;
 }
#endif
}
static int go_popover_supported(void) { return popover_configure != NULL; }
static int go_pointer_button_supported(void) { return pointer_button != NULL; }
static cui_bridge_status go_queue_pointer_button(cui_bridge_app *app, cui_bridge_pointer_phase p,
                                                 cui_bridge_pointer_button button, float x, float y) {
 return pointer_button ? pointer_button(app, p, button, x, y) : CUI_BRIDGE_INVALID_STATE;
}
static cui_bridge_status go_popover_configure(cui_bridge_app *app, cui_bridge_node node,
                                              const cui_bridge_popover_config_v1 *config) {
 return popover_configure
  ? popover_configure(app, node, config ? sizeof(*config) : 0, config)
  : CUI_BRIDGE_INVALID_STATE;
}

static cui_bridge_status (*input_configure)(cui_bridge_app *, cui_bridge_node,
                                           const cui_bridge_input_layout_v1 *);
static cui_bridge_status (*input_placeholder)(cui_bridge_app *, cui_bridge_node, const char *);
static void go_input_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&input_configure, sizeof input_configure,
                          "cui_bridge_input_configure_layout_v1");
  go_load_optional_symbol(&input_placeholder, sizeof input_placeholder,
                          "cui_bridge_input_set_placeholder_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  input_configure = cui_bridge_input_configure_layout_v1;
  input_placeholder = cui_bridge_input_set_placeholder_v1;
 }
#endif
}
static int go_input_layout_supported(void) { return input_configure && input_placeholder; }
static cui_bridge_status go_input_configure(cui_bridge_app *app, cui_bridge_node node,
                                            const cui_bridge_input_layout_v1 *layout) {
 return go_input_layout_supported() ? input_configure(app, node, layout)
                                     : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}
static cui_bridge_status go_input_placeholder(cui_bridge_app *app, cui_bridge_node node,
                                              const char *text) {
 return go_input_layout_supported() ? input_placeholder(app, node, text)
                                     : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_status (*textarea_configure)(cui_bridge_app *, cui_bridge_node,
                                              const cui_bridge_textarea_layout_v1 *);
static void go_textarea_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&textarea_configure, sizeof textarea_configure,
                          "cui_bridge_textarea_configure_layout_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  textarea_configure = cui_bridge_textarea_configure_layout_v1;
 }
#endif
}
static int go_textarea_layout_supported(void) { return textarea_configure != NULL; }
static cui_bridge_status go_textarea_configure(cui_bridge_app *app, cui_bridge_node node,
                                               const cui_bridge_textarea_layout_v1 *layout) {
 return textarea_configure ? textarea_configure(app, node, layout) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

#if defined(CUI_GO_STATIC)
#pragma weak cui_bridge_dialog_configure_v1
#pragma weak cui_bridge_dialog_slot_create_v1
#pragma weak cui_bridge_dialog_set_action_v1
#endif
static cui_bridge_status (*dialog_configure)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                            const cui_bridge_dialog_config_v1 *);
static cui_bridge_status (*dialog_slot_create)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                              const char *, cui_bridge_node *);
static cui_bridge_status (*dialog_action_set)(cui_bridge_app *, cui_bridge_node, uint32_t);
static void go_dialog_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&dialog_configure, sizeof dialog_configure, "cui_bridge_dialog_configure_v1");
  go_load_optional_symbol(&dialog_slot_create, sizeof dialog_slot_create, "cui_bridge_dialog_slot_create_v1");
  go_load_optional_symbol(&dialog_action_set, sizeof dialog_action_set, "cui_bridge_dialog_set_action_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  dialog_configure = cui_bridge_dialog_configure_v1;
  dialog_slot_create = cui_bridge_dialog_slot_create_v1;
  dialog_action_set = cui_bridge_dialog_set_action_v1;
 }
#endif
}
static int go_dialog_supported(void) { return dialog_configure && dialog_slot_create && dialog_action_set; }
static cui_bridge_status go_dialog_configure(cui_bridge_app *app, cui_bridge_node node,
                                             const cui_bridge_dialog_config_v1 *config) {
 return dialog_configure(app, node, config ? sizeof(*config) : 0, config);
}
static cui_bridge_status go_dialog_slot_create(cui_bridge_app *app, cui_bridge_node node,
                                               uint32_t role, const char *key, cui_bridge_node *out) {
 return dialog_slot_create(app, node, role, key, out);
}
static cui_bridge_status go_dialog_set_action(cui_bridge_app *app, cui_bridge_node node, uint32_t action) {
 return dialog_action_set(app, node, action);
}

static cui_bridge_status (*radio_tooltip_set)(cui_bridge_app *, cui_bridge_node, const char *, uint32_t);
static void go_radio_tooltip_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&radio_tooltip_set, sizeof radio_tooltip_set,
                          "cui_bridge_radio_set_tooltip_v1");
 }
#if defined(CUI_GO_STATIC)
 else { radio_tooltip_set = cui_bridge_radio_set_tooltip_v1; }
#endif
}
static int go_radio_tooltip_supported(void) { return radio_tooltip_set != NULL; }
static cui_bridge_status go_set_radio_tooltip(cui_bridge_app *app, cui_bridge_node node,
                                               const char *text, uint32_t delay) {
 return radio_tooltip_set ? radio_tooltip_set(app, node, text, delay)
                         : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_status (*radio_paint_set)(cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_radio_paint_v1 *);
static void go_radio_paint_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&radio_paint_set, sizeof radio_paint_set, "cui_bridge_radio_set_paint_v1");
 }
#if defined(CUI_GO_STATIC)
 else { radio_paint_set = cui_bridge_radio_set_paint_v1; }
#endif
}
static int go_radio_paint_supported(void) { return radio_paint_set != NULL; }
static cui_bridge_status go_set_radio_paint(cui_bridge_app *app, cui_bridge_node node,
                                           uint32_t layer, const cui_bridge_radio_paint_v1 *paint) {
 return radio_paint_set ? radio_paint_set(app, node, layer, paint) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_status (*responsive_notifications_set)(cui_bridge_app *, uint32_t);
static void go_responsive_notifications_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&responsive_notifications_set, sizeof responsive_notifications_set,
                          "cui_bridge_set_responsive_notifications_v1");
 }
#if defined(CUI_GO_STATIC)
 else { responsive_notifications_set = cui_bridge_set_responsive_notifications_v1; }
#endif
}
static int go_responsive_notifications_supported(void) { return responsive_notifications_set != NULL; }
static cui_bridge_status go_set_responsive_notifications(cui_bridge_app *app, uint32_t enabled) {
 return responsive_notifications_set ? responsive_notifications_set(app, enabled)
                                     : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_status (*radio_motion_set)(cui_bridge_app *, cui_bridge_node, uint32_t);

static cui_bridge_status (*radio_content_set)(cui_bridge_app *, cui_bridge_node, uint32_t);
static void go_radio_content_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&radio_content_set, sizeof radio_content_set,
                          "cui_bridge_radio_item_set_content_v1");
 }
#if defined(CUI_GO_STATIC)
 else { radio_content_set = cui_bridge_radio_item_set_content_v1; }
#endif
}
static int go_radio_content_supported(void) { return radio_content_set != NULL; }
static cui_bridge_status go_set_radio_content(cui_bridge_app *app, cui_bridge_node node,
                                              uint32_t enabled) {
 return radio_content_set ? radio_content_set(app, node, enabled)
                          : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_status (*radio_tab_index_set)(cui_bridge_app *, cui_bridge_node, uint32_t, int32_t);
static void go_radio_tab_index_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&radio_tab_index_set, sizeof radio_tab_index_set,
                         "cui_bridge_radio_set_tab_index_v1");
 }
#if defined(CUI_GO_STATIC)
 else { radio_tab_index_set = cui_bridge_radio_set_tab_index_v1; }
#endif
}
static int go_radio_tab_index_supported(void) { return radio_tab_index_set != NULL; }
static cui_bridge_status go_set_radio_tab_index(cui_bridge_app *app, cui_bridge_node node,
                                                uint32_t enabled, int32_t index) {
 return radio_tab_index_set ? radio_tab_index_set(app, node, enabled, index)
                            : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static void go_radio_motion_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&radio_motion_set, sizeof radio_motion_set,
                          "cui_bridge_radio_set_motion_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  radio_motion_set = cui_bridge_radio_set_motion_v1;
 }
#endif
}

static int go_radio_motion_supported(void) {
 return radio_motion_set != NULL;
}

static cui_bridge_status go_set_radio_motion(cui_bridge_app *app, cui_bridge_node node,
                                             uint32_t enabled) {
 return radio_motion_set ? radio_motion_set(app, node, enabled)
                         : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static void go_data_table_initialize(void) {
 if (!bridge_lib) {
#if defined(CUI_GO_STATIC)
  table_keyed = cui_bridge_data_table_set_keyed;
  table_capacity.maximum = cui_bridge_data_table_max_row_capacity_v1;
  table_capacity.set = cui_bridge_data_table_set_keyed_capacity_v1;
  table_paging.size = cui_bridge_data_table_load_more_size_v1;
  table_paging.configure = cui_bridge_data_table_configure_load_more_v1;
  table_paging.poll = cui_bridge_data_table_poll_load_more_v1;
#endif
 } else {
  go_load_optional_symbol(&table_keyed, sizeof table_keyed, "cui_bridge_data_table_set_keyed");
  go_load_optional_symbol(&table_capacity.maximum, sizeof table_capacity.maximum,
                            "cui_bridge_data_table_max_row_capacity_v1");
  go_load_optional_symbol(&table_capacity.set, sizeof table_capacity.set,
                            "cui_bridge_data_table_set_keyed_capacity_v1");
  go_load_optional_symbol(&table_paging.size, sizeof table_paging.size,
                            "cui_bridge_data_table_load_more_size_v1");
  go_load_optional_symbol(&table_paging.configure, sizeof table_paging.configure,
                            "cui_bridge_data_table_configure_load_more_v1");
  go_load_optional_symbol(&table_paging.poll, sizeof table_paging.poll,
                            "cui_bridge_data_table_poll_load_more_v1");
 }
 table_paging_supported = table_paging.size && table_paging.configure && table_paging.poll &&
                          table_paging.size() == sizeof(cui_bridge_data_table_load_more_v1);
}

static int go_data_table_keyed_supported(void) {
 return table_keyed != NULL;
}

static cui_bridge_status go_data_table_set_keyed(cui_bridge_app *app, cui_bridge_node node,
 const char *const *headers, uint32_t columns, const char *const *cells,
 const uint32_t *row_keys, uint32_t rows) {
 return table_keyed ? table_keyed(app, node, headers, columns, cells, row_keys, rows)
                    : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static uint32_t go_data_table_max_row_capacity(void) {
 return table_capacity.maximum && table_capacity.set ? table_capacity.maximum() : 0;
}

static cui_bridge_status go_data_table_set_keyed_capacity(cui_bridge_app *app,
 cui_bridge_node node, const char *const *headers, uint32_t columns, const char *const *cells,
 const uint32_t *row_keys, uint32_t rows, uint32_t capacity) {
 return table_capacity.maximum && table_capacity.set
        ? table_capacity.set(app, node, headers, columns, cells, row_keys, rows, capacity)
        : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static int go_data_table_paging_supported(void) {
 return table_paging_supported;
}

static cui_bridge_status go_data_table_configure_load_more(cui_bridge_app *app,
 cui_bridge_node node, uint32_t enabled, uint32_t threshold) {
 return table_paging_supported ? table_paging.configure(app, node, enabled, threshold)
                               : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static cui_bridge_status go_data_table_poll_load_more(cui_bridge_app *app,
 cui_bridge_node node, cui_bridge_data_table_load_more_v1 *out) {
 return table_paging_supported ? table_paging.poll(app, node, sizeof(*out), out)
                               : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

static struct {
 cui_bridge_status (*set_rows)(cui_bridge_app *, cui_bridge_node, uint32_t,
                               const cui_bridge_virtual_list_row_v1 *, uint32_t);
 cui_bridge_status (*preserve_anchor)(cui_bridge_app *, cui_bridge_node, uint32_t);
 cui_bridge_status (*set_axis)(cui_bridge_app *, cui_bridge_node, uint32_t);
} virtual_list_api;

static void go_virtual_list_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&virtual_list_api.set_axis, sizeof virtual_list_api.set_axis,
                          "cui_bridge_virtual_list_set_axis_v1");
  go_load_optional_symbol(&virtual_list_api.set_rows, sizeof virtual_list_api.set_rows,
                          "cui_bridge_virtual_list_set_rows_v1");
  go_load_optional_symbol(&virtual_list_api.preserve_anchor, sizeof virtual_list_api.preserve_anchor,
                          "cui_bridge_virtual_list_preserve_anchor_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  virtual_list_api.set_axis = cui_bridge_virtual_list_set_axis_v1;
  virtual_list_api.set_rows = cui_bridge_virtual_list_set_rows_v1;
  virtual_list_api.preserve_anchor = cui_bridge_virtual_list_preserve_anchor_v1;
 }
#endif
}

static int go_virtual_list_axis_supported(void) { return virtual_list_api.set_axis != NULL; }
static cui_bridge_status go_virtual_list_set_axis(cui_bridge_app *app, cui_bridge_node list, uint32_t axis) {
 return virtual_list_api.set_axis(app, list, axis);
}

static int go_virtual_list_rows_supported(void) {
 return virtual_list_api.set_rows && virtual_list_api.preserve_anchor;
}

static cui_bridge_status go_virtual_list_set_rows(cui_bridge_app *app, cui_bridge_node list,
 const cui_bridge_virtual_list_row_v1 *rows, uint32_t count) {
 return virtual_list_api.set_rows(app, list, sizeof *rows, rows, count);
}

static cui_bridge_status go_virtual_list_preserve_anchor(cui_bridge_app *app,
 cui_bridge_node list, uint32_t enabled) {
 return virtual_list_api.preserve_anchor(app, list, enabled);
}

static cui_bridge_status (*disclosure_configure)(cui_bridge_app *, cui_bridge_node,
 const cui_bridge_disclosure_config_v1 *);
static cui_bridge_status (*disclosure_style)(cui_bridge_app *, cui_bridge_node,
 const cui_bridge_disclosure_trigger_style_v1 *);
static cui_bridge_status (*disclosure_heading)(cui_bridge_app *, cui_bridge_node, uint32_t,
 const cui_bridge_disclosure_heading_v1 *);
static cui_bridge_status (*disclosure_title)(cui_bridge_app *, cui_bridge_node, uint32_t,
 const cui_bridge_disclosure_heading_v1 *);
static cui_bridge_status (*disclosure_divider)(cui_bridge_app *, cui_bridge_node,
 const cui_bridge_disclosure_divider_v1 *);
static void go_disclosure_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&disclosure_configure, sizeof disclosure_configure,
                          "cui_bridge_disclosure_configure_v1");
  go_load_optional_symbol(&disclosure_style, sizeof disclosure_style,
                          "cui_bridge_disclosure_set_trigger_style_v1");
  go_load_optional_symbol(&disclosure_heading, sizeof disclosure_heading,
                          "cui_bridge_disclosure_set_heading_v1");
  go_load_optional_symbol(&disclosure_title, sizeof disclosure_title,
                          "cui_bridge_disclosure_set_title_state_v1");
  go_load_optional_symbol(&disclosure_divider, sizeof disclosure_divider,
                          "cui_bridge_disclosure_set_divider_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  disclosure_configure = cui_bridge_disclosure_configure_v1;
  disclosure_style = cui_bridge_disclosure_set_trigger_style_v1;
  disclosure_heading = cui_bridge_disclosure_set_heading_v1;
  disclosure_title = cui_bridge_disclosure_set_title_state_v1;
  disclosure_divider = cui_bridge_disclosure_set_divider_v1;
 }
#endif
}
static int go_disclosure_supported(void) { return disclosure_configure && disclosure_style; }
static int go_disclosure_heading_supported(void) { return disclosure_heading != NULL; }
static int go_disclosure_title_supported(void) { return disclosure_title != NULL; }
static int go_disclosure_divider_supported(void) { return disclosure_divider != NULL; }
static cui_bridge_status go_disclosure_configure(cui_bridge_app *app, cui_bridge_node node,
 const cui_bridge_disclosure_config_v1 *config) { return disclosure_configure(app, node, config); }
static cui_bridge_status go_disclosure_style(cui_bridge_app *app, cui_bridge_node node,
 const cui_bridge_disclosure_trigger_style_v1 *style) { return disclosure_style(app, node, style); }
static cui_bridge_status go_disclosure_heading(cui_bridge_app *app, cui_bridge_node node,
 uint32_t layer, const cui_bridge_disclosure_heading_v1 *style) {
 return disclosure_heading(app, node, layer, style);
}
static cui_bridge_status go_disclosure_title(cui_bridge_app *app, cui_bridge_node node,
 uint32_t state, const cui_bridge_disclosure_heading_v1 *style) {
 return disclosure_title(app, node, state, style);
}
static cui_bridge_status go_disclosure_divider(cui_bridge_app *app, cui_bridge_node node,
 const cui_bridge_disclosure_divider_v1 *style) { return disclosure_divider(app, node, style); }

static cui_bridge_status (*button_focus)(cui_bridge_app *, cui_bridge_node, uint32_t);
static void go_button_focus_initialize(void) {
 if (bridge_lib)
  go_load_optional_symbol(&button_focus, sizeof button_focus, "cui_bridge_set_button_focus_v1");
#if defined(CUI_GO_STATIC)
 else
  button_focus = cui_bridge_set_button_focus_v1;
#endif
}
static int go_button_focus_supported(void) { return button_focus != NULL; }
static cui_bridge_status go_button_focus(cui_bridge_app *a, cui_bridge_node n, uint32_t mode) {
 return button_focus(a, n, mode);
}

static cui_bridge_status (*button_paint)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                         const cui_bridge_button_paint_v1 *);
static void go_button_paint_initialize(void) {
 if (bridge_lib)
  go_load_optional_symbol(&button_paint, sizeof button_paint, "cui_bridge_button_set_paint_v1");
#if defined(CUI_GO_STATIC)
 else
  button_paint = cui_bridge_button_set_paint_v1;
#endif
}
static int go_button_paint_supported(void) { return button_paint != NULL; }
static cui_bridge_status go_button_paint(cui_bridge_app *a, cui_bridge_node n, uint32_t phase,
                                         const cui_bridge_button_paint_v1 *paint) {
 return button_paint ? button_paint(a, n, phase, paint) : CUI_BRIDGE_BACKEND_UNAVAILABLE;
}

#include "data_table_selection_internal.h"

static uint32_t button_group_versions;
static cui_bridge_status (*button_group_configure)(cui_bridge_app *, cui_bridge_node, uint32_t, uint32_t);
static cui_bridge_status (*button_group_set)(cui_bridge_app *, cui_bridge_node, uint32_t, const cui_bridge_node *, uint32_t);
static cui_bridge_status (*button_group_get)(cui_bridge_app *, cui_bridge_node, uint32_t *, cui_bridge_node *, uint32_t, uint32_t *);
static cui_bridge_status (*button_group_poll)(cui_bridge_app *, uint32_t, uint32_t,
    cui_bridge_button_group_notification_v1 *, char *, uint32_t, uint32_t *, cui_bridge_node *, uint32_t, uint32_t *);
static void go_button_group_initialize(void) {
 notification_query_fn versions = NULL, size = NULL;
 if (bridge_lib) {
#define BUTTON_GROUP_LOAD(dst, name) go_load_optional_symbol(&dst, sizeof dst, "cui_bridge_" #name)
  BUTTON_GROUP_LOAD(versions, button_group_versions);
  BUTTON_GROUP_LOAD(size, notification_v1_size);
  BUTTON_GROUP_LOAD(button_group_configure, button_group_configure_v1);
  BUTTON_GROUP_LOAD(button_group_set, button_group_set_selection_v1);
  BUTTON_GROUP_LOAD(button_group_get, button_group_get_selection_v1);
  BUTTON_GROUP_LOAD(button_group_poll, poll_button_group_notification_v1);
#undef BUTTON_GROUP_LOAD
 }
#if defined(CUI_GO_STATIC)
 else {
  versions = cui_bridge_button_group_versions;
  size = cui_bridge_notification_v1_size;
  button_group_configure = cui_bridge_button_group_configure_v1;
  button_group_set = cui_bridge_button_group_set_selection_v1;
  button_group_get = cui_bridge_button_group_get_selection_v1;
  button_group_poll = cui_bridge_poll_button_group_notification_v1;
 }
#endif
 uint32_t offered = versions ? versions() : 0;
 if (!button_group_configure || !(offered & CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1)) return;
 button_group_versions = CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1;
 if ((offered & CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1) && size &&
     size() == sizeof(cui_bridge_notification_v1) &&
     button_group_set && button_group_get && button_group_poll)
  button_group_versions |= CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1;
}
static uint32_t go_button_group_versions(void) { return button_group_versions; }
static cui_bridge_status go_button_group_configure(cui_bridge_app *a, cui_bridge_node n, uint32_t flags, uint32_t focus) {
 return button_group_configure(a, n, flags, focus);
}
static cui_bridge_status go_button_group_set(cui_bridge_app *a, cui_bridge_node n, uint32_t mode,
    const cui_bridge_node *children, uint32_t count) {
 return button_group_set(a, n, mode, children, count);
}
static cui_bridge_status go_button_group_get(cui_bridge_app *a, cui_bridge_node n, uint32_t *mode,
    cui_bridge_node *children, uint32_t capacity, uint32_t *required) {
 return button_group_get(a, n, mode, children, capacity, required);
}
static cui_bridge_status go_button_group_poll(cui_bridge_app *a, uint32_t enabled, cui_bridge_button_group_notification_v1 *out,
    char *text, uint32_t text_capacity, uint32_t *required_text, cui_bridge_node *selected,
    uint32_t selection_capacity, uint32_t *required_selection) {
 return button_group_poll(a, sizeof(*out), enabled, out, text, text_capacity, required_text,
                          selected, selection_capacity, required_selection);
}

static cui_bridge_status (*text_defaults)(cui_bridge_app *, cui_bridge_node, float, uint32_t, uint32_t);
static void go_text_defaults_initialize(void) {
 if (bridge_lib)
  go_load_optional_symbol(&text_defaults, sizeof text_defaults, "cui_bridge_set_text_defaults_v1");
#if defined(CUI_GO_STATIC)
 else
  text_defaults = cui_bridge_set_text_defaults_v1;
#endif
}
static int go_text_defaults_supported(void) { return text_defaults != NULL; }
static cui_bridge_status go_text_defaults(cui_bridge_app *a, cui_bridge_node n, float size,
                                         uint32_t color, uint32_t custom) {
 return text_defaults(a, n, size, color, custom);
}

static cui_bridge_status (*font_placeholders_supported)(cui_bridge_app *, uint32_t *);
static cui_bridge_status (*set_font_placeholders)(cui_bridge_app *, uint32_t);
static void go_font_placeholders_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&font_placeholders_supported, sizeof font_placeholders_supported,
                          "cui_bridge_font_placeholders_supported_v1");
  go_load_optional_symbol(&set_font_placeholders, sizeof set_font_placeholders,
                          "cui_bridge_set_font_placeholders_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  font_placeholders_supported = cui_bridge_font_placeholders_supported_v1;
  set_font_placeholders = cui_bridge_set_font_placeholders_v1;
 }
#endif
}
static cui_bridge_status go_font_placeholders_supported(cui_bridge_app *app, uint32_t *supported) {
 if (!font_placeholders_supported || !set_font_placeholders) {
  *supported = 0;
  return CUI_BRIDGE_OK;
 }
 return font_placeholders_supported(app, supported);
}
static cui_bridge_status go_set_font_placeholders(cui_bridge_app *app, uint32_t enabled) {
 if (!font_placeholders_supported || !set_font_placeholders)
  return CUI_BRIDGE_BACKEND_UNAVAILABLE;
 return set_font_placeholders(app, enabled);
}

static cui_bridge_status (*attachment_configure)(cui_bridge_app *, cui_bridge_node,
 const cui_bridge_attachment_config_v1 *);
static cui_bridge_status (*attachment_preview)(cui_bridge_app *, cui_bridge_node,
 const uint8_t *, uint32_t, uint32_t, uint32_t, uint32_t);
static cui_bridge_status (*attachment_slot_create)(cui_bridge_app *, cui_bridge_node, uint32_t, const char *, float, cui_bridge_node *);
static cui_bridge_status (*notification_action_create)(cui_bridge_app *, cui_bridge_node, const char *, cui_bridge_node *);
static cui_bridge_status (*notification_slot_create)(cui_bridge_app *, cui_bridge_node, uint32_t, const char *, cui_bridge_node *);
static uint32_t (*notification_slot_supports_kind)(uint32_t);
static cui_bridge_status (*notification_auto_hide)(cui_bridge_app *, cui_bridge_node, uint32_t);
static cui_bridge_status (*notification_card_style)(cui_bridge_app *, cui_bridge_node, uint32_t,
 const cui_bridge_notification_card_style_v1 *);
static int go_notification_card_style_supported(void) { return notification_card_style != NULL; }
static cui_bridge_status go_notification_card_style_set(cui_bridge_app *a, cui_bridge_node n,
 const cui_bridge_notification_card_style_v1 *style) {
 return notification_card_style(a, n, style ? sizeof *style : 0, style);
}
static cui_bridge_status (*notification_close_style)(cui_bridge_app *, cui_bridge_node, uint32_t,
 const cui_bridge_notification_close_style_v1 *);
static int go_notification_close_style_supported(void) { return notification_close_style != NULL; }
static cui_bridge_status go_notification_close_style_set(cui_bridge_app *a, cui_bridge_node n,
 const cui_bridge_notification_close_style_v1 *style) {
 return notification_close_style(a, n, style ? sizeof *style : 0, style);
}
static int go_notification_auto_hide_supported(void) { return notification_auto_hide != NULL; }
static cui_bridge_status go_notification_auto_hide(cui_bridge_app *a, cui_bridge_node n, uint32_t enabled) { return notification_auto_hide(a,n,enabled); }
static int go_notification_action_supported(void) { return notification_action_create != NULL; }
static cui_bridge_status go_notification_action_create(cui_bridge_app *a, cui_bridge_node n, const char *key, cui_bridge_node *out) { return notification_action_create(a,n,key,out); }
static int go_notification_slots_supported(void) { return notification_slot_create != NULL; }
static int go_notification_slot_kind(uint32_t kind) {
 return notification_slot_supports_kind ? (notification_slot_supports_kind(kind) != 0) : -1;
}
static cui_bridge_status go_notification_slot_create(cui_bridge_app *a, cui_bridge_node parent,
 uint32_t role, const char *key, cui_bridge_node *out) {
 return notification_slot_create(a, parent, role, key, out);
}
static int go_attachment_slots_supported(void) { return attachment_slot_create != NULL; }
static cui_bridge_status go_attachment_slot_create(cui_bridge_app *a, cui_bridge_node n, uint32_t role, const char *key, float width, cui_bridge_node *out) { return attachment_slot_create(a,n,role,key,width,out); }
static cui_bridge_status (*attachment_set_actions)(cui_bridge_app *, cui_bridge_node, uint32_t);

static void go_attachment_initialize(void) {
 if (bridge_lib) {
  uint32_t (*card_style_size)(void) = NULL;
  go_load_optional_symbol(&card_style_size, sizeof card_style_size, "cui_bridge_notification_card_style_v1_size");
  if (card_style_size && card_style_size() == sizeof(cui_bridge_notification_card_style_v1))
   go_load_optional_symbol(&notification_card_style, sizeof notification_card_style,
                           "cui_bridge_notification_set_card_style_v1");
  uint32_t (*close_style_size)(void) = NULL;
  go_load_optional_symbol(&close_style_size, sizeof close_style_size, "cui_bridge_notification_close_style_v1_size");
  if (close_style_size && close_style_size() == sizeof(cui_bridge_notification_close_style_v1))
   go_load_optional_symbol(&notification_close_style, sizeof notification_close_style,
                           "cui_bridge_notification_set_close_style_v1");
  go_load_optional_symbol(&notification_auto_hide, sizeof notification_auto_hide, "cui_bridge_notification_set_auto_hide_v1");
  go_load_optional_symbol(&notification_action_create, sizeof notification_action_create, "cui_bridge_notification_action_create_v1");
  go_load_optional_symbol(&notification_slot_create, sizeof notification_slot_create,
                          "cui_bridge_notification_slot_create_v1");
  go_load_optional_symbol(&notification_slot_supports_kind, sizeof notification_slot_supports_kind,
                          "cui_bridge_notification_slot_supports_kind_v1");
  go_load_optional_symbol(&attachment_slot_create, sizeof attachment_slot_create, "cui_bridge_attachment_slot_create_v1");
  go_load_optional_symbol(&attachment_configure, sizeof attachment_configure,
                          "cui_bridge_attachment_configure_v1");
  go_load_optional_symbol(&attachment_preview, sizeof attachment_preview,
                          "cui_bridge_attachment_set_preview_rgba_v1");
  go_load_optional_symbol(&attachment_set_actions, sizeof attachment_set_actions,
                          "cui_bridge_attachment_set_actions_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  notification_card_style = cui_bridge_notification_set_card_style_v1;
  notification_close_style = cui_bridge_notification_set_close_style_v1;
  notification_auto_hide = cui_bridge_notification_set_auto_hide_v1;
  notification_action_create = cui_bridge_notification_action_create_v1;
  notification_slot_create = cui_bridge_notification_slot_create_v1;
  notification_slot_supports_kind = cui_bridge_notification_slot_supports_kind_v1;
  attachment_slot_create = cui_bridge_attachment_slot_create_v1;
  attachment_configure = cui_bridge_attachment_configure_v1;
  attachment_preview = cui_bridge_attachment_set_preview_rgba_v1;
  attachment_set_actions = cui_bridge_attachment_set_actions_v1;
 }
#endif
}

static int go_attachment_configure_supported(void) { return attachment_configure != NULL; }
static int go_attachment_preview_supported(void) { return attachment_preview != NULL; }
static int go_attachment_actions_supported(void) {
 notification_value_poll_fn poll;
 uint32_t enabled;
 return attachment_set_actions && go_value_notification_setup(CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1,
  CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1, 0, &poll, &enabled) == CUI_BRIDGE_OK;
}
static cui_bridge_status go_attachment_set_actions(cui_bridge_app *app, cui_bridge_node node, uint32_t mask) {
 return attachment_set_actions(app, node, mask);
}
static cui_bridge_status go_attachment_configure(cui_bridge_app *a, cui_bridge_node n,
 const cui_bridge_attachment_config_v1 *options) {
 return attachment_configure(a, n, options);
}
static cui_bridge_status go_attachment_preview(cui_bridge_app *a, cui_bridge_node n,
 const uint8_t *pixels, uint32_t w, uint32_t h, uint32_t stride, uint32_t length) {
 return attachment_preview(a, n, pixels, w, h, stride, length);
}

typedef cui_bridge_status (*carousel_navigate_fn)(cui_bridge_app *, cui_bridge_node,
                                                   uint32_t, cui_bridge_node *);
static carousel_navigate_fn carousel_adjacent, carousel_step;
static cui_bridge_status (*carousel_set_basis)(cui_bridge_app *, cui_bridge_node, float);
static cui_bridge_status (*carousel_set_fit)(cui_bridge_app *, cui_bridge_node, uint32_t);
static cui_bridge_status (*carousel_set_axis)(cui_bridge_app *, cui_bridge_node, uint32_t);
static cui_bridge_status (*carousel_set_looping)(cui_bridge_app *, cui_bridge_node, uint32_t);
static cui_bridge_status (*carousel_set_controls)(cui_bridge_app *, cui_bridge_node, uint32_t);
static cui_bridge_status (*carousel_set_control_sizes)(cui_bridge_app *, cui_bridge_node,
                                                       uint32_t, uint32_t);
static cui_bridge_status (*carousel_create_slot)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                                 const char *, cui_bridge_node *);
static cui_bridge_status (*kbd_stroke_set)(cui_bridge_app *, cui_bridge_node, uint32_t,
                                           uint32_t, const char *, size_t, const char *, size_t);
static int go_kbd_stroke_supported(void) { return kbd_stroke_set != NULL; }
static cui_bridge_status go_kbd_stroke_set(cui_bridge_app *a, cui_bridge_node n, uint32_t m,
                                           uint32_t f, const char *k, size_t kb,
                                           const char *name, size_t nb) {
 return kbd_stroke_set(a, n, m, f, k, kb, name, nb);
}
static cui_bridge_status (*kbd_style_set)(cui_bridge_app *, cui_bridge_node, const cui_bridge_kbd_style_v1 *);
static int go_kbd_style_supported(void) { return kbd_style_set != NULL; }
static cui_bridge_status go_kbd_style_set(cui_bridge_app *a, cui_bridge_node n, const cui_bridge_kbd_style_v1 *s) { return kbd_style_set(a, n, s); }
static void go_kbd_stroke_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&kbd_style_set, sizeof kbd_style_set, "cui_bridge_set_kbd_style_v1");
  go_load_optional_symbol(&kbd_stroke_set, sizeof kbd_stroke_set,
                          "cui_bridge_set_kbd_stroke_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  kbd_style_set = cui_bridge_set_kbd_style_v1;
  kbd_stroke_set = cui_bridge_set_kbd_stroke_v1;
 }
#endif
}
static void go_carousel_initialize(void) {
 if (bridge_lib) {
  go_load_optional_symbol(&carousel_adjacent, sizeof carousel_adjacent,
                          "cui_bridge_carousel_adjacent_v1");
  go_load_optional_symbol(&carousel_step, sizeof carousel_step,
                          "cui_bridge_carousel_step_v1");
  go_load_optional_symbol(&carousel_set_basis, sizeof carousel_set_basis,
                          "cui_bridge_set_carousel_slide_basis_v1");
  go_load_optional_symbol(&carousel_set_fit, sizeof carousel_set_fit,
                          "cui_bridge_set_carousel_slide_fit_v1");
  go_load_optional_symbol(&carousel_set_axis, sizeof carousel_set_axis,
                          "cui_bridge_set_carousel_axis_v1");
  go_load_optional_symbol(&carousel_set_looping, sizeof carousel_set_looping,
                          "cui_bridge_set_carousel_looping_v1");
  go_load_optional_symbol(&carousel_set_controls, sizeof carousel_set_controls,
                          "cui_bridge_set_carousel_controls_v1");
  go_load_optional_symbol(&carousel_set_control_sizes, sizeof carousel_set_control_sizes,
                          "cui_bridge_set_carousel_control_sizes_v1");
  go_load_optional_symbol(&carousel_create_slot, sizeof carousel_create_slot,
                          "cui_bridge_carousel_slot_create_v1");
 }
#if defined(CUI_GO_STATIC)
 else {
  carousel_adjacent = cui_bridge_carousel_adjacent_v1;
  carousel_step = cui_bridge_carousel_step_v1;
  carousel_set_basis = cui_bridge_set_carousel_slide_basis_v1;
  carousel_set_fit = cui_bridge_set_carousel_slide_fit_v1;
  carousel_set_axis = cui_bridge_set_carousel_axis_v1;
  carousel_set_looping = cui_bridge_set_carousel_looping_v1;
  carousel_set_controls = cui_bridge_set_carousel_controls_v1;
  carousel_set_control_sizes = cui_bridge_set_carousel_control_sizes_v1;
  carousel_create_slot = cui_bridge_carousel_slot_create_v1;
 }
#endif
}
static int go_carousel_navigation_supported(void) { return carousel_adjacent && carousel_step; }
static cui_bridge_status go_carousel_navigate(cui_bridge_app *a, cui_bridge_node carousel,
                                               uint32_t next, int commit, cui_bridge_node *out) {
 return (commit ? carousel_step : carousel_adjacent)(a, carousel, next, out);
}
static int go_carousel_basis_supported(void) { return carousel_set_basis != NULL; }
static cui_bridge_status go_carousel_set_basis(cui_bridge_app *a, cui_bridge_node slide, float basis) {
 return carousel_set_basis(a, slide, basis);
}
static int go_carousel_fit_supported(void) { return carousel_set_fit != NULL; }
static cui_bridge_status go_carousel_set_fit(cui_bridge_app *a, cui_bridge_node slide, uint32_t enabled) {
 return carousel_set_fit(a, slide, enabled);
}
static int go_carousel_axis_supported(void) { return carousel_set_axis != NULL; }
static cui_bridge_status go_carousel_set_axis(cui_bridge_app *a, cui_bridge_node carousel, uint32_t axis) {
 return carousel_set_axis(a, carousel, axis);
}

static int go_carousel_looping_supported(void) { return carousel_set_looping != NULL; }
static cui_bridge_status go_carousel_set_looping(cui_bridge_app *a, cui_bridge_node carousel, uint32_t enabled) {
 return carousel_set_looping(a, carousel, enabled);
}

static int go_carousel_controls_supported(void) { return carousel_set_controls != NULL; }
static cui_bridge_status go_carousel_set_controls(cui_bridge_app *a, cui_bridge_node carousel, uint32_t mask) {
 return carousel_set_controls(a, carousel, mask);
}
static int go_carousel_control_sizes_supported(void) { return carousel_set_control_sizes != NULL; }
static cui_bridge_status go_carousel_set_control_sizes(cui_bridge_app *a, cui_bridge_node carousel,
                                                       uint32_t arrows, uint32_t pagination) {
 return carousel_set_control_sizes(a, carousel, arrows, pagination);
}
static int go_carousel_slots_supported(void) { return carousel_create_slot != NULL; }
static cui_bridge_status go_carousel_create_slot(cui_bridge_app *a, cui_bridge_node owner,
 uint32_t role, const char *key, cui_bridge_node *out) {
 return carousel_create_slot(a, owner, role, key, out);
}

static int bridge_open(const char *path) {
 if (bridge_initialized) return 0;
#if defined(CUI_GO_STATIC)
 if (!path[0]) {
#define STATIC_LOAD(name, ret, params, args) fp_##name = cui_bridge_##name;
 API(STATIC_LOAD, STATIC_LOAD)
#undef STATIC_LOAD
 go_data_table_initialize();
 go_skeleton_initialize();
 go_spinner_initialize();
 go_spinner_icon_initialize();
 go_pagination_initialize();
 go_rating_initialize();
 go_responsive_notifications_initialize();
 go_radio_motion_initialize();
 go_radio_paint_initialize();
 go_radio_tab_index_initialize();
 go_radio_content_initialize();
 go_radio_tooltip_initialize();
 go_stepper_fill_initialize();
 go_stepper_wrapped_fill_initialize();
 go_stepper_centered_fill_initialize();
 go_popover_initialize();
 go_input_initialize();
 go_textarea_initialize();
 go_dialog_initialize();
 go_virtual_list_initialize();
 go_disclosure_initialize();
 go_text_defaults_initialize();
 go_font_placeholders_initialize();
 go_button_focus_initialize();
 go_button_paint_initialize();
 go_button_group_initialize();
 go_table_selection_initialize();
 go_attachment_initialize();
 go_carousel_initialize();
 go_kbd_stroke_initialize();
 cui_go_icon_resources_init(bridge_lib);
 cui_go_icon_badge_init(bridge_lib);
 bridge_initialized = 1;
 return 0;
 }
#endif
#if defined(_WIN32)
 int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
 if (count <= 0) { bridge_last_error = GetLastError(); return -3; }
 wchar_t *wide = malloc((size_t)count * sizeof *wide);
 if (!wide) { bridge_last_error = ERROR_OUTOFMEMORY; return -4; }
 if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, count) != count) {
   bridge_last_error = GetLastError(); free(wide); return -3;
 }
 HMODULE lib = LoadLibraryW(wide);
 free(wide);
 if (!lib) { bridge_last_error = GetLastError(); return -1; }
#define LOAD(name, ret, params, args) do { FARPROC sym = GetProcAddress(lib, "cui_bridge_" #name); if (!sym) { bridge_last_error = GetLastError(); FreeLibrary(lib); return -2; } memcpy(&fp_##name, &sym, sizeof sym); } while (0);
#else
 void *lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
 if (!lib) return -1;
#define LOAD(name, ret, params, args) do { void *sym = dlsym(lib, "cui_bridge_" #name); if (!sym) { dlclose(lib); return -2; } memcpy(&fp_##name, &sym, sizeof sym); } while (0);
#endif
 API(LOAD, LOAD)
#undef LOAD
 bridge_lib = lib;
 go_data_table_initialize();
 go_skeleton_initialize();
 go_spinner_initialize();
 go_spinner_icon_initialize();
 go_pagination_initialize();
 go_rating_initialize();
 go_responsive_notifications_initialize();
 go_radio_motion_initialize();
 go_radio_paint_initialize();
 go_radio_tab_index_initialize();
 go_radio_content_initialize();
 go_radio_tooltip_initialize();
 go_stepper_fill_initialize();
 go_stepper_wrapped_fill_initialize();
 go_stepper_centered_fill_initialize();
 go_popover_initialize();
 go_input_initialize();
 go_textarea_initialize();
 go_dialog_initialize();
 go_virtual_list_initialize();
 go_disclosure_initialize();
 go_text_defaults_initialize();
 go_font_placeholders_initialize();
 go_button_focus_initialize();
 go_button_paint_initialize();
 go_button_group_initialize();
 go_table_selection_initialize();
 go_attachment_initialize();
 go_carousel_initialize();
 go_kbd_stroke_initialize();
 cui_go_icon_resources_init(bridge_lib);
 cui_go_icon_badge_init(bridge_lib);
 bridge_initialized = 1;
 return 0;
}
static const char *bridge_dlerror(void) {
#if defined(_WIN32)
 snprintf(bridge_error_buf, sizeof bridge_error_buf, "Windows loader error %lu", (unsigned long)bridge_last_error);
 return bridge_error_buf;
#else
 const char *e = dlerror(); return e ? e : "missing bridge symbol";
#endif
}
static bridge_thread_token bridge_thread(void) {
#if defined(_WIN32)
 return GetCurrentThreadId();
#else
 return pthread_self();
#endif
}
static int bridge_same_thread(bridge_thread_token t) {
#if defined(_WIN32)
 return t == GetCurrentThreadId();
#else
 return pthread_equal(t, pthread_self());
#endif
}
#include "slider_model_ffi.h"
#include "time_localized_ffi.h"
*/
import "C"

import (
	"bytes"
	"errors"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"runtime"
	"runtime/cgo"
	"slices"
	"strings"
	"sync"
	"unicode/utf8"
	"unsafe"
)

const (
	buttonKind             = C.CUI_BRIDGE_BUTTON
	inputKind              = C.CUI_BRIDGE_INPUT
	textareaKind           = C.CUI_BRIDGE_TEXTAREA
	inputGroupKind         = C.CUI_BRIDGE_INPUT_GROUP
	editorKind             = C.CUI_BRIDGE_EDITOR
	sliderKind             = C.CUI_BRIDGE_SLIDER
	numberInputKind        = C.CUI_BRIDGE_NUMBER_INPUT
	paginationKind         = C.CUI_BRIDGE_PAGINATION
	ratingKind             = C.CUI_BRIDGE_RATING
	buttonGroupKind        = C.CUI_BRIDGE_BUTTON_GROUP
	buttonGroupMaxChildren = C.CUI_BRIDGE_BUTTON_GROUP_MAX_CHILDREN
	comboboxKind           = C.CUI_BRIDGE_COMBOBOX
	commandKind            = C.CUI_BRIDGE_COMMAND
	treeKind               = C.CUI_BRIDGE_TREE
	timeFieldKind          = C.CUI_BRIDGE_TIME_FIELD
	colorPickerKind        = C.CUI_BRIDGE_COLOR_PICKER
	calendarKind           = C.CUI_BRIDGE_CALENDAR
	datePickerKind         = C.CUI_BRIDGE_DATE_PICKER
	pickerDateMask         = pickerCallbackMask(C.CUI_BRIDGE_VALUE_DATE_V1)
	pickerTimeMask         = pickerCallbackMask(C.CUI_BRIDGE_VALUE_TIME_V1)
	pickerColorMask        = pickerCallbackMask(C.CUI_BRIDGE_VALUE_COLOR_RGBA_V1)
	ownerDispatchMask      = C.CUI_BRIDGE_VALUE_SCALAR_V1 | C.CUI_BRIDGE_VALUE_TEXT_V1 |
		C.CUI_BRIDGE_VALUE_SELECTION_V1 |
		C.CUI_BRIDGE_VALUE_COMBOBOX_V1 |
		C.CUI_BRIDGE_VALUE_MENU_COMMAND_V1 |
		C.CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 | C.CUI_BRIDGE_VALUE_DISCLOSURE_V1 |
		C.CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 | C.CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 |
		C.CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1 |
		C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 | C.CUI_BRIDGE_VALUE_COMMAND_V1 |
		C.CUI_BRIDGE_VALUE_TREE_V1 | C.CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 |
		C.CUI_BRIDGE_VALUE_DATE_V1 | C.CUI_BRIDGE_VALUE_TIME_V1 | C.CUI_BRIDGE_VALUE_COLOR_RGBA_V1
)

type App struct {
	timeEnabled, timeDispatching     bool
	closeRequested                   bool
	timeCapacity                     uint32
	sliderNamespace                  *sliderNamespace
	sliderDispatching, sliderClosing bool
	ptr                              *C.cui_bridge_app
	thread                           C.bridge_thread_token
	root                             *Node
	nodes                            map[uint64]*Node
	closed                           bool
	running                          bool
	buttonGroupEvents                bool
	// Retain typed dispatch after disabling capture because records may be queued.
	inputSubmitEvents           bool
	dialogCallbacks             dialogCallbackCategories
	booleanChangeEvents         bool
	scalarChangeHandlers        int
	textChangeHandlers          int
	selectionChangeHandlers     int
	comboboxEvents              bool
	pickerEvents                pickerCallbackMask
	menuCommandEvents           bool
	attachmentActionEvents      bool
	disclosureChangeEvents      bool
	dataTableInteractionEvents  bool
	dataTableRowHeaderEvents    bool
	dataTableColumnEvents       bool
	dataTableSelectionSetEvents bool
	commandEvents               bool
	treeChangeEvents            bool
	treeActivationEvents        bool
}
type Options struct {
	InitiallyHidden          bool
	Native                   bool
	Width, Height            float32
	Title, FontPath, Library string
	FontFallbacks            []string
	MaxNodes, MaxEvents      uint32
}
type Node struct {
	popoverOptions                  *PopoverOptions
	inputLayout                     *InputLayout
	inputHint                       string
	textareaLayout                  *TextareaLayout
	suppressedEditKeys              []EditKeyChord
	captureSubmit                   bool
	onSubmit                        func(InputSubmitNotificationV1)
	dialogOptions                   *DialogOptions
	dialogSlot                      DialogSlotRole
	dialogAction                    DialogAction
	dialogActionHandler             func(DialogActionNotificationV1)
	closeNotificationHandler        func(DialogCompletedCloseNotificationV1)
	comboboxChangeHandler           func(ComboBoxChangeNotificationV1)
	booleanChangeHandler            func(BooleanChangeNotificationV1)
	scalarChangeHandler             func(ScalarChangeNotificationV1)
	textChangeHandler               func(TextChangeNotificationV1)
	selectionChangeHandler          func(SelectionChangeNotificationV1)
	pickerCallbacks                 pickerCallbacks
	menuCommandHandler              func(MenuCommandNotificationV1)
	attachmentActionHandler         func(AttachmentActionNotificationV1)
	disclosureChangeHandler         func(DisclosureChangeNotificationV1)
	captureDataTableInteractions    bool
	dataTableInteractionHandler     func(DataTableInteractionNotificationV1)
	tableRowHeaders                 bool
	tableRowHeaderWidth             float32
	captureDataTableRowHeaderEvents bool
	dataTableRowHeaderHandler       func(DataTableRowHeaderNotificationV1)
	tablePinnedColumnCount          uint32
	tableLoading                    bool
	tableContent                    *dataTableContentAddress
	tableColumns                    []DataTableColumnLayout
	captureDataTableColumnEvents    bool
	dataTableColumnHandler          func(DataTableColumnNotificationV1)
	tableSelectionCapacity          uint32
	initialTableSelection           []DataTableSelectionPair
	captureDataTableSelectionSets   bool
	dataTableSelectionSetHandler    func(DataTableSelectionSetNotificationV1)
	commandChangeHandler            func(CommandNotificationV1)
	commandActivateHandler          func(CommandNotificationV1)
	treeChangeHandler               func(TreeChangeNotificationV1)
	treeActivateHandler             func(TreeActivationNotificationV1)

	notificationAction                   bool
	notificationSlot                     NotificationSlotRole
	buttonFocus                          *ButtonFocusMode
	buttonPaint                          map[ButtonPaintPhase]C.cui_bridge_button_paint_v1
	buttonGroup                          *buttonGroupState
	textDefaults                         *TextDefaults
	notificationAutoHide                 *bool
	treeRowActivation                    bool
	notificationCardStyle                *notificationCardStyleWire
	notificationCloseStyle               *notificationCloseStyleWire
	timeLocalized                        *TimeFieldConfig
	spinnerIconResource                  *IconResource
	spinnerConfig                        *SpinnerConfig
	skeletonConfig                       *SkeletonConfig
	paginationConfig                     *PaginationConfig
	ratingConfig                         *RatingConfig
	disclosureConfig                     *disclosureConfigWire
	disclosureStyle                      *disclosureStyleWire
	disclosureHeadings                   disclosureHeadingLayers
	disclosureTitles                     disclosureTitleStyles
	disclosureDivider                    *disclosureDividerWire
	paginationCustomSize                 float32
	iconConfig                           *IconConfig
	badgeConfig                          *BadgeConfig
	timeChange                           func(TimeFieldChange)
	slider                               *sliderNode
	kind                                 int
	key, text                            string
	children                             []*Node
	app                                  *App
	handle                               C.cui_bridge_node
	gap                                  float32
	size, variant, rounding              int
	radius                               float32
	disabled                             bool
	hover                                [4]uint8
	hasHover                             bool
	click                                func(Event)
	change                               func(Event)
	radioPaints                          map[RadioPaintLayer]RadioPaint
	radioTooltipText                     string
	radioTooltipDelay                    int
	radioTabIndex                        *int32
	checked, radioMotion, radioContent   bool
	value, min, max, step                float64
	hasRange, hasValue, hasChecked       bool
	detail                               string
	opened, hasOpen                      bool
	selected                             *Node
	anchor                               *Node
	visualWidth, visualHeight            float32
	hasVisualSize                        bool
	total                                uint32
	hasTotal                             bool
	stepStatus                           uint32
	hasStepStatus                        bool
	scrollWidth, scrollHeight            float32
	hasScrollExtent                      bool
	attachmentStatus                     int
	hasAttachmentStatus                  bool
	attachmentOptions                    *attachmentOptionsWire
	attachmentPreview                    *attachmentPreview
	attachmentActions                    AttachmentActions
	attachmentSlot                       AttachmentSlotRole
	carouselSlot                         CarouselSlotRole
	attachmentSlotWidth                  float32
	carouselBasis                        float32
	carouselFit                          bool
	kbdStyle                             *C.cui_bridge_kbd_style_v1
	kbdStroke                            *kbdStrokeConfig
	virtualListAxis                      VirtualListAxis
	carouselAxis                         CarouselAxis
	carouselLooping                      bool
	carouselControls                     C.uint32_t
	carouselControlSizes                 CarouselControlSizes
	imagePixels                          []byte
	imageWidth, imageHeight, imageStride uint32
	timeValue                            Time
	hasTime                              bool
	colorRGBA                            uint32
	hasColor                             bool
	textViewFormat                       uint32
	hasTextViewFormat                    bool
	chartKind                            ChartKind
	hasChartKind                         bool
	chartData                            []ChartDatum
	hasChartData                         bool
	tableHeaders                         []string
	tableRows                            [][]string
	tableRowKeys                         []uint32
	tableRowCapacity                     uint32
	hasTableData                         bool
	tableLoadMore                        bool
	tableLoadMoreThreshold               uint32
	tableSelectionMode                   uint32
	hasTableSelectionMode                bool
	plotPoints                           []PlotPoint
	hasPlotPoints                        bool
	rootPadding                          float32
	hasRootPadding                       bool
	questionRequired, questionMultiple   bool
	hasQuestionConfig                    bool
	settingsQuery                        string
	hasSettingsQuery                     bool
	dateValue                            Date
	hasDate                              bool
	onClose                              func(Event)
	err                                  error
	removed                              bool

	stepperVisual, stepperVertical, hasStepperVisual   bool
	stepperFill                                        bool
	stepperWrappedFill                                 bool
	stepperCenteredFill                                bool
	stepperFillWidth, stepperFillHeight                float32
	stepperDensity                                     StepperDensity
	designSize                                         int
	hasDesignSize                                      bool
	avatarIdentity, avatarCustomHue, hasAvatarIdentity bool
	shadowStyle                                        *ShadowStyle
	partShadows                                        map[ShadowPart]ShadowStyle
	avatarHue                                          uint8
	avatarAnonymous, hasAvatarPlaceholder              bool
	avatarPlaceholder                                  string
}
type Rect struct{ X, Y, Width, Height float32 }
type Handle struct{ Slot, Generation uint32 }
type Time struct{ Hour, Minute, Second uint32 }
type Date struct{ Year, Month, Day int32 }
type Event struct {
	Node           *Node
	Frame          uint64
	Type           int
	Checked        bool
	Value          float64
	Text           string
	Selected       *Node
	SelectedHandle Handle
	CloseResult    int
}

// DesignSize is the shared scale for Button, Avatar, Pagination and Stepper.
type DesignSize = Size

type Size int

const (
	Inherit Size = iota
	XS
	SM
	Base
	MD
	LG
	XL
	Size2XL
	Size3XL
	Size4XL
	Size5XL
	Size6XL
	Size7XL
	Size8XL
	Size9XL
)

type Variant int

const (
	Primary Variant = iota
	Secondary
	Outline
	Ghost
)

type Rounding int

const (
	Theme Rounding = iota
	Square
	Small
	Large
	Custom
)

type PointerPhase int

const (
	PointerMove PointerPhase = iota
	PointerDown
	PointerUp
)

type KeyPhase int

const (
	KeyDown KeyPhase = iota
	KeyUp
)

type Key int

const (
	Tab Key = iota + 1
	Enter
	Space
	Escape
	Left
	Right
	Up
	Down
	Home
	End
	Backspace
	Delete
	KeyA
	KeyZ
	KeyY
	KeyC
	KeyX
	KeyV
	PageUp
	PageDown
)
const (
	ModShift = 1
	ModCtrl  = 2
	ModAlt   = 4
	ModMeta  = 8
)

func valid(s string) error {
	if !utf8.ValidString(s) || strings.IndexByte(s, 0) >= 0 || len(s) > 4096 {
		return errors.New("string must be UTF-8 without NUL and <=4096 bytes")
	}
	return nil
}
func finite(v float32) bool { return !math.IsNaN(float64(v)) && !math.IsInf(float64(v), 0) }

var ErrClosed = errors.New("cui bridge closed")
var loaderMu sync.Mutex
var loadedLibrary string

func result(s C.cui_bridge_status) error {
	if s == C.CUI_BRIDGE_CLOSED {
		return ErrClosed
	}
	if s == C.CUI_BRIDGE_OK {
		return nil
	}
	return fmt.Errorf("cui bridge: %s", C.GoString(C.go_status_message(s)))
}
func cs(s string) *C.char { return C.CString(s) }
func New(o Options) (*App, error) {
	if o.Library == "" {
		o.Library = os.Getenv("CUI_BRIDGE_LIBRARY")
	}
	if o.Library == "" {
		var err error
		o.Library, err = packagedLibrary(o.Native)
		if err != nil {
			return nil, err
		}
	}
	if o.Width == 0 {
		o.Width = 480
	}
	if o.Height == 0 {
		o.Height = 240
	}
	if !finite(o.Width) || !finite(o.Height) || o.Width <= 0 || o.Height <= 0 || o.Width > 32768 || o.Height > 32768 {
		return nil, errors.New("invalid viewport")
	}
	if err := valid(o.Title); err != nil {
		return nil, err
	}
	if err := valid(o.FontPath); err != nil {
		return nil, err
	}
	if o.Native && o.FontPath == "" {
		return nil, errors.New("native backend requires FontPath")
	}
	if err := valid(o.Library); err != nil {
		return nil, fmt.Errorf("invalid bridge library path: %w", err)
	}
	if o.Library != "" && !filepath.IsAbs(o.Library) {
		return nil, errors.New("bridge library path must be absolute")
	}
	identity := o.Library
	if identity == "" {
		identity = "<statically linked CUI>"
	}
	loaderMu.Lock()
	if loadedLibrary != "" && loadedLibrary != identity {
		loaderMu.Unlock()
		return nil, errors.New("different bridge library already loaded")
	}
	path := cs(o.Library)
	codeLoad := C.bridge_open(path)
	C.free(unsafe.Pointer(path))
	if codeLoad != 0 {
		loaderMu.Unlock()
		return nil, fmt.Errorf("bridge load failed: %s", C.GoString(C.bridge_dlerror()))
	}
	loadedLibrary = identity
	loaderMu.Unlock()
	if C.go_abi_version() != C.CUI_BRIDGE_ABI_VERSION || C.go_options_size() != C.uint32_t(C.sizeof_cui_bridge_options) {
		return nil, errors.New("bridge ABI mismatch")
	}
	title, font := cs(o.Title), cs(o.FontPath)
	defer C.free(unsafe.Pointer(title))
	defer C.free(unsafe.Pointer(font))
	backend := C.CUI_BRIDGE_BACKEND_NONE
	if o.Native {
		backend = C.CUI_BRIDGE_BACKEND_SDL
	}
	options := C.cui_bridge_options{struct_size: C.uint32_t(C.sizeof_cui_bridge_options), abi_version: C.CUI_BRIDGE_ABI_VERSION, backend: C.cui_bridge_backend(backend), max_nodes: C.uint32_t(o.MaxNodes), max_events: C.uint32_t(o.MaxEvents), width: C.float(o.Width), height: C.float(o.Height), title_utf8: title, font_path_utf8: font}
	runtime.LockOSThread()
	var code C.cui_bridge_status
	var ptr *C.cui_bridge_app
	if o.InitiallyHidden {
		ptr = C.go_create_window(&options, 1, &code)
	} else {
		ptr = C.go_create(&options, &code)
	}
	if ptr == nil {
		runtime.UnlockOSThread()
		return nil, result(code)
	}
	a := &App{ptr: ptr, thread: C.bridge_thread(), nodes: map[uint64]*Node{}}
	if len(o.FontFallbacks) > 0 {
		if e := a.SetFontFallbacks(o.FontFallbacks); e != nil {
			_ = a.Close()
			return nil, e
		}
	}
	return a, nil
}
func (a *App) check() error {
	if a == nil || a.closed || a.ptr == nil {
		return ErrClosed
	}
	if C.bridge_same_thread(a.thread) == 0 {
		return errors.New("app called on another OS thread")
	}
	return nil
}
func (a *App) ThemePresets() ([]string, error) {
	if err := a.check(); err != nil {
		return nil, err
	}
	count := uint32(C.go_theme_preset_count())
	if count > 1024 {
		return nil, errors.New("theme preset count exceeds limit")
	}
	names := make([]string, 0, count)
	buf := (*C.char)(C.malloc(4096))
	if buf == nil {
		return nil, errors.New("theme preset allocation failed")
	}
	defer C.free(unsafe.Pointer(buf))
	for i := uint32(0); i < count; i++ {
		var length C.uint32_t
		if err := result(C.go_theme_preset_name(C.uint32_t(i), buf, 4096, &length)); err != nil {
			return nil, err
		}
		names = append(names, C.GoStringN(buf, C.int(length)))
	}
	return names, nil
}
func (a *App) SetThemePreset(index uint32) error {
	if err := a.check(); err != nil {
		return err
	}
	return result(C.go_set_theme_preset(a.ptr, C.uint32_t(index)))
}
func (a *App) ThemePreset() (uint32, bool, error) {
	if err := a.check(); err != nil {
		return 0, false, err
	}
	var index C.uint32_t
	code := C.go_get_theme_preset(a.ptr, &index)
	if code == C.CUI_BRIDGE_EMPTY {
		return 0, false, nil
	}
	if err := result(code); err != nil {
		return 0, false, err
	}
	return uint32(index), true, nil
}

// SetWindowVisible changes the native window on its owning UI thread, outside stepping.
func (a *App) SetWindowVisible(visible bool) error {
	if err := a.check(); err != nil {
		return err
	}
	var value C.uint32_t
	if visible {
		value = 1
	}
	return result(C.go_window_visible(a.ptr, value, nil))
}
func (a *App) WindowVisible() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	var value C.uint32_t
	if err := result(C.go_window_visible(a.ptr, 0, &value)); err != nil {
		return false, err
	}
	return value != 0, nil
}

func (a *App) SetClipboard(text string) error {
	if err := a.check(); err != nil {
		return err
	}
	if !utf8.ValidString(text) || strings.IndexByte(text, 0) >= 0 || len(text) > 65536 {
		return errors.New("clipboard text must be UTF-8 without NUL and <=65536 bytes")
	}
	p := cs(text)
	defer C.free(unsafe.Pointer(p))
	return result(C.go_clipboard_set(a.ptr, p))
}
func (a *App) Clipboard() (string, error) {
	if err := a.check(); err != nil {
		return "", err
	}
	p := (*C.char)(C.malloc(65537))
	if p == nil {
		return "", errors.New("clipboard allocation failed")
	}
	defer C.free(unsafe.Pointer(p))
	var length C.uint32_t
	if err := result(C.go_clipboard_get(a.ptr, p, 65537, &length)); err != nil {
		return "", err
	}
	return C.GoStringN(p, C.int(length)), nil
}
func Speech(key string) *Node        { return &Node{kind: 77, key: key} }
func Questionnaire(key string) *Node { return &Node{kind: 78, key: key} }
func Dock(key string) *Node          { return &Node{kind: 79, key: key} }
func Settings(key string) *Node      { return &Node{kind: 80, key: key} }
func (n *Node) Query(query string) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 80 || n.removed || !utf8.ValidString(query) || strings.IndexByte(query, 0) >= 0 || len(query) > 256 {
		n.err = errors.New("invalid Settings query")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		p := cs(query)
		defer C.free(unsafe.Pointer(p))
		if e := result(C.go_settings_set_query(n.app.ptr, n.handle, p)); e != nil {
			n.err = e
			return n
		}
	}
	n.settingsQuery = query
	n.hasSettingsQuery = true
	return n
}
func (a *App) settingsNode(n *Node) error {
	if e := a.check(); e != nil {
		return e
	}
	if n == nil || n.app != a || n.removed || n.kind != 80 {
		return errors.New("invalid Settings node")
	}
	return nil
}
func (a *App) settingsPage(settings, page *Node) error {
	if e := a.settingsNode(settings); e != nil {
		return e
	}
	if page == nil || page.app != a || page.removed || page.kind != 20 {
		return errors.New("invalid Settings page")
	}
	return nil
}
func (a *App) SettingsPage(settings *Node) (*Node, error) {
	if e := a.settingsNode(settings); e != nil {
		return nil, e
	}
	var page C.cui_bridge_node
	if e := result(C.go_settings_get_page(a.ptr, settings.handle, &page)); e != nil {
		return nil, e
	}
	return a.nodes[keyID(page)], nil
}
func (a *App) SetSettingsPage(settings, page *Node) error {
	if e := a.settingsPage(settings, page); e != nil {
		return e
	}
	return result(C.go_settings_set_page(a.ptr, settings.handle, page.handle))
}
func (a *App) ResetSettingsPage(settings, page *Node) error {
	if e := a.settingsPage(settings, page); e != nil {
		return e
	}
	return result(C.go_settings_reset_page(a.ptr, settings.handle, page.handle))
}
func (a *App) SettingsFieldBounds(settings, field *Node) (Rect, error) {
	if e := a.settingsNode(settings); e != nil {
		return Rect{}, e
	}
	if field == nil || field.app != a || field.removed {
		return Rect{}, errors.New("invalid Settings field")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_settings_field_bounds(a.ptr, settings.handle, field.handle, &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}

type DockAxis uint32

const (
	DockHorizontal DockAxis = iota
	DockVertical
)

func (a *App) dockPanel(dock, panel *Node) error {
	if err := a.check(); err != nil {
		return err
	}
	if dock == nil || dock.app != a || dock.removed || dock.kind != 79 || panel == nil || panel.app != a || panel.removed || panel.kind != 20 {
		return errors.New("invalid Dock panel")
	}
	return nil
}
func (a *App) ActivateDockPanel(dock, panel *Node) error {
	if err := a.dockPanel(dock, panel); err != nil {
		return err
	}
	return result(C.go_dock_activate(a.ptr, dock.handle, panel.handle))
}
func (a *App) MoveDockSplit(dock, panel, reference *Node, axis DockAxis, ratio float64, before bool) error {
	if err := a.dockPanel(dock, panel); err != nil {
		return err
	}
	if err := a.dockPanel(dock, reference); err != nil {
		return err
	}
	if axis > DockVertical || math.IsNaN(ratio) || math.IsInf(ratio, 0) || ratio <= 0 || ratio >= 1 {
		return errors.New("invalid Dock split")
	}
	return result(C.go_dock_move_split(a.ptr, dock.handle, panel.handle, reference.handle, C.uint32_t(axis), C.double(ratio), C.uint32_t(btoi(before))))
}
func (a *App) ActiveDockPanel(dock *Node) (*Node, error) {
	if err := a.check(); err != nil {
		return nil, err
	}
	if dock == nil || dock.app != a || dock.removed || dock.kind != 79 {
		return nil, errors.New("invalid Dock")
	}
	var panel C.cui_bridge_node
	if err := result(C.go_dock_get_active(a.ptr, dock.handle, &panel)); err != nil {
		return nil, err
	}
	return a.nodes[keyID(panel)], nil
}
func (a *App) DockPanelBounds(dock, panel *Node) (Rect, error) {
	if err := a.dockPanel(dock, panel); err != nil {
		return Rect{}, err
	}
	var r C.cui_bridge_rect
	if err := result(C.go_dock_panel_bounds(a.ptr, dock.handle, panel.handle, &r)); err != nil {
		return Rect{}, err
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (a *App) SerializeDock(dock *Node) (string, error) {
	if err := a.check(); err != nil {
		return "", err
	}
	if dock == nil || dock.app != a || dock.removed || dock.kind != 79 {
		return "", errors.New("invalid Dock")
	}
	var required C.uint32_t
	code := C.go_dock_serialize(a.ptr, dock.handle, nil, 0, &required)
	if code != C.CUI_BRIDGE_CAPACITY {
		return "", result(code)
	}
	if required == 0 || required > 1048576 {
		return "", errors.New("Dock model exceeds limit")
	}
	p := (*C.char)(C.malloc(C.size_t(required)))
	if p == nil {
		return "", errors.New("Dock model allocation failed")
	}
	defer C.free(unsafe.Pointer(p))
	if err := result(C.go_dock_serialize(a.ptr, dock.handle, p, required, &required)); err != nil {
		return "", err
	}
	return C.GoStringN(p, C.int(required-1)), nil
}
func (n *Node) Question(required, multiple bool) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 20 || n.removed {
		n.err = errors.New("question requires Item")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if e := result(C.go_questionnaire_set_question(n.app.ptr, n.handle, C.uint32_t(btoi(required)), C.uint32_t(btoi(multiple)))); e != nil {
			n.err = e
			return n
		}
	}
	n.questionRequired, n.questionMultiple, n.hasQuestionConfig = required, multiple, true
	return n
}
func (a *App) questionnaireNode(n *Node) error {
	if err := a.check(); err != nil {
		return err
	}
	if n == nil || n.app != a || n.removed || n.kind != 78 {
		return errors.New("invalid Questionnaire node")
	}
	return nil
}
func (a *App) QuestionnaireState(n *Node) (*Node, bool, error) {
	if err := a.questionnaireNode(n); err != nil {
		return nil, false, err
	}
	var current C.cui_bridge_node
	var complete C.uint32_t
	if err := result(C.go_questionnaire_get_state(a.ptr, n.handle, &current, &complete)); err != nil {
		return nil, false, err
	}
	return a.nodes[keyID(current)], complete != 0, nil
}
func (a *App) ChoiceSelected(choice *Node) (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	if choice == nil || choice.app != a || choice.removed || choice.kind != 20 {
		return false, errors.New("invalid questionnaire choice")
	}
	var selected C.uint32_t
	if err := result(C.go_questionnaire_choice_selected(a.ptr, choice.handle, &selected)); err != nil {
		return false, err
	}
	return selected != 0, nil
}
func (a *App) NextQuestion(n *Node) error {
	if err := a.questionnaireNode(n); err != nil {
		return err
	}
	return result(C.go_questionnaire_next(a.ptr, n.handle))
}
func (a *App) PreviousQuestion(n *Node) error {
	if err := a.questionnaireNode(n); err != nil {
		return err
	}
	return result(C.go_questionnaire_previous(a.ptr, n.handle))
}
func (a *App) SubmitQuestionnaire(n *Node) error {
	if err := a.questionnaireNode(n); err != nil {
		return err
	}
	return result(C.go_questionnaire_submit(a.ptr, n.handle))
}
func (a *App) speechNode(n *Node) error {
	if err := a.check(); err != nil {
		return err
	}
	if n == nil || n.app != a || n.removed || n.kind != 77 {
		return errors.New("invalid Speech node")
	}
	return nil
}
func (a *App) StartSpeech(n *Node) error {
	if err := a.speechNode(n); err != nil {
		return err
	}
	return result(C.go_speech_start(a.ptr, n.handle))
}
func (a *App) ReportSpeech(n *Node, text string, finalPhrase bool) error {
	if err := a.speechNode(n); err != nil {
		return err
	}
	if err := valid(text); err != nil {
		return err
	}
	p := cs(text)
	defer C.free(unsafe.Pointer(p))
	return result(C.go_speech_report(a.ptr, n.handle, p, C.uint32_t(btoi(finalPhrase))))
}
func (a *App) FinishSpeech(n *Node) error {
	if err := a.speechNode(n); err != nil {
		return err
	}
	return result(C.go_speech_finish(a.ptr, n.handle))
}
func (a *App) SpeechTranscript(n *Node) (string, error) {
	if err := a.speechNode(n); err != nil {
		return "", err
	}
	p := (*C.char)(C.malloc(4097))
	if p == nil {
		return "", errors.New("transcript allocation failed")
	}
	defer C.free(unsafe.Pointer(p))
	var length C.uint32_t
	if err := result(C.go_speech_transcript(a.ptr, n.handle, p, 4097, &length)); err != nil {
		return "", err
	}
	return C.GoStringN(p, C.int(length)), nil
}
func (a *App) Close() error {
	if err := a.check(); err != nil {
		return err
	}
	C.go_destroy(a.ptr)
	for _, n := range a.nodes {
		n.timeChange, n.onSubmit = nil, nil
		n.dialogActionHandler, n.closeNotificationHandler = nil, nil
		n.comboboxChangeHandler = nil
		n.booleanChangeHandler = nil
		n.setScalarChangeHandler(nil)
		n.setTextChangeHandler(nil)
		n.setSelectionChangeHandler(nil)
		n.pickerCallbacks = pickerCallbacks{}
		n.menuCommandHandler = nil
		n.attachmentActionHandler = nil
		n.disclosureChangeHandler = nil
		n.dataTableInteractionHandler = nil
		n.dataTableRowHeaderHandler = nil
		n.dataTableColumnHandler = nil
		n.dataTableSelectionSetHandler = nil
		n.commandChangeHandler, n.commandActivateHandler = nil, nil
		n.treeChangeHandler, n.treeActivateHandler = nil, nil
		if n.buttonGroup != nil {
			n.buttonGroup.change, n.change = nil, nil
		}
		n.iconConfig, n.badgeConfig, n.paginationConfig, n.ratingConfig = nil, nil, nil, nil
		n.disclosureConfig, n.disclosureStyle = nil, nil
		n.disclosureHeadings, n.disclosureDivider = disclosureHeadingLayers{}, nil
		n.disclosureTitles = disclosureTitleStyles{}
		if n.slider != nil {
			n.slider.callback = nil
		}
	}
	a.sliderClosing = true
	a.closeRequested = true
	a.ptr = nil
	a.closed = true
	if !a.running {
		runtime.UnlockOSThread()
	}
	return nil
}
func (a *App) RequestClose() error {
	if err := a.check(); err != nil {
		return err
	}
	e := result(C.go_request_close(a.ptr))
	if e == nil {
		a.closeRequested = true
	}
	if e == nil && a.sliderNamespace != nil {
		a.sliderClosing = true
	}
	return e
}

// SetFontFallbacks replaces the SDL font chain; an empty list clears it.
func (a *App) SetFontFallbacks(paths []string) error {
	if e := a.check(); e != nil {
		return e
	}
	if len(paths) > 32 {
		return errors.New("too many font fallbacks")
	}
	if len(paths) == 0 {
		return result(C.go_set_font_fallbacks(a.ptr, nil, 0))
	}
	csPaths := make([]*C.char, len(paths))
	defer func() {
		for _, p := range csPaths {
			if p != nil {
				C.free(unsafe.Pointer(p))
			}
		}
	}()
	for i, p := range paths {
		if p == "" || !filepath.IsAbs(p) {
			return errors.New("font fallback path must be absolute")
		}
		if e := valid(p); e != nil {
			return e
		}
		csPaths[i] = cs(p)
	}
	return result(C.go_set_font_fallbacks(a.ptr, (**C.char)(unsafe.Pointer(&csPaths[0])), C.uint32_t(len(csPaths))))
}

// SupportsFontPlaceholders reports whether this native SDL app can draw missing-glyph placeholders.
func (a *App) SupportsFontPlaceholders() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	var supported C.uint32_t
	err := result(C.go_font_placeholders_supported(a.ptr, &supported))
	return supported != 0, err
}

// SetFontPlaceholders enables placeholders after the font fallback chain is exhausted.
// Call between frames. Passing false restores strict coverage.
func (a *App) SetFontPlaceholders(enabled bool) error {
	if err := a.check(); err != nil {
		return err
	}
	var value C.uint32_t
	if enabled {
		value = 1
	}
	return result(C.go_set_font_placeholders(a.ptr, value))
}

func keyID(h C.cui_bridge_node) uint64 { return uint64(h.slot)<<32 | uint64(h.generation) }
func Row(key string) *Node             { return &Node{kind: 1, key: key, size: int(Base)} }
func Column(key string) *Node          { return &Node{kind: 2, key: key, size: int(Base)} }
func RootView(key string) *Node        { return &Node{kind: 76, key: key} }
func (n *Node) RootPadding(padding float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 76 || n.removed || !finite(padding) || padding < 0 || padding > 256 {
		n.err = errors.New("invalid root padding")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if e := result(C.go_set_root_padding(n.app.ptr, n.handle, C.float(padding))); e != nil {
			n.err = e
			return n
		}
	}
	n.rootPadding, n.hasRootPadding = padding, true
	return n
}
func Label(text string) *Node { return &Node{kind: 3, text: text, size: int(Base)} }
func Button(key string) *Node { return &Node{kind: buttonKind, key: key, size: int(Base)} }
func (n *Node) Key(key string) *Node {
	if n.err != nil {
		return n
	}
	if n.app != nil {
		n.err = errors.New("cannot change key after mount")
		return n
	}
	n.key = key
	return n
}
func (n *Node) Children(v ...*Node) *Node {
	if n.err != nil {
		return n
	}
	if n.app != nil {
		n.err = errors.New("cannot add children after mount")
	} else {
		n.children = append(n.children, v...)
	}
	return n
}
func (n *Node) Err() error { return n.err }
func (n *Node) Text(v string) *Node {
	if n.err != nil {
		return n
	}
	n.err = n.SetText(v)
	return n
}
func (n *Node) SetText(v string) error {
	if err := valid(v); err != nil {
		return err
	}
	if n.removed {
		return errors.New("removed node")
	}
	if err := n.validateAttachmentLabel(v); err != nil {
		return err
	}
	if n.iconConfig != nil || n.kind == configuredBadgeKind {
		return errors.New("use configuration to set Icon or Badge text")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if err := n.setNativeText(v); err != nil {
			return err
		}
	}
	n.text = v
	return nil
}
func (n *Node) setNativeText(v string) error {
	s := cs(v)
	defer C.free(unsafe.Pointer(s))
	return result(C.go_set_text(n.app.ptr, n.handle, s))
}
func (n *Node) GapPx(v float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 1 && n.kind != 2 || !finite(v) || v < 0 {
		n.err = errors.New("invalid gap")
		return n
	}
	n.gap = v
	if n.app != nil {
		if err := n.app.check(); err != nil {
			n.err = err
		} else {
			n.err = result(C.go_set_gap(n.app.ptr, n.handle, C.float(v)))
		}
	}
	return n
}
func (n *Node) GapUnits(v float32) *Node { return n.GapPx(4 * v) }
func (n *Node) Variant(v Variant) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 4 || v < Primary || v > Ghost {
		n.err = errors.New("invalid variant")
		return n
	}
	n.variant = int(v)
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_button_variant(n.app.ptr, n.handle, C.cui_bridge_button_variant(v)))
		}
	}
	return n
}
func (n *Node) Size(v Size) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 4 || v < Inherit || v > Size9XL {
		n.err = errors.New("invalid size")
		return n
	}
	n.size = int(v)
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_button_size(n.app.ptr, n.handle, C.cui_bridge_button_size(v)))
		}
	}
	return n
}

// StepperDensity selects the source visual proportions.
type StepperDensity uint32

const (
	StepperMD StepperDensity = iota
	StepperXS
	StepperSM
	StepperLG
)

// StepperVisual opts into connectors/icons; selection still dispatches aggregate CHANGE.
func (n *Node) StepperVisual(enabled, vertical bool, density StepperDensity) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 44 || density > StepperLG {
		n.err = errors.New("invalid Stepper visual options")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		var on, axis C.uint32_t
		if enabled {
			on = 1
		}
		if vertical {
			axis = 1
		}
		if e := result(C.go_set_stepper_visual(n.app.ptr, n.handle, on, axis, C.uint32_t(density))); e != nil {
			n.err = e
			return n
		}
	}
	n.stepperVisual, n.stepperVertical, n.stepperDensity, n.hasStepperVisual = enabled, vertical, density, true
	n.stepperFill, n.stepperWrappedFill, n.stepperCenteredFill = false, false, false
	return n
}

// ErrStepperFillUnavailable indicates that the selected provider lacks filled steppers.
var ErrStepperFillUnavailable = errors.New("Stepper fill unavailable from bridge provider")

// SupportsStepperFill reports whether the loaded provider offers filled Stepper presentation.
func (a *App) SupportsStepperFill() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_stepper_fill_supported() != 0, nil
}

// StepperFill fills the available width when width is zero; zero height is intrinsic.
// A subsequent StepperVisual call restores ordinary presentation.
func (n *Node) StepperFill(vertical bool, density StepperDensity, width, height float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 44 || density > StepperLG || !(0 <= width && width <= 4096 && 0 <= height && height <= 4096) {
		n.err = errors.New("invalid Stepper fill options")
		return n
	}
	if n.app != nil {
		supported, err := n.app.SupportsStepperFill()
		if err != nil {
			n.err = err
			return n
		}
		if !supported {
			n.err = ErrStepperFillUnavailable
			return n
		}
		var axis C.uint32_t
		if vertical {
			axis = 1
		}
		if err := result(C.go_stepper_fill(n.app.ptr, n.handle, axis, C.uint32_t(density), C.float(width), C.float(height))); err != nil {
			n.err = err
			return n
		}
	}
	n.stepperFill, n.stepperWrappedFill, n.stepperCenteredFill, n.hasStepperVisual = true, false, false, false
	n.stepperVertical, n.stepperDensity = vertical, density
	n.stepperFillWidth, n.stepperFillHeight = width, height
	return n
}

// ErrStepperWrappedFillUnavailable indicates that the selected provider lacks wrapped filled steppers.
var ErrStepperWrappedFillUnavailable = errors.New("Stepper wrapped fill unavailable from bridge provider")

// SupportsStepperWrappedFill independently probes wrapped Fill without affecting ordinary Fill.
func (a *App) SupportsStepperWrappedFill() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_stepper_wrapped_fill_supported() != 0, nil
}

// StepperWrappedFill wraps Title and description in equal horizontal lanes or beside vertical indicators.
// Zero width grows with the parent; zero height fits the wrapped rows.
// A subsequent StepperVisual call restores ordinary presentation.
func (n *Node) StepperWrappedFill(vertical bool, density StepperDensity, width, height float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 44 || density > StepperLG || !(0 <= width && width <= 4096 && 0 <= height && height <= 4096) {
		n.err = errors.New("invalid Stepper wrapped fill options")
		return n
	}
	if n.app != nil {
		supported, err := n.app.SupportsStepperWrappedFill()
		if err != nil {
			n.err = err
			return n
		}
		if !supported {
			n.err = ErrStepperWrappedFillUnavailable
			return n
		}
		var axis C.uint32_t
		if vertical {
			axis = 1
		}
		if err := result(C.go_stepper_wrapped_fill(n.app.ptr, n.handle, axis, C.uint32_t(density), C.float(width), C.float(height))); err != nil {
			n.err = err
			return n
		}
	}
	n.stepperWrappedFill, n.stepperFill, n.stepperCenteredFill, n.hasStepperVisual = true, false, false, false
	n.stepperVertical, n.stepperDensity = vertical, density
	n.stepperFillWidth, n.stepperFillHeight = width, height
	return n
}

// ErrStepperCenteredFillUnavailable indicates that the selected provider lacks centered filled steppers.
var ErrStepperCenteredFillUnavailable = errors.New("Stepper centered fill unavailable from bridge provider")

// SupportsStepperCenteredFill independently probes centered Fill without affecting ordinary Fill.
func (a *App) SupportsStepperCenteredFill() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_stepper_centered_fill_supported() != 0, nil
}

// StepperCenteredFill centers horizontal labels and vertically centers each vertical marker beside its label.
// Zero width grows with the parent; zero height fits the centered rows.
// A subsequent StepperVisual call restores ordinary presentation.
func (n *Node) StepperCenteredFill(vertical bool, density StepperDensity, width, height float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 44 || density > StepperLG || !(0 <= width && width <= 4096 && 0 <= height && height <= 4096) {
		n.err = errors.New("invalid Stepper centered fill options")
		return n
	}
	if n.app != nil {
		supported, err := n.app.SupportsStepperCenteredFill()
		if err != nil {
			n.err = err
			return n
		}
		if !supported {
			n.err = ErrStepperCenteredFillUnavailable
			return n
		}
		var axis C.uint32_t
		if vertical {
			axis = 1
		}
		if err := result(C.go_stepper_centered_fill(n.app.ptr, n.handle, axis, C.uint32_t(density), C.float(width), C.float(height))); err != nil {
			n.err = err
			return n
		}
	}
	n.stepperCenteredFill, n.stepperFill, n.stepperWrappedFill, n.hasStepperVisual = true, false, false, false
	n.stepperVertical, n.stepperDensity = vertical, density
	n.stepperFillWidth, n.stepperFillHeight = width, height
	return n
}

// DesignSize applies the shared scale to Button, Avatar, Pagination, Stepper and Attachment.
func (n *Node) DesignSize(v DesignSize) *Node {
	if n.kind == 4 {
		return n.Size(v)
	}
	if n.err != nil {
		return n
	}
	if (n.kind != 30 && n.kind != 42 && n.kind != 44 && n.kind != C.CUI_BRIDGE_ATTACHMENT) || v < Inherit || v > Size9XL {
		n.err = errors.New("design size requires Button, Avatar, Pagination, Stepper or Attachment and a supported size")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if n.kind == 42 && C.go_pagination_supported() == 0 {
			n.err = ErrPaginationOptionsUnavailable
			return n
		}
		if e := result(C.go_set_design_size(n.app.ptr, n.handle, C.cui_bridge_button_size(v))); e != nil {
			n.err = e
			return n
		}
	}
	n.designSize = int(v)
	n.hasDesignSize = true
	return n
}

// IdentityColors enables Avatar identity colors with zero or one hue (0..11).
func (n *Node) IdentityColors(enabled bool, hue ...uint8) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 30 || len(hue) > 1 || (len(hue) == 1 && hue[0] > 11) {
		n.err = errors.New("identity colors requires Avatar and optional hue 0..11")
		return n
	}
	var h uint8
	if len(hue) == 1 {
		h = hue[0]
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if e := result(C.go_set_avatar_identity(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)), C.uint32_t(btoi(len(hue) == 1)), C.uint32_t(h))); e != nil {
			n.err = e
			return n
		}
	}
	n.avatarIdentity = enabled
	n.avatarCustomHue = len(hue) == 1
	n.avatarHue = h
	n.hasAvatarIdentity = true
	return n
}

// AnonymousIcon supplies an owned named SVG fallback for an empty Avatar name.
func (n *Node) AnonymousIcon(enabled bool, name string) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 30 {
		n.err = errors.New("anonymous icon requires Avatar")
		return n
	}
	if e := valid(name); e != nil {
		n.err = e
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		p := cs(name)
		e := result(C.go_set_avatar_placeholder(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)), p))
		C.free(unsafe.Pointer(p))
		if e != nil {
			n.err = e
			return n
		}
	}
	n.avatarAnonymous = enabled
	n.avatarPlaceholder = name
	n.hasAvatarPlaceholder = true
	return n
}
func (n *Node) Rounding(v Rounding, r float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 4 || v < Theme || v > Custom || !finite(r) || r < 0 {
		n.err = errors.New("invalid rounding")
		return n
	}
	n.rounding = int(v)
	n.radius = r
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_button_rounding(n.app.ptr, n.handle, C.cui_bridge_button_rounding(v), C.float(r)))
		}
	}
	return n
}
func (n *Node) RoundedMD() *Node { return n.Rounding(Theme, 0) }
func (n *Node) Disabled(v bool) *Node {
	if n.kind == 81 {
		if e := n.sliderCheck(); e != nil {
			n.err = e
			return n
		}
		if n.app != nil {
			if e := result(C.go_set_disabled(n.app.ptr, n.handle, C.uint32_t(btoi(v)))); e != nil {
				n.err = e
				return n
			}
		}
		n.disabled = v
		return n
	}
	if n.err != nil {
		return n
	}
	if !(n.dialogSlot != 0 || n.dialogOptions != nil || n.attachmentSlot != 0 || n.notificationSlot != 0 ||
		n.kind == 52 || n.kind == 4 || n.kind == configuredBadgeKind || (n.kind >= 5 && n.kind <= 9) || (n.kind >= 12 && n.kind <= 15) || (n.kind >= 17 && n.kind <= 23) || n.kind == 28 || n.kind == 29 || (n.kind >= 40 && n.kind <= 44) || n.kind == 48 || (n.kind >= 54 && n.kind <= 61) || (n.kind >= 65 && n.kind <= 69) || n.kind == 71 || n.kind == 73 || n.kind == 74 || n.kind == 75 || n.kind == 77 || n.kind == 78 || n.kind == 79 || n.kind == buttonGroupKind) {
		n.err = errors.New("disabled requires control")
		return n
	}
	n.disabled = v
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else if n.kind == 4 {
			n.err = result(C.go_set_button_disabled(n.app.ptr, n.handle, C.uint32_t(btoi(v))))
		} else {
			n.err = result(C.go_set_disabled(n.app.ptr, n.handle, C.uint32_t(btoi(v))))
		}
	}
	return n
}
func btoi(v bool) int {
	if v {
		return 1
	}
	return 0
}
func (n *Node) HoverRGBA(r, g, b, a uint8) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 4 {
		n.err = errors.New("hover requires button")
		return n
	}
	n.hover = [4]uint8{r, g, b, a}
	n.hasHover = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_button_hover_rgba(n.app.ptr, n.handle, C.uint8_t(r), C.uint8_t(g), C.uint8_t(b), C.uint8_t(a)))
		}
	}
	return n
}
func (n *Node) OnClick(fn func(Event)) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 4 && n.kind != 23 && n.kind != 20 && n.kind != 62 {
		n.err = errors.New("click requires button")
		return n
	}
	n.click = fn
	return n
}
func (a *App) Mount(root *Node) error {
	if err := a.check(); err != nil {
		return err
	}
	if a.root != nil {
		return errors.New("root already mounted")
	}
	seen := map[*Node]bool{}
	keys := map[string]bool{}
	usesSpinner := false
	usesResponsiveSkeleton := false
	usesButtonGroupSelection := false
	usesInputSubmit := false
	usesBooleanCallbacks := false
	scalarChangeHandlers := 0
	textChangeHandlers := 0
	selectionChangeHandlers := 0
	usesComboBoxCallbacks := false
	usesMenuCommands := false
	usesAttachmentCallbacks := false
	usesDisclosureCallbacks := false
	usesDataTableInteractions := false
	usesDataTableRowHeaderEvents := false
	usesDataTableColumnEvents := false
	usesDataTableSelectionSetCallbacks := false
	usesCommands := false
	usesTreeChanges := false
	usesTreeActivations := false
	var dialogCallbacks dialogCallbackCategories
	var pickerCategories pickerCallbackMask
	var visit func(*Node, *Node, int, bool, bool, bool, bool) error
	visit = func(n, parent *Node, d int, content, attachmentContent, notificationContent, settingsContent bool) error {
		if n == nil || seen[n] || n.app != nil || n.removed {
			return errors.New("invalid or reused node")
		}
		if attachmentContent && n.kind == int(C.CUI_BRIDGE_NOTIFICATION) {
			return errors.New("Notification cannot be nested inside an Attachment slot")
		}
		seen[n] = true
		if err := a.validateButtonGroup(n, parent); err != nil {
			return err
		}
		usesButtonGroupSelection = usesButtonGroupSelection ||
			(n.buttonGroup != nil && n.buttonGroup.mode != ButtonGroupAction)
		if n.buttonFocus != nil && *n.buttonFocus != ButtonFocusLegacy && C.go_button_focus_supported() == 0 {
			return ErrButtonFocusUnavailable
		}
		if len(n.buttonPaint) != 0 && C.go_button_paint_supported() == 0 {
			return ErrButtonPaintUnavailable
		}
		if n.textDefaults != nil && C.go_text_defaults_supported() == 0 {
			return ErrTextDefaultsUnavailable
		}
		if (n.inputLayout != nil || n.inputHint != "") && C.go_input_layout_supported() == 0 {
			return ErrInputLayoutUnavailable
		}
		if n.kind == textareaKind && (n.textareaLayout != nil || n.detail != "") &&
			C.go_textarea_layout_supported() == 0 {
			return ErrTextareaLayoutUnavailable
		}
		if len(n.suppressedEditKeys) != 0 {
			if settingsContent {
				return errSettingsEditShortcuts
			}
			if C.go_edit_shortcuts_supported() == 0 {
				return ErrEditShortcutsUnavailable
			}
		}
		if n.captureSubmit {
			if settingsContent {
				return errSettingsInputSubmit
			}
			if C.go_input_submit_supported() == 0 {
				return ErrInputSubmitUnavailable
			}
			usesInputSubmit = true
		}
		if n.notificationCardStyle != nil && C.go_notification_card_style_supported() == 0 {
			return ErrNotificationCardStyleUnavailable
		}
		if n.notificationCloseStyle != nil && C.go_notification_close_style_supported() == 0 {
			return ErrNotificationCloseStyleUnavailable
		}
		if n.notificationAutoHide != nil && C.go_notification_auto_hide_supported() == 0 {
			return ErrNotificationAutoHideUnavailable
		}
		if (n.treeRowActivation || n.treeActivateHandler != nil) && C.go_tree_row_activation_supported() == 0 {
			return ErrTreeRowActivationUnavailable
		}
		if n.treeChangeHandler != nil && !usesTreeChanges {
			if err := a.requireTreeChangeCallbacks(); err != nil {
				return err
			}
			usesTreeChanges = true
		}
		usesTreeActivations = usesTreeActivations || n.treeActivateHandler != nil
		if err := a.validateNotificationContent(n, parent, notificationContent); err != nil {
			return err
		}
		if err := a.validateDialogComposition(n, parent); err != nil {
			return err
		}
		categories := n.dialogHandlerCategories()
		if err := a.requireDialogCallbacks(categories &^ dialogCallbacks); err != nil {
			return err
		}
		dialogCallbacks |= categories
		if n.booleanChangeHandler != nil && !usesBooleanCallbacks {
			if !a.SupportsBooleanChangeCallbacks() {
				return ErrBooleanChangeCallbacksUnavailable
			}
			usesBooleanCallbacks = true
		}
		if n.scalarChangeHandler != nil {
			if scalarChangeHandlers == 0 && !a.SupportsScalarChangeCallbacks() {
				return ErrScalarChangeCallbacksUnavailable
			}
			scalarChangeHandlers++
		}
		if n.textChangeHandler != nil {
			if textChangeHandlers == 0 && !a.SupportsTextChangeCallbacks() {
				return ErrTextChangeCallbacksUnavailable
			}
			textChangeHandlers++
		}
		if n.selectionChangeHandler != nil {
			if selectionChangeHandlers == 0 && !a.SupportsSelectionChangeCallbacks() {
				return ErrSelectionChangeCallbacksUnavailable
			}
			selectionChangeHandlers++
		}
		picker := n.pickerCallbacks.categories()
		if err := a.requirePickerCallbacks(picker &^ pickerCategories); err != nil {
			return err
		}
		pickerCategories |= picker
		if n.comboboxChangeHandler != nil && !usesComboBoxCallbacks {
			if err := a.requireComboBoxCallbacks(); err != nil {
				return err
			}
			usesComboBoxCallbacks = true
		}
		if n.menuCommandHandler != nil && !usesMenuCommands {
			if err := a.requireMenuCommandCallbacks(); err != nil {
				return err
			}
			usesMenuCommands = true
		}
		if n.attachmentActionHandler != nil && !usesAttachmentCallbacks {
			if err := a.requireAttachmentActions(); err != nil {
				return err
			}
			usesAttachmentCallbacks = true
		}
		if n.disclosureChangeHandler != nil && !usesDisclosureCallbacks {
			if err := a.requireDisclosureChangeNotifications(); err != nil {
				return err
			}
			usesDisclosureCallbacks = true
		}
		if n.captureDataTableInteractions {
			if !n.hasTableData {
				return errors.New("DataTable interactions require column headers")
			}
			if !usesDataTableInteractions && C.go_data_table_interactions_supported() == 0 {
				return ErrDataTableInteractionsUnavailable
			}
			usesDataTableInteractions = true
		}
		if n.tableRowHeaders || n.captureDataTableRowHeaderEvents {
			if !n.hasTableData {
				return errors.New("DataTable row headers require a bound matrix")
			}
			if n.tableRowHeaders && C.go_row_header_layout_supported() == 0 {
				return ErrDataTableRowHeadersUnavailable
			}
			if n.captureDataTableRowHeaderEvents {
				if !usesDataTableRowHeaderEvents && C.go_row_header_events_supported() == 0 {
					return ErrDataTableRowHeaderEventsUnavailable
				}
				usesDataTableRowHeaderEvents = true
			}
		}
		if n.tableColumns != nil && C.go_data_table_columns_supported() == 0 {
			return ErrDataTableColumnsUnavailable
		}
		if n.tablePinnedColumnCount != 0 && C.go_column_pinning_supported() == 0 {
			return ErrDataTableColumnPinningUnavailable
		}
		if n.tableLoading && C.go_table_loading_supported() == 0 {
			return ErrDataTableLoadingUnavailable
		}
		if n.tableSelectionCapacity != 0 && C.go_table_selection_supported() == 0 {
			return ErrDataTableMultiSelectionUnavailable
		}
		if n.captureDataTableSelectionSets {
			if err := a.requireDataTableSelectionSetEvents(); err != nil {
				return err
			}
			usesDataTableSelectionSetCallbacks = usesDataTableSelectionSetCallbacks || n.dataTableSelectionSetHandler != nil
		}
		if n.captureDataTableColumnEvents {
			if !n.hasTableData {
				return errors.New("DataTable column event capture requires column headers")
			}
			if !usesDataTableColumnEvents && C.go_data_table_column_events_supported() == 0 {
				return ErrDataTableColumnEventsUnavailable
			}
			usesDataTableColumnEvents = true
		}
		if (n.commandChangeHandler != nil || n.commandActivateHandler != nil) && !usesCommands {
			if err := a.requireCommandCallbacks(); err != nil {
				return err
			}
			usesCommands = true
		}
		if err := a.validateAttachmentSlots(n, parent); err != nil {
			return err
		}
		if err := a.validateCarouselSlots(n, parent); err != nil {
			return err
		}
		if err := validateDataTableContent(n, parent); err != nil {
			return err
		}
		if n.tableContent != nil && C.go_table_content_supported() == 0 {
			return ErrDataTableContentUnavailable
		}
		if n.kbdStyle != nil && C.go_kbd_style_supported() == 0 {
			return ErrKbdStyleUnavailable
		}
		if n.kbdStroke != nil && C.go_kbd_stroke_supported() == 0 {
			return ErrKbdStrokeUnavailable
		}
		if n.virtualListAxis == VirtualListHorizontal && C.go_virtual_list_axis_supported() == 0 {
			return ErrVirtualListAxisUnavailable
		}
		if n.carouselAxis == CarouselVertical && C.go_carousel_axis_supported() == 0 {
			return ErrCarouselAxisUnavailable
		}
		if n.carouselLooping && C.go_carousel_looping_supported() == 0 {
			return ErrCarouselLoopingUnavailable
		}
		if n.carouselControls != 0 && C.go_carousel_controls_supported() == 0 {
			return ErrCarouselControlsUnavailable
		}
		if n.carouselControlSizes != (CarouselControlSizes{}) && C.go_carousel_control_sizes_supported() == 0 {
			return ErrCarouselControlSizesUnavailable
		}
		if n.carouselBasis > 0 {
			if parent == nil || parent.kind != int(C.CUI_BRIDGE_CAROUSEL) {
				return errors.New("CarouselBasis requires a direct Carousel Item")
			}
			if C.go_carousel_basis_supported() == 0 {
				return ErrCarouselBasisUnavailable
			}
		}
		if n.carouselFit {
			if parent == nil || parent.kind != int(C.CUI_BRIDGE_CAROUSEL) {
				return errors.New("CarouselFit requires a direct Carousel Item")
			}
			if C.go_carousel_fit_supported() == 0 {
				return ErrCarouselFitUnavailable
			}
		}
		if content && !radioContentKind(n.kind) {
			return errors.New("Control decorations require passive content")
		}
		if len(n.radioPaints) != 0 {
			if n.kind == int(C.CUI_BRIDGE_ITEM) && (parent == nil || parent.kind != int(C.CUI_BRIDGE_RADIO_GROUP)) {
				return errors.New("Radio paint requires a direct RadioGroup Item")
			}
			if C.go_radio_paint_supported() == 0 {
				return ErrRadioPaintUnavailable
			}
		}
		if n.radioTooltipText != "" {
			if n.kind == int(C.CUI_BRIDGE_ITEM) && (parent == nil || parent.kind != int(C.CUI_BRIDGE_RADIO_GROUP)) {
				return errors.New("Radio tooltip requires a direct RadioGroup Item")
			}
			if C.go_radio_tooltip_supported() == 0 {
				return ErrRadioTooltipUnavailable
			}
		}
		if n.radioContent {
			if parent == nil || parent.kind != int(C.CUI_BRIDGE_RADIO_GROUP) {
				return errors.New("decorative content requires a direct RadioGroup Item")
			}
			if C.go_radio_content_supported() == 0 {
				return ErrRadioItemContentUnavailable
			}
		}
		if n.tableRowCapacity != 0 {
			if err := a.requireDataTableCapacity(n.tableRowCapacity); err != nil {
				return err
			}
		} else if n.tableRowKeys != nil && C.go_data_table_keyed_supported() == 0 {
			return ErrKeyedDataTableUnavailable
		}
		if n.tableLoadMore {
			if C.go_data_table_paging_supported() == 0 {
				return ErrDataTablePagingUnavailable
			}
			if !n.hasTableData {
				return errors.New("DataTable paging requires column headers")
			}
		}
		if d > 128 {
			return errors.New("tree too deep")
		}
		if n.kind == 76 && d != 1 {
			return errors.New("RootView must be the root")
		}
		if n.kind == 78 {
			if len(n.children) == 0 || len(n.children) > 16 {
				return errors.New("Questionnaire needs 1..16 questions")
			}
			total := 0
			for _, q := range n.children {
				if q == nil || q.kind != 20 || len(q.children) == 0 {
					return errors.New("Questionnaire questions require Item choices")
				}
				total += len(q.children)
				for _, c := range q.children {
					if c == nil || c.kind != 20 || len(c.children) > 0 {
						return errors.New("Questionnaire choices must be leaf Items")
					}
				}
			}
			if total > 256 {
				return errors.New("Questionnaire exceeds 256 choices")
			}
		}
		if n.kind == 80 {
			if len(n.children) == 0 || len(n.children) > 8 {
				return errors.New("Settings needs 1..8 pages")
			}
			groups, fields := 0, 0
			for _, page := range n.children {
				if page == nil || page.kind != 20 || len(page.children) == 0 || len(page.children) > 8 {
					return errors.New("Settings pages need 1..8 Item groups")
				}
				groups += len(page.children)
				for _, group := range page.children {
					if group == nil || group.kind != 20 || len(group.children) == 0 || len(group.children) > 16 {
						return errors.New("Settings groups need 1..16 fields")
					}
					fields += len(group.children)
					for _, field := range group.children {
						if field == nil || (field.kind != 5 && field.kind != 7 && field.kind != 12 && field.kind != 14) || len(field.children) > 0 {
							return errors.New("invalid Settings field")
						}
						if field.inputLayout != nil || field.inputHint != "" {
							return errors.New("Input options are unavailable for built-in Settings fields")
						}
					}
				}
			}
			if groups > 32 || fields > 128 {
				return errors.New("Settings exceeds group or field limit")
			}
		}
		if n.err != nil {
			return n.err
		}
		if n.iconConfig != nil {
			if _, err := a.iconPresentationHandle(*n.iconConfig); err != nil {
				return err
			}
		}
		if n.badgeConfig != nil {
			if err := a.requireConfiguredBadge(); err != nil {
				return err
			}
			if _, _, err := n.badgeConfig.wire(a); err != nil {
				return err
			}
		}
		if n.radioTabIndex != nil && C.go_radio_tab_index_supported() == 0 {
			return ErrRadioTabIndexUnavailable
		}
		if n.radioMotion && C.go_radio_motion_supported() == 0 {
			return ErrRadioMotionUnavailable
		}
		if n.stepperWrappedFill && C.go_stepper_wrapped_fill_supported() == 0 {
			return ErrStepperWrappedFillUnavailable
		}
		if n.stepperCenteredFill && C.go_stepper_centered_fill_supported() == 0 {
			return ErrStepperCenteredFillUnavailable
		}
		if n.stepperFill && C.go_stepper_fill_supported() == 0 {
			return ErrStepperFillUnavailable
		}
		usesSpinner = usesSpinner || n.spinnerConfig != nil
		usesResponsiveSkeleton = usesResponsiveSkeleton || n.skeletonConfig != nil
		if n.paginationCustomSize != 0 && C.go_pagination_custom_supported() == 0 {
			return ErrPaginationCustomSizeUnavailable
		}
		if n.kind == 42 && (n.paginationConfig != nil || n.hasDesignSize) && C.go_pagination_supported() == 0 {
			return ErrPaginationOptionsUnavailable
		}
		if n.ratingConfig != nil {
			if C.go_rating_supported() == 0 {
				return ErrRatingOptionsUnavailable
			}
			if _, err := n.ratingConfig.wire(a); err != nil {
				return err
			}
		}
		if (n.disclosureConfig != nil || n.disclosureStyle != nil) && C.go_disclosure_supported() == 0 {
			return ErrDisclosureOptionsUnavailable
		}
		if n.disclosureStyle != nil && n.kind == C.CUI_BRIDGE_ITEM &&
			(parent == nil || parent.kind != C.CUI_BRIDGE_ACCORDION) {
			return errors.New("disclosure trigger style requires a direct Accordion Item")
		}
		if n.disclosureHeadings != (disclosureHeadingLayers{}) {
			if C.go_disclosure_heading_supported() == 0 {
				return ErrDisclosureOptionsUnavailable
			}
			if n.kind == C.CUI_BRIDGE_ITEM && (parent == nil || parent.kind != C.CUI_BRIDGE_ACCORDION) {
				return errors.New("disclosure heading requires a direct Accordion Item")
			}
		}
		if n.disclosureTitles != (disclosureTitleStyles{}) {
			if C.go_disclosure_title_supported() == 0 {
				return ErrDisclosureOptionsUnavailable
			}
			if n.kind == C.CUI_BRIDGE_ITEM && (parent == nil || parent.kind != C.CUI_BRIDGE_ACCORDION) {
				return errors.New("disclosure title style requires a direct Accordion Item")
			}
		}
		if n.disclosureDivider != nil && C.go_disclosure_divider_supported() == 0 {
			return ErrDisclosureOptionsUnavailable
		}
		if n.attachmentActions != 0 && C.go_attachment_actions_supported() == 0 {
			return ErrAttachmentActionsUnavailable
		}
		if n.key == "" {
			n.key = fmt.Sprintf("go-%p", n)
		}
		if err := valid(n.key); err != nil {
			return err
		}
		if err := valid(n.text); err != nil {
			return err
		}
		if keys[n.key] {
			return errors.New("duplicate key")
		}
		keys[n.key] = true
		if n.kind >= 3 && n.kind != 52 && n.kind != 15 && n.kind != 17 && n.kind != 18 && n.kind != 19 && n.kind != 20 && n.kind != 21 && n.kind != 22 && n.kind != 23 && n.kind != 24 && n.kind != 26 && n.kind != 27 && n.kind != 29 && n.kind != 33 && n.kind != 40 && n.kind != 41 && n.kind != 44 && n.kind != 45 && n.kind != 46 && n.kind != 47 && n.kind != 48 && n.kind != 49 && n.kind != 54 && n.kind != 60 && n.kind != 61 && n.kind != 62 && n.kind != 63 && n.kind != 64 && n.kind != 65 && n.kind != 66 && n.kind != 70 && n.kind != int(C.CUI_BRIDGE_DATA_TABLE) && n.kind != 73 && n.kind != 74 && n.kind != 75 && n.kind != 76 && n.kind != 78 && n.kind != 79 && n.kind != 80 && n.kind != configuredBadgeKind && n.kind != buttonGroupKind && n.dialogOptions == nil && len(n.children) > 0 {
			return errors.New("leaf has children")
		}
		if (n.kind == 54 || n.kind == 60 || n.kind == 64 || n.kind == 66 || n.kind == 73 || n.kind == 74 || n.kind == 75 || n.kind == 79) && len(n.children) > 64 {
			return errors.New("tree exceeds 64 Items")
		}
		if n.kind == 17 || n.kind == 18 || n.kind == 19 || n.kind == 21 || n.kind == 22 || n.kind == 23 || n.kind == 40 || n.kind == 41 || n.kind == 44 || n.kind == 45 || n.kind == 47 || n.kind == 48 || n.kind == 49 || n.kind == 54 || n.kind == 60 || n.kind == 61 || n.kind == 64 || n.kind == 66 || n.kind == 70 || n.kind == 73 || n.kind == 74 || n.kind == 75 || n.kind == 79 {
			for _, ch := range n.children {
				if ch == nil || ch.kind != 20 {
					return errors.New("group children must be Item")
				}
			}
		}
		for _, ch := range n.children {
			if err := visit(ch, n, d+1, content || n.radioContent || n.carouselSlot != 0 || n.tableContent != nil,
				attachmentContent || n.attachmentSlot != 0, notificationContent || n.notificationSlot != 0,
				settingsContent || n.kind == int(C.CUI_BRIDGE_SETTINGS)); err != nil {
				return err
			}
		}
		return nil
	}
	if err := visit(root, nil, 1, false, false, false, false); err != nil {
		return err
	}
	if usesSpinner && C.go_spinner_supported() == 0 {
		return ErrSpinnerPresentationUnavailable
	}
	if usesResponsiveSkeleton && C.go_skeleton_supported() == 0 {
		return ErrSkeletonPresentationUnavailable
	}
	if e := a.timePreflight(root); e != nil {
		return e
	}
	if e := a.sliderPreflight(root); e != nil {
		return e
	}
	var mountedAttachmentPreviews []*Node
	var mountedButtonPaints []*Node
	var add func(*Node, C.cui_bridge_node) error
	add = func(n *Node, p C.cui_bridge_node) error {
		key := cs(n.key)
		defer C.free(unsafe.Pointer(key))
		var h C.cui_bridge_node
		if n.notificationAction {
			if e := result(C.go_notification_action_create(a.ptr, p, key, &h)); e != nil {
				return e
			}
		} else if n.notificationSlot != 0 {
			if e := result(C.go_notification_slot_create(a.ptr, p, C.uint32_t(n.notificationSlot), key, &h)); e != nil {
				return e
			}
		} else if n.dialogSlot != 0 {
			if e := result(C.go_dialog_slot_create(a.ptr, p, C.uint32_t(n.dialogSlot), key, &h)); e != nil {
				return e
			}
		} else if n.attachmentSlot != 0 {
			if e := result(C.go_attachment_slot_create(a.ptr, p, C.uint32_t(n.attachmentSlot), key, C.float(n.attachmentSlotWidth), &h)); e != nil {
				return e
			}
		} else if address := n.tableContent; address != nil {
			if err := result(C.go_create_table_content(a.ptr, p, C.uint32_t(address.row), C.uint32_t(address.column), key, &h)); err != nil {
				return err
			}
		} else if n.carouselSlot != 0 {
			if e := result(C.go_carousel_create_slot(a.ptr, p, C.uint32_t(n.carouselSlot), key, &h)); e != nil {
				return e
			}
		} else if n.kind == 81 {
			c, v := sliderWireConfig(n.slider.config), sliderWireValue(n.slider.confirmed)
			if e := result(C.go_slider_create(a.ptr, p, key, &c, &v, &h)); e != nil {
				return e
			}
		} else if n.kind == configuredBadgeKind {
			badge, err := a.createNativeBadge(n, p, key)
			if err != nil {
				return err
			}
			h = badge
		} else {
			if err := result(C.go_node_create(a.ptr, p, C.cui_bridge_kind(n.kind), key, &h)); err != nil {
				return err
			}
		}
		n.app = a
		n.handle = h
		a.nodes[keyID(h)] = n
		if n.dialogOptions != nil {
			if err := n.configureDialog(n.dialogOptions); err != nil {
				return err
			}
		}
		if n.dialogAction != DialogActionNone {
			if err := n.setDialogAction(n.dialogAction); err != nil {
				return err
			}
		}
		for layer, paint := range n.radioPaints {
			if err := n.SetRadioPaint(layer, paint); err != nil {
				return err
			}
		}
		if n.radioTooltipText != "" {
			if err := n.SetRadioTooltip(n.radioTooltipText, n.radioTooltipDelay); err != nil {
				return err
			}
		}
		if n.radioContent {
			if err := n.SetRadioItemContent(true); err != nil {
				return err
			}
		}
		if n.radioTabIndex != nil {
			if err := n.SetRadioTabIndex(*n.radioTabIndex); err != nil {
				return err
			}
		}
		if n.radioMotion {
			if err := n.SetRadioMotion(true); err != nil {
				return err
			}
		}
		if n.spinnerConfig != nil {
			if e := n.configureMountedSpinner(*n.spinnerConfig); e != nil {
				return e
			}
		}
		if n.skeletonConfig != nil {
			if e := n.configureMountedSkeleton(*n.skeletonConfig); e != nil {
				return e
			}
		}
		if n.paginationCustomSize != 0 {
			if e := n.setMountedPaginationCustomSize(n.paginationCustomSize); e != nil {
				return e
			}
		}
		if n.paginationConfig != nil {
			if e := n.setPaginationConfig(n.paginationConfig); e != nil {
				return e
			}
		}
		if n.ratingConfig != nil {
			wire, err := n.ratingConfig.wire(a)
			if err != nil {
				return err
			}
			if err := n.setRatingWire(&wire); err != nil {
				return err
			}
		}
		if n.disclosureConfig != nil {
			if err := n.setDisclosureConfig(n.disclosureConfig); err != nil {
				return err
			}
		}
		if n.disclosureStyle != nil {
			if err := n.setDisclosureStyle(n.disclosureStyle); err != nil {
				return err
			}
		}
		for layer, heading := range n.disclosureHeadings {
			if heading != nil {
				if err := n.setDisclosureHeading(DisclosureHeadingLayer(layer), heading); err != nil {
					return err
				}
			}
		}
		for state, style := range n.disclosureTitles {
			if style != nil {
				if err := n.setDisclosureTitleState(DisclosureTitleState(state), style); err != nil {
					return err
				}
			}
		}
		if n.disclosureDivider != nil {
			if err := n.setDisclosureDivider(n.disclosureDivider); err != nil {
				return err
			}
		}
		if n.hasSettingsQuery {
			p := cs(n.settingsQuery)
			e := result(C.go_settings_set_query(a.ptr, h, p))
			C.free(unsafe.Pointer(p))
			if e != nil {
				return e
			}
		}
		if n.hasQuestionConfig {
			if e := result(C.go_questionnaire_set_question(a.ptr, h, C.uint32_t(btoi(n.questionRequired)), C.uint32_t(btoi(n.questionMultiple)))); e != nil {
				return e
			}
		}
		if n.hasRootPadding {
			if e := result(C.go_set_root_padding(a.ptr, h, C.float(n.rootPadding))); e != nil {
				return e
			}
		}
		if n.kind == 59 && n.hasTotal {
			if e := result(C.go_set_total(a.ptr, h, C.uint32_t(n.total))); e != nil {
				return e
			}
		}
		if n.text != "" {
			if err := n.setNativeText(n.text); err != nil {
				return err
			}
		}
		if n.hasTextViewFormat {
			if e := result(C.go_set_text_view_format(a.ptr, h, C.uint32_t(n.textViewFormat))); e != nil {
				return e
			}
		}
		if n.hasChartKind {
			if e := result(C.go_chart_set_kind(a.ptr, h, C.uint32_t(n.chartKind))); e != nil {
				return e
			}
		}
		if n.hasChartData {
			if e := n.SetData(n.chartData); e != nil {
				return e
			}
		}
		if n.hasTableData {
			if e := n.applyTable(n.tableHeaders, n.tableRows, n.tableRowKeys, n.tableRowCapacity); e != nil {
				return e
			}
			if n.tablePinnedColumnCount != 0 {
				if e := result(C.go_pin_table_columns(a.ptr, h, C.uint32_t(n.tablePinnedColumnCount))); e != nil {
					return e
				}
			}
			if n.tableLoading {
				if e := result(C.go_set_table_loading(a.ptr, h, 1)); e != nil {
					return e
				}
			}
			if n.tableRowHeaders {
				if e := result(C.go_configure_table_row_headers(a.ptr, h, 1, C.float(n.tableRowHeaderWidth))); e != nil {
					return e
				}
			}
			if n.captureDataTableRowHeaderEvents {
				if e := result(C.go_set_row_header_events(a.ptr, h, 1)); e != nil {
					return e
				}
			}
			if n.tableColumns != nil {
				if e := n.applyDataTableColumns(n.tableColumns); e != nil {
					return e
				}
			}
			if n.captureDataTableColumnEvents {
				if e := result(C.go_set_data_table_column_events(a.ptr, h, 1)); e != nil {
					return e
				}
			}
			if n.captureDataTableInteractions {
				if e := result(C.go_set_data_table_interactions(a.ptr, h, 1)); e != nil {
					return e
				}
			}
		}
		if n.tableLoadMore {
			if e := n.ConfigureLoadMore(true, n.tableLoadMoreThreshold); e != nil {
				return e
			}
		}
		if n.hasTableSelectionMode {
			if e := result(C.go_data_table_set_selection_mode(a.ptr, h, C.uint32_t(n.tableSelectionMode))); e != nil {
				return e
			}
		}
		if n.tableSelectionCapacity != 0 {
			if e := result(C.go_table_selection_configure(a.ptr, h, C.uint32_t(n.tableSelectionCapacity))); e != nil {
				return e
			}
			if len(n.initialTableSelection) != 0 {
				if e := n.applyDataTableSelectionSet(n.initialTableSelection); e != nil {
					return e
				}
			}
		}
		if n.captureDataTableSelectionSets {
			if e := result(C.go_table_selection_capture(a.ptr, h, 1)); e != nil {
				return e
			}
		}
		if n.hasPlotPoints {
			if e := n.SetPoints(n.plotPoints); e != nil {
				return e
			}
		}
		if len(n.imagePixels) > 0 {
			e := result(C.go_set_image_rgba(a.ptr, h, (*C.uint8_t)(unsafe.Pointer(&n.imagePixels[0])), C.uint32_t(n.imageWidth), C.uint32_t(n.imageHeight), C.uint32_t(n.imageStride), C.uint32_t(len(n.imagePixels))))
			runtime.KeepAlive(n.imagePixels)
			if e != nil {
				return e
			}
		}
		if n.hasTime {
			if e := result(C.go_set_time(a.ptr, h, C.cui_bridge_time{hour: C.uint32_t(n.timeValue.Hour), minute: C.uint32_t(n.timeValue.Minute), second: C.uint32_t(n.timeValue.Second)})); e != nil {
				return e
			}
		}
		if n.timeLocalized != nil {
			if e := n.SetLocalizedTime(*n.timeLocalized); e != nil {
				return e
			}
		}
		if n.hasColor {
			if e := result(C.go_set_color_rgba(a.ptr, h, C.uint32_t(n.colorRGBA))); e != nil {
				return e
			}
		}
		if n.hasDate {
			if e := result(C.go_set_date(a.ptr, h, C.cui_bridge_date{year: C.int32_t(n.dateValue.Year), month: C.int32_t(n.dateValue.Month), day: C.int32_t(n.dateValue.Day)})); e != nil {
				return e
			}
		}
		if n.hasAttachmentStatus {
			if e := result(C.go_set_attachment_status(a.ptr, h, C.cui_bridge_attachment_status(n.attachmentStatus))); e != nil {
				return e
			}
		}
		if n.hasScrollExtent {
			if e := result(C.go_set_scroll_extent(a.ptr, h, C.float(n.scrollWidth), C.float(n.scrollHeight))); e != nil {
				return e
			}
		}
		if n.hasTotal && n.kind != 59 {
			if e := result(C.go_set_total(a.ptr, h, C.uint32_t(n.total))); e != nil {
				return e
			}
		}
		if n.hasStepStatus {
			if e := result(C.go_set_step_status(a.ptr, h, C.uint32_t(n.stepStatus))); e != nil {
				return e
			}
		}
		if n.stepperWrappedFill {
			if e := n.StepperWrappedFill(n.stepperVertical, n.stepperDensity, n.stepperFillWidth, n.stepperFillHeight).err; e != nil {
				return e
			}
		}
		if n.stepperCenteredFill {
			if e := n.StepperCenteredFill(n.stepperVertical, n.stepperDensity, n.stepperFillWidth, n.stepperFillHeight).err; e != nil {
				return e
			}
		}
		if n.stepperFill {
			if e := n.StepperFill(n.stepperVertical, n.stepperDensity, n.stepperFillWidth, n.stepperFillHeight).err; e != nil {
				return e
			}
		}
		if n.hasStepperVisual {
			if e := n.StepperVisual(n.stepperVisual, n.stepperVertical, n.stepperDensity).err; e != nil {
				return e
			}
		}
		if n.hasDesignSize {
			if e := result(C.go_set_design_size(a.ptr, h, C.cui_bridge_button_size(n.designSize))); e != nil {
				return e
			}
		}
		if n.shadowStyle != nil {
			wire, e := shadowWire(*n.shadowStyle)
			if e != nil {
				return e
			}
			if e := shadowResult(C.go_shadow_set(a.ptr, h, &wire)); e != nil {
				return e
			}
		}
		for part, style := range n.partShadows {
			if e := n.setPartNative(part, style); e != nil {
				return e
			}
		}
		if n.hasAvatarIdentity {
			if e := result(C.go_set_avatar_identity(a.ptr, h, C.uint32_t(btoi(n.avatarIdentity)), C.uint32_t(btoi(n.avatarCustomHue)), C.uint32_t(n.avatarHue))); e != nil {
				return e
			}
		}
		if n.hasAvatarPlaceholder {
			p := cs(n.avatarPlaceholder)
			e := result(C.go_set_avatar_placeholder(a.ptr, h, C.uint32_t(btoi(n.avatarAnonymous)), p))
			C.free(unsafe.Pointer(p))
			if e != nil {
				return e
			}
		}
		if n.hasVisualSize {
			if e := result(C.go_set_visual_size(a.ptr, h, C.float(n.visualWidth), C.float(n.visualHeight))); e != nil {
				return e
			}
		}
		if n.carouselBasis > 0 {
			if err := result(C.go_carousel_set_basis(a.ptr, h, C.float(n.carouselBasis))); err != nil {
				return err
			}
		}
		if n.carouselFit {
			if err := result(C.go_carousel_set_fit(a.ptr, h, 1)); err != nil {
				return err
			}
		}
		if n.carouselLooping {
			if err := result(C.go_carousel_set_looping(a.ptr, h, 1)); err != nil {
				return err
			}
		}
		if n.carouselControls != 0 {
			if err := result(C.go_carousel_set_controls(a.ptr, h, n.carouselControls)); err != nil {
				return err
			}
		}
		if sizes := n.carouselControlSizes; sizes != (CarouselControlSizes{}) {
			if err := n.setCarouselControlSizes(sizes); err != nil {
				return err
			}
		}
		if n.virtualListAxis == VirtualListHorizontal {
			if err := result(C.go_virtual_list_set_axis(a.ptr, h, C.uint32_t(n.virtualListAxis))); err != nil {
				return err
			}
		}
		if n.carouselAxis == CarouselVertical {
			if err := result(C.go_carousel_set_axis(a.ptr, h, C.uint32_t(n.carouselAxis))); err != nil {
				return err
			}
		}
		if n.kbdStyle != nil {
			if err := n.setKbdStyle(n.kbdStyle); err != nil {
				return err
			}
		}
		if n.kbdStroke != nil {
			if err := n.setKbdStroke(*n.kbdStroke); err != nil {
				return err
			}
		}
		if n.iconConfig != nil {
			if err := n.setNativeIcon(*n.iconConfig); err != nil {
				return err
			}
		}
		if n.detail != "" {
			p := cs(n.detail)
			e := result(C.go_set_detail_text(a.ptr, h, p))
			C.free(unsafe.Pointer(p))
			if e != nil {
				return e
			}
		}
		if n.inputLayout != nil {
			if err := n.configureInputLayout(n.inputLayout); err != nil {
				return err
			}
		}
		if n.inputHint != "" {
			if err := n.configureInputPlaceholder(n.inputHint); err != nil {
				return err
			}
		}
		if n.textareaLayout != nil {
			if err := n.configureTextareaLayout(n.textareaLayout); err != nil {
				return err
			}
		}
		if len(n.suppressedEditKeys) != 0 {
			if err := n.applySuppressedEditKeys(n.suppressedEditKeys); err != nil {
				return err
			}
		}
		if n.captureSubmit {
			if err := n.applyCaptureSubmit(true); err != nil {
				return err
			}
		}
		if n.attachmentOptions != nil {
			if err := n.applyAttachmentOptions(n.attachmentOptions); err != nil {
				return err
			}
		}
		if n.attachmentActions != 0 {
			if err := n.applyAttachmentActions(n.attachmentActions); err != nil {
				return err
			}
		}
		if n.attachmentPreview != nil {
			if err := n.applyAttachmentPreview(n.attachmentPreview); err != nil {
				return err
			}
			mountedAttachmentPreviews = append(mountedAttachmentPreviews, n)
		}
		parent := a.nodes[keyID(p)]
		if n.buttonFocus != nil && (parent == nil || parent.buttonGroup == nil) && C.go_button_focus_supported() != 0 {
			if e := result(C.go_button_focus(a.ptr, h, C.uint32_t(*n.buttonFocus))); e != nil {
				return e
			}
		}
		for phase, wire := range n.buttonPaint {
			if e := result(C.go_button_paint(a.ptr, h, C.uint32_t(phase), &wire)); e != nil {
				return e
			}
		}
		if len(n.buttonPaint) != 0 {
			mountedButtonPaints = append(mountedButtonPaints, n)
		}
		if n.textDefaults != nil {
			color, custom := n.textDefaults.rawColor()
			if e := result(C.go_text_defaults(a.ptr, h, C.float(n.textDefaults.FontSize), C.uint32_t(color), C.uint32_t(custom))); e != nil {
				return e
			}
		}
		if n.notificationCardStyle != nil {
			if e := a.applyNotificationCardStyle(h, n.notificationCardStyle); e != nil {
				return e
			}
		}
		if n.notificationCloseStyle != nil {
			if e := a.applyNotificationCloseStyle(h, n.notificationCloseStyle); e != nil {
				return e
			}
		}
		if n.notificationAutoHide != nil {
			if e := result(C.go_notification_auto_hide(a.ptr, h, C.uint32_t(btoi(*n.notificationAutoHide)))); e != nil {
				return e
			}
		}
		if n.treeRowActivation {
			if e := result(C.go_tree_row_activation(a.ptr, h, 1)); e != nil {
				return e
			}
		}
		if n.hasOpen && (n.kind < 24 || n.kind == 58 || n.kind == 62 || n.kind == 63 || n.kind == 75) {
			if e := result(C.go_set_open(a.ptr, h, C.uint32_t(btoi(n.opened)))); e != nil {
				return e
			}
		}
		if n.gap != 0 || n.dialogSlot == DialogFooter {
			if err := result(C.go_set_gap(a.ptr, h, C.float(n.gap))); err != nil {
				return err
			}
		}
		if ((n.kind >= 5 && n.kind <= 8) || (n.kind == 20 && p.slot != 0 && n.hasChecked)) && n.hasChecked {
			if err := result(C.go_set_checked(a.ptr, h, C.uint32_t(btoi(n.checked)))); err != nil {
				return err
			}
		}
		if (n.dialogSlot != 0 || n.dialogOptions != nil || n.attachmentSlot != 0 || n.notificationSlot != 0 ||
			n.kind == 52 || n.kind == 81 || n.kind == configuredBadgeKind || (n.kind >= 5 && n.kind <= 9) || (n.kind >= 12 && n.kind <= 15) || ((n.kind >= 17 && n.kind <= 23) || n.kind == 28 || n.kind == 29 || (n.kind >= 40 && n.kind <= 44) || n.kind == 48 || (n.kind >= 54 && n.kind <= 61) || (n.kind >= 65 && n.kind <= 69) || n.kind == 71 || n.kind == 73 || n.kind == 74 || n.kind == 75 || n.kind == 77 || n.kind == 78 || n.kind == 79 || n.kind == buttonGroupKind)) && n.disabled {
			if err := result(C.go_set_disabled(a.ptr, h, 1)); err != nil {
				return err
			}
		}
		if (n.kind == 9 || n.kind == 14) && n.hasRange {
			if err := result(C.go_set_range(a.ptr, h, C.double(n.min), C.double(n.max), C.double(n.step))); err != nil {
				return err
			}
		}
		if (n.kind == 9 || n.kind == 10 || n.kind == 14 || n.kind == 42 || n.kind == 43 || n.kind == 52 || n.kind == 20 || n.kind == 74) && n.hasValue {
			if err := result(C.go_set_value(a.ptr, h, C.double(n.value))); err != nil {
				return err
			}
		}
		if n.kind == 4 {
			if err := result(C.go_set_button_variant(a.ptr, h, C.cui_bridge_button_variant(n.variant))); err != nil {
				return err
			}
			if err := result(C.go_set_button_size(a.ptr, h, C.cui_bridge_button_size(n.size))); err != nil {
				return err
			}
			if err := result(C.go_set_button_rounding(a.ptr, h, C.cui_bridge_button_rounding(n.rounding), C.float(n.radius))); err != nil {
				return err
			}
			if n.disabled {
				if err := result(C.go_set_button_disabled(a.ptr, h, 1)); err != nil {
					return err
				}
			}
			if n.hasHover {
				v := n.hover
				if err := result(C.go_set_button_hover_rgba(a.ptr, h, C.uint8_t(v[0]), C.uint8_t(v[1]), C.uint8_t(v[2]), C.uint8_t(v[3]))); err != nil {
					return err
				}
			}
		}
		for _, ch := range n.children {
			if err := add(ch, h); err != nil {
				return err
			}
		}
		if state := n.buttonGroup; state != nil {
			if err := n.applyButtonGroupLayout(state.orientation, state.focus); err != nil {
				return err
			}
			if state.mode != ButtonGroupAction {
				if err := n.applyButtonGroupSelection(state.mode, state.selected); err != nil {
					return err
				}
			}
		}
		if n.selected != nil {
			member := false
			for _, ch := range n.children {
				if ch == n.selected {
					member = true
				}
			}
			if !member {
				return errors.New("selected Item must be a direct child")
			}
			if n.selected.app != a {
				return errors.New("selected Item must belong to group")
			}
			if e := result(C.go_set_selected(a.ptr, h, n.selected.handle)); e != nil {
				return e
			}
		}
		return nil
	}
	rollback := func() {
		if root.app == a {
			_ = result(C.go_node_remove(a.ptr, root.handle))
		}
		var clear func(*Node)
		clear = func(n *Node) {
			if n == nil {
				return
			}
			if n.app == a {
				delete(a.nodes, keyID(n.handle))
				n.app = nil
				n.handle = C.cui_bridge_node{}
			}
			for _, ch := range n.children {
				clear(ch)
			}
		}
		clear(root)
	}
	if err := add(root, C.cui_bridge_node{}); err != nil {
		rollback()
		return err
	}
	var surfaces func(*Node) error
	surfaces = func(n *Node) error {
		for _, ch := range n.children {
			if e := surfaces(ch); e != nil {
				return e
			}
		}
		if n.anchor != nil {
			if n.anchor.app != a || n.anchor.removed {
				return errors.New("popover anchor must belong to app")
			}
			if e := result(C.go_set_anchor(a.ptr, n.handle, n.anchor.handle)); e != nil {
				return e
			}
		}
		if n.popoverOptions != nil {
			if e := n.configurePopover(n.popoverOptions); e != nil {
				return e
			}
		}
		if n.kind >= 24 && n.kind <= 27 && n.hasOpen {
			if e := result(C.go_set_open(a.ptr, n.handle, C.uint32_t(btoi(n.opened)))); e != nil {
				return e
			}
		}
		return nil
	}
	if e := surfaces(root); e != nil {
		rollback()
		return e
	}
	for _, node := range mountedAttachmentPreviews {
		node.attachmentPreview = nil
	}
	for _, node := range mountedButtonPaints {
		node.buttonPaint = nil
	}
	a.root = root
	a.buttonGroupEvents = usesButtonGroupSelection
	a.inputSubmitEvents = a.inputSubmitEvents || usesInputSubmit
	a.dialogCallbacks |= dialogCallbacks
	a.booleanChangeEvents = a.booleanChangeEvents || usesBooleanCallbacks
	a.scalarChangeHandlers = scalarChangeHandlers
	a.textChangeHandlers = textChangeHandlers
	a.selectionChangeHandlers = selectionChangeHandlers
	a.pickerEvents |= pickerCategories
	a.comboboxEvents = a.comboboxEvents || usesComboBoxCallbacks
	a.menuCommandEvents = a.menuCommandEvents || usesMenuCommands
	a.attachmentActionEvents = a.attachmentActionEvents || usesAttachmentCallbacks
	a.disclosureChangeEvents = a.disclosureChangeEvents || usesDisclosureCallbacks
	a.dataTableInteractionEvents = a.dataTableInteractionEvents || usesDataTableInteractions
	a.dataTableRowHeaderEvents = a.dataTableRowHeaderEvents || usesDataTableRowHeaderEvents
	a.dataTableColumnEvents = a.dataTableColumnEvents || usesDataTableColumnEvents
	a.dataTableSelectionSetEvents = a.dataTableSelectionSetEvents || usesDataTableSelectionSetCallbacks
	a.commandEvents = a.commandEvents || usesCommands
	a.treeChangeEvents = a.treeChangeEvents || usesTreeChanges
	a.treeActivationEvents = a.treeActivationEvents || usesTreeActivations
	return nil
}
func (a *App) Step(dt float32) error {
	if a != nil && (a.sliderDispatching || a.timeDispatching) {
		return errors.New("Step unavailable during controlled Slider dispatch")
	}
	if a != nil && a.running {
		return errors.New("Step is unavailable during Run")
	}
	if err := a.check(); err != nil {
		return err
	}
	if !finite(dt) || dt < 0 {
		return errors.New("invalid dt")
	}
	return result(C.go_step(a.ptr, C.float(dt)))
}
func (a *App) QueuePointer(p PointerPhase, x, y float32) error {
	if err := a.check(); err != nil {
		return err
	}
	if p < PointerMove || p > PointerUp || !finite(x) || !finite(y) {
		return errors.New("invalid pointer")
	}
	return result(C.go_queue_pointer(a.ptr, C.cui_bridge_pointer_phase(p), C.float(x), C.float(y)))
}

// QueuePointerButton queues a primary, secondary or middle mouse button. Only
// PointerPrimary is valid for movement. Primary works with legacy providers.
func (a *App) QueuePointerButton(p PointerPhase, button PointerButton, x, y float32) error {
	if button == PointerPrimary {
		return a.QueuePointer(p, x, y)
	}
	if err := a.check(); err != nil {
		return err
	}
	if p < PointerDown || p > PointerUp || button < PointerSecondary || button > PointerMiddle ||
		!finite(x) || !finite(y) {
		return errors.New("invalid pointer button")
	}
	if C.go_pointer_button_supported() == 0 {
		return ErrPointerButtonUnavailable
	}
	return result(C.go_queue_pointer_button(a.ptr, C.cui_bridge_pointer_phase(p),
		C.cui_bridge_pointer_button(button), C.float(x), C.float(y)))
}

func (a *App) QueueKey(p KeyPhase, k Key, mods uint32, repeat bool) error {
	if err := a.check(); err != nil {
		return err
	}
	if p < KeyDown || p > KeyUp || k < Tab || k > PageDown {
		return errors.New("invalid key")
	}
	if k > Down && C.go_edit_shortcuts_supported() == 0 {
		return ErrEditShortcutsUnavailable
	}
	return result(C.go_queue_key(a.ptr, C.cui_bridge_key_phase(p), C.cui_bridge_key(k), C.uint32_t(mods), C.uint32_t(btoi(repeat))))
}
func (a *App) Bounds(n *Node) (Rect, error) {
	if err := a.check(); err != nil {
		return Rect{}, err
	}
	if n == nil || n.app != a || n.removed {
		return Rect{}, errors.New("node belongs to another app or was removed")
	}
	var r C.cui_bridge_rect
	if err := result(C.go_node_bounds(a.ptr, n.handle, &r)); err != nil {
		return Rect{}, err
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}

// PollEvent reads the extended legacy view. Opted-in fields can return
// SUBMIT (type 4). Use PollInteractionNotificationV1 for its keyboard evidence.
func (a *App) PollEvent() (Event, bool, error) {
	if err := a.check(); err != nil {
		return Event{}, false, err
	}
	var e C.cui_bridge_event_ex
	var required C.uint32_t
	dst := (*C.char)(C.malloc(4097))
	defer C.free(unsafe.Pointer(dst))
	code := C.go_poll_event_ex(a.ptr, &e, dst, 4097, &required)
	if code == C.CUI_BRIDGE_EMPTY {
		return Event{}, false, nil
	}
	if err := result(code); err != nil {
		return Event{}, false, err
	}
	event, err := a.legacyEvent(e, C.GoStringN(dst, C.int(e.text_length)))
	return event, err == nil, err
}

func (a *App) legacyEvent(e C.cui_bridge_event_ex, text string) (Event, error) {
	n := a.nodes[keyID(e.node)]
	if n == nil {
		return Event{}, errors.New("unknown event node")
	}
	selected := a.nodes[keyID(e.selected)]
	return Event{Node: n, Frame: uint64(e.frame_sequence), Type: int(e._type), Checked: e.checked != 0, Value: float64(e.value), Text: text, Selected: selected, SelectedHandle: Handle{uint32(e.selected.slot), uint32(e.selected.generation)}, CloseResult: int(e.value)}, nil
}

// NotificationKindV1 identifies the owning payload view. Initial V1 deliberately
// leaves scalar/text/selection producers in NotificationLegacyV1.
type NotificationKindV1 uint32

const (
	NotificationActivationV1 NotificationKindV1 = iota + 1
	NotificationBooleanChangeV1
	NotificationTableChangeV1
	NotificationSurfaceCloseV1
	NotificationLegacyV1
)

type LegacySnapshotV1 struct {
	Type           uint32
	Handle         Handle
	Frame          uint64
	CheckedRaw     uint32
	Value          float64
	Text           string
	SelectedHandle Handle
}
type BooleanChangeV1 struct{ Value bool }
type TableChangeV1 struct{ Reason, Row, Column, SortColumn, SortDirection uint32 }
type SurfaceCloseV1 struct{ Result uint32 }

// Exactly the Kind-selected payload is nonnil; Activation/Legacy have none.
// Handle/frame are captured identities, not live references or global ordering.
type NotificationV1 struct {
	Kind     NotificationKindV1
	Handle   Handle
	Node     *Node
	NodeKind uint32
	Frame    uint64
	HasFrame bool
	Legacy   LegacySnapshotV1
	Boolean  *BooleanChangeV1
	Table    *TableChangeV1
	Surface  *SurfaceCloseV1
}

var ErrNotificationPayloadLimit = errors.New("notification V1 text exceeds 1 MiB including NUL; event remains queued")

const notificationTextLimitV1 = 1 << 20

// readNotificationTextV1 retries once and never asks C to consume an event whose
// reported capacity exceeds the policy. Only successful native reads dequeue.
func readNotificationTextV1(read func([]byte) (uint32, uint32, error)) ([]byte, error) {
	buffer := make([]byte, 4097)
	for attempt := 0; attempt < 2; attempt++ {
		status, required, err := read(buffer)
		if err != nil {
			return nil, err
		}
		if status == 0 {
			return buffer, nil
		}
		if status == 1 {
			return nil, nil
		}
		if status != 5 {
			return nil, fmt.Errorf("notification V1 status %d", status)
		}
		if required > notificationTextLimitV1 {
			return nil, ErrNotificationPayloadLimit
		}
		if attempt != 0 || required <= uint32(len(buffer)) {
			return nil, errors.New("inconsistent notification V1 capacity")
		}
		buffer = make([]byte, int(required))
	}
	panic("unreachable")
}

func copyLegacySnapshotV1(raw C.cui_bridge_event_ex, text string) LegacySnapshotV1 {
	return LegacySnapshotV1{
		Type: uint32(raw._type), Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)},
		Frame: uint64(raw.frame_sequence), CheckedRaw: uint32(raw.checked), Value: float64(raw.value),
		Text: text, SelectedHandle: Handle{uint32(raw.selected.slot), uint32(raw.selected.generation)},
	}
}

// PollNotificationV1 manually drains the same FIFO as PollEvent/Dispatch. It
// invokes no handlers. Unsupported old libraries fail without legacy fallback.
func (a *App) PollNotificationV1() (NotificationV1, bool, error) {
	if err := a.check(); err != nil {
		return NotificationV1{}, false, err
	}
	var raw C.cui_bridge_notification_v1
	buffer, err := readNotificationTextV1(func(buffer []byte) (uint32, uint32, error) {
		var required C.uint32_t
		code := C.go_poll_notification_v1(a.ptr, &raw, (*C.char)(unsafe.Pointer(&buffer[0])), C.uint32_t(len(buffer)), &required)
		if code != C.CUI_BRIDGE_OK && code != C.CUI_BRIDGE_EMPTY && code != C.CUI_BRIDGE_CAPACITY {
			return 0, 0, result(code)
		}
		return uint32(code), uint32(required), nil
	})
	if err != nil || buffer == nil {
		return NotificationV1{}, false, err
	}
	if raw.struct_size != C.sizeof_cui_bridge_notification_v1 || raw.schema_version != 1 || uint64(raw.text_length) >= uint64(len(buffer)) || buffer[int(raw.text_length)] != 0 || raw.flags & ^C.uint32_t(1) != 0 {
		return NotificationV1{}, false, errors.New("invalid notification V1 layout/text/flags")
	}
	text := string(buffer[:int(raw.text_length)])
	if !utf8.ValidString(text) {
		return NotificationV1{}, false, errors.New("invalid notification V1 UTF-8")
	}
	out := NotificationV1{Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)}, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind), Frame: uint64(raw.frame_sequence), HasFrame: raw.flags&1 != 0,
		Legacy: copyLegacySnapshotV1(raw.legacy, text)}
	switch raw.payload_kind {
	case C.CUI_BRIDGE_PAYLOAD_NONE:
		if raw.kind != C.CUI_BRIDGE_NOTIFY_ACTIVATE {
			return NotificationV1{}, false, errors.New("invalid activation V1 kind")
		}
		out.Kind = NotificationActivationV1
	case C.CUI_BRIDGE_PAYLOAD_BOOLEAN:
		value := C.go_notification_boolean(&raw)
		if value > 1 || raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE {
			return NotificationV1{}, false, errors.New("invalid boolean V1 payload")
		}
		out.Kind, out.Boolean = NotificationBooleanChangeV1, &BooleanChangeV1{Value: value != 0}
	case C.CUI_BRIDGE_PAYLOAD_TABLE:
		table := C.go_notification_table(&raw)
		if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE {
			return NotificationV1{}, false, errors.New("invalid table V1 kind")
		}
		out.Kind, out.Table = NotificationTableChangeV1, &TableChangeV1{uint32(table.reason), uint32(table.row), uint32(table.column), uint32(table.sort_column), uint32(table.sort_direction)}
	case C.CUI_BRIDGE_PAYLOAD_SURFACE:
		value := uint32(C.go_notification_surface(&raw))
		if value < 1 || value > 3 || raw.kind != C.CUI_BRIDGE_NOTIFY_LIFECYCLE {
			return NotificationV1{}, false, errors.New("invalid surface V1 payload")
		}
		out.Kind, out.Surface = NotificationSurfaceCloseV1, &SurfaceCloseV1{value}
	case C.CUI_BRIDGE_PAYLOAD_LEGACY:
		out.Kind = NotificationLegacyV1
	default:
		return NotificationV1{}, false, errors.New("unsupported notification V1 payload")
	}
	return out, true, nil
}

// SupportsBooleanChangeCallbacks checks the initial V1 symbols, version and layout.
func (a *App) SupportsBooleanChangeCallbacks() bool {
	return a.check() == nil && C.go_notification_v1_setup(nil) == C.CUI_BRIDGE_OK
}

// SupportsScalarChangeCallbacks checks the V1 layout and advertised scalar category.
func (a *App) SupportsScalarChangeCallbacks() bool {
	return a.check() == nil && C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_SCALAR_V1) != 0
}

// SupportsTextChangeCallbacks checks the V1 layout and advertised TEXT category.
func (a *App) SupportsTextChangeCallbacks() bool {
	return a.check() == nil && C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_TEXT_V1) != 0
}

// SupportsSelectionChangeCallbacks checks the V1 layout and advertised SELECTION category.
func (a *App) SupportsSelectionChangeCallbacks() bool {
	return a.check() == nil && C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_SELECTION_V1) != 0
}

func (n *Node) supportsSelectionChangeHandler() bool {
	switch n.kind {
	case C.CUI_BRIDGE_RADIO_GROUP, C.CUI_BRIDGE_TABS, C.CUI_BRIDGE_SELECT, C.CUI_BRIDGE_LIST, C.CUI_BRIDGE_STEPPER:
		return true
	default:
		return false
	}
}

func (a *App) readInitialDispatchNotificationV1() (C.cui_bridge_notification_v1, string, bool, error) {
	var raw C.cui_bridge_notification_v1
	var required C.uint32_t
	buffer := make([]byte, 4097)
	code := C.go_poll_notification_v1(a.ptr, &raw, (*C.char)(unsafe.Pointer(&buffer[0])),
		C.uint32_t(len(buffer)), &required)
	if code == C.CUI_BRIDGE_EMPTY {
		return raw, "", false, nil
	}
	if err := result(code); err != nil {
		return raw, "", false, err
	}
	text, err := decodeValueNotificationTextV1(raw, buffer, uint32(required), 0)
	return raw, text, err == nil, err
}

// ValueNotificationKindV1 is separate from the unchanged initial V1 enum.
type ValueNotificationKindV1 uint32

const (
	ValueNotificationActivationV1 ValueNotificationKindV1 = iota + 1
	ValueNotificationBooleanChangeV1
	ValueNotificationTableChangeV1
	ValueNotificationSurfaceCloseV1
	ValueNotificationLegacyV1
	ValueNotificationScalarChangeV1
	ValueNotificationTextChangeV1
	ValueNotificationSelectionChangeV1
)

type ScalarChangeV1 struct{ Value float64 }
type TextChangeV1 struct{ Text string }
type SelectionChangeV1 struct {
	Handle Handle
	Node   *Node
}

// ValueNotificationV1 owns copied values. Node references are optional live objects.
// Only the Kind-selected payload is nonnil; activation/legacy have none.
type ValueNotificationV1 struct {
	Kind      ValueNotificationKindV1
	Handle    Handle
	Node      *Node
	NodeKind  uint32
	Frame     uint64
	HasFrame  bool
	Legacy    LegacySnapshotV1
	Boolean   *BooleanChangeV1
	Table     *TableChangeV1
	Surface   *SurfaceCloseV1
	Scalar    *ScalarChangeV1
	Text      *TextChangeV1
	Selection *SelectionChangeV1
}

// PollValueNotificationV1 explicitly drains the shared queue without dispatching.
// It negotiates known value categories; unavailable libraries never fall back.
func (a *App) PollValueNotificationV1() (ValueNotificationV1, bool, error) {
	raw, text, ok, err := a.readValueNotificationV1(0)
	if !ok || err != nil {
		return ValueNotificationV1{}, false, err
	}
	return a.decodeValueNotificationV1(raw, text)
}

// SupportsComboBoxNotifications checks the optional reason category and exact V1 layout.
func (a *App) SupportsComboBoxNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_COMBOBOX_V1) != 0, nil
}

// PollComboBoxNotificationV1 consumes one record from the shared FIFO after
// Step. It invokes no handlers. A missing category leaves the queue intact.
func (a *App) PollComboBoxNotificationV1() (ComboBoxNotificationV1, bool, error) {
	supported, err := a.SupportsComboBoxNotifications()
	if err != nil {
		return ComboBoxNotificationV1{}, false, err
	}
	if !supported {
		return ComboBoxNotificationV1{}, false, ErrComboBoxNotificationsUnavailable
	}
	raw, query, present, err := a.readValueNotificationV1(C.CUI_BRIDGE_VALUE_COMBOBOX_V1)
	if !present || err != nil {
		return ComboBoxNotificationV1{}, false, err
	}
	if raw.payload_kind != C.CUI_BRIDGE_PAYLOAD_COMBOBOX {
		value, ok, err := a.decodeValueNotificationV1(raw, query)
		if !ok || err != nil {
			return ComboBoxNotificationV1{}, false, err
		}
		return ComboBoxNotificationV1{Value: &value}, true, nil
	}
	change, err := a.decodeComboBoxChangeNotificationV1(raw, query)
	if err != nil {
		return ComboBoxNotificationV1{}, false, err
	}
	return ComboBoxNotificationV1{Change: &change}, true, nil
}

func (a *App) decodeComboBoxChangeNotificationV1(raw C.cui_bridge_notification_v1, query string) (ComboBoxChangeNotificationV1, error) {
	wire := C.go_notification_combobox(&raw)
	selected := wire.selected
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || raw.node_kind != C.CUI_BRIDGE_COMBOBOX ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		raw.text_length > 4096 || raw.legacy.checked != 0 ||
		float64(raw.legacy.value) != float64(selected.slot) || selected != raw.legacy.selected ||
		((selected.slot == 0) != (selected.generation == 0)) ||
		(wire.reason != C.CUI_BRIDGE_COMBOBOX_QUERY_V1 && wire.reason != C.CUI_BRIDGE_COMBOBOX_SELECTION_V1) ||
		(wire.reason == C.CUI_BRIDGE_COMBOBOX_SELECTION_V1 && selected.slot == 0) {
		return ComboBoxChangeNotificationV1{}, errors.New("invalid ComboBox change notification")
	}
	change := ComboBoxChangeNotificationV1{
		Handle:         Handle{uint32(raw.node.slot), uint32(raw.node.generation)},
		Node:           a.nodes[keyID(raw.node)],
		Frame:          uint64(raw.frame_sequence),
		Legacy:         copyLegacySnapshotV1(raw.legacy, query),
		Reason:         ComboBoxChangeReason(wire.reason),
		Query:          query,
		SelectedHandle: Handle{uint32(selected.slot), uint32(selected.generation)},
		SelectedNode:   a.nodes[keyID(selected)],
	}
	return change, nil
}

// SupportsMenuCommandNotifications checks the optional command category and exact V1 layout.
func (a *App) SupportsMenuCommandNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_MENU_COMMAND_V1) != 0, nil
}

// SupportsCommandNotifications checks the optional Command category and exact V1 layout.
func (a *App) SupportsCommandNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_COMMAND_V1) != 0, nil
}

// PollMenuCommandNotificationV1 consumes one record after Step without dispatching
// handlers. An unavailable category leaves the shared FIFO intact.
func (a *App) PollMenuCommandNotificationV1() (MenuNotificationV1, bool, error) {
	supported, err := a.SupportsMenuCommandNotifications()
	if err != nil {
		return MenuNotificationV1{}, false, err
	}
	if !supported {
		return MenuNotificationV1{}, false, ErrMenuCommandNotificationsUnavailable
	}
	raw, text, present, err := a.readValueNotificationV1(C.CUI_BRIDGE_VALUE_MENU_COMMAND_V1)
	if !present || err != nil {
		return MenuNotificationV1{}, false, err
	}
	if raw.payload_kind != C.CUI_BRIDGE_PAYLOAD_MENU_COMMAND {
		value, ok, err := a.decodeValueNotificationV1(raw, text)
		if !ok || err != nil {
			return MenuNotificationV1{}, false, err
		}
		return MenuNotificationV1{Value: &value}, true, nil
	}
	notice, err := a.decodeMenuCommandNotificationV1(raw, text)
	if err != nil {
		return MenuNotificationV1{}, false, err
	}
	return MenuNotificationV1{Command: &notice}, true, nil
}

func (a *App) decodeMenuCommandNotificationV1(raw C.cui_bridge_notification_v1, text string) (MenuCommandNotificationV1, error) {
	wire := C.go_notification_menu_command(&raw)
	command := wire.command
	if raw.kind != C.CUI_BRIDGE_NOTIFY_ACTIVATE ||
		(raw.node_kind != C.CUI_BRIDGE_MENU && raw.node_kind != C.CUI_BRIDGE_DROPDOWN_BUTTON) ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		raw.text_length != 0 || raw.legacy.checked != 0 || raw.legacy.value != C.double(command.slot) ||
		command.slot == 0 || command.generation == 0 || command != raw.legacy.selected ||
		!validActivationEvidenceV1(wire.source, wire.flags, wire.event_index) {
		return MenuCommandNotificationV1{}, errors.New("invalid Menu command notification")
	}
	notice := MenuCommandNotificationV1{
		Handle:        Handle{uint32(raw.node.slot), uint32(raw.node.generation)},
		Node:          a.nodes[keyID(raw.node)],
		Frame:         uint64(raw.frame_sequence),
		Legacy:        copyLegacySnapshotV1(raw.legacy, text),
		CommandHandle: Handle{uint32(command.slot), uint32(command.generation)},
		CommandNode:   a.nodes[keyID(command)],
		Source:        ActivationSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		notice.EventIndex = &index
	}
	return notice, nil
}

const baseValueNotificationMaskV1 = C.CUI_BRIDGE_VALUE_SCALAR_V1 |
	C.CUI_BRIDGE_VALUE_TEXT_V1 | C.CUI_BRIDGE_VALUE_SELECTION_V1

func (a *App) readValueNotificationV1(requiredMask C.uint32_t) (C.cui_bridge_notification_v1, string, bool, error) {
	wanted := baseValueNotificationMaskV1 | requiredMask
	if requiredMask == C.CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 {
		wanted |= C.CUI_BRIDGE_VALUE_DIALOG_ACTION_V1
	}
	return a.readValueNotificationMaskedV1(wanted, requiredMask, 0, true)
}

func (a *App) readValueNotificationMaskedV1(wanted, requiredMask C.uint32_t, allowEmpty C.int, allowLargeText bool) (C.cui_bridge_notification_v1, string, bool, error) {
	var raw C.cui_bridge_notification_v1
	if err := a.check(); err != nil {
		return raw, "", false, err
	}
	var requiredCopy uint32
	var enabled C.uint32_t
	buffer, err := readNotificationTextV1(func(buffer []byte) (uint32, uint32, error) {
		var required C.uint32_t
		code := C.go_poll_value_notification_v1(a.ptr, &raw, (*C.char)(unsafe.Pointer(&buffer[0])), C.uint32_t(len(buffer)), &required, wanted, requiredMask, allowEmpty, &enabled)
		if code != C.CUI_BRIDGE_OK && code != C.CUI_BRIDGE_EMPTY &&
			!(code == C.CUI_BRIDGE_CAPACITY && allowLargeText) {
			return 0, 0, result(code)
		}
		requiredCopy = uint32(required)
		return uint32(code), uint32(required), nil
	})
	if err != nil || buffer == nil {
		return raw, "", false, err
	}
	text, err := decodeValueNotificationTextV1(raw, buffer, requiredCopy, enabled)
	return raw, text, err == nil, err
}

func decodeValueNotificationTextV1(raw C.cui_bridge_notification_v1, buffer []byte, requiredCopy uint32, enabled C.uint32_t) (string, error) {
	if raw.struct_size != C.sizeof_cui_bridge_notification_v1 || raw.schema_version != 1 || uint64(raw.text_length) >= uint64(len(buffer)) || buffer[int(raw.text_length)] != 0 || raw.flags & ^C.uint32_t(1) != 0 {
		return "", errors.New("invalid notification V1 layout/text/flags")
	}
	tag := raw.payload_kind
	legacyType := raw.kind
	request := raw.kind == C.CUI_BRIDGE_NOTIFY_REQUEST &&
		(tag == C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION || tag == C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER)
	if tag == C.CUI_BRIDGE_PAYLOAD_MENU_COMMAND || request {
		legacyType = C.CUI_BRIDGE_EVENT_CHANGE
	}
	if requiredCopy != uint32(raw.text_length)+1 || raw.legacy.text_length != raw.text_length ||
		raw.legacy.frame_sequence != raw.frame_sequence || raw.legacy.node != raw.node || C.uint32_t(raw.legacy._type) != legacyType ||
		raw.kind < 1 || (raw.kind > C.CUI_BRIDGE_NOTIFY_SUBMIT && !request) ||
		(raw.kind == C.CUI_BRIDGE_NOTIFY_SUBMIT) != (tag == C.CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT) ||
		((raw.flags&1 != 0) != (raw.frame_sequence != 0)) {
		return "", errors.New("invalid value notification V1 metadata")
	}
	optional := (tag >= C.CUI_BRIDGE_PAYLOAD_SCALAR && tag <= C.CUI_BRIDGE_PAYLOAD_SELECTION) ||
		(tag >= C.CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION && tag <= C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER)
	if optional && enabled&(1<<tag) == 0 {
		return "", errors.New("unnegotiated value notification V1 payload")
	}
	text := string(buffer[:int(raw.text_length)])
	if !utf8.ValidString(text) {
		return "", errors.New("invalid notification V1 UTF-8")
	}
	return text, nil
}

func (a *App) decodeValueNotificationV1(raw C.cui_bridge_notification_v1, text string) (ValueNotificationV1, bool, error) {
	out := ValueNotificationV1{Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)}, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind), Frame: uint64(raw.frame_sequence), HasFrame: raw.flags&1 != 0,
		Legacy: copyLegacySnapshotV1(raw.legacy, text)}
	switch raw.payload_kind {
	case C.CUI_BRIDGE_PAYLOAD_NONE:
		if raw.kind != C.CUI_BRIDGE_NOTIFY_ACTIVATE {
			return ValueNotificationV1{}, false, errors.New("invalid activation V1 kind")
		}
		out.Kind = ValueNotificationActivationV1
	case C.CUI_BRIDGE_PAYLOAD_BOOLEAN:
		value := C.go_notification_boolean(&raw)
		if value > 1 || raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE {
			return ValueNotificationV1{}, false, errors.New("invalid boolean V1 payload")
		}
		out.Kind, out.Boolean = ValueNotificationBooleanChangeV1, &BooleanChangeV1{Value: value != 0}
	case C.CUI_BRIDGE_PAYLOAD_SCALAR:
		value, err := scalarNotificationValueV1(&raw)
		if err != nil {
			return ValueNotificationV1{}, false, err
		}
		out.Kind, out.Scalar = ValueNotificationScalarChangeV1, &ScalarChangeV1{Value: value}
	case C.CUI_BRIDGE_PAYLOAD_TEXT:
		if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE {
			return ValueNotificationV1{}, false, errors.New("invalid text V1 kind")
		}
		out.Kind, out.Text = ValueNotificationTextChangeV1, &TextChangeV1{Text: text}
	case C.CUI_BRIDGE_PAYLOAD_SELECTION:
		selected, err := selectionNotificationHandleV1(&raw)
		if err != nil {
			return ValueNotificationV1{}, false, err
		}
		out.Kind, out.Selection = ValueNotificationSelectionChangeV1, &SelectionChangeV1{Handle: Handle{uint32(selected.slot), uint32(selected.generation)}, Node: a.nodes[keyID(selected)]}
	case C.CUI_BRIDGE_PAYLOAD_TABLE:
		table := C.go_notification_table(&raw)
		if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || (table.reason != 1 && table.reason != 2) {
			return ValueNotificationV1{}, false, errors.New("invalid table V1 kind")
		}
		out.Kind, out.Table = ValueNotificationTableChangeV1, &TableChangeV1{uint32(table.reason), uint32(table.row), uint32(table.column), uint32(table.sort_column), uint32(table.sort_direction)}
	case C.CUI_BRIDGE_PAYLOAD_SURFACE:
		value := uint32(C.go_notification_surface(&raw))
		if value < 1 || value > 3 || raw.kind != C.CUI_BRIDGE_NOTIFY_LIFECYCLE {
			return ValueNotificationV1{}, false, errors.New("invalid surface V1 payload")
		}
		out.Kind, out.Surface = ValueNotificationSurfaceCloseV1, &SurfaceCloseV1{value}
	case C.CUI_BRIDGE_PAYLOAD_LEGACY:
		out.Kind = ValueNotificationLegacyV1
	default:
		return ValueNotificationV1{}, false, errors.New("unsupported notification V1 payload")
	}
	return out, true, nil
}

func scalarNotificationValueV1(raw *C.cui_bridge_notification_v1) (float64, error) {
	value := float64(C.go_notification_scalar(raw))
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || math.IsNaN(value) || math.IsInf(value, 0) ||
		value != float64(raw.legacy.value) {
		return 0, errors.New("invalid scalar V1 payload")
	}
	return value, nil
}

func selectionNotificationHandleV1(raw *C.cui_bridge_notification_v1) (C.cui_bridge_node, error) {
	selected := C.go_notification_selected(raw)
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || selected != raw.legacy.selected ||
		((selected.slot == 0) != (selected.generation == 0)) {
		return C.cui_bridge_node{}, errors.New("invalid selection V1 payload")
	}
	return selected, nil
}

func (a *App) Dispatch() (int, error) {
	if a != nil && (a.sliderDispatching || a.timeDispatching) {
		return 0, errors.New("nested typed dispatch")
	}
	// Newly enabled owner categories participate in the next drain.
	booleanChanges := a != nil && a.booleanChangeEvents
	var dispatchMask C.uint32_t
	if a != nil {
		if a.scalarChangeHandlers != 0 {
			dispatchMask |= C.CUI_BRIDGE_VALUE_SCALAR_V1
		}
		if a.textChangeHandlers != 0 {
			dispatchMask |= C.CUI_BRIDGE_VALUE_TEXT_V1
		}
		if a.selectionChangeHandlers != 0 {
			dispatchMask |= C.CUI_BRIDGE_VALUE_SELECTION_V1
		}
		dispatchMask |= C.uint32_t(a.pickerEvents)
		if a.dialogCallbacks&dialogActionCallbacks != 0 {
			dispatchMask |= C.CUI_BRIDGE_VALUE_DIALOG_ACTION_V1
		}
		if a.dialogCallbacks&dialogCloseCallbacks != 0 {
			dispatchMask |= C.CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1
		}
		if a.comboboxEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_COMBOBOX_V1
		}
		if a.menuCommandEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_MENU_COMMAND_V1
		}
		if a.attachmentActionEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1
		}
		if a.disclosureChangeEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_DISCLOSURE_V1
		}
		if a.dataTableInteractionEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1
		}
		if a.dataTableRowHeaderEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1
		}
		if a.dataTableColumnEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1
		}
		if a.dataTableSelectionSetEvents {
			dispatchMask |= C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1
		}
		if a.commandEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_COMMAND_V1
		}
		if a.treeChangeEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_TREE_V1
		}
		if a.treeActivationEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1
		}
		if dispatchMask&ownerDispatchMask != 0 && a.inputSubmitEvents {
			dispatchMask |= C.CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1
		}
	}
	count := 0
	for {
		delivery, ok, err := a.pollDispatchEvent(dispatchMask, booleanChanges)
		if err != nil {
			return count, err
		}
		if !ok {
			if a.sliderNamespace != nil && !a.closed && !a.sliderClosing {
				n, e := a.DispatchSliderRequests()
				if e != nil {
					return count + n, e
				}
				count += n
			}
			if a.timeEnabled && !a.closed && !a.closeRequested {
				n, e := a.DispatchTimeFieldChanges()
				return count + n, e
			}
			return count, nil
		}
		if set := delivery.dataTableSelectionSet; set != nil &&
			(set.Node == nil || set.Node.dataTableSelectionSetHandler == nil) {
			continue
		}
		if header := delivery.dataTableRowHeader; header != nil &&
			(header.Node == nil || header.Node.dataTableRowHeaderHandler == nil) {
			continue
		}
		if column := delivery.dataTableColumn; column != nil &&
			(column.Node == nil || column.Node.dataTableColumnHandler == nil) {
			continue
		}
		if table := delivery.dataTableInteraction; table != nil &&
			(table.Node == nil || table.Node.dataTableInteractionHandler == nil) {
			continue
		}
		count++
		switch {
		case delivery.dataTableSelectionSet != nil:
			notice := delivery.dataTableSelectionSet
			notice.Node.dataTableSelectionSetHandler(*notice)
		case delivery.dataTableRowHeader != nil:
			notice := delivery.dataTableRowHeader
			notice.Node.dataTableRowHeaderHandler(*notice)
		case delivery.dataTableColumn != nil:
			notice := delivery.dataTableColumn
			notice.Node.dataTableColumnHandler(*notice)
		case delivery.dataTableInteraction != nil:
			notice := delivery.dataTableInteraction
			notice.Node.dataTableInteractionHandler(*notice)
		case delivery.booleanChange != nil:
			delivery.booleanChange.Node.booleanChangeHandler(*delivery.booleanChange)
		case delivery.scalarChange != nil:
			delivery.scalarChange.Node.scalarChangeHandler(*delivery.scalarChange)
		case delivery.textChange != nil:
			delivery.textChange.Node.textChangeHandler(*delivery.textChange)
		case delivery.selectionChange != nil:
			delivery.selectionChange.Node.selectionChangeHandler(*delivery.selectionChange)
		case delivery.date != nil:
			delivery.date.Node.pickerCallbacks.date(*delivery.date)
		case delivery.time != nil:
			delivery.time.Node.pickerCallbacks.time(*delivery.time)
		case delivery.color != nil:
			delivery.color.Node.pickerCallbacks.color(*delivery.color)
		case delivery.combobox != nil:
			delivery.combobox.Node.comboboxChangeHandler(*delivery.combobox)
		case delivery.menuCommand != nil:
			delivery.menuCommand.Node.menuCommandHandler(*delivery.menuCommand)
		case delivery.attachmentAction != nil:
			delivery.attachmentAction.Node.attachmentActionHandler(*delivery.attachmentAction)
		case delivery.disclosureChange != nil:
			delivery.disclosureChange.OwnerNode.disclosureChangeHandler(*delivery.disclosureChange)
		case delivery.palette != nil:
			delivery.paletteHandler(*delivery.palette)
		case delivery.treeChange != nil:
			delivery.treeChangeHandler(*delivery.treeChange)
		case delivery.treeActivation != nil:
			delivery.treeActivateHandler(*delivery.treeActivation)
		case delivery.action != nil:
			delivery.action.Node.dialogActionHandler(*delivery.action)
		case delivery.close != nil:
			delivery.close.Node.closeNotificationHandler(*delivery.close)
		case delivery.submit != nil:
			if n := delivery.submit.Node; n != nil && n.onSubmit != nil {
				n.onSubmit(*delivery.submit)
			}
		default:
			e := delivery.Event
			if e.Type == 1 && e.Node.click != nil {
				e.Node.click(e)
			}
			if e.Type == 2 {
				if delivery.Change != nil && e.Node.buttonGroup.change != nil {
					e.Node.buttonGroup.change(*delivery.Change)
				} else if e.Node.change != nil {
					e.Node.change(e)
				}
			}
			if e.Type == 3 && e.Node.onClose != nil {
				e.Node.onClose(e)
			}
		}
		if a.closed {
			return count, nil
		}
	}
}

// Run owns native event pumping, including live resize. dt is retained for
// compatibility; native scheduling supplies actual frame timing.
func (a *App) Run(dt float32) error {
	return a.RunWith(dt, nil)
}

// RunWith calls afterFrame on the owner thread after each successful native
// frame and regular dispatch. Closing during dispatch skips the hook.
// Returning an error stops the runner and returns that error to the caller.
func (a *App) RunWith(dt float32, afterFrame func(*App) error) error {
	if a != nil && (a.sliderDispatching || a.timeDispatching) {
		return errors.New("Run unavailable during typed dispatch")
	}
	if err := a.check(); err != nil {
		return err
	}
	if a.root == nil {
		return errors.New("mount a tree first")
	}
	if !finite(dt) || dt <= 0 {
		return errors.New("Run requires positive finite dt")
	}
	if a.running {
		return errors.New("app is already running")
	}
	state := &runState{app: a, afterFrame: afterFrame}
	handle := cgo.NewHandle(state)
	defer handle.Delete()
	a.running = true
	defer func() {
		a.running = false
		if a.closed {
			runtime.UnlockOSThread()
		}
	}()
	code := C.go_run(a.ptr, C.uintptr_t(handle))
	if state.panicked {
		panic(state.panicValue)
	}
	if state.err != nil {
		return state.err
	}
	if code == C.CUI_BRIDGE_CLOSED {
		return nil
	}
	return result(code)
}
func (n *Node) Remove() error {
	if n == nil || n.app == nil {
		return errors.New("node not mounted")
	}
	if err := n.app.check(); err != nil {
		return err
	}
	if err := result(C.go_node_remove(n.app.ptr, n.handle)); err != nil {
		return err
	}
	var mark func(*Node)
	mark = func(x *Node) {
		delete(x.app.nodes, keyID(x.handle))
		x.removed = true
		if x.notificationAction {
			x.click = nil
		}
		x.timeChange, x.onSubmit = nil, nil
		x.dialogActionHandler, x.closeNotificationHandler = nil, nil
		x.comboboxChangeHandler = nil
		x.booleanChangeHandler = nil
		x.setScalarChangeHandler(nil)
		x.setTextChangeHandler(nil)
		x.setSelectionChangeHandler(nil)
		x.pickerCallbacks = pickerCallbacks{}
		x.menuCommandHandler = nil
		x.attachmentActionHandler = nil
		x.disclosureChangeHandler = nil
		x.dataTableInteractionHandler = nil
		x.dataTableRowHeaderHandler = nil
		x.dataTableColumnHandler = nil
		x.dataTableSelectionSetHandler = nil
		x.commandChangeHandler, x.commandActivateHandler = nil, nil
		x.treeChangeHandler, x.treeActivateHandler = nil, nil
		if x.buttonGroup != nil {
			x.buttonGroup.change, x.change = nil, nil
		}
		x.iconConfig, x.badgeConfig, x.paginationConfig, x.ratingConfig = nil, nil, nil, nil
		x.disclosureConfig, x.disclosureStyle = nil, nil
		x.disclosureHeadings, x.disclosureDivider = disclosureHeadingLayers{}, nil
		x.disclosureTitles = disclosureTitleStyles{}
		if x.slider != nil {
			x.slider.callback = nil
		}
		for _, ch := range x.children {
			mark(ch)
		}
	}
	mark(n)
	return nil
}

const (
	checkboxKind = int(C.CUI_BRIDGE_CHECKBOX)
	switchKind   = int(C.CUI_BRIDGE_SWITCH)
	toggleKind   = int(C.CUI_BRIDGE_TOGGLE)
)

func Checkbox(key string) *Node { return &Node{kind: checkboxKind, key: key} }
func Radio(key string) *Node    { return &Node{kind: 6, key: key} }
func Switch(key string) *Node   { return &Node{kind: switchKind, key: key} }
func Toggle(key string) *Node   { return &Node{kind: toggleKind, key: key} }
func Slider(key string) *Node   { return &Node{kind: sliderKind, key: key, min: 0, max: 1, step: 0.01} }
func Progress(key string) *Node { return &Node{kind: 10, key: key} }
func Badge(text string) *Node   { return &Node{kind: 11, text: text} }

// ErrRadioItemContentUnavailable indicates the provider lacks passive RadioGroup Item content.
var ErrRadioItemContentUnavailable = errors.New("RadioGroup Item content is unavailable in this bridge")

// SupportsRadioItemContent reports whether passive Item decorations are available.
func (a *App) SupportsRadioItemContent() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_radio_content_supported() != 0, nil
}

// DecorateContent opts a direct RadioGroup Item into passive child rendering.
// Use SetRadioItemContent to handle mounted update errors directly.
func (n *Node) DecorateContent(enabled bool) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetRadioItemContent(enabled)
	}
	return n
}

// SetRadioItemContent enables or hides retained passive children without changing selection.
// Only direct RadioGroup Items may enable it. Children accept Row, Column, Label,
// plain Badge, Avatar, Kbd, Tag, Icon and Image; the radio row owns their input.
// Disabling remains usable with older providers.
func (n *Node) SetRadioItemContent(enabled bool) error {
	if n == nil || n.removed || n.kind != int(C.CUI_BRIDGE_ITEM) {
		return errors.New("decorative content requires a live RadioGroup Item")
	}
	if n.app != nil {
		supported, err := n.app.SupportsRadioItemContent()
		if err != nil {
			return err
		}
		if supported {
			if err := result(C.go_set_radio_content(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)))); err != nil {
				return err
			}
		} else if enabled {
			return ErrRadioItemContentUnavailable
		}
	}
	n.radioContent = enabled
	return nil
}

func radioContentKind(kind int) bool {
	switch kind {
	case int(C.CUI_BRIDGE_ROW), int(C.CUI_BRIDGE_COLUMN), int(C.CUI_BRIDGE_LABEL),
		int(C.CUI_BRIDGE_BADGE), int(C.CUI_BRIDGE_AVATAR), int(C.CUI_BRIDGE_KBD),
		int(C.CUI_BRIDGE_TAG), int(C.CUI_BRIDGE_ICON), int(C.CUI_BRIDGE_IMAGE):
		return true
	}
	return false
}

func legacyNotificationInlineKind(kind int) bool {
	switch kind {
	case int(C.CUI_BRIDGE_BUTTON), buttonGroupKind, int(C.CUI_BRIDGE_CHECKBOX),
		int(C.CUI_BRIDGE_SWITCH), int(C.CUI_BRIDGE_TOGGLE), int(C.CUI_BRIDGE_SLIDER),
		int(C.CUI_BRIDGE_PROGRESS), int(C.CUI_BRIDGE_INPUT), int(C.CUI_BRIDGE_TEXTAREA),
		int(C.CUI_BRIDGE_NUMBER_INPUT), int(C.CUI_BRIDGE_SPINNER), int(C.CUI_BRIDGE_SKELETON),
		configuredBadgeKind:
		return true
	}
	return radioContentKind(kind)
}

// ErrRadioTooltipUnavailable indicates the selected bridge lacks retained Radio hints.
var ErrRadioTooltipUnavailable = errors.New("Radio tooltip is unavailable in this bridge")

// SupportsRadioTooltip reports support for retained standalone Radio and group Item hints.
func (a *App) SupportsRadioTooltip() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_radio_tooltip_supported() != 0, nil
}

// RadioTooltip configures a copied hover/focus hint. Delay defaults to 350 milliseconds.
// Use SetRadioTooltip to handle mounted update errors directly.
func (n *Node) RadioTooltip(text string, delayMS ...int) *Node {
	if n != nil && n.err == nil {
		n.err = n.SetRadioTooltip(text, delayMS...)
	}
	return n
}

// SetRadioTooltip replaces a hint atomically. Text is at most 256 valid UTF-8 bytes,
// without NUL; delay is 0..10000 milliseconds (default 350). Empty text clears
// and ignores the numeric delay.
// Only standalone Radio and direct RadioGroup Item nodes support hints. Detached
// Item ownership is checked at Mount. Clearing works with older providers.
func (n *Node) SetRadioTooltip(text string, delayMS ...int) error {
	if n == nil || n.removed || (n.kind != int(C.CUI_BRIDGE_RADIO) && n.kind != int(C.CUI_BRIDGE_ITEM)) {
		return errors.New("Radio tooltip requires a live Radio or RadioGroup Item")
	}
	delay := 350
	if len(delayMS) > 1 {
		return errors.New("Radio tooltip accepts one delay")
	}
	if len(delayMS) == 1 {
		delay = delayMS[0]
	}
	if !utf8.ValidString(text) || strings.IndexByte(text, 0) >= 0 || len(text) > 256 || (text != "" && (delay < 0 || delay > 10000)) {
		return errors.New("invalid Radio tooltip text or delay")
	}
	if text == "" {
		delay = 350
	}
	if n.app != nil {
		supported, err := n.app.SupportsRadioTooltip()
		if err != nil {
			return err
		}
		if supported {
			value := C.CString(text)
			defer C.free(unsafe.Pointer(value))
			if err := result(C.go_set_radio_tooltip(n.app.ptr, n.handle, value, C.uint32_t(delay))); err != nil {
				return err
			}
		} else if text != "" {
			return ErrRadioTooltipUnavailable
		}
	}
	n.radioTooltipText, n.radioTooltipDelay = text, delay
	return nil
}

// ErrRadioTabIndexUnavailable indicates the bridge lacks optional Radio tab order.
var ErrRadioTabIndexUnavailable = errors.New("Radio tab index is unavailable in this bridge")

// SupportsRadioTabIndex reports optional signed Radio and RadioGroup tab order support.
func (a *App) SupportsRadioTabIndex() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_radio_tab_index_supported() != 0, nil
}

// TabIndex opts a Radio or RadioGroup into explicit signed tab order, including zero.
// Lower values come first. RadioGroup shares one stop across its Items.
func (n *Node) TabIndex(index int32) *Node {
	if n.err == nil {
		n.err = n.SetRadioTabIndex(index)
	}
	return n
}

// SetRadioTabIndex sets explicit tab order before or after Mount without selecting.
func (n *Node) SetRadioTabIndex(index int32) error { return n.setRadioTabIndex(&index) }

// ClearRadioTabIndex restores automatic tab order. Clearing also works on older bridges.
func (n *Node) ClearRadioTabIndex() error { return n.setRadioTabIndex(nil) }

func (n *Node) setRadioTabIndex(index *int32) error {
	if n == nil || n.removed || (n.kind != int(C.CUI_BRIDGE_RADIO) && n.kind != int(C.CUI_BRIDGE_RADIO_GROUP)) {
		return errors.New("tab index requires a live Radio or RadioGroup")
	}
	if n.app != nil {
		supported, err := n.app.SupportsRadioTabIndex()
		if err != nil {
			return err
		}
		if supported {
			var value int32
			if index != nil {
				value = *index
			}
			if err := result(C.go_set_radio_tab_index(n.app.ptr, n.handle, C.uint32_t(btoi(index != nil)), C.int32_t(value))); err != nil {
				return err
			}
		} else if index != nil {
			return ErrRadioTabIndexUnavailable
		}
	}
	n.radioTabIndex = index
	return nil
}

// ErrRadioMotionUnavailable indicates the selected bridge lacks retained Radio motion.
var ErrRadioMotionUnavailable = errors.New("Radio motion is unavailable in this bridge")

// SupportsRadioMotion reports whether the active bridge can animate retained Radio selection.
func (a *App) SupportsRadioMotion() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_radio_motion_supported() != 0, nil
}

// AnimateSelection is the fluent Radio and RadioGroup motion setting.
// Use SetRadioMotion to handle errors directly when changing a mounted control.
func (n *Node) AnimateSelection(enabled bool) *Node {
	if n.err == nil {
		n.err = n.SetRadioMotion(enabled)
	}
	return n
}

// SetRadioMotion sets the optional theme animation before or after Mount.
// It preserves selection and change events. Disabling works on older bridges.
func (n *Node) SetRadioMotion(enabled bool) error {
	if n == nil || n.removed || (n.kind != int(C.CUI_BRIDGE_RADIO) && n.kind != int(C.CUI_BRIDGE_RADIO_GROUP)) {
		return errors.New("selection motion requires a live Radio or RadioGroup")
	}
	if n.app != nil {
		supported, err := n.app.SupportsRadioMotion()
		if err != nil {
			return err
		}
		if supported {
			if err := result(C.go_set_radio_motion(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)))); err != nil {
				return err
			}
		} else if enabled {
			return ErrRadioMotionUnavailable
		}
	}
	n.radioMotion = enabled
	return nil
}

func (n *Node) Checked(v bool) *Node {
	if n.err != nil {
		return n
	}
	if (n.kind < 5 || n.kind > 8) && n.kind != 20 {
		n.err = errors.New("checked requires selection component")
		return n
	}
	n.checked = v
	n.hasChecked = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_checked(n.app.ptr, n.handle, C.uint32_t(btoi(v))))
		}
	}
	return n
}
func (n *Node) Value(v float64) *Node {
	if n.err != nil {
		return n
	}
	if (n.kind != 9 && n.kind != 10 && n.kind != 14 && n.kind != 42 && n.kind != 43 && n.kind != 52 && n.kind != 74) || math.IsNaN(v) || math.IsInf(v, 0) || (n.kind == 74 && (v < 0 || v > 1000000)) {
		n.err = errors.New("invalid value")
		return n
	}
	n.value = v
	n.hasValue = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_value(n.app.ptr, n.handle, C.double(v)))
		}
	}
	return n
}
func (n *Node) Range(min, max, step float64) *Node {
	if n.err != nil {
		return n
	}
	if (n.kind != 9 && n.kind != 14) || math.IsNaN(min) || math.IsNaN(max) || math.IsNaN(step) || math.IsInf(min, 0) || math.IsInf(max, 0) || math.IsInf(step, 0) || min >= max || step <= 0 {
		n.err = errors.New("invalid range")
		return n
	}
	n.min, n.max, n.step = min, max, step
	n.hasRange = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_range(n.app.ptr, n.handle, C.double(min), C.double(max), C.double(step)))
		}
	}
	return n
}
func (n *Node) OnChange(fn func(Event)) *Node {
	if n.err != nil {
		return n
	}
	if !((n.kind >= 5 && n.kind <= 9) || (n.kind >= 12 && n.kind <= 15) || n.kind == 17 || n.kind == 18 || (n.kind >= 20 && n.kind <= 23) || n.kind == 28 || n.kind == 29 || (n.kind >= 40 && n.kind <= 44) || n.kind == 46 || (n.kind >= 54 && n.kind <= 59) || n.kind == 61 || n.kind == 64 || n.kind == 65 || n.kind == 67 || n.kind == 68 || n.kind == 71 || n.kind == 73 || n.kind == 74 || n.kind == 75 || n.kind == 77 || n.kind == 78 || n.kind == 79 || n.kind == 80 || n.kind == buttonGroupKind) {
		n.err = errors.New("change requires stateful component")
		return n
	}
	n.change = fn
	return n
}
func (a *App) Checked(n *Node) (bool, error) {
	if e := a.check(); e != nil {
		return false, e
	}
	if n == nil || n.app != a || n.removed {
		return false, errors.New("invalid node")
	}
	var v C.uint32_t
	if e := result(C.go_get_checked(a.ptr, n.handle, &v)); e != nil {
		return false, e
	}
	return v != 0, nil
}
func (a *App) Value(n *Node) (float64, error) {
	if e := a.check(); e != nil {
		return 0, e
	}
	if n == nil || n.app != a || n.removed {
		return 0, errors.New("invalid node")
	}
	var v C.double
	if e := result(C.go_get_value(a.ptr, n.handle, &v)); e != nil {
		return 0, e
	}
	return float64(v), nil
}
func Input(key string) *Node    { return &Node{kind: inputKind, key: key} }
func Textarea(key string) *Node { return &Node{kind: textareaKind, key: key} }
func NumberInput(key string) *Node {
	return &Node{kind: numberInputKind, key: key, min: 0, max: 100, step: 1}
}
func (a *App) QueueText(v string) error {
	if err := a.check(); err != nil {
		return err
	}
	if err := valid(v); err != nil {
		return err
	}
	p := cs(v)
	defer C.free(unsafe.Pointer(p))
	return result(C.go_queue_text(a.ptr, p))
}
func (a *App) Text(n *Node) (string, error) {
	if err := a.check(); err != nil {
		return "", err
	}
	if n == nil || n.app != a || n.removed {
		return "", errors.New("invalid node")
	}
	p := (*C.char)(C.malloc(4097))
	defer C.free(unsafe.Pointer(p))
	var required C.uint32_t
	if err := result(C.go_get_text(a.ptr, n.handle, p, 4097, &required)); err != nil {
		return "", err
	}
	return C.GoString(p), nil
}
func Collapsible(key string) *Node { return &Node{kind: 15, key: key} }
func Alert(key, title, message string) *Node {
	return &Node{kind: 16, key: key, text: title, detail: message}
}
func RadioGroup(key string) *Node  { return &Node{kind: 17, key: key} }
func Tabs(key string) *Node        { return &Node{kind: 18, key: key} }
func Accordion(key string) *Node   { return &Node{kind: 19, key: key} }
func Item(key, label string) *Node { return &Node{kind: 20, key: key, text: label} }
func (n *Node) Detail(v string) *Node {
	if n.err != nil {
		return n
	}
	if n.kind == textareaKind {
		n.err = n.setTextareaPlaceholder(v)
		return n
	}
	if n.kind != 12 && n.kind != 14 && n.kind != 16 && n.kind != 20 && n.kind != 21 && n.kind != 22 && n.kind != 23 && n.kind != 32 && n.kind != 51 && n.kind != 52 && n.kind != 61 && n.kind != 62 && n.kind != 68 && (n.kind < 24 || n.kind > 27) {
		n.err = errors.New("detail requires Alert, Select, or ComboBox")
		return n
	}
	if err := valid(v); err != nil {
		n.err = err
		return n
	}
	if err := n.validateAttachmentLabel(v); err != nil {
		n.err = err
		return n
	}
	n.detail = v
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			p := cs(v)
			n.err = result(C.go_set_detail_text(n.app.ptr, n.handle, p))
			C.free(unsafe.Pointer(p))
		}
	}
	return n
}

func (n *Node) setTextareaPlaceholder(v string) error {
	if n.removed {
		return errors.New("removed node")
	}
	if err := valid(v); err != nil {
		return err
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if v != "" || n.detail != "" {
			if C.go_textarea_layout_supported() == 0 {
				return ErrTextareaLayoutUnavailable
			}
			p := cs(v)
			err := result(C.go_set_detail_text(n.app.ptr, n.handle, p))
			C.free(unsafe.Pointer(p))
			if err != nil {
				return err
			}
		}
	}
	n.detail = v
	return nil
}
func (n *Node) Open(v bool) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 15 && n.kind != 20 && n.kind != 58 && n.kind != 62 && n.kind != 63 && n.kind != 75 && (n.kind < 24 || n.kind > 27) {
		n.err = errors.New("open requires Collapsible or Accordion Item")
		return n
	}
	n.opened = v
	n.hasOpen = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_open(n.app.ptr, n.handle, C.uint32_t(btoi(v))))
		}
	}
	return n
}
func (n *Node) Selected(item *Node) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 17 && n.kind != 18 && n.kind != 21 && n.kind != 22 && n.kind != 23 && n.kind != 40 && n.kind != 41 && n.kind != 44 && n.kind != 54 && n.kind != 65 {
		n.err = errors.New("selected requires a choice group")
		return n
	}
	if item == nil || item.kind != 20 {
		n.err = errors.New("selected must be Item")
		return n
	}
	n.selected = item
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else if item.app != n.app {
			n.err = errors.New("cross-app selection")
		} else {
			n.err = result(C.go_set_selected(n.app.ptr, n.handle, item.handle))
		}
	}
	return n
}
func (a *App) Selected(n *Node) (*Node, error) {
	if e := a.check(); e != nil {
		return nil, e
	}
	if n == nil || n.app != a || n.removed {
		return nil, errors.New("invalid group")
	}
	var h C.cui_bridge_node
	if e := result(C.go_get_selected(a.ptr, n.handle, &h)); e != nil {
		return nil, e
	}
	return a.nodes[keyID(h)], nil
}
func Select(key, name, placeholder string) *Node {
	return &Node{kind: 21, key: key, text: name, detail: placeholder}
}
func ComboBox(key, label string) *Node { return &Node{kind: comboboxKind, key: key, detail: label} }
func DropdownButton(key, label, menuLabel string) *Node {
	return &Node{kind: 23, key: key, text: label, detail: menuLabel}
}
func (a *App) DropdownPartBounds(n *Node, menuPart bool) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 23 {
		return Rect{}, errors.New("invalid dropdown")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_dropdown_part_bounds(a.ptr, n.handle, C.uint32_t(btoi(menuPart)), &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}

const (
	SurfaceAccepted  = 1
	SurfaceCancelled = 2
	SurfaceClosed    = 3
)

func Dialog(key, title, description string) *Node {
	return &Node{kind: 24, key: key, text: title, detail: description}
}
func AlertDialog(key, title, description string) *Node {
	return &Node{kind: 25, key: key, text: title, detail: description}
}
func Sheet(key, title, description string) *Node {
	return &Node{kind: 26, key: key, text: title, detail: description}
}
func Popover(key, title, description string) *Node {
	return &Node{kind: 27, key: key, text: title, detail: description}
}
func (n *Node) Anchor(anchor *Node) *Node {
	if n.err != nil {
		return n
	}
	if (n.kind != 27 && n.kind != 28 && n.kind != 29) || anchor == nil {
		n.err = errors.New("anchor requires Popover, Tooltip, or HoverCard and a node")
		return n
	}
	n.anchor = anchor
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else if anchor.app != n.app || anchor.removed {
			n.err = errors.New("cross-app or removed anchor")
		} else {
			n.err = result(C.go_set_anchor(n.app.ptr, n.handle, anchor.handle))
		}
	}
	return n
}
func (n *Node) OnClose(fn func(Event)) *Node {
	if n.err != nil {
		return n
	}
	if (n.kind < 24 || n.kind > 27) && n.kind != 62 {
		n.err = errors.New("close requires surface")
		return n
	}
	n.onClose = fn
	return n
}
func (a *App) Open(n *Node) (bool, error) {
	if e := a.check(); e != nil {
		return false, e
	}
	if n == nil || n.app != a || n.removed {
		return false, errors.New("invalid node")
	}
	var v C.uint32_t
	if e := result(C.go_get_open(a.ptr, n.handle, &v)); e != nil {
		return false, e
	}
	return v != 0, nil
}
func Tooltip(key, text string) *Node   { return &Node{kind: 28, key: key, text: text} }
func HoverCard(key, name string) *Node { return &Node{kind: 29, key: key, text: name} }
func Avatar(key, name string) *Node    { return &Node{kind: 30, key: key, text: name} }
func Bubble(key, message string) *Node { return &Node{kind: 31, key: key, text: message} }
func EmptyView(key, title, description string) *Node {
	return &Node{kind: 32, key: key, text: title, detail: description}
}
func GroupBox(key, title string) *Node { return &Node{kind: 33, key: key, text: title} }
func Kbd(key, text string) *Node       { return &Node{kind: 34, key: key, text: text} }
func Skeleton(key string) *Node        { return &Node{kind: 35, key: key} }
func Spinner(key string) *Node         { return &Node{kind: 36, key: key} }
func Tag(key, text string) *Node       { return &Node{kind: 37, key: key, text: text} }
func Marker(key, text string) *Node    { return &Node{kind: 38, key: key, text: text} }
func Shimmer(key, text string) *Node   { return &Node{kind: 39, key: key, text: text} }
func (n *Node) VisualSize(width, height float32) *Node {
	if n.err != nil {
		return n
	}
	if n.spinnerConfig != nil {
		n.err = errors.New("use Spinner configuration to size a configured Spinner")
		return n
	}
	if n.skeletonConfig != nil {
		n.err = errors.New("use Skeleton configuration to size a responsive Skeleton")
		return n
	}
	if n.iconConfig != nil {
		n.err = errors.New("use Icon configuration to size a configured Icon")
		return n
	}
	if !(n.kind == 30 || n.kind == 32 || n.kind == 33 || n.kind == 35 || n.kind == 36 || n.kind == 46 || n.kind == 50 || n.kind == 51 || n.kind == 52 || n.kind == 53 || n.kind == 54 || n.kind == 56 || n.kind == 58 || n.kind == 60 || n.kind == 61 || n.kind == 64 || n.kind == 65 || n.kind == 66 || n.kind == 67 || n.kind == 68 || n.kind == 69 || n.kind == 70 || n.kind == 71 || n.kind == 72 || n.kind == 73 || n.kind == 74 || n.kind == 75 || n.kind == 78 || n.kind == 79 || n.kind == 80) || !finite(width) || !finite(height) || width < 0 || height < 0 || width > 4096 || height > 4096 {
		n.err = errors.New("invalid visual size")
		return n
	}
	n.visualWidth, n.visualHeight = width, height
	n.hasVisualSize = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_visual_size(n.app.ptr, n.handle, C.float(width), C.float(height)))
		}
	}
	return n
}
func List(key string) *Node       { return &Node{kind: 40, key: key} }
func Menu(key string) *Node       { return &Node{kind: 41, key: key} }
func Pagination(key string) *Node { return &Node{kind: paginationKind, key: key} }
func Rating(key string) *Node     { return &Node{kind: ratingKind, key: key} }
func Stepper(key string) *Node    { return &Node{kind: 44, key: key} }
func (n *Node) Total(v uint32) *Node {
	if n.err != nil {
		return n
	}
	if (n.kind != 42 && n.kind != 43 && n.kind != 59) || v == 0 || (n.kind == 43 && v > 10) || (n.kind == 42 && v > 1000000) || (n.kind == 59 && v > 256) {
		n.err = errors.New("invalid total")
		return n
	}
	n.total = v
	n.hasTotal = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_total(n.app.ptr, n.handle, C.uint32_t(v)))
		}
	}
	return n
}
func (n *Node) StepStatus(v uint32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 20 || v > 3 {
		n.err = errors.New("invalid step status")
		return n
	}
	n.stepStatus = v
	n.hasStepStatus = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_step_status(n.app.ptr, n.handle, C.uint32_t(v)))
		}
	}
	return n
}

// Tree records are flat Item children. Depth is their preorder indentation, 0..63.
func Tree(key string) *Node { return &Node{kind: treeKind, key: key} }

// SupportsTreeChangeNotifications checks the optional Tree change category and exact V1 layout.
func (a *App) SupportsTreeChangeNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_TREE_V1) != 0, nil
}

// SupportsDisclosureChangeNotifications checks the V1 layout and category
// for typed polling or an Accordion or Collapsible owner handler.
func (a *App) SupportsDisclosureChangeNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_DISCLOSURE_V1) != 0, nil
}

func (a *App) requireDisclosureChangeNotifications() error {
	supported, err := a.SupportsDisclosureChangeNotifications()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDisclosureChangeUnavailable
	}
	return nil
}

// SupportsTreeRowActivation checks for both configuration and typed delivery.
func (a *App) SupportsTreeRowActivation() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_tree_row_activation_supported() != 0, nil
}

// RowActivation opts a Tree into Item Clicks from pointer and keyboard
// invocation. It is off by default. Disabling preserves pending Clicks.
func (n *Node) RowActivation(enabled bool) *Node {
	if n.err != nil {
		return n
	}
	n.err = n.setTreeRowActivation(enabled)
	return n
}

func (n *Node) setTreeRowActivation(enabled bool) error {
	if n.kind != treeKind || n.removed {
		return errors.New("RowActivation requires a live or unmounted Tree")
	}
	if n.app != nil {
		supported, err := n.app.SupportsTreeRowActivation()
		if err == nil && supported {
			err = result(C.go_tree_row_activation(n.app.ptr, n.handle, C.uint32_t(btoi(enabled))))
		} else if err == nil && enabled {
			err = ErrTreeRowActivationUnavailable
		}
		if err != nil {
			return err
		}
	}
	n.treeRowActivation = enabled
	return nil
}
func (n *Node) Depth(v uint32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 20 || v > 63 {
		n.err = errors.New("invalid tree depth")
		return n
	}
	n.stepStatus, n.hasStepStatus = v, true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_step_status(n.app.ptr, n.handle, C.uint32_t(v)))
		}
	}
	return n
}
func (a *App) NumericPartBounds(n *Node, part uint32) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if n == nil || n.app != a || n.removed {
		return Rect{}, errors.New("invalid node")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_numeric_part_bounds(a.ptr, n.handle, C.uint32_t(part), &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func DescriptionList(key string) *Node { return &Node{kind: 45, key: key} }
func Scrollable(key string) *Node      { return &Node{kind: 46, key: key} }
func (n *Node) ScrollExtent(width, height float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 46 || !finite(width) || !finite(height) || width < 0 || height < 0 || width > 32768 || height > 32768 {
		n.err = errors.New("invalid scroll extent")
		return n
	}
	n.scrollWidth, n.scrollHeight = width, height
	n.hasScrollExtent = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_scroll_extent(n.app.ptr, n.handle, C.float(width), C.float(height)))
		}
	}
	return n
}
func (a *App) QueueScroll(x, y, dx, dy float32) error {
	if e := a.check(); e != nil {
		return e
	}
	if !finite(x) || !finite(y) || !finite(dx) || !finite(dy) {
		return errors.New("invalid scroll input")
	}
	return result(C.go_queue_scroll(a.ptr, C.float(x), C.float(y), C.float(dx), C.float(dy)))
}
func StatusBar(key string) *Node  { return &Node{kind: 47, key: key} }
func Toolbar(key string) *Node    { return &Node{kind: 48, key: key} }
func TitleBar(key string) *Node   { return &Node{kind: 49, key: key} }
func Icon(key, name string) *Node { return &Node{kind: 50, key: key, text: name} }
func Message(key, header, body string) *Node {
	return &Node{kind: 51, key: key, text: body, detail: header}
}

type AttachmentState int

const (
	AttachmentPending AttachmentState = iota
	AttachmentUploading
	AttachmentProcessing
	AttachmentFailed
	AttachmentComplete
)

func Attachment(key, title, description string) *Node {
	return &Node{kind: 52, key: key, text: title, detail: description}
}
func (n *Node) AttachmentStatus(v AttachmentState) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 52 || v < AttachmentPending || v > AttachmentComplete {
		n.err = errors.New("invalid attachment status")
		return n
	}
	n.attachmentStatus = int(v)
	n.hasAttachmentStatus = true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_attachment_status(n.app.ptr, n.handle, C.cui_bridge_attachment_status(v)))
		}
	}
	return n
}

// SupportsAttachmentOptions reports whether the loaded bridge supports fitted metadata.
func (a *App) SupportsAttachmentOptions() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_attachment_configure_supported() != 0, nil
}

// SupportsAttachmentPreview reports whether the loaded bridge accepts RGBA previews.
func (a *App) SupportsAttachmentPreview() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_attachment_preview_supported() != 0, nil
}

// SupportsAttachmentSlots probes the optional factory independently of preview and action APIs.
func (a *App) SupportsAttachmentSlots() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_attachment_slots_supported() != 0, nil
}

// SupportsAttachmentActions reports whether the bridge has the optional producer and V1 queue view.
func (a *App) SupportsAttachmentActions() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_attachment_actions_supported() != 0, nil
}

func (n *Node) applyAttachmentActions(actions AttachmentActions) error {
	if err := n.app.requireAttachmentActions(); err != nil {
		return err
	}
	return result(C.go_attachment_set_actions(n.app.ptr, n.handle, C.uint32_t(actions)))
}

// PollComponentNotificationV1 drains one event from the same queue as Dispatch and
// PollValueNotificationV1, adding the negotiated AttachmentAction view.
func (a *App) PollComponentNotificationV1() (ComponentNotificationV1, bool, error) {
	var notice ComponentNotificationV1
	ok, err := a.SupportsAttachmentActions()
	if err != nil {
		return notice, false, err
	}
	if !ok {
		return notice, false, ErrAttachmentActionsUnavailable
	}
	raw, text, ok, err := a.readValueNotificationV1(C.CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1)
	if !ok || err != nil {
		return notice, false, err
	}
	if raw.payload_kind == C.CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION {
		action, err := decodeAttachmentAction(raw, C.go_notification_attachment(&raw), a.nodes[keyID(raw.node)])
		if err != nil {
			return notice, false, err
		}
		notice.AttachmentAction = &action
		return notice, true, nil
	}
	value, ok, err := a.decodeValueNotificationV1(raw, text)
	if ok && err == nil {
		notice.Value = &value
	}
	return notice, ok, err
}

func (n *Node) applyAttachmentOptions(options *attachmentOptionsWire) error {
	ok, err := n.app.SupportsAttachmentOptions()
	if err != nil {
		return err
	}
	if !ok {
		return ErrAttachmentOptionsUnavailable
	}
	return result(C.go_attachment_configure(n.app.ptr, n.handle, options))
}

func (n *Node) applyAttachmentPreview(preview *attachmentPreview) error {
	ok, err := n.app.SupportsAttachmentPreview()
	if err != nil {
		return err
	}
	if !ok {
		return ErrAttachmentPreviewUnavailable
	}
	if preview == nil {
		return result(C.go_attachment_preview(n.app.ptr, n.handle, nil, 0, 0, 0, 0))
	}
	return result(C.go_attachment_preview(n.app.ptr, n.handle, (*C.uint8_t)(unsafe.Pointer(&preview.pixels[0])),
		C.uint32_t(preview.width), C.uint32_t(preview.height), C.uint32_t(preview.stride), C.uint32_t(len(preview.pixels))))
}

func Image(key, description string) *Node { return &Node{kind: 53, key: key, text: description} }
func TimeField(key string) *Node          { return &Node{kind: 55, key: key} }
func ColorPicker(key string) *Node        { return &Node{kind: 56, key: key} }
func Calendar(key string) *Node           { return &Node{kind: 57, key: key} }
func DatePicker(key string) *Node         { return &Node{kind: 58, key: key} }
func OTPInput(key string) *Node           { return &Node{kind: 59, key: key} }
func Form(key string) *Node               { return &Node{kind: 60, key: key} }
func InputGroup(key string) *Node         { return &Node{kind: inputGroupKind, key: key} }
func Notification(key, title, message string) *Node {
	return &Node{kind: 62, key: key, text: title, detail: message}
}
func FocusTrap(key string) *Node       { return &Node{kind: 63, key: key} }
func MessageScroller(key string) *Node { return &Node{kind: 64, key: key} }
func Carousel(key string) *Node        { return &Node{kind: 65, key: key} }
func Resizable(key string) *Node       { return &Node{kind: 66, key: key} }

// CarouselAxis selects the primary direction of a Carousel.
type CarouselAxis uint32

const (
	CarouselHorizontal CarouselAxis = C.CUI_BRIDGE_CAROUSEL_HORIZONTAL
	CarouselVertical   CarouselAxis = C.CUI_BRIDGE_CAROUSEL_VERTICAL
)

// ErrCarouselAxisUnavailable means the loaded bridge only supports horizontal carousels.
var ErrCarouselAxisUnavailable = errors.New("Carousel axis requires cui_bridge_set_carousel_axis_v1")

// SupportsCarouselAxis reports whether the loaded bridge supports vertical Carousel layout.
func (a *App) SupportsCarouselAxis() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_axis_supported() != 0, nil
}

// CarouselAxis sets the direction for the next frame. The selected slide is preserved.
func (n *Node) CarouselAxis(axis CarouselAxis) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != int(C.CUI_BRIDGE_CAROUSEL) || n.removed || (axis != CarouselHorizontal && axis != CarouselVertical) {
		n.err = errors.New("CarouselAxis requires a live Carousel and a valid axis")
		return n
	}
	if n.app != nil && axis != n.carouselAxis {
		supported, err := n.app.SupportsCarouselAxis()
		if err != nil {
			n.err = err
		} else if !supported {
			n.err = ErrCarouselAxisUnavailable
		} else {
			n.err = result(C.go_carousel_set_axis(n.app.ptr, n.handle, C.uint32_t(axis)))
		}
		if n.err != nil {
			return n
		}
	}
	n.carouselAxis = axis
	return n
}

// ErrCarouselLoopingUnavailable means the loaded bridge lacks Carousel edge wrapping.
var ErrCarouselLoopingUnavailable = errors.New("Carousel looping requires cui_bridge_set_carousel_looping_v1")

// SupportsCarouselLooping reports whether the loaded bridge supports Carousel edge wrapping.
func (a *App) SupportsCarouselLooping() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_looping_supported() != 0, nil
}

// CarouselLooping enables edge wrapping on a track long enough to loop.
func (n *Node) CarouselLooping(enabled bool) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != int(C.CUI_BRIDGE_CAROUSEL) || n.removed {
		n.err = errors.New("CarouselLooping requires a live Carousel")
		return n
	}
	if n.app != nil && enabled != n.carouselLooping {
		supported, err := n.app.SupportsCarouselLooping()
		if err != nil {
			n.err = err
		} else if !supported {
			n.err = ErrCarouselLoopingUnavailable
		} else {
			n.err = result(C.go_carousel_set_looping(n.app.ptr, n.handle, C.uint32_t(btoi(enabled))))
		}
		if n.err != nil {
			return n
		}
	}
	n.carouselLooping = enabled
	return n
}

// CarouselControls selects which navigation controls appear below a Carousel.
type CarouselControls struct {
	Arrows     bool
	Pagination bool
}

// ErrCarouselControlsUnavailable means the loaded bridge lacks retained controls.
var ErrCarouselControlsUnavailable = errors.New("Carousel controls require cui_bridge_set_carousel_controls_v1")

// CarouselSlotRole identifies the control whose artwork a passive Row replaces.
type CarouselSlotRole uint32

const (
	CarouselSlotPrevious CarouselSlotRole = iota + 1
	CarouselSlotNext
	CarouselSlotMarker
)

// ErrCarouselSlotsUnavailable indicates that the provider lacks the slot factory.
var ErrCarouselSlotsUnavailable = errors.New("Carousel slots require cui_bridge_carousel_slot_create_v1")

// CarouselSlot creates a passive content row. Place Previous and Next directly
// in a Carousel and Marker directly in a slide Item. Text overrides the
// accessible name. The children supply the visible content.
func CarouselSlot(key string, role CarouselSlotRole) *Node {
	n := Row(key)
	if role < CarouselSlotPrevious || role > CarouselSlotMarker {
		n.err = errors.New("invalid Carousel slot role")
	}
	n.carouselSlot = role
	return n
}

// SupportsCarouselSlots reports whether the loaded bridge supports custom content.
func (a *App) SupportsCarouselSlots() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_slots_supported() != 0, nil
}

func (a *App) validateCarouselSlots(n, parent *Node) error {
	const carousel = int(C.CUI_BRIDGE_CAROUSEL)
	const item = int(C.CUI_BRIDGE_ITEM)
	if n.carouselSlot != 0 {
		if parent == nil ||
			(n.carouselSlot == CarouselSlotMarker && parent.kind != item) ||
			(n.carouselSlot != CarouselSlotMarker && parent.kind != carousel) {
			return errors.New("invalid Carousel slot owner")
		}
		if C.go_carousel_slots_supported() == 0 {
			return ErrCarouselSlotsUnavailable
		}
	}
	switch n.kind {
	case carousel:
		var roles [4]bool
		slides := 0
		for _, child := range n.children {
			if child == nil {
				return errors.New("invalid Carousel child")
			}
			switch child.carouselSlot {
			case 0:
				if child.kind != item {
					return errors.New("Carousel children must be Items or arrow slots")
				}
				slides++
			case CarouselSlotPrevious, CarouselSlotNext:
				if roles[child.carouselSlot] {
					return errors.New("duplicate Carousel arrow slot")
				}
				roles[child.carouselSlot] = true
			default:
				return errors.New("invalid Carousel arrow slot")
			}
		}
		if slides > 64 {
			return errors.New("Carousel exceeds 64 Items")
		}
	case item:
		marker := false
		for _, child := range n.children {
			if child == nil || child.carouselSlot == 0 {
				continue
			}
			if marker || child.carouselSlot != CarouselSlotMarker || parent == nil || parent.kind != carousel {
				return errors.New("invalid or duplicate Carousel marker slot")
			}
			marker = true
		}
	}
	return nil
}

// SupportsCarouselControls reports whether the loaded bridge supports retained navigation controls.
func (a *App) SupportsCarouselControls() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_controls_supported() != 0, nil
}

// CarouselControls configures the built-in arrows and slide markers.
func (n *Node) CarouselControls(options CarouselControls) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != int(C.CUI_BRIDGE_CAROUSEL) || n.removed {
		n.err = errors.New("CarouselControls requires a live Carousel")
		return n
	}
	var mask C.uint32_t
	if options.Arrows {
		mask |= C.CUI_BRIDGE_CAROUSEL_ARROWS_V1
	}
	if options.Pagination {
		mask |= C.CUI_BRIDGE_CAROUSEL_PAGINATION_V1
	}
	if n.app != nil && mask != n.carouselControls {
		supported, err := n.app.SupportsCarouselControls()
		if err != nil {
			n.err = err
		} else if !supported {
			n.err = ErrCarouselControlsUnavailable
		} else {
			n.err = result(C.go_carousel_set_controls(n.app.ptr, n.handle, mask))
		}
		if n.err != nil {
			return n
		}
	}
	n.carouselControls = mask
	return n
}

// CarouselControlSizes configures the named size of each Carousel control group.
// Inherit restores the original dimensions.
type CarouselControlSizes struct {
	Arrows, Pagination DesignSize
}

var ErrCarouselControlSizesUnavailable = errors.New("Carousel control sizes require cui_bridge_set_carousel_control_sizes_v1")

// SupportsCarouselControlSizes reports whether the loaded bridge accepts named control sizes.
func (a *App) SupportsCarouselControlSizes() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_control_sizes_supported() != 0, nil
}

func (n *Node) setCarouselControlSizes(sizes CarouselControlSizes) error {
	supported, err := n.app.SupportsCarouselControlSizes()
	if err != nil {
		return err
	}
	if !supported {
		return ErrCarouselControlSizesUnavailable
	}
	return result(C.go_carousel_set_control_sizes(n.app.ptr, n.handle, C.uint32_t(sizes.Arrows), C.uint32_t(sizes.Pagination)))
}

// CarouselControlSizes sets both sizes together, during authoring or after mount.
func (n *Node) CarouselControlSizes(sizes CarouselControlSizes) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != int(C.CUI_BRIDGE_CAROUSEL) || n.removed ||
		sizes.Arrows < Inherit || sizes.Arrows > Size9XL ||
		sizes.Pagination < Inherit || sizes.Pagination > Size9XL {
		n.err = errors.New("CarouselControlSizes requires a live Carousel and valid design sizes")
		return n
	}
	if n.app != nil && sizes != n.carouselControlSizes {
		if err := n.setCarouselControlSizes(sizes); err != nil {
			n.err = err
			return n
		}
	}
	n.carouselControlSizes = sizes
	return n
}

// ErrCarouselBasisUnavailable means the loaded bridge lacks fractional slide sizing.
var ErrCarouselBasisUnavailable = errors.New("Carousel basis requires cui_bridge_set_carousel_slide_basis_v1")

// SupportsCarouselBasis reports whether the loaded bridge supports fractional slides.
func (a *App) SupportsCarouselBasis() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_basis_supported() != 0, nil
}

// CarouselBasis sets the fraction of the viewport occupied by this Carousel
// Item and clears content sizing. Zero resets it to the full viewport. Layout
// changes emit no selection events.
func (n *Node) CarouselBasis(fraction float32) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != int(C.CUI_BRIDGE_ITEM) || n.removed || !finite(fraction) || fraction < 0 || fraction > 1 {
		n.err = errors.New("CarouselBasis requires a live Item and a finite fraction in [0,1]")
		return n
	}
	if n.app != nil && (fraction > 0 || n.carouselBasis > 0 || n.carouselFit) {
		supported, err := n.app.SupportsCarouselBasis()
		if err != nil {
			n.err = err
		} else if !supported {
			n.err = ErrCarouselBasisUnavailable
		} else {
			n.err = result(C.go_carousel_set_basis(n.app.ptr, n.handle, C.float(fraction)))
		}
		if n.err != nil {
			return n
		}
	}
	n.carouselBasis = fraction
	n.carouselFit = false
	return n
}

// ErrCarouselNavigationUnavailable means the loaded bridge lacks custom Carousel navigation.
var ErrCarouselNavigationUnavailable = errors.New("Carousel navigation requires the optional adjacent and step operations")

// SupportsCarouselNavigation reports if the loaded bridge offers both operations.
func (a *App) SupportsCarouselNavigation() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_navigation_supported() != 0, nil
}

// CarouselAdjacent reads the destination in the last laid out Carousel.
// next=false moves toward the previous snap. Nil means no destination.
func (a *App) CarouselAdjacent(carousel *Node, next bool) (*Node, error) {
	return a.carouselNavigate(carousel, next, false)
}

// CarouselStep selects a reachable slide and queues one ordinary Carousel change.
// It returns nil at a boundary or when the Carousel has no usable layout.
func (a *App) CarouselStep(carousel *Node, next bool) (*Node, error) {
	return a.carouselNavigate(carousel, next, true)
}

func (a *App) carouselNavigate(carousel *Node, next, commit bool) (*Node, error) {
	supported, err := a.SupportsCarouselNavigation()
	if err != nil {
		return nil, err
	}
	if carousel == nil || carousel.app != a || carousel.removed || carousel.kind != int(C.CUI_BRIDGE_CAROUSEL) {
		return nil, errors.New("Carousel navigation requires a live Carousel in this App")
	}
	if !supported {
		return nil, ErrCarouselNavigationUnavailable
	}
	var item C.cui_bridge_node
	if err := result(C.go_carousel_navigate(a.ptr, carousel.handle, C.uint32_t(btoi(next)),
		C.int(btoi(commit)), &item)); err != nil {
		return nil, err
	}
	return a.nodes[keyID(item)], nil
}

// ErrCarouselFitUnavailable means the loaded bridge lacks content-sized slides.
var ErrCarouselFitUnavailable = errors.New("Carousel fit requires cui_bridge_set_carousel_slide_fit_v1")

// SupportsCarouselFit reports whether the loaded bridge supports content-sized slides.
func (a *App) SupportsCarouselFit() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_carousel_fit_supported() != 0, nil
}

// CarouselFit measures the in-flow content of this direct Carousel Item.
// Enabling it replaces any previous basis. Disabling it restores the ordinary
// size if the Item was fitted. Layout changes emit no selection events.
func (n *Node) CarouselFit(enabled bool) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != int(C.CUI_BRIDGE_ITEM) || n.removed {
		n.err = errors.New("CarouselFit requires a live Item")
		return n
	}
	if n.app != nil {
		supported, err := n.app.SupportsCarouselFit()
		if err != nil {
			n.err = err
		} else if !supported && enabled {
			n.err = ErrCarouselFitUnavailable
		} else if supported {
			var value C.uint32_t
			if enabled {
				value = 1
			}
			n.err = result(C.go_carousel_set_fit(n.app.ptr, n.handle, value))
		}
		if n.err != nil {
			return n
		}
	}
	n.carouselFit = enabled
	if enabled {
		n.carouselBasis = 0
	}
	return n
}

type TextViewFormat uint32

const (
	Markdown TextViewFormat = iota
	HTML
	Plain
)

func TextView(key, source string) *Node { return &Node{kind: 67, key: key, text: source} }
func Editor(key, source, language string) *Node {
	return &Node{kind: editorKind, key: key, text: source, detail: language}
}

type ChartKind uint32

const (
	LineChart ChartKind = iota
	AreaChart
	BarChart
	PieChart
)

type ChartDatum struct {
	Label string
	Value float64
}

func Chart(key string) *Node     { return &Node{kind: 69, key: key} }
func Table(key string) *Node     { return &Node{kind: 70, key: key} }
func DataTable(key string) *Node { return &Node{kind: 71, key: key} }

type PlotPoint struct{ X, Y float64 }

func Plot(key string) *Node        { return &Node{kind: 72, key: key} }
func Command(key string) *Node     { return &Node{kind: commandKind, key: key} }
func VirtualList(key string) *Node { return &Node{kind: 74, key: key} }
func Sidebar(key string) *Node     { return &Node{kind: 75, key: key} }

// VirtualListAxis selects the main direction of a retained VirtualList.
type VirtualListAxis uint32

const (
	VirtualListVertical VirtualListAxis = iota
	VirtualListHorizontal
)

// ErrVirtualListAxisUnavailable means the bridge lacks the optional axis setter.
var ErrVirtualListAxisUnavailable = errors.New("VirtualList axis requires cui_bridge_virtual_list_set_axis_v1")

// SupportsVirtualListAxis reports support for horizontal retained lists.
func (a *App) SupportsVirtualListAxis() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_virtual_list_axis_supported() != 0, nil
}

// VirtualListAxis sets the direction for the next frame, preserving the scalar
// main offset subject to clamping. Row extents are widths when horizontal.
func (n *Node) VirtualListAxis(axis VirtualListAxis) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 74 || n.removed || (axis != VirtualListVertical && axis != VirtualListHorizontal) {
		n.err = errors.New("VirtualListAxis requires a live VirtualList and a valid axis")
		return n
	}
	if n.app != nil && axis != n.virtualListAxis {
		supported, err := n.app.SupportsVirtualListAxis()
		if err != nil {
			n.err = err
		} else if !supported {
			n.err = ErrVirtualListAxisUnavailable
		} else {
			n.err = result(C.go_virtual_list_set_axis(n.app.ptr, n.handle, C.uint32_t(axis)))
		}
		if n.err != nil {
			return n
		}
	}
	n.virtualListAxis = axis
	return n
}

// VirtualListRow places an existing direct Item in the next layout.
type VirtualListRow struct {
	Item *Node
	// Extent is the main-axis width or height in logical pixels.
	// Use zero for 32, or a value from 1 through 4096.
	Extent float32
}

// ErrVirtualListRowsUnavailable means the loaded bridge does not export the live row API.
var ErrVirtualListRowsUnavailable = errors.New("live VirtualList rows are unavailable in this bridge")

// SupportsVirtualListRows reports whether the bridge supports projections and anchor preservation.
func (a *App) SupportsVirtualListRows() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_virtual_list_rows_supported() != 0, nil
}

func (n *Node) mountedVirtualList() error {
	if n == nil || n.app == nil || n.removed || n.kind != int(C.CUI_BRIDGE_VIRTUAL_LIST) {
		return errors.New("mounted VirtualList required")
	}
	return n.app.check()
}

// AppendVirtualListItem attaches a text Item after the existing rows.
// Call SetVirtualListRows to move it or assign a custom extent.
func (n *Node) AppendVirtualListItem(key, label string) (*Node, error) {
	if err := n.mountedVirtualList(); err != nil {
		return nil, err
	}
	if err := valid(key); err != nil {
		return nil, err
	}
	if err := valid(label); err != nil {
		return nil, err
	}
	name := cs(key)
	defer C.free(unsafe.Pointer(name))
	a := n.app
	var handle C.cui_bridge_node
	if err := result(C.go_node_create(a.ptr, n.handle, C.CUI_BRIDGE_ITEM, name, &handle)); err != nil {
		return nil, err
	}
	item := Item(key, label)
	item.app, item.handle = a, handle
	if err := item.setNativeText(label); err != nil {
		_ = C.go_node_remove(a.ptr, handle)
		return nil, err
	}
	a.nodes[keyID(handle)] = item
	n.children = slices.DeleteFunc(n.children, func(child *Node) bool { return child.removed })
	n.children = append(n.children, item)
	return item, nil
}

// PreserveVirtualListAnchor opts into retaining the first visible Item and its
// offset during row edits. An explicit scroll value before the next step wins.
func (n *Node) PreserveVirtualListAnchor(enabled bool) error {
	if err := n.mountedVirtualList(); err != nil {
		return err
	}
	if C.go_virtual_list_rows_supported() == 0 {
		return ErrVirtualListRowsUnavailable
	}
	return result(C.go_virtual_list_preserve_anchor(n.app.ptr, n.handle, C.uint32_t(btoi(enabled))))
}

// SetVirtualListRows copies a complete order and set of extents for the existing
// direct Items. Include each live Item once. Errors preserve order and extents.
// Change membership through AppendVirtualListItem and Item.Remove before calling this.
func (n *Node) SetVirtualListRows(rows []VirtualListRow) error {
	if err := n.mountedVirtualList(); err != nil {
		return err
	}
	if C.go_virtual_list_rows_supported() == 0 {
		return ErrVirtualListRowsUnavailable
	}
	var data [64]C.cui_bridge_virtual_list_row_v1
	if len(rows) > len(data) {
		return errors.New("VirtualList supports up to 64 direct Items")
	}
	children := make([]*Node, len(rows))
	for i, row := range rows {
		if row.Item == nil || row.Item.app != n.app || row.Item.removed ||
			row.Item.kind != int(C.CUI_BRIDGE_ITEM) {
			return errors.New("live same-app VirtualList Item required")
		}
		if row.Extent != 0 && !(row.Extent >= 1 && row.Extent <= 4096) {
			return errors.New("invalid VirtualList Item extent")
		}
		data[i] = C.cui_bridge_virtual_list_row_v1{item: row.Item.handle, extent: C.float(row.Extent)}
		children[i] = row.Item
	}
	if err := result(C.go_virtual_list_set_rows(n.app.ptr, n.handle, &data[0], C.uint32_t(len(rows)))); err != nil {
		return err
	}
	n.children = children
	return nil
}

func (a *App) VirtualListItemBounds(list, item *Node) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if list == nil || item == nil || list.app != a || item.app != a || list.removed || item.removed || list.kind != 74 || item.kind != 20 {
		return Rect{}, errors.New("invalid virtual list item")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_virtual_list_item_bounds(a.ptr, list.handle, item.handle, &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (a *App) CommandItemBounds(command, item *Node) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if command == nil || item == nil || command.app != a || item.app != a || command.removed || item.removed || command.kind != 73 || item.kind != 20 {
		return Rect{}, errors.New("invalid command item")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_command_item_bounds(a.ptr, command.handle, item.handle, &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (n *Node) Points(v []PlotPoint) *Node {
	if n.err == nil {
		n.err = n.SetPoints(v)
	}
	return n
}
func (n *Node) SetPoints(v []PlotPoint) error {
	if n == nil || n.kind != 72 {
		return errors.New("points require Plot")
	}
	if n.removed {
		return errors.New("removed plot")
	}
	if len(v) > 256 {
		return errors.New("too many plot points")
	}
	for _, p := range v {
		if math.IsNaN(p.X) || math.IsNaN(p.Y) || math.IsInf(p.X, 0) || math.IsInf(p.Y, 0) || math.Abs(p.X) > 16384 || math.Abs(p.Y) > 16384 {
			return errors.New("invalid plot point")
		}
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			return e
		}
		points := make([]C.cui_bridge_plot_point, len(v))
		for i, p := range v {
			points[i] = C.cui_bridge_plot_point{x: C.double(p.X), y: C.double(p.Y)}
		}
		var ptr *C.cui_bridge_plot_point
		if len(points) > 0 {
			ptr = &points[0]
		}
		if e := result(C.go_plot_set_points(n.app.ptr, n.handle, ptr, C.uint32_t(len(points)))); e != nil {
			return e
		}
		runtime.KeepAlive(points)
	}
	n.plotPoints = append([]PlotPoint(nil), v...)
	n.hasPlotPoints = true
	return nil
}
func (a *App) PlotPoint(n *Node, index uint32) (PlotPoint, error) {
	if e := a.check(); e != nil {
		return PlotPoint{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 72 {
		return PlotPoint{}, errors.New("invalid Plot")
	}
	var p C.cui_bridge_plot_point
	if e := result(C.go_plot_get_point(a.ptr, n.handle, C.uint32_t(index), &p)); e != nil {
		return PlotPoint{}, e
	}
	return PlotPoint{float64(p.x), float64(p.y)}, nil
}

// DataTableState reports the selected row key and one-based column positions.
// Zero means no row, column, or sort column is selected.
type DataTableState struct{ Row, Column, SortColumn, SortDirection uint32 }

const (
	dataTableLegacyRows = 32
	dataTableMaxRows    = 10_000
	dataTableTextBytes  = 128
)

// ErrKeyedDataTableUnavailable indicates that the loaded bridge lacks keyed replacement.
var ErrKeyedDataTableUnavailable = errors.New("keyed DataTable replacement is unavailable in this bridge")

// SupportsKeyedDataTable reports whether the active bridge exports keyed replacement.
func (a *App) SupportsKeyedDataTable() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_data_table_keyed_supported() != 0, nil
}

// ErrDataTableCapacityUnavailable indicates that the loaded bridge does not
// support the optional DataTable capacity API.
var ErrDataTableCapacityUnavailable = errors.New("DataTable capacity is unavailable in this bridge")

// DataTableMaxRowCapacity reports the active bridge's usable opt-in row limit.
// It returns zero when the bridge does not support the capacity API.
func (a *App) DataTableMaxRowCapacity() (uint32, error) {
	if err := a.check(); err != nil {
		return 0, err
	}
	maximum := uint32(C.go_data_table_max_row_capacity())
	if maximum > dataTableMaxRows {
		maximum = dataTableMaxRows
	}
	return maximum, nil
}

func (a *App) requireDataTableCapacity(capacity uint32) error {
	maximum, err := a.DataTableMaxRowCapacity()
	if err != nil {
		return err
	}
	if maximum == 0 {
		return ErrDataTableCapacityUnavailable
	}
	if capacity > maximum {
		return fmt.Errorf("DataTable capacity exceeds the provider's %d-row limit", maximum)
	}
	return nil
}

// DataTableLoadMore is a copied near-end request. The visible index range is
// half-open. LastRowKey is zero when the table has no rows.
type DataTableLoadMore struct {
	FrameSequence            uint64
	RowCount                 uint32
	VisibleBegin, VisibleEnd uint32
	LastRowKey, Capacity     uint32
}

// ErrDataTablePagingUnavailable indicates that the active bridge lacks the
// complete and compatible V1 paging API.
var ErrDataTablePagingUnavailable = errors.New("DataTable paging is unavailable in this bridge")

// SupportsDataTablePaging reports whether the active bridge supports V1 paging.
func (a *App) SupportsDataTablePaging() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_data_table_paging_supported() != 0, nil
}

// LoadMore opts into DataTable paging using the remaining-row threshold.
func (n *Node) LoadMore(threshold uint32) *Node {
	if n.err == nil {
		n.err = n.ConfigureLoadMore(true, threshold)
	}
	return n
}

// ConfigureLoadMore enables or disables paging. A mounted DataTable must have
// column headers, even when empty. The app owns any in-flight request.
func (n *Node) ConfigureLoadMore(enabled bool, threshold uint32) error {
	if n == nil || n.kind != 71 || n.removed {
		return errors.New("paging requires a live DataTable")
	}
	if threshold > 32 {
		return errors.New("DataTable paging threshold must be in 0..32")
	}
	if n.app != nil {
		supported, err := n.app.SupportsDataTablePaging()
		if err != nil {
			return err
		}
		if !supported {
			return ErrDataTablePagingUnavailable
		}
		if err := result(C.go_data_table_configure_load_more(n.app.ptr, n.handle,
			C.uint32_t(btoi(enabled)), C.uint32_t(threshold))); err != nil {
			return err
		}
	}
	n.tableLoadMore, n.tableLoadMoreThreshold = enabled, threshold
	return nil
}

// PollLoadMore consumes one demand raised by a successful frame. Its copy
// stays valid after removal or close. A false return means there is no demand.
// Polling leaves the regular callback queue untouched.
func (n *Node) PollLoadMore() (DataTableLoadMore, bool, error) {
	if n == nil || n.kind != 71 || n.app == nil || n.removed {
		return DataTableLoadMore{}, false, errors.New("polling requires a mounted DataTable")
	}
	supported, err := n.app.SupportsDataTablePaging()
	if err != nil {
		return DataTableLoadMore{}, false, err
	}
	if !supported {
		return DataTableLoadMore{}, false, ErrDataTablePagingUnavailable
	}
	var wire C.cui_bridge_data_table_load_more_v1
	status := C.go_data_table_poll_load_more(n.app.ptr, n.handle, &wire)
	if status == C.CUI_BRIDGE_EMPTY {
		return DataTableLoadMore{}, false, nil
	}
	if err := result(status); err != nil {
		return DataTableLoadMore{}, false, err
	}
	capacity := n.tableRowCapacity
	if capacity == 0 {
		capacity = dataTableLegacyRows
	}
	if wire.reserved != 0 || wire.frame == 0 || wire.visible_begin > wire.visible_end ||
		wire.visible_end > wire.row_count || wire.row_count >= wire.capacity ||
		uint32(wire.capacity) != capacity ||
		(wire.row_count == 0) != (wire.last_row_key == 0) {
		return DataTableLoadMore{}, false, errors.New("malformed DataTable load-more record")
	}
	return DataTableLoadMore{
		FrameSequence: uint64(wire.frame), RowCount: uint32(wire.row_count),
		VisibleBegin: uint32(wire.visible_begin), VisibleEnd: uint32(wire.visible_end),
		LastRowKey: uint32(wire.last_row_key), Capacity: uint32(wire.capacity),
	}, true, nil
}

type TableSelectionMode uint32

const (
	SelectRows TableSelectionMode = iota
	SelectColumns
	SelectCells
)

func (n *Node) SelectionMode(mode TableSelectionMode) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 71 || mode > SelectCells || n.removed {
		n.err = errors.New("invalid data table selection mode")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if e := result(C.go_data_table_set_selection_mode(n.app.ptr, n.handle, C.uint32_t(mode))); e != nil {
			n.err = e
			return n
		}
	}
	n.tableSelectionMode = uint32(mode)
	n.hasTableSelectionMode = true
	n.initialTableSelection = nil
	return n
}

func (n *Node) TableData(headers []string, rows [][]string) *Node {
	if n.err == nil {
		n.err = n.SetTable(headers, rows)
	}
	return n
}

// TableDataKeyed copies the matrix and stable row keys, retaining position on replacement.
func (n *Node) TableDataKeyed(headers []string, rows [][]string, rowKeys []uint32) *Node {
	if n.err == nil {
		n.err = n.SetTableKeyed(headers, rows, rowKeys)
	}
	return n
}

// TableDataKeyedCapacity copies a keyed snapshot with an explicit row capacity.
// The loaded bridge must support the capacity API to mount the table.
func (n *Node) TableDataKeyedCapacity(headers []string, rows [][]string, rowKeys []uint32, capacity uint32) *Node {
	if n.err == nil {
		n.err = n.SetTableKeyedCapacity(headers, rows, rowKeys, capacity)
	}
	return n
}

// SetTable copies the matrix, assigns one-based positional row keys, and resets table state.
func (n *Node) SetTable(headers []string, rows [][]string) error {
	return n.setTable(headers, rows, nil, 0)
}

// SetTableKeyed copies the matrix and keys. Keys are distinct, nonzero, and
// stable across replacements. The viewport follows the first visible row,
// and selection and navigation follow surviving keys. A failed update leaves
// the previous matrix and state intact.
func (n *Node) SetTableKeyed(headers []string, rows [][]string, rowKeys []uint32) error {
	if rowKeys == nil {
		rowKeys = []uint32{}
	}
	return n.setTable(headers, rows, rowKeys, 0)
}

// SetTableKeyedCapacity replaces the copied keyed matrix and its row capacity
// together, preserving the viewport and selection for surviving row keys.
// Supply one key per row and a capacity from 1 through DataTableMaxRowCapacity.
// A nil key slice is valid for an empty snapshot. A failed update leaves the
// previous matrix, capacity and state intact.
func (n *Node) SetTableKeyedCapacity(headers []string, rows [][]string, rowKeys []uint32, capacity uint32) error {
	if capacity == 0 || capacity > dataTableMaxRows {
		return fmt.Errorf("DataTable capacity must be in 1..%d", dataTableMaxRows)
	}
	if rowKeys == nil {
		rowKeys = []uint32{}
	}
	return n.setTable(headers, rows, rowKeys, capacity)
}

func (n *Node) setTable(headers []string, rows [][]string, rowKeys []uint32, capacity uint32) error {
	if n == nil || n.kind != 71 {
		return errors.New("table data requires DataTable")
	}
	if n.removed {
		return errors.New("removed data table")
	}
	limit := uint32(dataTableLegacyRows)
	if capacity != 0 {
		limit = capacity
		if n.app != nil {
			if err := n.app.requireDataTableCapacity(capacity); err != nil {
				return err
			}
		}
	}
	if len(headers) == 0 || len(headers) > 16 || len(rows) > int(limit) {
		return errors.New("invalid data table dimensions")
	}
	if rowKeys != nil {
		if len(rowKeys) != len(rows) {
			return errors.New("DataTable requires one row key per row")
		}
		seen := make(map[uint32]bool, len(rowKeys))
		for _, key := range rowKeys {
			if key == 0 || seen[key] {
				return errors.New("DataTable row keys must be distinct and nonzero")
			}
			seen[key] = true
		}
	}
	for _, s := range headers {
		if e := valid(s); e != nil {
			return e
		}
		if len(s) > dataTableTextBytes {
			return errors.New("data table text exceeds 128 bytes")
		}
	}
	for _, row := range rows {
		if len(row) != len(headers) {
			return errors.New("data table row width mismatch")
		}
		for _, s := range row {
			if e := valid(s); e != nil {
				return e
			}
			if len(s) > dataTableTextBytes {
				return errors.New("data table text exceeds 128 bytes")
			}
		}
	}
	if n.app != nil {
		if capacity == 0 {
			if err := n.app.check(); err != nil {
				return err
			}
			if rowKeys != nil && C.go_data_table_keyed_supported() == 0 {
				return ErrKeyedDataTableUnavailable
			}
		}
		if err := n.applyTable(headers, rows, rowKeys, capacity); err != nil {
			return err
		}
	}
	if rowKeys == nil || len(headers) != len(n.tableHeaders) {
		n.tableColumns = nil
		n.tablePinnedColumnCount = 0
		n.initialTableSelection = nil
	} else if len(n.initialTableSelection) > 0 {
		keys := make(map[uint32]bool, len(rowKeys))
		for _, key := range rowKeys {
			keys[key] = true
		}
		kept := n.initialTableSelection[:0]
		for _, pair := range n.initialTableSelection {
			if pair.RowKey == 0 || keys[pair.RowKey] {
				kept = append(kept, pair)
			}
		}
		n.initialTableSelection = kept
	}
	n.tableHeaders = copyTableRow(headers, capacity != 0)
	n.tableRows = make([][]string, len(rows))
	for i, row := range rows {
		n.tableRows[i] = copyTableRow(row, capacity != 0)
	}
	n.tableRowKeys = nil
	if rowKeys != nil {
		n.tableRowKeys = append([]uint32{}, rowKeys...)
	}
	n.tableRowCapacity = capacity
	n.hasTableData = true
	return nil
}

func copyTableRow(row []string, cloneText bool) []string {
	copied := append([]string(nil), row...)
	if cloneText {
		// Short substrings can otherwise retain arbitrarily large backing strings.
		for i, s := range copied {
			copied[i] = strings.Clone(s)
		}
	}
	return copied
}

// applyTable receives an already validated snapshot. C copies the contents
// synchronously. Every pointer in the Go vector addresses temporary C memory.
// SupportsDataTableInteractions reports whether the provider offers both
// per-table capture and the exact V1 notification category.
func (a *App) SupportsDataTableInteractions() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_data_table_interactions_supported() != 0, nil
}

// SetDataTableInteractionCapture controls future snapshots for a DataTable.
// Capture starts disabled and preserves legacy summaries. For an unmounted
// node, bind column headers before mounting. Disabling preserves queued records.
func (n *Node) SetDataTableInteractionCapture(enabled bool) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed {
		return errors.New("interaction capture requires a live or unmounted DataTable")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if n.captureDataTableInteractions == enabled {
			return nil
		}
		if !n.hasTableData {
			return errors.New("DataTable interactions require column headers")
		}
		if C.go_data_table_interactions_supported() == 0 {
			return ErrDataTableInteractionsUnavailable
		}
		if err := result(C.go_set_data_table_interactions(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)))); err != nil {
			return err
		}
		n.app.dataTableInteractionEvents = n.app.dataTableInteractionEvents || enabled
	}
	n.captureDataTableInteractions = enabled
	return nil
}

// SetDataTableInteractionHandler observes exact operations during Dispatch.
// Installing a handler enables capture. Passing nil removes the handler
// while leaving capture available to PollInteractionNotificationV1.
func (n *Node) SetDataTableInteractionHandler(handler func(DataTableInteractionNotificationV1)) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed {
		return errors.New("interaction handler requires a live or unmounted DataTable")
	}
	if handler != nil {
		if err := n.SetDataTableInteractionCapture(true); err != nil {
			return err
		}
	} else if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
	}
	n.dataTableInteractionHandler = handler
	return nil
}

// SupportsDataTableMultiSelection reports whether this bridge manages retained selection sets.
func (a *App) SupportsDataTableMultiSelection() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_table_selection_supported() != 0, nil
}

// SupportsDataTableSelectionSetEvents checks for exact capture and collection polling.
func (a *App) SupportsDataTableSelectionSetEvents() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	const category = C.CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1
	return C.go_table_selection_capture_supported(category) != 0 &&
		C.go_value_notification_category_supported(category) != 0, nil
}

func (a *App) requireDataTableSelectionSetEvents() error {
	supported, err := a.SupportsDataTableSelectionSetEvents()
	if err == nil && !supported {
		return ErrDataTableSelectionSetEventsUnavailable
	}
	return err
}

func (n *Node) validateDataTableSelection(requireCapacity bool) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed || !n.hasTableData {
		return errors.New("DataTable multi-selection requires a live or unmounted DataTable with a matrix")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
	}
	if requireCapacity && n.tableSelectionCapacity == 0 {
		return errors.New("DataTable multi-selection requires a nonzero capacity")
	}
	return nil
}

// SetDataTableMultiSelection configures a capacity of 1..4096 pairs.
// Zero restores single selection and stops new exact set records.
func (n *Node) SetDataTableMultiSelection(capacity uint32) error {
	if err := n.validateDataTableSelection(false); err != nil {
		return err
	}
	if capacity > dataTableSelectionLimit {
		return errors.New("DataTable selection capacity must be in 0..4096")
	}
	if capacity == n.tableSelectionCapacity {
		return nil
	}
	if n.app != nil {
		if C.go_table_selection_supported() == 0 {
			return ErrDataTableMultiSelectionUnavailable
		}
		if err := result(C.go_table_selection_configure(n.app.ptr, n.handle, C.uint32_t(capacity))); err != nil {
			return err
		}
	} else if capacity != 0 && int(capacity) < len(n.initialTableSelection) {
		return errors.New("DataTable selection exceeds the requested capacity")
	}
	n.tableSelectionCapacity = capacity
	if capacity == 0 {
		n.initialTableSelection = nil
		n.captureDataTableSelectionSets = false
	}
	return nil
}

// DataTableSelectionSet returns an independent copy in unspecified order.
func (n *Node) DataTableSelectionSet() ([]DataTableSelectionPair, error) {
	if err := n.validateDataTableSelection(true); err != nil {
		return nil, err
	}
	if n.app == nil {
		return slices.Clone(n.initialTableSelection), nil
	}
	if C.go_table_selection_supported() == 0 {
		return nil, ErrDataTableMultiSelectionUnavailable
	}
	wire := make([]C.cui_bridge_data_table_selection_pair_v1, n.tableSelectionCapacity)
	var count C.uint32_t
	if err := result(C.go_table_selection_get(n.app.ptr, n.handle, &wire[0], C.uint32_t(len(wire)), &count)); err != nil {
		return nil, err
	}
	if count > C.uint32_t(len(wire)) {
		return nil, errors.New("invalid DataTable selection count")
	}
	pairs := copyDataTableSelectionSet(wire[:count])
	if err := n.validateDataTableSelectionPairs(pairs, false); err != nil {
		return nil, err
	}
	return pairs, nil
}

// ReplaceDataTableSelectionSet copies an entire set without queuing a change.
// The final pair becomes primary and anchors the next range. Nil clears it.
func (n *Node) ReplaceDataTableSelectionSet(pairs []DataTableSelectionPair) error {
	if err := n.validateDataTableSelection(true); err != nil {
		return err
	}
	if len(pairs) > int(n.tableSelectionCapacity) {
		return errors.New("DataTable selection exceeds the configured capacity")
	}
	if n.app == nil {
		if err := n.validateDataTableSelectionPairs(pairs, true); err != nil {
			return err
		}
		n.initialTableSelection = slices.Clone(pairs)
		return nil
	}
	if C.go_table_selection_supported() == 0 {
		return ErrDataTableMultiSelectionUnavailable
	}
	return n.applyDataTableSelectionSet(pairs)
}

func (n *Node) applyDataTableSelectionSet(pairs []DataTableSelectionPair) error {
	wire := make([]C.cui_bridge_data_table_selection_pair_v1, len(pairs))
	for i, pair := range pairs {
		wire[i] = C.cui_bridge_data_table_selection_pair_v1{row: C.uint32_t(pair.RowKey), column: C.uint32_t(pair.Column)}
	}
	return result(C.go_table_selection_replace(n.app.ptr, n.handle, unsafe.SliceData(wire), C.uint32_t(len(wire))))
}

func copyDataTableSelectionSet(wire []C.cui_bridge_data_table_selection_pair_v1) []DataTableSelectionPair {
	if len(wire) == 0 {
		return nil
	}
	pairs := make([]DataTableSelectionPair, len(wire))
	for i, pair := range wire {
		pairs[i] = DataTableSelectionPair{uint32(pair.row), uint32(pair.column)}
	}
	return pairs
}

// SetDataTableSelectionSetCapture toggles exact records for shared manual or
// callback delivery. Disabling capture leaves already queued records intact.
func (n *Node) SetDataTableSelectionSetCapture(enabled bool) error {
	if err := n.validateDataTableSelection(enabled); err != nil {
		return err
	}
	if n.app != nil && enabled != n.captureDataTableSelectionSets {
		if err := n.app.requireDataTableSelectionSetEvents(); err != nil {
			return err
		}
		if err := result(C.go_table_selection_capture(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)))); err != nil {
			return err
		}
		if enabled && n.dataTableSelectionSetHandler != nil {
			n.app.dataTableSelectionSetEvents = true
		}
	}
	n.captureDataTableSelectionSets = enabled
	return nil
}

// SetDataTableSelectionSetHandler enables capture and runs the handler during
// Dispatch after Step. Nil clears the handler while leaving capture enabled.
func (n *Node) SetDataTableSelectionSetHandler(handler func(DataTableSelectionSetNotificationV1)) error {
	if err := n.validateDataTableSelection(false); err != nil {
		return err
	}
	if handler != nil {
		if err := n.SetDataTableSelectionSetCapture(true); err != nil {
			return err
		}
		if n.app != nil {
			n.app.dataTableSelectionSetEvents = true
		}
	}
	n.dataTableSelectionSetHandler = handler
	return nil
}

// SupportsDataTableContent checks for the optional passive content factory.
func (a *App) SupportsDataTableContent() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_table_content_supported() != 0, nil
}

func validateDataTableContent(n, parent *Node) error {
	if n.tableContent != nil && (parent == nil || parent.kind != int(C.CUI_BRIDGE_DATA_TABLE)) {
		return errors.New("DataTable content requires a direct DataTable parent")
	}
	if n.kind != int(C.CUI_BRIDGE_DATA_TABLE) || len(n.children) == 0 {
		return nil
	}
	if !n.hasTableData {
		return errors.New("DataTable content requires a bound matrix")
	}
	if len(n.children) > int(C.CUI_BRIDGE_DATA_TABLE_MAX_CONTENT_SLOTS_V1) {
		return errors.New("DataTable accepts at most 64 content slots")
	}
	seen := make(map[dataTableContentAddress]bool, len(n.children))
	for _, child := range n.children {
		if child == nil || child.tableContent == nil {
			return errors.New("DataTable children must be content slots")
		}
		address := *child.tableContent
		if seen[address] {
			return errors.New("duplicate DataTable content address")
		}
		if address.column >= uint32(len(n.tableHeaders)) ||
			(address.row != 0 && !slices.Contains(n.tableRowKeys, address.row)) {
			return errors.New("DataTable content address is outside the bound matrix")
		}
		seen[address] = true
	}
	return nil
}

// SupportsDataTableLoading checks for the optional busy-state setter.
func (a *App) SupportsDataTableLoading() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_table_loading_supported() != 0, nil
}

// SetDataTableLoading shows a busy status in place of body rows and pauses paging.
func (n *Node) SetDataTableLoading(loading bool) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed || !n.hasTableData {
		return errors.New("loading requires a live or unmounted DataTable with a matrix")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if C.go_table_loading_supported() != 0 {
			if err := result(C.go_set_table_loading(n.app.ptr, n.handle, C.uint32_t(btoi(loading)))); err != nil {
				return err
			}
		} else if loading {
			return ErrDataTableLoadingUnavailable
		}
	}
	n.tableLoading = loading
	return nil
}

// SupportsDataTableColumnPinning checks for the two optional prefix layout exports.
func (a *App) SupportsDataTableColumnPinning() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_column_pinning_supported() != 0, nil
}

// SetDataTablePinnedColumnCount freezes the first count columns in display order.
func (n *Node) SetDataTablePinnedColumnCount(count uint32) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed || !n.hasTableData {
		return errors.New("column pinning requires a live or unmounted DataTable with a matrix")
	}
	if count > uint32(len(n.tableHeaders)) {
		return errors.New("pinned count must be between zero and the column count")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if C.go_column_pinning_supported() != 0 {
			if err := result(C.go_pin_table_columns(n.app.ptr, n.handle, C.uint32_t(count))); err != nil {
				return err
			}
		} else if count != 0 {
			return ErrDataTableColumnPinningUnavailable
		}
	}
	n.tablePinnedColumnCount = count
	return nil
}

// TablePinnedColumnCount reads the applied leading pinned column count.
func (n *Node) TablePinnedColumnCount() (uint32, error) {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed || n.app == nil || !n.hasTableData {
		return 0, errors.New("column pinning requires a mounted DataTable with a matrix")
	}
	if err := n.app.check(); err != nil {
		return 0, err
	}
	if C.go_column_pinning_supported() == 0 {
		return 0, ErrDataTableColumnPinningUnavailable
	}
	var count C.uint32_t
	if err := result(C.go_pinned_column_count(n.app.ptr, n.handle, &count)); err != nil {
		return 0, err
	}
	if uint32(count) > uint32(len(n.tableHeaders)) {
		return 0, errors.New("invalid DataTable pinned column count")
	}
	return uint32(count), nil
}

// SupportsDataTableRowHeaders checks for the row-header configuration and bounds exports.
func (a *App) SupportsDataTableRowHeaders() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_row_header_layout_supported() != 0, nil
}

// SupportsDataTableRowHeaderEvents checks for capture and the V1 poll category.
func (a *App) SupportsDataTableRowHeaderEvents() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_row_header_events_supported() != 0, nil
}

// SetDataTableRowHeaders controls a numbered leading band. Width is zero for
// the default or 16 through 256 logical pixels. Disabling requires zero width.
func (n *Node) SetDataTableRowHeaders(enabled bool, width float32) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed {
		return errors.New("row headers require a live or unmounted DataTable")
	}
	if width != 0 && (!enabled || !finite(width) || width < 16 || width > 256) {
		return errors.New("invalid DataTable row-header width")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if !enabled && !n.tableRowHeaders {
			return nil
		}
		if !n.hasTableData {
			return errors.New("DataTable row headers require a bound matrix")
		}
		if C.go_row_header_layout_supported() == 0 {
			return ErrDataTableRowHeadersUnavailable
		}
		if err := result(C.go_configure_table_row_headers(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)), C.float(width))); err != nil {
			return err
		}
	}
	n.tableRowHeaders, n.tableRowHeaderWidth = enabled, width
	return nil
}

// TableRowHeaderBounds returns the last completed bounds of a mounted header.
func (n *Node) TableRowHeaderBounds(rowKey uint32) (Rect, error) {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed || n.app == nil || rowKey == 0 {
		return Rect{}, errors.New("row-header bounds require a mounted DataTable and a nonzero row key")
	}
	if err := n.app.check(); err != nil {
		return Rect{}, err
	}
	if C.go_row_header_layout_supported() == 0 {
		return Rect{}, ErrDataTableRowHeadersUnavailable
	}
	var out C.cui_bridge_rect
	if err := result(C.go_table_row_header_bounds(n.app.ptr, n.handle, C.uint32_t(rowKey), &out)); err != nil {
		return Rect{}, err
	}
	rect := Rect{float32(out.x), float32(out.y), float32(out.width), float32(out.height)}
	if !finite(rect.X) || !finite(rect.Y) || !finite(rect.Width) || !finite(rect.Height) ||
		rect.Width <= 0 || rect.Height <= 0 {
		return Rect{}, errors.New("invalid DataTable row-header bounds")
	}
	return rect, nil
}

// SetDataTableRowHeaderEventCapture controls future events. Disabling
// preserves queued records. Capture is off by default.
func (n *Node) SetDataTableRowHeaderEventCapture(enabled bool) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed {
		return errors.New("row-header event capture requires a live or unmounted DataTable")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if enabled == n.captureDataTableRowHeaderEvents {
			return nil
		}
		if !n.hasTableData {
			return errors.New("DataTable row-header events require a bound matrix")
		}
		if C.go_row_header_events_supported() == 0 {
			return ErrDataTableRowHeaderEventsUnavailable
		}
		if err := result(C.go_set_row_header_events(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)))); err != nil {
			return err
		}
		n.app.dataTableRowHeaderEvents = n.app.dataTableRowHeaderEvents || enabled
	}
	n.captureDataTableRowHeaderEvents = enabled
	return nil
}

// SetDataTableRowHeaderEventHandler enables capture and registers an after-step
// handler. Passing nil removes the handler while leaving capture available.
func (n *Node) SetDataTableRowHeaderEventHandler(handler func(DataTableRowHeaderNotificationV1)) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed {
		return errors.New("row-header event handler requires a live or unmounted DataTable")
	}
	if handler != nil {
		if err := n.SetDataTableRowHeaderEventCapture(true); err != nil {
			return err
		}
	} else if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
	}
	n.dataTableRowHeaderHandler = handler
	return nil
}

// SupportsDataTableColumns checks for the column configuration and query exports.
func (a *App) SupportsDataTableColumns() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_data_table_columns_supported() != 0, nil
}

// SupportsDataTableColumnEvents checks for capture and the separate typed poll category.
func (a *App) SupportsDataTableColumnEvents() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_data_table_column_events_supported() != 0, nil
}

// SetDataTableColumns copies one layout per bound column in source order.
// Pass nil to restore fixed default widths and source order.
func (n *Node) SetDataTableColumns(columns []DataTableColumnLayout) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed || !n.hasTableData {
		return errors.New("column layout requires a live or unmounted DataTable with a matrix")
	}
	if columns != nil && len(columns) != len(n.tableHeaders) {
		return errors.New("provide one layout per source column")
	}
	for _, column := range columns {
		if !validDataTableColumn(column) {
			return errors.New("DataTable column width is outside its finite bounds")
		}
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if C.go_data_table_columns_supported() == 0 {
			return ErrDataTableColumnsUnavailable
		}
		if err := n.applyDataTableColumns(columns); err != nil {
			return err
		}
	}
	n.tableColumns = append([]DataTableColumnLayout(nil), columns...)
	return nil
}

func (n *Node) applyDataTableColumns(columns []DataTableColumnLayout) error {
	var records [16]C.cui_bridge_data_table_column_layout_v1
	for i, col := range columns {
		records[i].width = C.float(col.Width)
		records[i].minimum = C.float(col.Minimum)
		records[i].maximum = C.float(col.Maximum)
		if col.Resizable {
			records[i].flags |= C.CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1
		}
		if col.Movable {
			records[i].flags |= C.CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1
		}
	}
	var data *C.cui_bridge_data_table_column_layout_v1
	if len(columns) != 0 {
		data = &records[0]
	}
	return result(C.go_configure_table_columns(n.app.ptr, n.handle, data, C.uint32_t(len(columns))))
}

// TableColumnLayout queries the current layout of a zero-based source column.
func (n *Node) TableColumnLayout(sourceColumn uint32) (DataTableColumnState, error) {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.app == nil || !n.hasTableData {
		return DataTableColumnState{}, errors.New("column layout query requires a mounted DataTable with a matrix")
	}
	if err := n.app.check(); err != nil {
		return DataTableColumnState{}, err
	}
	if sourceColumn >= uint32(len(n.tableHeaders)) {
		return DataTableColumnState{}, errors.New("invalid DataTable source column")
	}
	if C.go_data_table_columns_supported() == 0 {
		return DataTableColumnState{}, ErrDataTableColumnsUnavailable
	}
	var out C.cui_bridge_data_table_column_layout_v1
	var display C.uint32_t
	if err := result(C.go_get_table_column_layout(n.app.ptr, n.handle, C.uint32_t(sourceColumn), &out, &display)); err != nil {
		return DataTableColumnState{}, err
	}
	col := DataTableColumnLayout{
		Width: float32(out.width), Minimum: float32(out.minimum), Maximum: float32(out.maximum),
		Resizable: out.flags&C.CUI_BRIDGE_DATA_TABLE_COLUMN_RESIZABLE_V1 != 0,
		Movable:   out.flags&C.CUI_BRIDGE_DATA_TABLE_COLUMN_MOVABLE_V1 != 0,
	}
	if out.flags & ^C.uint32_t(3) != 0 || uint32(display) >= uint32(len(n.tableHeaders)) || !validDataTableColumn(col) {
		return DataTableColumnState{}, errors.New("invalid DataTable column layout")
	}
	return DataTableColumnState{Layout: col, DisplayIndex: uint32(display)}, nil
}

// SetDataTableColumnEventCapture controls future column changes. Disabling
// preserves queued records. Capture is off by default.
func (n *Node) SetDataTableColumnEventCapture(enabled bool) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed {
		return errors.New("column event capture requires a live or unmounted DataTable")
	}
	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if enabled == n.captureDataTableColumnEvents {
			return nil
		}
		if C.go_data_table_column_events_supported() == 0 {
			return ErrDataTableColumnEventsUnavailable
		}
		if err := result(C.go_set_data_table_column_events(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)))); err != nil {
			return err
		}
		n.app.dataTableColumnEvents = n.app.dataTableColumnEvents || enabled
	}
	n.captureDataTableColumnEvents = enabled
	return nil
}

// SetDataTableColumnEventHandler enables capture and registers an after-step
// handler. Passing nil removes the handler while leaving capture enabled.
func (n *Node) SetDataTableColumnEventHandler(handler func(DataTableColumnNotificationV1)) error {
	if n == nil || n.kind != C.CUI_BRIDGE_DATA_TABLE || n.removed {
		return errors.New("column event handler requires a live or unmounted DataTable")
	}
	if handler != nil {
		if err := n.SetDataTableColumnEventCapture(true); err != nil {
			return err
		}
	} else if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
	}
	n.dataTableColumnHandler = handler
	return nil
}

func (n *Node) applyTable(headers []string, rows [][]string, rowKeys []uint32, capacity uint32) error {
	columns := len(headers)
	count := (len(rows) + 1) * columns
	const stride = dataTableTextBytes + 1
	memory := C.malloc(C.size_t(count * stride))
	defer C.free(memory)
	text := unsafe.Slice((*byte)(memory), count*stride)
	pointers := make([]*C.char, count)
	put := func(i int, value string) {
		offset := i * stride
		copy(text[offset:offset+len(value)], value)
		text[offset+len(value)] = 0
		pointers[i] = (*C.char)(unsafe.Pointer(&text[offset]))
	}
	for i, value := range headers {
		put(i, value)
	}
	for r, row := range rows {
		for c, value := range row {
			put((r+1)*columns+c, value)
		}
	}
	var cells **C.char
	if len(rows) != 0 {
		cells = &pointers[columns]
	}
	if rowKeys == nil {
		return result(C.go_data_table_set(n.app.ptr, n.handle, &pointers[0], C.uint32_t(columns),
			cells, C.uint32_t(len(rows))))
	}
	var keys *C.uint32_t
	if len(rowKeys) != 0 {
		keys = (*C.uint32_t)(unsafe.Pointer(&rowKeys[0]))
	}
	if capacity != 0 {
		return result(C.go_data_table_set_keyed_capacity(n.app.ptr, n.handle, &pointers[0], C.uint32_t(columns),
			cells, keys, C.uint32_t(len(rows)), C.uint32_t(capacity)))
	}
	return result(C.go_data_table_set_keyed(n.app.ptr, n.handle, &pointers[0], C.uint32_t(columns),
		cells, keys, C.uint32_t(len(rows))))
}
func (a *App) DataTableCell(n *Node, row, col uint32) (string, error) {
	if e := a.check(); e != nil {
		return "", e
	}
	if n == nil || n.app != a || n.removed || n.kind != 71 {
		return "", errors.New("invalid DataTable")
	}
	p := (*C.char)(C.malloc(129))
	if p == nil {
		return "", errors.New("out of memory")
	}
	defer C.free(unsafe.Pointer(p))
	var required C.uint32_t
	if e := result(C.go_data_table_get_cell(a.ptr, n.handle, C.uint32_t(row), C.uint32_t(col), p, 129, &required)); e != nil {
		return "", e
	}
	return C.GoStringN(p, C.int(required-1)), nil
}
func (a *App) DataTableState(n *Node) (DataTableState, error) {
	if e := a.check(); e != nil {
		return DataTableState{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 71 {
		return DataTableState{}, errors.New("invalid DataTable")
	}
	var row, col, sortCol, sortDir C.uint32_t
	if e := result(C.go_data_table_get_state(a.ptr, n.handle, &row, &col, &sortCol, &sortDir)); e != nil {
		return DataTableState{}, e
	}
	return DataTableState{uint32(row), uint32(col), uint32(sortCol), uint32(sortDir)}, nil
}
func (a *App) DataTableCellBounds(n *Node, row, col uint32) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 71 {
		return Rect{}, errors.New("invalid DataTable")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_data_table_cell_bounds(a.ptr, n.handle, C.uint32_t(row), C.uint32_t(col), &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (a *App) DataTableHeaderBounds(n *Node, col uint32) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 71 {
		return Rect{}, errors.New("invalid DataTable")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_data_table_header_bounds(a.ptr, n.handle, C.uint32_t(col), &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (n *Node) ChartKind(v ChartKind) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 69 || v > PieChart {
		n.err = errors.New("invalid chart kind")
		return n
	}
	if v == PieChart {
		for _, d := range n.chartData {
			if d.Value < 0 {
				n.err = errors.New("pie values must be nonnegative")
				return n
			}
		}
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if e := result(C.go_chart_set_kind(n.app.ptr, n.handle, C.uint32_t(v))); e != nil {
			n.err = e
			return n
		}
	}
	n.chartKind, n.hasChartKind = v, true
	return n
}
func (n *Node) Data(v []ChartDatum) *Node {
	if n.err == nil {
		n.err = n.SetData(v)
	}
	return n
}
func (n *Node) SetData(v []ChartDatum) error {
	if n == nil || n.kind != 69 {
		return errors.New("data requires Chart")
	}
	if n.removed {
		return errors.New("removed chart")
	}
	if len(v) > 64 {
		return errors.New("too many chart data")
	}
	for _, d := range v {
		if e := valid(d.Label); e != nil {
			return e
		}
		if len(d.Label) > 128 || math.IsNaN(d.Value) || math.IsInf(d.Value, 0) || d.Value < -1e9 || d.Value > 1e9 || (n.chartKind == PieChart && d.Value < 0) {
			return errors.New("invalid chart datum")
		}
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			return e
		}
		data := make([]C.cui_bridge_chart_datum, len(v))
		for i, d := range v {
			data[i].label_utf8 = cs(d.Label)
			data[i].value = C.double(d.Value)
		}
		defer func() {
			for _, d := range data {
				C.free(unsafe.Pointer(d.label_utf8))
			}
		}()
		var ptr *C.cui_bridge_chart_datum
		if len(data) > 0 {
			ptr = &data[0]
		}
		if e := result(C.go_chart_set_data(n.app.ptr, n.handle, ptr, C.uint32_t(len(data)))); e != nil {
			return e
		}
		runtime.KeepAlive(data)
	}
	n.chartData = append([]ChartDatum(nil), v...)
	n.hasChartData = true
	return nil
}
func (a *App) ChartDatum(n *Node, index uint32) (ChartDatum, error) {
	if e := a.check(); e != nil {
		return ChartDatum{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 69 {
		return ChartDatum{}, errors.New("invalid chart")
	}
	p := (*C.char)(C.malloc(129))
	if p == nil {
		return ChartDatum{}, errors.New("out of memory")
	}
	defer C.free(unsafe.Pointer(p))
	var required C.uint32_t
	var value C.double
	if e := result(C.go_chart_get_datum(a.ptr, n.handle, C.uint32_t(index), p, 129, &required, &value)); e != nil {
		return ChartDatum{}, e
	}
	return ChartDatum{Label: C.GoStringN(p, C.int(required-1)), Value: float64(value)}, nil
}
func (n *Node) Format(v TextViewFormat) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 67 || v > Plain {
		n.err = errors.New("invalid TextView format")
		return n
	}
	n.textViewFormat, n.hasTextViewFormat = uint32(v), true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_text_view_format(n.app.ptr, n.handle, C.uint32_t(v)))
		}
	}
	return n
}
func (a *App) SelectText(n *Node, anchor, cursor uint32) error {
	if e := a.check(); e != nil {
		return e
	}
	if n == nil || n.app != a || n.removed || n.kind != 67 {
		return errors.New("invalid TextView")
	}
	return result(C.go_text_view_select(a.ptr, n.handle, C.uint32_t(anchor), C.uint32_t(cursor)))
}
func (a *App) CopySelection(n *Node) (string, error) {
	if e := a.check(); e != nil {
		return "", e
	}
	if n == nil || n.app != a || n.removed || n.kind != 67 {
		return "", errors.New("invalid TextView")
	}
	p := (*C.char)(C.malloc(4097))
	if p == nil {
		return "", errors.New("out of memory")
	}
	defer C.free(unsafe.Pointer(p))
	var required C.uint32_t
	if e := result(C.go_text_view_copy_selection(a.ptr, n.handle, p, 4097, &required)); e != nil {
		return "", e
	}
	return C.GoStringN(p, C.int(required-1)), nil
}
func (n *Node) PanelSize(v float64) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 20 || math.IsNaN(v) || math.IsInf(v, 0) || v < 100 || v > 4096 {
		n.err = errors.New("invalid resizable panel size")
		return n
	}
	n.value, n.hasValue = v, true
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
		} else {
			n.err = result(C.go_set_value(n.app.ptr, n.handle, C.double(v)))
		}
	}
	return n
}
func (a *App) ResizableHandleBounds(group, before *Node) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if group == nil || before == nil || group.app != a || before.app != a || group.removed || before.removed || group.kind != 66 || before.kind != 20 {
		return Rect{}, errors.New("invalid resizable handle")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_resizable_handle_bounds(a.ptr, group.handle, before.handle, &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (n *Node) SetOffset(v float64) error {
	if n == nil || n.kind != 64 {
		return errors.New("offset requires MessageScroller")
	}
	if n.removed {
		return errors.New("removed message scroller")
	}
	if math.IsNaN(v) || math.IsInf(v, 0) || v < 0 {
		return errors.New("invalid scroll offset")
	}
	if n.app == nil {
		return errors.New("mount and step MessageScroller before setting offset")
	}
	if e := n.app.check(); e != nil {
		return e
	}
	return result(C.go_set_value(n.app.ptr, n.handle, C.double(v)))
}
func (n *Node) Date(v Date) *Node {
	if n.err != nil {
		return n
	}
	n.err = n.SetDate(v)
	return n
}
func validDate(v Date) bool {
	if v.Year < 1 || v.Year > 9999 || v.Month < 1 || v.Month > 12 || v.Day < 1 {
		return false
	}
	days := [...]int32{0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}
	limit := days[v.Month]
	if v.Month == 2 && (v.Year%400 == 0 || (v.Year%4 == 0 && v.Year%100 != 0)) {
		limit++
	}
	return v.Day <= limit
}
func cdate(v Date) C.cui_bridge_date {
	return C.cui_bridge_date{year: C.int32_t(v.Year), month: C.int32_t(v.Month), day: C.int32_t(v.Day)}
}
func (n *Node) SetDate(v Date) error {
	if n == nil || (n.kind != 57 && n.kind != 58) {
		return errors.New("date requires Calendar or DatePicker")
	}
	if n.removed {
		return errors.New("removed date control")
	}
	if !validDate(v) {
		return errors.New("invalid date")
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			return e
		}
		if e := result(C.go_set_date(n.app.ptr, n.handle, cdate(v))); e != nil {
			return e
		}
	}
	n.dateValue, n.hasDate = v, true
	return nil
}
func (a *App) Date(n *Node) (Date, error) {
	if e := a.check(); e != nil {
		return Date{}, e
	}
	if n == nil || n.app != a || n.removed || (n.kind != 57 && n.kind != 58) {
		return Date{}, errors.New("invalid date control")
	}
	var v C.cui_bridge_date
	if e := result(C.go_get_date(a.ptr, n.handle, &v)); e != nil {
		return Date{}, e
	}
	return Date{int32(v.year), int32(v.month), int32(v.day)}, nil
}
func (a *App) CalendarDayBounds(n *Node, day Date) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 57 || !validDate(day) {
		return Rect{}, errors.New("invalid calendar day")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_calendar_day_bounds(a.ptr, n.handle, cdate(day), &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (n *Node) ColorRGBA(v uint32) *Node {
	if n.err != nil {
		return n
	}
	n.err = n.SetColorRGBA(v)
	return n
}
func (n *Node) SetColorRGBA(v uint32) error {
	if n == nil || n.kind != 56 {
		return errors.New("color requires ColorPicker")
	}
	if n.removed {
		return errors.New("removed color picker")
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			return e
		}
		if e := result(C.go_set_color_rgba(n.app.ptr, n.handle, C.uint32_t(v))); e != nil {
			return e
		}
	}
	n.colorRGBA, n.hasColor = v, true
	return nil
}
func (a *App) ColorRGBA(n *Node) (uint32, error) {
	if e := a.check(); e != nil {
		return 0, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 56 {
		return 0, errors.New("invalid color picker")
	}
	var v C.uint32_t
	if e := result(C.go_get_color_rgba(a.ptr, n.handle, &v)); e != nil {
		return 0, e
	}
	return uint32(v), nil
}
func (a *App) ColorPartBounds(n *Node, part uint32) (Rect, error) {
	if e := a.check(); e != nil {
		return Rect{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 56 || part < 1 || part > 3 {
		return Rect{}, errors.New("invalid color part")
	}
	var r C.cui_bridge_rect
	if e := result(C.go_color_part_bounds(a.ptr, n.handle, C.uint32_t(part), &r)); e != nil {
		return Rect{}, e
	}
	return Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}, nil
}
func (n *Node) Time(v Time) *Node {
	if n.err != nil {
		return n
	}
	n.err = n.SetTime(v)
	return n
}
func (n *Node) SetTime(v Time) error {
	if n == nil || n.kind != 55 {
		return errors.New("time requires TimeField")
	}
	if n.removed {
		return errors.New("removed time field")
	}
	if v.Hour > 23 || v.Minute > 59 || v.Second > 59 {
		return errors.New("invalid 24-hour time")
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			return e
		}
		if e := result(C.go_set_time(n.app.ptr, n.handle, C.cui_bridge_time{hour: C.uint32_t(v.Hour), minute: C.uint32_t(v.Minute), second: C.uint32_t(v.Second)})); e != nil {
			return e
		}
	}
	n.timeValue, n.hasTime = v, true
	return nil
}
func (a *App) Time(n *Node) (Time, error) {
	if e := a.check(); e != nil {
		return Time{}, e
	}
	if n == nil || n.app != a || n.removed || n.kind != 55 {
		return Time{}, errors.New("invalid time field")
	}
	var v C.cui_bridge_time
	if e := result(C.go_get_time(a.ptr, n.handle, &v)); e != nil {
		return Time{}, e
	}
	return Time{uint32(v.hour), uint32(v.minute), uint32(v.second)}, nil
}
func validRGBALength(length int, width, height, stride uint32) bool {
	count := uint64(stride) * uint64(height)
	return width > 0 && height > 0 && width <= 2048 && height <= 2048 &&
		stride >= width*4 && count <= 16*1024*1024 && uint64(length) == count
}

func (n *Node) RGBA(pixels []byte, width, height, stride uint32) *Node {
	if n.err != nil {
		return n
	}
	n.err = n.SetRGBA(pixels, width, height, stride)
	return n
}
func (n *Node) SetRGBA(pixels []byte, width, height, stride uint32) error {
	if n == nil || (n.kind != 53 && n.kind != 20) {
		return errors.New("RGBA requires Image or Stepper Item")
	}
	if n.removed {
		return errors.New("removed image")
	}
	if !validRGBALength(len(pixels), width, height, stride) {
		return errors.New("invalid RGBA dimensions or data length")
	}
	copyPixels := append([]byte(nil), pixels...)
	if n.app != nil {
		if e := n.app.check(); e != nil {
			return e
		}
		e := result(C.go_set_image_rgba(n.app.ptr, n.handle, (*C.uint8_t)(unsafe.Pointer(&copyPixels[0])), C.uint32_t(width), C.uint32_t(height), C.uint32_t(stride), C.uint32_t(len(copyPixels))))
		runtime.KeepAlive(copyPixels)
		if e != nil {
			return e
		}
	}
	n.imagePixels = copyPixels
	n.imageWidth, n.imageHeight, n.imageStride = width, height, stride
	return nil
}

func shadowResult(status C.cui_bridge_status) error {
	if status == C.CUI_BRIDGE_BACKEND_UNAVAILABLE {
		return errors.New("shadow V1 unavailable; matching newer CUI bridge required")
	}
	return result(status)
}

// ShadowKind selects the root's DROP or INSET paint phase.
type ShadowKind uint32

const (
	ShadowDrop ShadowKind = iota
	ShadowInset
)

type ShadowPreset uint32

const (
	ShadowNone ShadowPreset = iota
	Shadow2XS
	ShadowXS
	ShadowSM
	ShadowMD
	ShadowLG
	ShadowXL
	Shadow2XL
)

type CornerRadii struct{ TopLeft, TopRight, BottomLeft, BottomRight float64 }
type BoxShadow struct {
	OffsetX, OffsetY, Sigma, Spread float64
	Kind                            ShadowKind
	RGBA                            uint32
}

// ShadowStyle is copied when authored. Empty layers suppress shadows; ResetBoxShadows restores defaults.
type ShadowStyle struct {
	Layers []BoxShadow
	Radii  CornerRadii
}

func shadowNumber(v, min, max float64) bool {
	return !math.IsNaN(v) && !math.IsInf(v, 0) && v >= min && v <= max && !math.IsInf(float64(float32(v)), 0)
}
func shadowRadii(r CornerRadii) bool {
	for _, v := range []float64{r.TopLeft, r.TopRight, r.BottomLeft, r.BottomRight} {
		if !shadowNumber(v, 0, 16384) {
			return false
		}
	}
	return true
}
func shadowKind(kind int) bool {
	return kind == 1 || kind == 2 || kind == 3 || kind == 4 || kind == 11 || kind == 12
}
func shadowWire(s ShadowStyle) (C.cui_bridge_box_shadows_v1, error) {
	v := C.cui_bridge_box_shadows_v1{struct_size: 224, schema_version: 1, count: C.uint32_t(len(s.Layers)), top_left: C.float(s.Radii.TopLeft), top_right: C.float(s.Radii.TopRight), bottom_left: C.float(s.Radii.BottomLeft), bottom_right: C.float(s.Radii.BottomRight)}
	if len(s.Layers) > 8 || !shadowRadii(s.Radii) {
		return v, errors.New("invalid shadow layer count/radii")
	}
	for i, l := range s.Layers {
		if l.Kind > ShadowInset || !shadowNumber(l.OffsetX, -4096, 4096) || !shadowNumber(l.OffsetY, -4096, 4096) || !shadowNumber(l.Sigma, 0, 256) || !shadowNumber(l.Spread, -4096, 4096) {
			return v, errors.New("invalid shadow layer")
		}
		v.layers[i] = C.cui_bridge_box_shadow_v1{offset_x: C.float(l.OffsetX), offset_y: C.float(l.OffsetY), sigma: C.float(l.Sigma), spread: C.float(l.Spread), kind: C.uint32_t(l.Kind), rgba: C.uint32_t(l.RGBA)}
	}
	return v, nil
}

// BoxShadows styles only row/column/label/button/input/badge roots, not parts or portals.
func (n *Node) BoxShadows(style ShadowStyle) *Node {
	if n.err != nil {
		return n
	}
	if !shadowKind(n.kind) {
		n.err = errors.New("unsupported shadow root")
		return n
	}
	wire, e := shadowWire(style)
	if e != nil {
		n.err = e
		return n
	}
	if n.app != nil {
		if e = n.app.check(); e == nil {
			e = shadowResult(C.go_shadow_set(n.app.ptr, n.handle, &wire))
		}
		if e != nil {
			n.err = e
			return n
		}
	}
	copied := style
	copied.Layers = append([]BoxShadow(nil), style.Layers...)
	delete(n.partShadows, ShadowRoot)
	n.shadowStyle = &copied
	return n
}
func (n *Node) ResetBoxShadows() *Node {
	if n.err != nil {
		return n
	}
	if !shadowKind(n.kind) {
		n.err = errors.New("unsupported shadow root")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if e := shadowResult(C.go_shadow_reset(n.app.ptr, n.handle)); e != nil {
			n.err = e
			return n
		}
	}
	delete(n.partShadows, ShadowRoot)
	n.shadowStyle = nil
	return n
}
func (a *App) ShadowCSS(x, y, radius, spread float64, rgba uint32, kind ShadowKind) (BoxShadow, error) {
	if e := a.check(); e != nil {
		return BoxShadow{}, e
	}
	if kind > ShadowInset || !shadowNumber(x, -4096, 4096) || !shadowNumber(y, -4096, 4096) || !shadowNumber(radius, 0, 512) || !shadowNumber(spread, -4096, 4096) {
		return BoxShadow{}, errors.New("invalid CSS shadow")
	}
	var v C.cui_bridge_box_shadow_v1
	if e := shadowResult(C.go_shadow_css(C.float(x), C.float(y), C.float(radius), C.float(spread), C.uint32_t(rgba), C.uint32_t(kind), &v)); e != nil {
		return BoxShadow{}, e
	}
	return BoxShadow{float64(v.offset_x), float64(v.offset_y), float64(v.sigma), float64(v.spread), ShadowKind(v.kind), uint32(v.rgba)}, nil
}
func (a *App) ShadowPreset(preset ShadowPreset, radii CornerRadii) (ShadowStyle, error) {
	if e := a.check(); e != nil {
		return ShadowStyle{}, e
	}
	if preset > Shadow2XL || !shadowRadii(radii) {
		return ShadowStyle{}, errors.New("invalid shadow preset/radii")
	}
	var v C.cui_bridge_box_shadows_v1
	if e := shadowResult(C.go_shadow_preset(C.uint32_t(preset), C.float(radii.TopLeft), C.float(radii.TopRight), C.float(radii.BottomLeft), C.float(radii.BottomRight), &v)); e != nil {
		return ShadowStyle{}, e
	}
	s := ShadowStyle{Radii: radii}
	for i := 0; i < int(v.count); i++ {
		l := v.layers[i]
		s.Layers = append(s.Layers, BoxShadow{float64(l.offset_x), float64(l.offset_y), float64(l.sigma), float64(l.spread), ShadowKind(l.kind), uint32(l.rgba)})
	}
	return s, nil
}

func (n *Node) setPartNative(part ShadowPart, style ShadowStyle) error {
	wire, e := shadowWire(style)
	if e != nil {
		return e
	}
	if n.app == nil {
		return nil
	}
	if e = n.app.check(); e != nil {
		return e
	}
	return shadowResult(C.go_part_set(n.app.ptr, n.handle, C.uint32_t(part), &wire))
}
func (n *Node) resetPartNative(part ShadowPart) error {
	if n.app == nil {
		return nil
	}
	if e := n.app.check(); e != nil {
		return e
	}
	return shadowResult(C.go_part_reset(n.app.ptr, n.handle, C.uint32_t(part)))
}
func (n *Node) ShadowTarget(part ShadowPart) (ShadowTargetInfo, error) {
	if n.app == nil {
		return ShadowTargetInfo{}, errors.New("capability query requires a mounted node")
	}
	if e := n.app.check(); e != nil {
		return ShadowTargetInfo{}, e
	}
	var info C.cui_bridge_shadow_target_info_v1
	if e := shadowResult(C.go_part_query(n.app.ptr, n.handle, C.uint32_t(part), &info)); e != nil {
		return ShadowTargetInfo{}, e
	}
	return ShadowTargetInfo{ShadowPart(info.canonical_role), uint32(info.flags)}, nil
}

func sliderWireValue(v SliderValue) C.cui_bridge_slider_value_v1 {
	return C.cui_bridge_slider_value_v1{kind: C.uint32_t(v.kind), start: C.double(v.start), end: C.double(v.end)}
}
func sliderWireConfig(c SliderConfig) C.cui_bridge_slider_config_v1 {
	flags := btoi(c.Requests) | btoi(c.Readonly)<<1 | btoi(c.ReverseFill)<<2 | btoi(c.ReducedMotion)<<3 | btoi(c.HideFocus)<<4
	return C.cui_bridge_slider_config_v1{struct_size: C.sizeof_cui_bridge_slider_config_v1, schema_version: 1, flags: C.uint32_t(flags), orientation: C.uint32_t(c.Orientation), source_generation: C.uint64_t(c.SourceGeneration), domain: C.cui_bridge_slider_domain_v1{minimum: C.double(c.Domain.Minimum), maximum: C.double(c.Domain.Maximum), step: C.double(c.Domain.Step), scale: C.uint32_t(c.Domain.Scale)}, rem: C.float(c.Rem), length: C.float(c.Length), layout: C.uint32_t(c.Layout)}
}
func sliderReadValue(v C.cui_bridge_slider_value_v1) (SliderValue, error) {
	if v.reserved != 0 {
		return SliderValue{}, errors.New("invalid Slider reserved value")
	}
	value := SliderValue{uint32(v.kind), float64(v.start), float64(v.end)}
	return value, value.validate()
}
func sliderReadDomain(d C.cui_bridge_slider_domain_v1) (SliderDomain, error) {
	if d.reserved != 0 {
		return SliderDomain{}, errors.New("invalid Slider reserved domain")
	}
	domain := SliderDomain{float64(d.minimum), float64(d.maximum), float64(d.step), SliderScale(d.scale)}
	return domain, domain.validate()
}
func (a *App) SupportsSliderModel() (bool, error) {
	if e := a.check(); e != nil {
		return false, e
	}
	return C.go_slider_supported() != 0, nil
}
func (a *App) EnableSliderRequests(capacity uint32) error {
	if e := a.check(); e != nil {
		return e
	}
	if capacity > 4096 {
		return errors.New("Slider capacity exceeds4096")
	}
	if e := result(C.go_slider_enable(a.ptr, C.uint32_t(capacity))); e != nil {
		return e
	}
	if a.sliderNamespace == nil {
		a.sliderNamespace = &sliderNamespace{nonzero: 1}
	}
	return nil
}
func (a *App) AcceptSliderRequest(receipt SliderReceipt, value SliderValue) error {
	if e := a.check(); e != nil {
		return e
	}
	if a.sliderNamespace == nil || receipt.namespace != a.sliderNamespace {
		return errors.New("foreign or unissued Slider receipt")
	}
	if e := value.validate(); e != nil {
		return e
	}
	i := receipt.info
	r := C.cui_bridge_slider_receipt_v1{struct_size: C.sizeof_cui_bridge_slider_receipt_v1, schema_version: 1, app_epoch: C.uint64_t(i.AppEpoch), node: C.cui_bridge_node{slot: C.uint32_t(i.Slot), generation: C.uint32_t(i.Generation)}, source_generation: C.uint64_t(i.SourceGeneration), configuration_revision: C.uint64_t(i.ConfigurationRevision), submission_frame: C.uint64_t(i.SubmissionFrame), request_sequence: C.uint64_t(i.RequestSequence)}
	v := sliderWireValue(value)
	return result(C.go_slider_accept(a.ptr, &r, &v))
}
func (a *App) PollSliderRequest() (SliderRequest, bool, error) {
	if e := a.check(); e != nil {
		return SliderRequest{}, false, e
	}
	if a.sliderNamespace == nil {
		return SliderRequest{}, false, errors.New("Slider queue not enabled")
	}
	var raw C.cui_bridge_slider_request_v1
	code := C.go_slider_poll(a.ptr, &raw)
	if code == C.CUI_BRIDGE_EMPTY {
		return SliderRequest{}, false, nil
	}
	if e := result(code); e != nil {
		return SliderRequest{}, false, e
	}
	r, e := a.sliderReadRequest(raw)
	return r, e == nil, e
}
func (a *App) sliderReadRequest(w C.cui_bridge_slider_request_v1) (SliderRequest, error) {
	bad := func() (SliderRequest, error) { return SliderRequest{}, errors.New("invalid Slider request copy") }
	if a.sliderNamespace == nil || w.struct_size != C.sizeof_cui_bridge_slider_request_v1 || w.schema_version != 1 || w.phase > 3 || w.reason > 9 || w.thumb > 1 || (w.event_kind != 1 && w.event_kind != 3 && w.event_kind != 5) || w.event_source > 4 || w.event_flags&^7 != 0 {
		return bad()
	}
	r := w.receipt
	if r.struct_size != C.sizeof_cui_bridge_slider_receipt_v1 || r.schema_version != 1 {
		return bad()
	}
	if w.event_flags&4 == 0 && w.event_source != 0 {
		return bad()
	}
	if w.event_flags&1 == 0 && w.event_frame != 0 || w.event_flags&2 == 0 && uint64(w.event_index) != ^uint64(0) {
		return bad()
	}
	current, e := sliderReadValue(w.current)
	if e != nil {
		return bad()
	}
	requested, e := sliderReadValue(w.requested)
	if e != nil {
		return bad()
	}
	domain, e := sliderReadDomain(w.domain)
	if e != nil {
		return bad()
	}
	gesture, e := sliderReadDomain(w.gesture_domain)
	if e != nil {
		return bad()
	}
	i := w.input
	if i.flags&^3 != 0 || i.modifiers&^15 != 0 {
		return bad()
	}
	if i.flags&1 == 0 && (i._type != 0 || i.flags != 0 || i.key != 0 || i.modifiers != 0 || i.x != 0 || i.y != 0 || i.repeat != 0 || i.pointer_type != 0 || i.pointer_button != 0 || i.accessibility_action != 0 || i.pointer_id != 0 || i.pointer_device != 0 || i.accessibility_target != 0 || i.accessibility_value != 0) {
		return bad()
	}
	if i.flags&1 != 0 {
		if !(i._type == 0 || i._type == 1 || i._type == 2 || i._type == 3 || i._type == 7 || i._type == 13) || !(i.key == 0 || i.key == 4 || i.key == 5 || i.key == 6 || i.key == 7 || i.key == 8 || i.key == 9 || i.key == 10 || i.key == 19 || i.key == 20) || i.repeat > 1 || i.pointer_type > 2 || i.pointer_button > 2 || !(i.accessibility_action == 0 || i.accessibility_action == 2 || i.accessibility_action == 3 || i.accessibility_action == 4) {
			return bad()
		}
	}
	if !finite(float32(i.x)) || !finite(float32(i.y)) || !sliderFinite(float64(i.accessibility_value)) || i.flags&2 != 0 && (i.flags&1 == 0 || i._type != 13 || i.accessibility_action != 4) {
		return bad()
	}
	if i.flags&2 == 0 && i.accessibility_value != 0 {
		return bad()
	}
	out := SliderRequest{Phase: SliderPhase(w.phase), Reason: uint32(w.reason), Thumb: uint32(w.thumb), EventKind: uint32(w.event_kind), EventSource: uint32(w.event_source), EventFlags: uint32(w.event_flags), Receipt: SliderReceipt{SliderReceiptInfo{uint64(r.app_epoch), uint32(r.node.slot), uint32(r.node.generation), uint64(r.source_generation), uint64(r.configuration_revision), uint64(r.submission_frame), uint64(r.request_sequence)}, a.sliderNamespace}, EventTarget: uint64(w.event_target), EventFrame: uint64(w.event_frame), EventIndex: uint64(w.event_index), Current: current, Requested: requested, Domain: domain, GestureDomain: gesture, Input: SliderInput{uint32(i._type), uint32(i.flags), uint32(i.key), uint32(i.modifiers), float32(i.x), float32(i.y), uint32(i.repeat), uint32(i.pointer_type), uint32(i.pointer_button), uint32(i.accessibility_action), uint64(i.pointer_id), uint64(i.pointer_device), uint64(i.accessibility_target), float64(i.accessibility_value)}}
	return out, nil
}
func (a *App) sliderConfigureNative(n *Node, c SliderConfig, value SliderValue) error {
	config, v := sliderWireConfig(c), sliderWireValue(value)
	return result(C.go_slider_configure(a.ptr, n.handle, &config, &v))
}
func (a *App) sliderSetNative(n *Node, value SliderValue) error {
	v := sliderWireValue(value)
	return result(C.go_slider_set(a.ptr, n.handle, &v))
}
func (a *App) sliderGetNative(n *Node) (SliderValue, error) {
	var v C.cui_bridge_slider_value_v1
	if e := result(C.go_slider_get(a.ptr, n.handle, &v)); e != nil {
		return SliderValue{}, e
	}
	return sliderReadValue(v)
}
func (a *App) sliderConfigNative(n *Node) (SliderConfig, error) {
	var w C.cui_bridge_slider_config_v1
	if e := result(C.go_slider_config(a.ptr, n.handle, &w)); e != nil {
		return SliderConfig{}, e
	}
	if w.struct_size != C.sizeof_cui_bridge_slider_config_v1 || w.schema_version != 1 || w.reserved != 0 || w.flags&^31 != 0 || (w.layout == 1 && w.length != 0) {
		return SliderConfig{}, errors.New("invalid Slider config copy")
	}
	d, e := sliderReadDomain(w.domain)
	if e != nil {
		return SliderConfig{}, e
	}
	return sliderConfig(SliderConfig{Domain: d, SourceGeneration: uint64(w.source_generation), Orientation: SliderOrientation(w.orientation), Layout: SliderLayout(w.layout), Rem: float32(w.rem), Length: float32(w.length), Requests: w.flags&1 != 0, Readonly: w.flags&2 != 0, ReverseFill: w.flags&4 != 0, ReducedMotion: w.flags&8 != 0, HideFocus: w.flags&16 != 0})
}
func (a *App) sliderBoundsNative(n *Node, part SliderPart) (Rect, bool, error) {
	var r C.cui_bridge_rect
	code := C.go_slider_bounds(a.ptr, n.handle, C.uint32_t(part), &r)
	if code == C.CUI_BRIDGE_EMPTY {
		return Rect{}, false, nil
	}
	if e := result(code); e != nil {
		return Rect{}, false, e
	}
	out := Rect{float32(r.x), float32(r.y), float32(r.width), float32(r.height)}
	if !finite(out.X) || !finite(out.Y) || !finite(out.Width) || !finite(out.Height) || out.Width < 0 || out.Height < 0 {
		return Rect{}, false, errors.New("invalid Slider bounds")
	}
	return out, true, nil
}
func (a *App) sliderPresentationNative(n *Node) (SliderPresentation, bool, error) {
	var p C.cui_bridge_slider_presentation_v1
	code := C.go_slider_presentation(a.ptr, n.handle, &p)
	if code == C.CUI_BRIDGE_EMPTY {
		return SliderPresentation{}, false, nil
	}
	if e := result(code); e != nil {
		return SliderPresentation{}, false, e
	}
	out := SliderPresentation{uint32(p.render_status), float64(p.core_time), float64(p.next_wake_seconds)}
	if p.struct_size != C.sizeof_cui_bridge_slider_presentation_v1 || p.schema_version != 1 || p.reserved != 0 || out.RenderStatus > 5 || !sliderFinite(out.CoreTime) || !sliderFinite(out.NextWakeSeconds) || out.CoreTime < 0 || out.NextWakeSeconds < 0 {
		return SliderPresentation{}, false, errors.New("invalid Slider presentation")
	}
	return out, true, nil
}

func (a *App) timeCall(n *Node, op uint32, capacity uint32, bytes []byte) (uint32, error) {
	if e := a.check(); e != nil {
		return 0, e
	}
	if op >= 2 && op <= 5 && n == nil {
		return 0, errors.New("nil localized TimeField")
	}
	var h C.cui_bridge_node
	if n != nil {
		if n.app != a || n.removed || n.kind != 55 {
			return 0, errors.New("invalid localized TimeField")
		}
		h = n.handle
	}
	var p *C.uchar
	if len(bytes) > 0 {
		p = (*C.uchar)(unsafe.Pointer(&bytes[0]))
	}
	code := C.go_time_call(a.ptr, h, C.uint32_t(op), C.uint32_t(capacity), p)
	runtime.KeepAlive(bytes)
	if code == C.CUI_BRIDGE_EMPTY {
		return uint32(code), nil
	}
	return uint32(code), result(code)
}
func (a *App) SupportsLocalizedTimeField() (bool, error) {
	if e := a.check(); e != nil {
		return false, e
	}
	return C.go_time_supported() != 0, nil
}

// SupportsSkeletonPresentation reports whether the active bridge exposes
// all of responsive Skeleton V1 with compatible record sizes.
func (a *App) SupportsSkeletonPresentation() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_skeleton_supported() != 0, nil
}

func (n *Node) configureMountedSkeleton(c SkeletonConfig) error {
	supported, err := n.app.SupportsSkeletonPresentation()
	if err != nil {
		return err
	}
	if !supported {
		return ErrSkeletonPresentationUnavailable
	}
	var flags C.uint32_t
	if c.Secondary {
		flags |= C.CUI_BRIDGE_SKELETON_SECONDARY
	}
	if c.CustomColor {
		flags |= C.CUI_BRIDGE_SKELETON_CUSTOM_COLOR
	}
	if c.ReducedMotion {
		flags |= C.CUI_BRIDGE_SKELETON_REDUCED_MOTION
	}
	r := C.cui_bridge_skeleton_config_v1{
		struct_size: C.sizeof_cui_bridge_skeleton_config_v1, schema_version: C.CUI_BRIDGE_SKELETON_V1,
		flags: flags, width_mode: C.uint32_t(c.WidthMode), width: C.float(c.Width),
		height: C.float(c.Height), max_width: C.float(c.MaxWidth), radius: C.float(c.Radius),
		duration: C.float(c.Duration), background_rgba: C.uint32_t(c.BackgroundRGBA),
	}
	return result(C.go_skeleton_configure(n.app.ptr, n.handle, &r))
}

// SkeletonConfig returns a copy of the authored responsive configuration.
func (n *Node) SkeletonConfig() (SkeletonConfig, error) {
	if n == nil || n.removed || n.skeletonConfig == nil {
		return SkeletonConfig{}, errors.New("node has no responsive Skeleton configuration")
	}
	if n.app == nil {
		return *n.skeletonConfig, nil
	}
	if err := n.app.check(); err != nil {
		return SkeletonConfig{}, err
	}
	r := C.cui_bridge_skeleton_config_v1{
		struct_size: C.sizeof_cui_bridge_skeleton_config_v1, schema_version: C.CUI_BRIDGE_SKELETON_V1,
	}
	if err := result(C.go_skeleton_get_config(n.app.ptr, n.handle, &r)); err != nil {
		return SkeletonConfig{}, err
	}
	c := SkeletonConfig{
		WidthMode: SkeletonWidthMode(r.width_mode), Width: float32(r.width), Height: float32(r.height),
		MaxWidth: float32(r.max_width), Radius: float32(r.radius), Duration: float32(r.duration),
		BackgroundRGBA: uint32(r.background_rgba), Secondary: r.flags&C.CUI_BRIDGE_SKELETON_SECONDARY != 0,
		CustomColor:   r.flags&C.CUI_BRIDGE_SKELETON_CUSTOM_COLOR != 0,
		ReducedMotion: r.flags&C.CUI_BRIDGE_SKELETON_REDUCED_MOTION != 0,
	}
	const knownFlags = C.CUI_BRIDGE_SKELETON_SECONDARY | C.CUI_BRIDGE_SKELETON_CUSTOM_COLOR | C.CUI_BRIDGE_SKELETON_REDUCED_MOTION
	if r.struct_size != C.sizeof_cui_bridge_skeleton_config_v1 ||
		r.schema_version != C.CUI_BRIDGE_SKELETON_V1 || r.flags&^knownFlags != 0 || c.validate() != nil {
		return SkeletonConfig{}, errors.New("invalid copied Skeleton configuration")
	}
	return c, nil
}

// SkeletonPresentation reads the most recent sample from a mounted responsive
// Skeleton. The bool is false when no current sample is available.
func (n *Node) SkeletonPresentation() (SkeletonPresentation, bool, error) {
	if n == nil || n.app == nil || n.removed || n.skeletonConfig == nil {
		return SkeletonPresentation{}, false, errors.New("presentation requires a mounted responsive Skeleton")
	}
	if err := n.app.check(); err != nil {
		return SkeletonPresentation{}, false, err
	}
	r := C.cui_bridge_skeleton_presentation_v1{
		struct_size: C.sizeof_cui_bridge_skeleton_presentation_v1, schema_version: C.CUI_BRIDGE_SKELETON_V1,
	}
	code := C.go_skeleton_get_presentation(n.app.ptr, n.handle, &r)
	if code == C.CUI_BRIDGE_EMPTY {
		return SkeletonPresentation{}, false, nil
	}
	if err := result(code); err != nil {
		return SkeletonPresentation{}, false, err
	}
	p := SkeletonPresentation{
		FrameSequence: uint64(r.frame_sequence), CoreTime: float64(r.core_time),
		NextWakeSeconds: float64(r.next_wake_seconds), Phase: float32(r.phase), Opacity: float32(r.opacity),
	}
	if r.struct_size != C.sizeof_cui_bridge_skeleton_presentation_v1 ||
		r.schema_version != C.CUI_BRIDGE_SKELETON_V1 || p.FrameSequence == 0 ||
		!(p.CoreTime >= 0) || math.IsInf(p.CoreTime, 0) ||
		(p.NextWakeSeconds != 0 && (!(p.NextWakeSeconds > p.CoreTime) || math.IsInf(p.NextWakeSeconds, 0))) ||
		!(p.Phase >= 0 && p.Phase <= 1 && p.Opacity >= .5 && p.Opacity <= 1) {
		return SkeletonPresentation{}, false, errors.New("invalid copied Skeleton presentation")
	}
	return p, true, nil
}

// SupportsDisclosurePresentation reports whether both Disclosure V1 setters
// are present in the selected provider.
func (a *App) SupportsDisclosurePresentation() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_disclosure_supported() != 0, nil
}

func (n *Node) setDisclosureConfig(config *disclosureConfigWire) error {
	supported, err := n.app.SupportsDisclosurePresentation()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDisclosureOptionsUnavailable
	}
	return result(C.go_disclosure_configure(n.app.ptr, n.handle, config))
}

func (n *Node) setDisclosureStyle(style *disclosureStyleWire) error {
	supported, err := n.app.SupportsDisclosurePresentation()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDisclosureOptionsUnavailable
	}
	return result(C.go_disclosure_style(n.app.ptr, n.handle, style))
}

// SupportsDisclosureHeading probes the optional retained heading setter.
func (a *App) SupportsDisclosureHeading() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_disclosure_heading_supported() != 0, nil
}

// SupportsDisclosureTitleState probes the retained title-state setter.
func (a *App) SupportsDisclosureTitleState() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_disclosure_title_supported() != 0, nil
}

// SupportsDisclosureDivider probes the optional joined divider setter.
func (a *App) SupportsDisclosureDivider() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_disclosure_divider_supported() != 0, nil
}

func (n *Node) setDisclosureHeading(layer DisclosureHeadingLayer, style *disclosureHeadingWire) error {
	supported, err := n.app.SupportsDisclosureHeading()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDisclosureOptionsUnavailable
	}
	return result(C.go_disclosure_heading(n.app.ptr, n.handle, C.uint32_t(layer), style))
}

func (n *Node) setDisclosureTitleState(state DisclosureTitleState, style *disclosureHeadingWire) error {
	supported, err := n.app.SupportsDisclosureTitleState()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDisclosureOptionsUnavailable
	}
	return result(C.go_disclosure_title(n.app.ptr, n.handle, C.uint32_t(state), style))
}

func (n *Node) setDisclosureDivider(style *disclosureDividerWire) error {
	supported, err := n.app.SupportsDisclosureDivider()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDisclosureOptionsUnavailable
	}
	return result(C.go_disclosure_divider(n.app.ptr, n.handle, style))
}

// SupportsRatingOptions reports whether the selected provider has Rating V1.
func (a *App) SupportsRatingOptions() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_rating_supported() != 0, nil
}

func (n *Node) setRatingWire(wire *ratingWire) error {
	supported, err := n.app.SupportsRatingOptions()
	if err != nil {
		return err
	}
	if !supported {
		return ErrRatingOptionsUnavailable
	}
	return result(C.go_rating_configure(n.app.ptr, n.handle, wire))
}

func (n *Node) readRatingWire(wire *ratingWire) (bool, error) {
	supported, err := n.app.SupportsRatingOptions()
	if err != nil || !supported {
		return false, err
	}
	status := C.go_rating_get_config(n.app.ptr, n.handle, wire)
	if status == C.CUI_BRIDGE_EMPTY {
		return false, nil
	}
	err = result(status)
	return err == nil, err
}

// SupportsPaginationOptions reports whether the selected provider exposes all
// of Pagination V1 with a compatible layout.
func (a *App) SupportsPaginationOptions() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_pagination_supported() != 0, nil
}

func paginationWire() C.cui_bridge_pagination_config_v1 {
	return C.cui_bridge_pagination_config_v1{
		struct_size: C.sizeof_cui_bridge_pagination_config_v1, schema_version: C.CUI_BRIDGE_PAGINATION_V1,
	}
}

func (n *Node) setPaginationConfig(config *PaginationConfig) error {
	supported, err := n.app.SupportsPaginationOptions()
	if err != nil {
		return err
	}
	if !supported {
		return ErrPaginationOptionsUnavailable
	}
	if config == nil {
		return result(C.go_pagination_configure(n.app.ptr, n.handle, nil))
	}
	wire := paginationWire()
	if config.Counter {
		wire.flags |= C.CUI_BRIDGE_PAGINATION_COUNTER
	}
	if config.IconOnly {
		wire.flags |= C.CUI_BRIDGE_PAGINATION_ICON_ONLY
	}
	if config.Chevrons {
		wire.flags |= C.CUI_BRIDGE_PAGINATION_CHEVRONS
	}
	if config.JumpMenu {
		wire.flags |= C.CUI_BRIDGE_PAGINATION_JUMP_MENU
	}
	wire.visible_pages = C.uint32_t(config.VisiblePages)
	wire.available_width = C.float(config.AvailableWidth)
	for _, label := range []struct {
		target *C.char
		value  string
	}{
		{&wire.group[0], config.Group}, {&wire.first[0], config.First},
		{&wire.previous[0], config.Previous}, {&wire.next[0], config.Next},
		{&wire.last[0], config.Last}, {&wire.earlier_pages[0], config.EarlierPages},
		{&wire.later_pages[0], config.LaterPages},
	} {
		copy(paginationLabelBytes(label.target), label.value)
	}
	return result(C.go_pagination_configure(n.app.ptr, n.handle, &wire))
}

func paginationLabelBytes(source *C.char) []byte {
	return unsafe.Slice((*byte)(unsafe.Pointer(source)), C.CUI_BRIDGE_PAGINATION_LABEL_BYTES)
}

// PaginationConfig returns an owned copy and a boolean indicating whether an
// override is set. An ordinary pager has no override on an earlier provider.
func (n *Node) PaginationConfig() (PaginationConfig, bool, error) {
	if err := n.checkPagination(); err != nil {
		return PaginationConfig{}, false, err
	}
	if n.app == nil {
		if n.paginationConfig == nil {
			return PaginationConfig{}, false, nil
		}
		return *n.paginationConfig, true, nil
	}
	supported, err := n.app.SupportsPaginationOptions()
	if err != nil || !supported {
		return PaginationConfig{}, false, err
	}
	wire := paginationWire()
	code := C.go_pagination_get_config(n.app.ptr, n.handle, &wire)
	if code == C.CUI_BRIDGE_EMPTY {
		return PaginationConfig{}, false, nil
	}
	if err := result(code); err != nil {
		return PaginationConfig{}, false, err
	}
	const known = C.CUI_BRIDGE_PAGINATION_COUNTER | C.CUI_BRIDGE_PAGINATION_ICON_ONLY |
		C.CUI_BRIDGE_PAGINATION_CHEVRONS | C.CUI_BRIDGE_PAGINATION_JUMP_MENU
	if wire.struct_size != C.sizeof_cui_bridge_pagination_config_v1 ||
		wire.schema_version != C.CUI_BRIDGE_PAGINATION_V1 || wire.flags&^known != 0 {
		return PaginationConfig{}, false, errors.New("invalid copied Pagination options")
	}
	config := PaginationConfig{
		Counter:        wire.flags&C.CUI_BRIDGE_PAGINATION_COUNTER != 0,
		IconOnly:       wire.flags&C.CUI_BRIDGE_PAGINATION_ICON_ONLY != 0,
		Chevrons:       wire.flags&C.CUI_BRIDGE_PAGINATION_CHEVRONS != 0,
		JumpMenu:       wire.flags&C.CUI_BRIDGE_PAGINATION_JUMP_MENU != 0,
		VisiblePages:   uint32(wire.visible_pages),
		AvailableWidth: float32(wire.available_width),
	}
	for _, label := range []struct {
		source *C.char
		target *string
	}{
		{&wire.group[0], &config.Group}, {&wire.first[0], &config.First},
		{&wire.previous[0], &config.Previous}, {&wire.next[0], &config.Next},
		{&wire.last[0], &config.Last}, {&wire.earlier_pages[0], &config.EarlierPages},
		{&wire.later_pages[0], &config.LaterPages},
	} {
		buf := paginationLabelBytes(label.source)
		end := bytes.IndexByte(buf, 0)
		if end < 0 {
			return PaginationConfig{}, false, errors.New("invalid copied Pagination label")
		}
		*label.target = string(buf[:end])
	}
	if err := config.validate(); err != nil {
		return PaginationConfig{}, false, err
	}
	return config, true, nil
}

// SupportsPaginationCustomSize reports the independent custom-height capability.
func (a *App) SupportsPaginationCustomSize() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_pagination_custom_supported() != 0, nil
}
func (n *Node) setMountedPaginationCustomSize(size float32) error {
	supported, err := n.app.SupportsPaginationCustomSize()
	if err != nil {
		return err
	}
	if !supported {
		return ErrPaginationCustomSizeUnavailable
	}
	return result(C.go_pagination_set_custom_size(n.app.ptr, n.handle, C.float(size)))
}

// PaginationCustomSize returns zero when the named design size is active.
// Explicit mounted reads require the independent custom-height capability.
func (n *Node) PaginationCustomSize() (float32, error) {
	if err := n.checkPagination(); err != nil {
		return 0, err
	}
	if n.app == nil {
		return n.paginationCustomSize, nil
	}
	supported, err := n.app.SupportsPaginationCustomSize()
	if err != nil {
		return 0, err
	}
	if !supported {
		return 0, ErrPaginationCustomSizeUnavailable
	}
	var size C.float
	err = result(C.go_pagination_get_custom_size(n.app.ptr, n.handle, &size))
	return float32(size), err
}

// RadioPaintLayer selects a retained Radio state override. Base geometry applies in every state.
type RadioPaintLayer uint32

const (
	RadioPaintBase RadioPaintLayer = iota
	RadioPaintChecked
	RadioPaintHovered
	RadioPaintPressed
	RadioPaintFocused
	RadioPaintDisabled
)

// RadioPaintFields selects explicitly present values, including transparent colors and zero dimensions.
type RadioPaintFields uint32

const (
	RadioPaintRootBackground       RadioPaintFields = 1 << 0
	RadioPaintRootBorder           RadioPaintFields = 1 << 1
	RadioPaintRootBorderWidth      RadioPaintFields = 1 << 2
	RadioPaintRootRadius           RadioPaintFields = 1 << 3
	RadioPaintRootPadding          RadioPaintFields = 1 << 4
	RadioPaintRootGap              RadioPaintFields = 1 << 5
	RadioPaintIndicatorBackground  RadioPaintFields = 1 << 6
	RadioPaintIndicatorBorder      RadioPaintFields = 1 << 7
	RadioPaintIndicatorBorderWidth RadioPaintFields = 1 << 8
	RadioPaintIndicatorRadius      RadioPaintFields = 1 << 9
	RadioPaintIndicatorExtent      RadioPaintFields = 1 << 10
	RadioPaintMarkColor            RadioPaintFields = 1 << 11
	RadioPaintLabelColor           RadioPaintFields = 1 << 12
	RadioPaintDescriptionColor     RadioPaintFields = 1 << 13
	RadioPaintLabelSize            RadioPaintFields = 1 << 14
	RadioPaintDescriptionSize      RadioPaintFields = 1 << 15
	RadioPaintLabelWeight          RadioPaintFields = 1 << 16
	RadioPaintDescriptionWeight    RadioPaintFields = 1 << 17
)

// RadioPaint replaces one layer. Colors use numeric 0xRRGGBBAA; dimensions are logical pixels.
// Weights are normal=0, medium=1, semibold=2, bold=3. Geometry and text metrics require Base.
type RadioPaint struct {
	Fields               RadioPaintFields
	RootBackground       uint32
	RootBorder           uint32
	RootBorderWidth      float32
	RootRadius           float32
	RootPadding          float32
	RootGap              float32
	IndicatorBackground  uint32
	IndicatorBorder      uint32
	IndicatorBorderWidth float32
	IndicatorRadius      float32
	IndicatorExtent      float32
	MarkColor            uint32
	LabelColor           uint32
	DescriptionColor     uint32
	LabelSize            float32
	DescriptionSize      float32
	LabelWeight          uint32
	DescriptionWeight    uint32
}

var ErrRadioPaintUnavailable = errors.New("Radio paint is unavailable in this bridge")

// SupportsRadioPaint reports optional retained Radio paint support.
func (a *App) SupportsRadioPaint() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_radio_paint_supported() != 0, nil
}

// RadioPaint sets one layer before or after Mount. A zero field mask clears that layer.
func (n *Node) RadioPaint(layer RadioPaintLayer, paint RadioPaint) *Node {
	if n.err == nil {
		n.err = n.SetRadioPaint(layer, paint)
	}
	return n
}

// ClearRadioPaint restores defaults for one layer and preserves all other layers.
func (n *Node) ClearRadioPaint(layer RadioPaintLayer) error {
	return n.SetRadioPaint(layer, RadioPaint{})
}

// SetRadioPaint copies one layer without selecting or notifying. Only direct RadioGroup Items accept description fields.
// RadioGroup accepts root fields on Base and Disabled only. Unspecified fields retain theme defaults.
// Color and border width overrides can use any option state; radius, padding, gap, extent, size and weight require Base.
func (n *Node) SetRadioPaint(layer RadioPaintLayer, paint RadioPaint) error {
	if n == nil || n.removed ||
		(n.kind != int(C.CUI_BRIDGE_RADIO) && n.kind != int(C.CUI_BRIDGE_RADIO_GROUP) &&
			n.kind != int(C.CUI_BRIDGE_ITEM)) {
		return errors.New("paint requires a live Radio, RadioGroup or direct Item")
	}
	if layer > RadioPaintDisabled {
		return errors.New("invalid Radio paint layer")
	}
	f := paint.Fields
	const baseFields = RadioPaintRootRadius | RadioPaintRootPadding | RadioPaintRootGap | RadioPaintIndicatorRadius | RadioPaintIndicatorExtent | RadioPaintLabelSize | RadioPaintDescriptionSize | RadioPaintLabelWeight | RadioPaintDescriptionWeight
	const descriptionFields = RadioPaintDescriptionColor | RadioPaintDescriptionSize | RadioPaintDescriptionWeight
	if f & ^RadioPaintFields((1<<18)-1) != 0 || (layer != RadioPaintBase && f&baseFields != 0) ||
		(n.kind == int(C.CUI_BRIDGE_RADIO_GROUP) &&
			(f & ^(RadioPaintRootGap<<1-1) != 0 || (layer != RadioPaintBase && layer != RadioPaintDisabled))) ||
		(n.kind != int(C.CUI_BRIDGE_ITEM) && f&descriptionFields != 0) {
		return errors.New("invalid Radio paint fields for owner or layer")
	}
	validRange := func(bit RadioPaintFields, value, min, max float32) bool {
		return f&bit == 0 || (value >= min && value <= max)
	}
	if !validRange(RadioPaintRootBorderWidth, paint.RootBorderWidth, 0, 64) ||
		!validRange(RadioPaintRootRadius, paint.RootRadius, 0, 256) ||
		!validRange(RadioPaintRootPadding, paint.RootPadding, 0, 256) ||
		!validRange(RadioPaintRootGap, paint.RootGap, 0, 256) ||
		!validRange(RadioPaintIndicatorBorderWidth, paint.IndicatorBorderWidth, 0, 64) ||
		!validRange(RadioPaintIndicatorRadius, paint.IndicatorRadius, 0, 256) ||
		!validRange(RadioPaintIndicatorExtent, paint.IndicatorExtent, 4, 128) ||
		!validRange(RadioPaintLabelSize, paint.LabelSize, 1, 128) ||
		!validRange(RadioPaintDescriptionSize, paint.DescriptionSize, 1, 128) ||
		(f&RadioPaintLabelWeight != 0 && paint.LabelWeight > 3) || (f&RadioPaintDescriptionWeight != 0 && paint.DescriptionWeight > 3) {
		return errors.New("invalid Radio paint range")
	}

	if n.app != nil {
		if err := n.app.check(); err != nil {
			return err
		}
		if C.go_radio_paint_supported() == 0 {
			if f != 0 {
				return ErrRadioPaintUnavailable
			}
		} else {
			wire := C.cui_bridge_radio_paint_v1{struct_size: C.sizeof_cui_bridge_radio_paint_v1,
				schema_version: 1, fields: C.uint32_t(f)}
			wire.root_background_rgba = C.uint32_t(paint.RootBackground)
			wire.root_border_rgba = C.uint32_t(paint.RootBorder)
			wire.root_border_width = C.float(paint.RootBorderWidth)
			wire.root_radius = C.float(paint.RootRadius)
			wire.root_padding = C.float(paint.RootPadding)
			wire.root_gap = C.float(paint.RootGap)
			wire.indicator_background_rgba = C.uint32_t(paint.IndicatorBackground)
			wire.indicator_border_rgba = C.uint32_t(paint.IndicatorBorder)
			wire.indicator_border_width = C.float(paint.IndicatorBorderWidth)
			wire.indicator_radius = C.float(paint.IndicatorRadius)
			wire.indicator_extent = C.float(paint.IndicatorExtent)
			wire.mark_rgba = C.uint32_t(paint.MarkColor)
			wire.label_rgba = C.uint32_t(paint.LabelColor)
			wire.description_rgba = C.uint32_t(paint.DescriptionColor)
			wire.label_size = C.float(paint.LabelSize)
			wire.description_size = C.float(paint.DescriptionSize)
			wire.label_weight = C.uint32_t(paint.LabelWeight)
			wire.description_weight = C.uint32_t(paint.DescriptionWeight)
			if err := result(C.go_set_radio_paint(n.app.ptr, n.handle, C.uint32_t(layer), &wire)); err != nil {
				return err
			}
		}
	}
	if f == 0 {
		delete(n.radioPaints, layer)
	} else {
		if n.radioPaints == nil {
			n.radioPaints = make(map[RadioPaintLayer]RadioPaint)
		}
		n.radioPaints[layer] = paint
	}
	return nil
}

// SupportsKbdStroke reports whether typed shortcut presentation is available.
func (a *App) SupportsKbdStroke() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_kbd_stroke_supported() != 0, nil
}
func (n *Node) setKbdStroke(c kbdStrokeConfig) error {
	supported, err := n.app.SupportsKbdStroke()
	if err != nil {
		return err
	}
	if !supported {
		return ErrKbdStrokeUnavailable
	}
	key, name := cs(c.key), cs(c.options.AccessibleName)
	defer C.free(unsafe.Pointer(key))
	defer C.free(unsafe.Pointer(name))
	var flags C.uint32_t
	if c.options.Plain {
		flags |= C.CUI_BRIDGE_KBD_PLAIN_V1
	}
	if c.options.Outline {
		flags |= C.CUI_BRIDGE_KBD_OUTLINE_V1
	}
	if c.options.MacSymbols {
		flags |= C.CUI_BRIDGE_KBD_MAC_SYMBOLS_V1
	}
	return result(C.go_kbd_stroke_set(n.app.ptr, n.handle, C.uint32_t(c.options.Modifiers),
		flags, key, C.size_t(len(c.key)), name, C.size_t(len(c.options.AccessibleName))))
}

// SupportsSpinnerPresentation reports whether the active bridge exposes
// all of rotating Spinner V1 with compatible record sizes.
func (a *App) SupportsSpinnerPresentation() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_spinner_supported() != 0, nil
}

func (n *Node) configureMountedSpinner(c SpinnerConfig) error {
	supported, err := n.app.SupportsSpinnerPresentation()
	if err != nil {
		return err
	}
	if !supported {
		return ErrSpinnerPresentationUnavailable
	}
	var flags C.uint32_t
	if c.CustomColor {
		flags |= C.CUI_BRIDGE_SPINNER_CUSTOM_COLOR
	}
	if c.ReducedMotion {
		flags |= C.CUI_BRIDGE_SPINNER_REDUCED_MOTION
	}
	r := C.cui_bridge_spinner_config_v1{
		struct_size: C.sizeof_cui_bridge_spinner_config_v1, schema_version: C.CUI_BRIDGE_SPINNER_V1,
		flags: flags, size: C.uint32_t(c.Size), pixels: C.float(c.Pixels), rem_size: C.float(c.RemSize),
		duration: C.float(c.Duration), rgba: C.uint32_t(c.RGBA), easing: C.uint32_t(c.Easing),
	}
	for i, b := range []byte(c.Icon) {
		r.icon[i] = C.char(b)
	}
	return result(C.go_spinner_configure(n.app.ptr, n.handle, &r))
}

// SpinnerConfig returns a copy of the authored rotating configuration.
func (n *Node) SpinnerConfig() (SpinnerConfig, error) {
	if n == nil || n.removed || n.spinnerConfig == nil {
		return SpinnerConfig{}, errors.New("node has no rotating Spinner configuration")
	}
	if n.app == nil {
		return *n.spinnerConfig, nil
	}
	if err := n.app.check(); err != nil {
		return SpinnerConfig{}, err
	}
	r := C.cui_bridge_spinner_config_v1{
		struct_size: C.sizeof_cui_bridge_spinner_config_v1, schema_version: C.CUI_BRIDGE_SPINNER_V1,
	}
	if err := result(C.go_spinner_get_config(n.app.ptr, n.handle, &r)); err != nil {
		return SpinnerConfig{}, err
	}
	icon := make([]byte, 0, 64)
	for _, b := range r.icon {
		if b == 0 {
			break
		}
		icon = append(icon, byte(b))
	}
	if len(icon) == 64 {
		return SpinnerConfig{}, errors.New("unterminated Spinner icon")
	}
	c := SpinnerConfig{Size: SpinnerSize(r.size), Pixels: float32(r.pixels), RemSize: float32(r.rem_size), Duration: float32(r.duration), RGBA: uint32(r.rgba), Easing: SpinnerEasing(r.easing), Icon: string(icon), CustomColor: r.flags&C.CUI_BRIDGE_SPINNER_CUSTOM_COLOR != 0, ReducedMotion: r.flags&C.CUI_BRIDGE_SPINNER_REDUCED_MOTION != 0}
	const knownFlags = C.CUI_BRIDGE_SPINNER_CUSTOM_COLOR | C.CUI_BRIDGE_SPINNER_REDUCED_MOTION
	if r.struct_size != C.sizeof_cui_bridge_spinner_config_v1 ||
		r.schema_version != C.CUI_BRIDGE_SPINNER_V1 || r.flags&^knownFlags != 0 || c.validate() != nil {
		return SpinnerConfig{}, errors.New("invalid copied Spinner configuration")
	}
	return c, nil
}

// SpinnerPresentation reads the most recent sample from a mounted rotating
// Spinner. The bool is false when no current sample is available.
func (n *Node) SpinnerPresentation() (SpinnerPresentation, bool, error) {
	if n == nil || n.app == nil || n.removed || n.spinnerConfig == nil {
		return SpinnerPresentation{}, false, errors.New("presentation requires a mounted rotating Spinner")
	}
	if err := n.app.check(); err != nil {
		return SpinnerPresentation{}, false, err
	}
	r := C.cui_bridge_spinner_presentation_v1{
		struct_size: C.sizeof_cui_bridge_spinner_presentation_v1, schema_version: C.CUI_BRIDGE_SPINNER_V1,
	}
	code := C.go_spinner_get_presentation(n.app.ptr, n.handle, &r)
	if code == C.CUI_BRIDGE_EMPTY {
		return SpinnerPresentation{}, false, nil
	}
	if err := result(code); err != nil {
		return SpinnerPresentation{}, false, err
	}
	p := SpinnerPresentation{
		FrameSequence: uint64(r.frame_sequence), CoreTime: float64(r.core_time),
		NextWakeSeconds: float64(r.next_wake_seconds), Phase: float32(r.phase),
	}
	if r.struct_size != C.sizeof_cui_bridge_spinner_presentation_v1 ||
		r.schema_version != C.CUI_BRIDGE_SPINNER_V1 || r.reserved != 0 || p.FrameSequence == 0 ||
		!(p.CoreTime >= 0) || math.IsInf(p.CoreTime, 0) ||
		(p.NextWakeSeconds != 0 && (!(p.NextWakeSeconds > p.CoreTime) || math.IsInf(p.NextWakeSeconds, 0))) ||
		!(p.Phase >= 0 && p.Phase <= 1) {
		return SpinnerPresentation{}, false, errors.New("invalid copied Spinner presentation")
	}
	return p, true, nil
}

// SupportsSpinnerIconResources checks the optional shared artwork group and Icon resources.
func (a *App) SupportsSpinnerIconResources() (bool, error) {
	ok, err := a.SupportsIconResources()
	return ok && C.go_spinner_icon_supported() != 0, err
}

// SetSpinnerIconResource binds shared app-owned artwork on a mounted Spinner.
// nil restores its configured catalog icon. The resource remains caller-owned.
func (n *Node) SetSpinnerIconResource(resource *IconResource) error {
	if n == nil || n.app == nil || n.removed || n.kind != 36 {
		return errors.New("artwork requires a mounted Spinner")
	}
	supported, err := n.app.SupportsSpinnerIconResources()
	if err != nil {
		return err
	}
	if !supported {
		return ErrSpinnerIconResourcesUnavailable
	}
	var handle C.cui_bridge_icon_handle_v1
	if resource != nil {
		handle, err = resource.handleFor(n.app)
		if err != nil {
			return err
		}
	}
	if err = result(C.go_spinner_icon_set(n.app.ptr, n.handle, handle)); err != nil {
		return err
	}
	n.spinnerIconResource = resource.alias()
	return nil
}

// SpinnerIconResource returns an alias sharing the original resource ownership.
func (n *Node) SpinnerIconResource() (*IconResource, error) {
	if n == nil || n.app == nil || n.removed || n.kind != 36 {
		return nil, errors.New("artwork requires a mounted Spinner")
	}
	supported, err := n.app.SupportsSpinnerIconResources()
	if err != nil {
		return nil, err
	}
	if !supported {
		return nil, ErrSpinnerIconResourcesUnavailable
	}
	var handle C.cui_bridge_icon_handle_v1
	status := C.go_spinner_icon_get(n.app.ptr, n.handle, &handle)
	if status == C.CUI_BRIDGE_EMPTY {
		return nil, nil
	}
	if err = result(status); err != nil {
		return nil, err
	}
	saved, err := n.spinnerIconResource.handleFor(n.app)
	if err != nil {
		return nil, err
	}
	if saved != handle {
		return nil, errors.New("unknown Spinner resource ownership")
	}
	return n.spinnerIconResource.alias(), nil
}

// ErrResponsiveNotificationsUnavailable indicates the provider lacks responsive notices.
var ErrResponsiveNotificationsUnavailable = errors.New("responsive notifications are unavailable in this bridge")

// SupportsResponsiveNotifications probes the optional retained notification layout.
func (a *App) SupportsResponsiveNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_responsive_notifications_supported() != 0, nil
}

// SetResponsiveNotifications enables wrapping and independent Close for all retained
// notifications in this app. It defaults off, is reversible, and must run outside Step.
func (a *App) SetResponsiveNotifications(enabled bool) error {
	supported, err := a.SupportsResponsiveNotifications()
	if err != nil {
		return err
	}
	if !supported {
		return ErrResponsiveNotificationsUnavailable
	}
	return result(C.go_set_responsive_notifications(a.ptr, C.uint32_t(btoi(enabled))))
}

// SupportsKbdStyle reports optional retained Kbd style support.
func (a *App) SupportsKbdStyle() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_kbd_style_supported() != 0, nil
}
func (n *Node) setKbdStyle(style *C.cui_bridge_kbd_style_v1) error {
	supported, err := n.app.SupportsKbdStyle()
	if err != nil {
		return err
	}
	if !supported {
		return ErrKbdStyleUnavailable
	}
	return result(C.go_kbd_style_set(n.app.ptr, n.handle, style))
}

func makeKbdStyleWire(s KbdStyleOptions) *C.cui_bridge_kbd_style_v1 {
	var w C.cui_bridge_kbd_style_v1
	w.struct_size = C.sizeof_cui_bridge_kbd_style_v1
	w.schema_version = 1
	if s.MaxWidth != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_MAX_WIDTH
		w.max_width = C.float(*s.MaxWidth)
	}
	if s.Radius != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_RADIUS
		w.radius = C.float(*s.Radius)
	}
	if s.FontSize != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_FONT_SIZE
		w.font_size = C.float(*s.FontSize)
	}
	if s.LineHeight != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_LINE_HEIGHT
		w.line_height = C.float(*s.LineHeight)
	}
	if s.Fill {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_FILL
	}
	if s.Wrap {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_WRAP
	}
	if s.Italic {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_ITALIC
	}
	if s.Monospace {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_MONOSPACE
	}
	if s.Padding != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_PADDING
		w.padding_x = C.float(s.Padding.X)
		w.padding_y = C.float(s.Padding.Y)
	}
	if s.Background != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_BACKGROUND
		w.background_rgba = C.uint32_t(*s.Background)
	}
	if s.Border != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_BORDER
		w.border_width = C.float(s.Border.Width)
		w.border_rgba = C.uint32_t(s.Border.Color)
	}
	if s.Weight != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_WEIGHT
		w.weight = C.uint32_t(*s.Weight)
	}
	if s.TextColor != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_TEXT_COLOR
		w.text_rgba = C.uint32_t(*s.TextColor)
	}
	if g := s.TextGradient; g != nil {
		w.fields |= C.CUI_BRIDGE_KBD_STYLE_TEXT_GRADIENT
		w.x0 = C.float(g.X0)
		w.y0 = C.float(g.Y0)
		w.x1 = C.float(g.X1)
		w.y1 = C.float(g.Y1)
		w.stop_count = C.uint32_t(len(g.Stops))
		for i, v := range g.Stops {
			w.stops[i].position = C.float(v.Position)
			w.stops[i].color_rgba = C.uint32_t(v.Color)
		}
	}
	return &w
}

// SupportsNotificationAction reports whether the provider can retain a Notification action Button.
func (a *App) SupportsNotificationAction() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_notification_action_supported() != 0, nil
}

// SupportsNotificationSlots reports whether the provider has Body and Actions columns.
func (a *App) SupportsNotificationSlots() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_notification_slots_supported() != 0, nil
}

// SupportsNotificationSlotChild checks a node kind for either named Notification
// slot without mounting it. The original set is available on older providers
// with the slot factory. Normal factory and parent rules still apply.
func (a *App) SupportsNotificationSlotChild(node *Node) (bool, error) {
	supported, err := a.SupportsNotificationSlots()
	if err != nil || !supported || node == nil {
		return false, err
	}
	eligible := C.go_notification_slot_kind(C.uint32_t(node.kind))
	if eligible < 0 {
		return legacyNotificationInlineKind(node.kind), nil
	}
	return eligible != 0, nil
}

// SupportsNotificationCardStyle reports whether compatible retained card paint is available.
func (a *App) SupportsNotificationCardStyle() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_notification_card_style_supported() != 0, nil
}

func (a *App) applyNotificationCardStyle(node C.cui_bridge_node, w *notificationCardStyleWire) error {
	if C.go_notification_card_style_supported() == 0 {
		return ErrNotificationCardStyleUnavailable
	}
	var record *C.cui_bridge_notification_card_style_v1
	if w != nil {
		record = &C.cui_bridge_notification_card_style_v1{
			struct_size:    C.sizeof_cui_bridge_notification_card_style_v1,
			schema_version: 1,
			fields:         C.uint32_t(w.fields),
			fill_rgba:      C.uint32_t(w.fillRGBA),
			border_rgba:    C.uint32_t(w.borderRGBA),
			border_width:   C.uint32_t(w.borderWidth),
			top_left:       C.float(w.corners.TopLeft),
			top_right:      C.float(w.corners.TopRight),
			bottom_left:    C.float(w.corners.BottomLeft),
			bottom_right:   C.float(w.corners.BottomRight),
		}
	}
	return result(C.go_notification_card_style_set(a.ptr, node, record))
}

// SupportsNotificationCloseStyle reports whether a compatible Close style is available.
func (a *App) SupportsNotificationCloseStyle() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_notification_close_style_supported() != 0, nil
}

func (a *App) applyNotificationCloseStyle(node C.cui_bridge_node, w *notificationCloseStyleWire) error {
	if C.go_notification_close_style_supported() == 0 {
		return ErrNotificationCloseStyleUnavailable
	}
	var record *C.cui_bridge_notification_close_style_v1
	if w != nil {
		record = &C.cui_bridge_notification_close_style_v1{
			struct_size:    C.sizeof_cui_bridge_notification_close_style_v1,
			schema_version: 1,
			fields:         C.uint32_t(w.fields),
			fill_rgba:      C.uint32_t(w.colors[0]),
			hover_rgba:     C.uint32_t(w.colors[1]),
			pressed_rgba:   C.uint32_t(w.colors[2]),
			icon_rgba:      C.uint32_t(w.colors[3]),
			focus_rgba:     C.uint32_t(w.colors[4]),
			cursor:         C.uint32_t(w.cursor),
			focus_mode:     C.uint32_t(w.focusMode),
			top_left:       C.float(w.corners.TopLeft),
			top_right:      C.float(w.corners.TopRight),
			bottom_left:    C.float(w.corners.BottomLeft),
			bottom_right:   C.float(w.corners.BottomRight),
		}
		for i := 0; i < len(w.icon); i++ {
			record.icon_key[i] = C.char(w.icon[i])
		}
	}
	return result(C.go_notification_close_style_set(a.ptr, node, record))
}

// SupportsNotificationAutoHide reports whether optional timed Notification dismissal is available.
func (a *App) SupportsNotificationAutoHide() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_notification_auto_hide_supported() != 0, nil
}

// AutoHide configures the next successful open. Enabled notifications dismiss
// after five seconds present, pausing while hovered or focused. The default is persistent.
func (n *Node) AutoHide(enabled bool) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 62 {
		n.err = errors.New("AutoHide requires Notification")
		return n
	}
	if n.app != nil {
		if e := n.app.check(); e != nil {
			n.err = e
			return n
		}
		if C.go_notification_auto_hide_supported() == 0 {
			n.err = ErrNotificationAutoHideUnavailable
			return n
		}
		if e := result(C.go_notification_auto_hide(n.app.ptr, n.handle, C.uint32_t(btoi(enabled)))); e != nil {
			n.err = e
			return n
		}
	}
	n.notificationAutoHide = &enabled
	return n
}

// SupportsPopoverOptions reports optional retained Popover presentation support.
func (a *App) SupportsPopoverOptions() (bool, error) {
	if e := a.check(); e != nil {
		return false, e
	}
	return C.go_popover_supported() != 0, nil
}

// SupportsInputLayout reports optional retained single-line Input options.
func (a *App) SupportsInputLayout() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_input_layout_supported() != 0, nil
}

// SupportsEditShortcuts reports whether the provider supports per-field overrides and extended keys.
func (a *App) SupportsEditShortcuts() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_edit_shortcuts_supported() != 0, nil
}

// SupportsInputSubmit reports compatible Submit capture and typed polling.
func (a *App) SupportsInputSubmit() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_input_submit_supported() != 0, nil
}

func (n *Node) acceptsInputSubmit() bool {
	return n.kind == C.CUI_BRIDGE_INPUT || n.kind == C.CUI_BRIDGE_INPUT_GROUP
}

func (n *Node) applyCaptureSubmit(enabled bool) error {
	supported, err := n.app.SupportsInputSubmit()
	if err != nil {
		return err
	}
	if !supported {
		return ErrInputSubmitUnavailable
	}
	return result(C.go_input_submit(n.app.ptr, n.handle, C.uint32_t(btoi(enabled))))
}

const maxSuppressedEditKeys = C.CUI_BRIDGE_MAX_SUPPRESSED_EDIT_KEYS_V1

func (n *Node) acceptsEditShortcuts() bool {
	switch n.kind {
	case C.CUI_BRIDGE_INPUT, C.CUI_BRIDGE_TEXTAREA, C.CUI_BRIDGE_EDITOR, C.CUI_BRIDGE_INPUT_GROUP, C.CUI_BRIDGE_NUMBER_INPUT:
		return true
	default:
		return false
	}
}

func (n *Node) applySuppressedEditKeys(chords []EditKeyChord) error {
	supported, err := n.app.SupportsEditShortcuts()
	if err != nil {
		return err
	}
	if !supported {
		return ErrEditShortcutsUnavailable
	}
	var wire [maxSuppressedEditKeys]C.cui_bridge_key_chord_v1
	var keys *C.cui_bridge_key_chord_v1
	if len(chords) != 0 {
		keys = &wire[0]
	}
	for i, chord := range chords {
		wire[i] = C.cui_bridge_key_chord_v1{key: C.uint32_t(chord.Key), modifiers: C.uint32_t(chord.Modifiers)}
	}
	return result(C.go_set_suppressed_edit_keys(n.app.ptr, n.handle, keys, C.uint32_t(len(chords))))
}

func (n *Node) configureInputLayout(layout *InputLayout) error {
	supported, err := n.app.SupportsInputLayout()
	if err != nil {
		return err
	}
	if !supported {
		return ErrInputLayoutUnavailable
	}
	if layout == nil {
		return result(C.go_input_configure(n.app.ptr, n.handle, nil))
	}
	wire := C.cui_bridge_input_layout_v1{
		struct_size: C.sizeof_cui_bridge_input_layout_v1, schema_version: C.CUI_BRIDGE_INPUT_LAYOUT_V1,
		width: C.float(layout.Width), height: C.float(layout.Height),
		design_size: C.uint32_t(layout.DesignSize), text_align: C.uint32_t(layout.TextAlign),
	}
	if layout.ReadOnly {
		wire.flags = C.CUI_BRIDGE_INPUT_READONLY_V1
	}
	return result(C.go_input_configure(n.app.ptr, n.handle, &wire))
}

func (n *Node) configureInputPlaceholder(text string) error {
	supported, err := n.app.SupportsInputLayout()
	if err != nil {
		return err
	}
	if !supported {
		return ErrInputLayoutUnavailable
	}
	value := cs(text)
	defer C.free(unsafe.Pointer(value))
	return result(C.go_input_placeholder(n.app.ptr, n.handle, value))
}

// SupportsTextareaLayout reports optional retained Textarea layout and placeholder support.
func (a *App) SupportsTextareaLayout() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_textarea_layout_supported() != 0, nil
}

func (n *Node) configureTextareaLayout(layout *TextareaLayout) error {
	supported, err := n.app.SupportsTextareaLayout()
	if err != nil {
		return err
	}
	if !supported {
		return ErrTextareaLayoutUnavailable
	}
	if layout == nil {
		return result(C.go_textarea_configure(n.app.ptr, n.handle, nil))
	}
	wire := C.cui_bridge_textarea_layout_v1{
		struct_size: C.sizeof_cui_bridge_textarea_layout_v1, schema_version: C.CUI_BRIDGE_TEXTAREA_LAYOUT_V1,
		width: C.float(layout.Width), height: C.float(layout.Height),
		rows: C.uint32_t(layout.Rows), min_rows: C.uint32_t(layout.MinRows),
		max_rows: C.uint32_t(layout.MaxRows),
	}
	if layout.AutoGrow {
		wire.flags |= C.CUI_BRIDGE_TEXTAREA_AUTO_GROW_V1
	}
	if layout.NoWrap {
		wire.flags |= C.CUI_BRIDGE_TEXTAREA_NO_WRAP_V1
	}
	if layout.ReadOnly {
		wire.flags |= C.CUI_BRIDGE_TEXTAREA_READONLY_V1
	}
	if layout.NoIndent {
		wire.flags |= C.CUI_BRIDGE_TEXTAREA_NO_INDENT_V1
	}
	return result(C.go_textarea_configure(n.app.ptr, n.handle, &wire))
}

// SupportsPopoverSecondaryTrigger reports support for opt-in right-click.
func (a *App) SupportsPopoverSecondaryTrigger() (bool, error) {
	if e := a.check(); e != nil {
		return false, e
	}
	return C.go_popover_supported() != 0 && C.go_pointer_button_supported() != 0, nil
}

func (n *Node) configurePopover(o *PopoverOptions) error {
	if e := n.app.check(); e != nil {
		return e
	}
	if C.go_popover_supported() == 0 {
		return ErrPopoverOptionsUnavailable
	}
	var c C.cui_bridge_popover_config_v1
	if o == nil {
		return result(C.go_popover_configure(n.app.ptr, n.handle, nil))
	}
	if o.SecondaryTrigger && C.go_pointer_button_supported() == 0 {
		return ErrPopoverSecondaryTriggerUnavailable
	}
	c.anchor = C.uint32_t(o.Anchor)
	c.width = C.float(o.Width)
	c.height = C.float(o.Height)
	c.margin = C.float(o.Margin)
	c.reference_rem = C.float(o.ReferenceRem)
	flags := uint32(0)
	for i, b := range []bool{o.Arrow, o.HideClose, o.KeepPointerFocus, o.FocusContent, o.NoEscapeDismiss, o.NoOutsideDismiss, o.CustomOffset, o.SecondaryTrigger} {
		if b {
			flags |= 1 << i
		}
	}
	c.flags = C.uint32_t(flags)
	if o.CustomOffset {
		c.offset = C.float(o.Offset)
	}
	return result(C.go_popover_configure(n.app.ptr, n.handle, &c))
}

// SupportsDialogActionNotifications checks the optional category and exact V1 layout.
func (a *App) SupportsDialogActionNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_DIALOG_ACTION_V1) != 0, nil
}

// PollDialogActionNotificationV1 consumes one record from the shared FIFO with
// named Footer actions enabled. Step before polling. The poll invokes no handlers.
func (a *App) PollDialogActionNotificationV1() (DialogNotificationV1, bool, error) {
	supported, err := a.SupportsDialogActionNotifications()
	if err != nil {
		return DialogNotificationV1{}, false, err
	}
	if !supported {
		return DialogNotificationV1{}, false, ErrDialogActionNotificationsUnavailable
	}
	notice, present, err := a.pollDialogNotificationV1(C.CUI_BRIDGE_VALUE_DIALOG_ACTION_V1)
	return DialogNotificationV1{Value: notice.Value, Action: notice.Action}, present, err
}

// SupportsDialogCloseNotifications checks the optional category and exact V1 layout.
func (a *App) SupportsDialogCloseNotifications() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_value_notification_category_supported(C.CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1) != 0, nil
}

// PollDialogNotificationV1 consumes one record from the shared FIFO with known
// close causes and supported named Footer actions enabled. Step before polling.
// The poll invokes no handlers. An unavailable provider leaves the queue intact.
func (a *App) PollDialogNotificationV1() (DialogInteractionNotificationV1, bool, error) {
	supported, err := a.SupportsDialogCloseNotifications()
	if err != nil {
		return DialogInteractionNotificationV1{}, false, err
	}
	if !supported {
		return DialogInteractionNotificationV1{}, false, ErrDialogCloseNotificationsUnavailable
	}
	return a.pollDialogNotificationV1(C.CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1)
}

func (a *App) pollDialogNotificationV1(category C.uint32_t) (DialogInteractionNotificationV1, bool, error) {
	var notice DialogInteractionNotificationV1
	raw, text, present, err := a.readValueNotificationV1(category)
	if !present || err != nil {
		return notice, false, err
	}
	switch raw.payload_kind {
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_ACTION:
		action, err := a.decodeDialogActionNotificationV1(raw)
		if err != nil {
			return notice, false, err
		}
		notice.Action = &action
		return notice, true, nil
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE:
		close, err := a.decodeDialogCloseNotificationV1(raw)
		if err != nil {
			return notice, false, err
		}
		notice.Close = &close
		return notice, true, nil
	}
	value, present, err := a.decodeValueNotificationV1(raw, text)
	if err == nil && present {
		notice.Value = &value
	}
	return notice, present, err
}

func (a *App) decodeDialogActionNotificationV1(raw C.cui_bridge_notification_v1) (DialogActionNotificationV1, error) {
	wire := C.go_notification_dialog_action(&raw)
	role, source := DialogAction(wire.role), ActivationSourceV1(wire.source)
	if raw.kind != C.CUI_BRIDGE_NOTIFY_ACTIVATE || raw.node_kind != C.CUI_BRIDGE_BUTTON ||
		raw.frame_sequence == 0 || raw.node.slot == 0 || raw.node.generation == 0 ||
		wire.dialog.slot == 0 || wire.dialog.generation == 0 || wire.dialog == raw.node ||
		raw.text_length != 0 || raw.legacy.checked != 0 || raw.legacy.value != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) || role < DialogActionConfirm || role > DialogActionClose {
		return DialogActionNotificationV1{}, errors.New("invalid Dialog action V1 metadata")
	}
	if !validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index) {
		return DialogActionNotificationV1{}, errors.New("invalid Dialog action V1 evidence")
	}
	action := DialogActionNotificationV1{
		Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)}, Node: a.nodes[keyID(raw.node)],
		DialogHandle: Handle{uint32(wire.dialog.slot), uint32(wire.dialog.generation)}, Dialog: a.nodes[keyID(wire.dialog)],
		Role: role, Source: source, Frame: uint64(raw.frame_sequence), Legacy: copyLegacySnapshotV1(raw.legacy, ""),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		action.EventIndex = &index
	}
	return action, nil
}

func (a *App) decodeDialogCloseNotificationV1(raw C.cui_bridge_notification_v1) (DialogCloseNotificationV1, error) {
	wire := C.go_notification_dialog_close(&raw)
	cause, source := DialogCloseCause(wire.cause), ActivationSourceV1(wire.source)
	if raw.kind != C.CUI_BRIDGE_NOTIFY_LIFECYCLE ||
		(raw.node_kind != C.CUI_BRIDGE_DIALOG && raw.node_kind != C.CUI_BRIDGE_ALERT_DIALOG) ||
		raw.frame_sequence == 0 || raw.node.slot == 0 || raw.node.generation == 0 ||
		raw.text_length != 0 || raw.legacy.checked != 0 || raw.legacy.selected != (C.cui_bridge_node{}) ||
		wire.result < C.CUI_BRIDGE_SURFACE_ACCEPTED || wire.result > C.CUI_BRIDGE_SURFACE_CLOSED ||
		raw.legacy.value != C.double(wire.result) || cause < DialogCloseConfirm || cause > DialogCloseRequest {
		return DialogCloseNotificationV1{}, errors.New("invalid Dialog close V1 metadata")
	}
	if (cause == DialogCloseRequest && wire.flags != 0) ||
		!validActivationEvidenceV1(wire.source, wire.flags, wire.event_index) {
		return DialogCloseNotificationV1{}, errors.New("invalid Dialog close V1 evidence")
	}
	close := DialogCloseNotificationV1{
		Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)}, Node: a.nodes[keyID(raw.node)],
		Cause: cause, Source: source, Result: uint32(wire.result),
		Frame: uint64(raw.frame_sequence), Legacy: copyLegacySnapshotV1(raw.legacy, ""),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		close.EventIndex = &index
	}
	return close, nil
}

func validActivationEvidenceV1(source, flags, index C.uint32_t) bool {
	const hasIndex = C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1
	const hasSource = C.CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1
	knownSource := source >= C.CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 &&
		source <= C.CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1
	return flags & ^C.uint32_t(hasIndex|hasSource) == 0 &&
		((flags&hasSource != 0 && knownSource) ||
			(flags&hasSource == 0 && source == C.CUI_BRIDGE_ACTIVATION_SOURCE_UNKNOWN_V1)) &&
		(flags&hasIndex != 0 || index == 0)
}

// SupportsDialogComposition reports all three operations for the retained layout.
func (a *App) SupportsDialogComposition() (bool, error) {
	if e := a.check(); e != nil {
		return false, e
	}
	return C.go_dialog_supported() != 0, nil
}

func (n *Node) configureDialog(o *DialogOptions) error {
	supported, err := n.app.SupportsDialogComposition()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDialogCompositionUnavailable
	}
	if o == nil {
		return result(C.go_dialog_configure(n.app.ptr, n.handle, nil))
	}
	config := C.cui_bridge_dialog_config_v1{width: C.float(o.Width), height: C.float(o.Height), margin: C.float(o.Margin)}
	for bit, enabled := range []bool{o.Centered, o.NoEscapeDismiss, o.NoOutsideDismiss, o.HideClose, o.ShowClose, o.OutsideDismiss} {
		if enabled {
			config.flags |= 1 << bit
		}
	}
	return result(C.go_dialog_configure(n.app.ptr, n.handle, &config))
}

func (n *Node) setDialogAction(action DialogAction) error {
	supported, err := n.app.SupportsDialogComposition()
	if err != nil {
		return err
	}
	if !supported {
		return ErrDialogCompositionUnavailable
	}
	return result(C.go_dialog_set_action(n.app.ptr, n.handle, C.uint32_t(action)))
}

// SupportsTextDefaults probes optional retained Row/Column text inheritance.
func (a *App) SupportsTextDefaults() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_text_defaults_supported() != 0, nil
}

// TextDefaults replaces the Row/Column's scoped defaults. Zero size and nil color
// inherit; an empty value resets both. Icon inherits size/tint, Label both, Spinner tint.
func (n *Node) TextDefaults(options TextDefaults) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 1 && n.kind != 2 {
		n.err = errors.New("TextDefaults requires Row or Column")
		return n
	}
	if err := options.validate(); err != nil {
		n.err = err
		return n
	}
	if n.app != nil {
		supported, err := n.app.SupportsTextDefaults()
		if err != nil {
			n.err = err
			return n
		}
		if !supported {
			n.err = ErrTextDefaultsUnavailable
			return n
		}
		color, custom := options.rawColor()
		if err := result(C.go_text_defaults(n.app.ptr, n.handle, C.float(options.FontSize), C.uint32_t(color), C.uint32_t(custom))); err != nil {
			n.err = err
			return n
		}
	}
	if options.ColorRGBA != nil {
		color := *options.ColorRGBA
		options.ColorRGBA = &color
	}
	n.textDefaults = &options
	return n
}

// SupportsButtonFocus probes the optional retained Button focus treatment.
func (a *App) SupportsButtonFocus() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_button_focus_supported() != 0, nil
}

// ButtonFocus selects the Button focus treatment. Legacy is also the default.
// Legacy remains usable with older providers and explicitly resets new providers.
func (n *Node) ButtonFocus(mode ButtonFocusMode) *Node {
	if n.err != nil {
		return n
	}
	if n.kind != 4 || mode > ButtonFocusOuterRing {
		n.err = errors.New("invalid Button focus treatment")
		return n
	}
	if n.app != nil {
		supported, err := n.app.SupportsButtonFocus()
		if err != nil {
			n.err = err
			return n
		}
		if !supported && mode != ButtonFocusLegacy {
			n.err = ErrButtonFocusUnavailable
			return n
		}
		if supported {
			if err := result(C.go_button_focus(n.app.ptr, n.handle, C.uint32_t(mode))); err != nil {
				n.err = err
				return n
			}
		}
	}
	n.buttonFocus = &mode
	return n
}

// SupportsButtonPaint probes the optional copied Button paint setter.
func (a *App) SupportsButtonPaint() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_button_paint_supported() != 0, nil
}

func buttonPaintWire(paint ButtonPaint) (C.cui_bridge_button_paint_v1, error) {
	wire := C.cui_bridge_button_paint_v1{struct_size: C.sizeof_cui_bridge_button_paint_v1, schema_version: 1}
	if paint.BackgroundRGBA != nil {
		wire.fields |= C.CUI_BRIDGE_BUTTON_PAINT_BACKGROUND_V1
		wire.background_rgba = C.uint32_t(*paint.BackgroundRGBA)
	}
	if paint.BorderRGBA != nil {
		wire.fields |= C.CUI_BRIDGE_BUTTON_PAINT_BORDER_V1
		wire.border_rgba = C.uint32_t(*paint.BorderRGBA)
	}
	if paint.ForegroundRGBA != nil {
		wire.fields |= C.CUI_BRIDGE_BUTTON_PAINT_FOREGROUND_V1
		wire.foreground_rgba = C.uint32_t(*paint.ForegroundRGBA)
	}
	if paint.Radius != nil {
		if !shadowNumber(*paint.Radius, 0, 16384) {
			return wire, errors.New("invalid Button paint radius")
		}
		wire.fields |= C.CUI_BRIDGE_BUTTON_PAINT_RADIUS_V1
		wire.radius = C.float(*paint.Radius)
	}
	if paint.Corners != nil {
		if !shadowRadii(*paint.Corners) {
			return wire, errors.New("invalid Button paint corners")
		}
		wire.fields |= C.CUI_BRIDGE_BUTTON_PAINT_CORNERS_V1
		wire.top_left = C.float(paint.Corners.TopLeft)
		wire.top_right = C.float(paint.Corners.TopRight)
		wire.bottom_left = C.float(paint.Corners.BottomLeft)
		wire.bottom_right = C.float(paint.Corners.BottomRight)
	}
	if paint.Opacity != nil {
		if !shadowNumber(*paint.Opacity, 0, 1) {
			return wire, errors.New("invalid Button paint opacity")
		}
		wire.fields |= C.CUI_BRIDGE_BUTTON_PAINT_OPACITY_V1
		wire.opacity = C.float(*paint.Opacity)
	}
	if paint.Shadows != nil {
		shadows, err := shadowWire(ShadowStyle{Layers: paint.Shadows})
		if err != nil {
			return wire, err
		}
		wire.fields |= C.CUI_BRIDGE_BUTTON_PAINT_SHADOWS_V1
		wire.shadow_count, wire.shadows = shadows.count, shadows.layers
	}
	return wire, nil
}

// SetButtonPaint copies or clears a phase on a live Button. The change affects
// its paint and schedules a redraw. It leaves bounds and events unchanged.
func (n *Node) SetButtonPaint(phase ButtonPaintPhase, paint ButtonPaint) error {
	if n == nil || n.removed || n.kind != int(C.CUI_BRIDGE_BUTTON) {
		return errors.New("Button paint requires a live Button")
	}
	if phase > ButtonPaintFocus {
		return errors.New("invalid Button paint phase")
	}
	wire, err := buttonPaintWire(paint)
	if err != nil {
		return err
	}
	if n.app != nil {
		supported, err := n.app.SupportsButtonPaint()
		if err != nil {
			return err
		}
		if !supported && wire.fields != 0 {
			return ErrButtonPaintUnavailable
		}
		if supported {
			return result(C.go_button_paint(n.app.ptr, n.handle, C.uint32_t(phase), &wire))
		}
		return nil
	}
	if wire.fields == 0 {
		delete(n.buttonPaint, phase)
		if len(n.buttonPaint) == 0 {
			n.buttonPaint = nil
		}
	} else {
		if n.buttonPaint == nil {
			n.buttonPaint = make(map[ButtonPaintPhase]C.cui_bridge_button_paint_v1)
		}
		n.buttonPaint[phase] = wire
	}
	return nil
}

// SupportsButtonGroups probes retained joined action groups.
func (a *App) SupportsButtonGroups() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_button_group_versions()&C.CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1 != 0, nil
}

// SupportsButtonGroupSelection probes selection and copied group changes.
func (a *App) SupportsButtonGroupSelection() (bool, error) {
	if err := a.check(); err != nil {
		return false, err
	}
	return C.go_button_group_versions()&C.CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1 != 0, nil
}

func (a *App) validateButtonGroup(n, parent *Node) error {
	if parent != nil && parent.buttonGroup != nil &&
		n.buttonFocus != nil && *n.buttonFocus != ButtonFocusLegacy {
		return errors.New("set shared focus paint on the ButtonGroup")
	}
	if n.buttonGroup == nil {
		return nil
	}
	versions := C.go_button_group_versions()
	if versions&C.CUI_BRIDGE_BUTTON_GROUP_PRESENTATION_V1 == 0 {
		return ErrButtonGroupUnavailable
	}
	if n.buttonGroup.mode != ButtonGroupAction && versions&C.CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1 == 0 {
		return ErrButtonGroupSelectionUnavailable
	}
	if len(n.children) > buttonGroupMaxChildren {
		return errors.New("ButtonGroup supports at most 256 children")
	}
	for _, child := range n.children {
		if child == nil || child.kind != buttonKind {
			return errors.New("ButtonGroup requires direct Button children")
		}
	}
	return nil
}

func (n *Node) applyButtonGroupLayout(orientation ButtonGroupOrientation, focus ButtonFocusMode) error {
	a := n.app
	supported, err := a.SupportsButtonGroups()
	if err != nil {
		return err
	}
	if !supported {
		return ErrButtonGroupUnavailable
	}
	return result(C.go_button_group_configure(a.ptr, n.handle, C.uint32_t(orientation), C.uint32_t(focus)))
}

func (n *Node) applyButtonGroupSelection(mode ButtonGroupMode, selected []*Node) error {
	a := n.app
	supported, err := a.SupportsButtonGroupSelection()
	if err != nil {
		return err
	}
	if !supported {
		if mode == ButtonGroupAction {
			return nil
		}
		return ErrButtonGroupSelectionUnavailable
	}
	handles := make([]C.cui_bridge_node, len(selected))
	for i, child := range selected {
		handles[i] = child.handle
	}
	return result(C.go_button_group_set(a.ptr, n.handle, C.uint32_t(mode), unsafe.SliceData(handles), C.uint32_t(len(handles))))
}

func (n *Node) nativeButtonGroupSelection() (ButtonGroupSelection, error) {
	a := n.app
	supported, err := a.SupportsButtonGroupSelection()
	if err != nil || !supported {
		return ButtonGroupSelection{}, err
	}
	var mode, count C.uint32_t
	var raw [buttonGroupMaxChildren]C.cui_bridge_node
	if err := result(C.go_button_group_get(a.ptr, n.handle, &mode, &raw[0], buttonGroupMaxChildren, &count)); err != nil {
		return ButtonGroupSelection{}, err
	}
	selection := ButtonGroupSelection{Mode: ButtonGroupMode(mode)}
	_, selection.SelectedButtons, err = a.decodeButtonGroupSelection(selection.Mode, raw[:], count)
	if err != nil {
		return ButtonGroupSelection{}, err
	}
	for _, child := range selection.SelectedButtons {
		if child == nil || !slices.Contains(n.children, child) {
			return ButtonGroupSelection{}, errors.New("invalid live ButtonGroup child")
		}
	}
	return selection, nil
}

func (a *App) decodeButtonGroupSelection(mode ButtonGroupMode, raw []C.cui_bridge_node, count C.uint32_t) ([]Handle, []*Node, error) {
	if count > buttonGroupMaxChildren || !buttonGroupCountValid(mode, int(count)) {
		return nil, nil, errors.New("invalid ButtonGroup selection count or mode")
	}
	handles := make([]Handle, count)
	buttons := make([]*Node, count)
	seen := make(map[uint32]bool, count)
	for i, handle := range raw[:count] {
		id := Handle{uint32(handle.slot), uint32(handle.generation)}
		if id.Slot == 0 || id.Generation == 0 || seen[id.Slot] {
			return nil, nil, errors.New("invalid ButtonGroup selected handle")
		}
		seen[id.Slot] = true
		handles[i], buttons[i] = id, a.nodes[keyID(handle)]
	}
	return handles, buttons, nil
}

// PollButtonGroupEvent drains the same FIFO as PollEvent and Dispatch. It
// returns an owning group Change where available and never invokes callbacks.
func (a *App) PollButtonGroupEvent() (ButtonGroupEvent, bool, error) {
	return a.pollButtonGroupEvent(true)
}

type retainedDispatchEvent struct {
	ButtonGroupEvent
	booleanChange         *BooleanChangeNotificationV1
	scalarChange          *ScalarChangeNotificationV1
	textChange            *TextChangeNotificationV1
	selectionChange       *SelectionChangeNotificationV1
	submit                *InputSubmitNotificationV1
	action                *DialogActionNotificationV1
	close                 *DialogCompletedCloseNotificationV1
	combobox              *ComboBoxChangeNotificationV1
	date                  *DateChangeNotificationV1
	time                  *TimeChangeNotificationV1
	color                 *ColorChangeNotificationV1
	menuCommand           *MenuCommandNotificationV1
	attachmentAction      *AttachmentActionNotificationV1
	disclosureChange      *DisclosureChangeNotificationV1
	dataTableInteraction  *DataTableInteractionNotificationV1
	dataTableRowHeader    *DataTableRowHeaderNotificationV1
	dataTableColumn       *DataTableColumnNotificationV1
	dataTableSelectionSet *DataTableSelectionSetNotificationV1
	palette               *CommandNotificationV1
	paletteHandler        func(CommandNotificationV1)
	treeChange            *TreeChangeNotificationV1
	treeChangeHandler     func(TreeChangeNotificationV1)
	treeActivation        *TreeActivationNotificationV1
	treeActivateHandler   func(TreeActivationNotificationV1)
}

func (a *App) pollDispatchEvent(mask C.uint32_t, booleanChanges bool) (retainedDispatchEvent, bool, error) {
	if mask&ownerDispatchMask == 0 && a != nil && a.inputSubmitEvents {
		mask |= C.CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1
	}
	if mask != 0 || booleanChanges {
		return a.pollDispatchWithValues(mask, booleanChanges)
	}
	if a != nil && a.buttonGroupEvents {
		event, present, err := a.pollButtonGroupEvent(false)
		return retainedDispatchEvent{ButtonGroupEvent: event}, present, err
	}
	event, present, err := a.PollEvent()
	return retainedDispatchEvent{ButtonGroupEvent: ButtonGroupEvent{Event: event}}, present, err
}

func (a *App) pollDispatchWithValues(mask C.uint32_t, booleanChanges bool) (retainedDispatchEvent, bool, error) {
	if err := a.check(); err != nil {
		return retainedDispatchEvent{}, false, err
	}
	if a.buttonGroupEvents || mask&C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 != 0 {
		allowLargeText := !a.buttonGroupEvents && mask&C.CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 != 0
		record, err := a.readButtonGroupNotificationV1(mask, allowLargeText)
		if record == nil || err != nil {
			return retainedDispatchEvent{}, false, err
		}
		raw := record.raw.notification
		if raw.payload_kind == C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET {
			notice, err := a.decodeDataTableSelectionSetV1(record, mask)
			return retainedDispatchEvent{dataTableSelectionSet: &notice}, err == nil, err
		}
		if !a.usesTypedDispatch(raw, mask, booleanChanges) {
			event, err := a.decodeButtonGroupEvent(record)
			return retainedDispatchEvent{ButtonGroupEvent: event}, err == nil, err
		}
		text, err := decodeValueNotificationTextV1(raw, record.text, uint32(record.required), mask)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		return a.decodeDispatchValue(raw, text)
	}
	var raw C.cui_bridge_notification_v1
	var text string
	var present bool
	var err error
	if mask == 0 {
		raw, text, present, err = a.readInitialDispatchNotificationV1()
	} else {
		// Retain the legacy Dispatch buffer limit unless Submit was already enabled.
		allowLargeText := mask&C.CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 != 0
		raw, text, present, err = a.readValueNotificationMaskedV1(mask, mask, 0, allowLargeText)
	}
	if !present || err != nil {
		return retainedDispatchEvent{}, false, err
	}
	if a.usesTypedDispatch(raw, mask, booleanChanges) {
		return a.decodeDispatchValue(raw, text)
	}
	return a.legacyDispatchValue(raw.legacy, text)
}

func (a *App) legacyDispatchValue(raw C.cui_bridge_event_ex, text string) (retainedDispatchEvent, bool, error) {
	event, err := a.legacyEvent(raw, text)
	return retainedDispatchEvent{ButtonGroupEvent: ButtonGroupEvent{Event: event}}, err == nil, err
}

func (a *App) usesTypedDispatch(raw C.cui_bridge_notification_v1, mask C.uint32_t, booleanChanges bool) bool {
	switch raw.payload_kind {
	case C.CUI_BRIDGE_PAYLOAD_BOOLEAN:
		n := a.nodes[keyID(raw.node)]
		return booleanChanges && n != nil && n.booleanChangeHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_SCALAR:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_SCALAR_V1 != 0 && n != nil && n.scalarChangeHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_TEXT:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_TEXT_V1 != 0 && n != nil && n.textChangeHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_SELECTION:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_SELECTION_V1 != 0 && n != nil && n.selectionChangeHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT:
		return mask&C.CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_DATE:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_DATE_V1 != 0 && n != nil && n.pickerCallbacks.date != nil
	case C.CUI_BRIDGE_PAYLOAD_TIME:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_TIME_V1 != 0 && n != nil && n.pickerCallbacks.time != nil
	case C.CUI_BRIDGE_PAYLOAD_COLOR_RGBA:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_COLOR_RGBA_V1 != 0 && n != nil && n.pickerCallbacks.color != nil
	case C.CUI_BRIDGE_PAYLOAD_COMBOBOX:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_COMBOBOX_V1 != 0 && n != nil && n.comboboxChangeHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_MENU_COMMAND:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_MENU_COMMAND_V1 != 0 && n != nil && n.menuCommandHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1 != 0 && n != nil && n.attachmentActionHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_DISCLOSURE:
		return mask&C.CUI_BRIDGE_VALUE_DISCLOSURE_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION:
		return mask&C.CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER:
		return mask&C.CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY:
		return mask&C.CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_COMMAND:
		return mask&C.CUI_BRIDGE_VALUE_COMMAND_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_TREE:
		return mask&C.CUI_BRIDGE_VALUE_TREE_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION:
		return mask&C.CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1 != 0
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_ACTION:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_DIALOG_ACTION_V1 != 0 && n != nil && n.dialogActionHandler != nil
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE, C.CUI_BRIDGE_PAYLOAD_SURFACE:
		n := a.nodes[keyID(raw.node)]
		return mask&C.CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1 != 0 && n != nil && n.closeNotificationHandler != nil
	default:
		return false
	}
}

func (a *App) decodeDispatchValue(raw C.cui_bridge_notification_v1, text string) (retainedDispatchEvent, bool, error) {
	switch raw.payload_kind {
	case C.CUI_BRIDGE_PAYLOAD_BOOLEAN:
		n := a.nodes[keyID(raw.node)]
		value := C.go_notification_boolean(&raw)
		if n == nil || int(raw.node_kind) != n.kind || raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE ||
			raw.node.slot == 0 || raw.node.generation == 0 ||
			value > 1 || value != raw.legacy.checked || raw.text_length != 0 ||
			raw.legacy.selected != (C.cui_bridge_node{}) {
			return retainedDispatchEvent{}, false, errors.New("invalid V1 boolean notification")
		}
		legacy := copyLegacySnapshotV1(raw.legacy, text)
		change := BooleanChangeNotificationV1{
			Handle: legacy.Handle, Node: n, NodeKind: uint32(raw.node_kind), Frame: legacy.Frame,
			HasFrame: raw.flags&C.CUI_BRIDGE_NOTIFY_HAS_FRAME != 0, Legacy: legacy, Value: value == 1,
		}
		return retainedDispatchEvent{booleanChange: &change}, true, nil
	case C.CUI_BRIDGE_PAYLOAD_SCALAR:
		n := a.nodes[keyID(raw.node)]
		if n == nil || int(raw.node_kind) != n.kind || raw.node.slot == 0 || raw.node.generation == 0 ||
			raw.text_length != 0 || raw.legacy.selected != (C.cui_bridge_node{}) {
			return retainedDispatchEvent{}, false, errors.New("invalid V1 scalar notification owner or metadata")
		}
		value, err := scalarNotificationValueV1(&raw)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		legacy := copyLegacySnapshotV1(raw.legacy, text)
		change := ScalarChangeNotificationV1{
			Handle: legacy.Handle, Node: n, NodeKind: uint32(raw.node_kind), Frame: legacy.Frame,
			HasFrame: raw.flags&C.CUI_BRIDGE_NOTIFY_HAS_FRAME != 0, Legacy: legacy, Value: value,
		}
		return retainedDispatchEvent{scalarChange: &change}, true, nil
	case C.CUI_BRIDGE_PAYLOAD_TEXT:
		n := a.nodes[keyID(raw.node)]
		if n == nil || int(raw.node_kind) != n.kind || raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE ||
			raw.node.slot == 0 || raw.node.generation == 0 ||
			raw.text_length > 4096 || raw.legacy.selected != (C.cui_bridge_node{}) {
			return retainedDispatchEvent{}, false, errors.New("invalid V1 text notification owner or metadata")
		}
		legacy := copyLegacySnapshotV1(raw.legacy, text)
		change := TextChangeNotificationV1{
			Handle: legacy.Handle, Node: n, NodeKind: uint32(raw.node_kind), Frame: legacy.Frame,
			HasFrame: raw.flags&C.CUI_BRIDGE_NOTIFY_HAS_FRAME != 0, Legacy: legacy, Text: text,
		}
		return retainedDispatchEvent{textChange: &change}, true, nil
	case C.CUI_BRIDGE_PAYLOAD_SELECTION:
		n := a.nodes[keyID(raw.node)]
		selected, err := selectionNotificationHandleV1(&raw)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		if n == nil || int(raw.node_kind) != n.kind || raw.node.slot == 0 ||
			raw.node.generation == 0 || raw.text_length != 0 || raw.legacy.value != C.double(selected.slot) {
			return retainedDispatchEvent{}, false, errors.New("invalid V1 selection notification owner or metadata")
		}
		legacy := copyLegacySnapshotV1(raw.legacy, text)
		change := SelectionChangeNotificationV1{
			Handle: legacy.Handle, Node: n, NodeKind: uint32(raw.node_kind), Frame: legacy.Frame,
			HasFrame: raw.flags&C.CUI_BRIDGE_NOTIFY_HAS_FRAME != 0, Legacy: legacy,
			SelectedHandle: legacy.SelectedHandle, SelectedNode: a.nodes[keyID(selected)],
		}
		return retainedDispatchEvent{selectionChange: &change}, true, nil
	case C.CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT:
		submit, err := a.decodeInputSubmit(raw, text)
		return retainedDispatchEvent{submit: &submit}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_DATE, C.CUI_BRIDGE_PAYLOAD_TIME, C.CUI_BRIDGE_PAYLOAD_COLOR_RGBA:
		notice, present, err := a.decodePickerNotificationV1(raw, text)
		return retainedDispatchEvent{date: notice.DateChange, time: notice.TimeChange, color: notice.ColorChange}, present, err
	case C.CUI_BRIDGE_PAYLOAD_COMBOBOX:
		notice, err := a.decodeComboBoxChangeNotificationV1(raw, text)
		return retainedDispatchEvent{combobox: &notice}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_MENU_COMMAND:
		command, err := a.decodeMenuCommandNotificationV1(raw, text)
		return retainedDispatchEvent{menuCommand: &command}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION:
		action, err := decodeAttachmentAction(raw, C.go_notification_attachment(&raw), a.nodes[keyID(raw.node)])
		return retainedDispatchEvent{attachmentAction: &action}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER:
		notice, err := a.decodeDataTableRowHeaderV1(raw)
		return retainedDispatchEvent{dataTableRowHeader: &notice}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY:
		notice, err := a.decodeDataTableColumnV1(raw)
		return retainedDispatchEvent{dataTableColumn: &notice}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION:
		notice, err := a.decodeDataTableInteractionV1(raw)
		return retainedDispatchEvent{dataTableInteraction: &notice}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_DISCLOSURE:
		notice, err := a.decodeDisclosureChangeNotificationV1(raw)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		if notice.Node != nil && notice.OwnerNode != nil && notice.OwnerNode.disclosureChangeHandler != nil {
			return retainedDispatchEvent{disclosureChange: &notice}, true, nil
		}
		return a.legacyDispatchValue(raw.legacy, text)
	case C.CUI_BRIDGE_PAYLOAD_COMMAND:
		notice, err := a.decodeCommandNotificationV1(raw, text)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		if handler := notice.dispatchHandler(); handler != nil {
			return retainedDispatchEvent{palette: &notice, paletteHandler: handler}, true, nil
		}
		return a.legacyDispatchValue(raw.legacy, text)
	case C.CUI_BRIDGE_PAYLOAD_TREE:
		notice, err := a.decodeTreeChangeNotificationV1(raw)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		if handler := notice.dispatchHandler(); handler != nil {
			return retainedDispatchEvent{treeChange: &notice, treeChangeHandler: handler}, true, nil
		}
		return a.legacyDispatchValue(raw.legacy, text)
	case C.CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION:
		notice, err := a.decodeTreeActivationNotificationV1(raw)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		if handler := notice.dispatchHandler(); handler != nil {
			return retainedDispatchEvent{treeActivation: &notice, treeActivateHandler: handler}, true, nil
		}
		return a.legacyDispatchValue(raw.legacy, text)
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_ACTION:
		action, err := a.decodeDialogActionNotificationV1(raw)
		return retainedDispatchEvent{action: &action}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE:
		close, err := a.decodeDialogCloseNotificationV1(raw)
		event := DialogCompletedCloseNotificationV1{
			Handle: close.Handle, Node: close.Node, Result: close.Result, Cause: &close.Cause,
			Source: close.Source, EventIndex: close.EventIndex, Frame: close.Frame, Legacy: close.Legacy,
		}
		return retainedDispatchEvent{close: &event}, err == nil, err
	case C.CUI_BRIDGE_PAYLOAD_SURFACE:
		value, _, err := a.decodeValueNotificationV1(raw, text)
		if err != nil {
			return retainedDispatchEvent{}, false, err
		}
		event := DialogCompletedCloseNotificationV1{
			Handle: value.Handle, Node: value.Node, Result: value.Surface.Result,
			Frame: value.Frame, Legacy: value.Legacy,
		}
		return retainedDispatchEvent{close: &event}, true, nil
	default:
		return retainedDispatchEvent{}, false, errors.New("unsupported typed dispatch payload")
	}
}

func (a *App) pollButtonGroupEvent(allowLargeText bool) (ButtonGroupEvent, bool, error) {
	supported, err := a.SupportsButtonGroupSelection()
	if err != nil {
		return ButtonGroupEvent{}, false, err
	}
	if !supported {
		return ButtonGroupEvent{}, false, ErrButtonGroupSelectionUnavailable
	}
	record, err := a.readButtonGroupNotificationV1(0, allowLargeText)
	if err != nil || record == nil {
		return ButtonGroupEvent{}, false, err
	}
	event, err := a.decodeButtonGroupEvent(record)
	return event, err == nil, err
}

func (a *App) decodeButtonGroupEvent(record *buttonGroupRecordV1) (ButtonGroupEvent, error) {
	notification := record.raw.notification
	change := record.raw.change
	event, err := a.legacyEvent(notification.legacy, string(record.text[:notification.text_length]))
	if err != nil {
		return ButtonGroupEvent{}, err
	}
	output := ButtonGroupEvent{Event: event}
	if change.mode == C.CUI_BRIDGE_BUTTON_GROUP_ACTION_V1 && record.count == 0 {
		return output, nil
	}
	output.Change, err = a.decodeButtonGroupChangeV1(event, notification.node_kind, record)
	if err != nil {
		return ButtonGroupEvent{}, err
	}
	return output, nil
}

type buttonGroupRecordV1 struct {
	raw                   C.cui_bridge_button_group_notification_v1
	selected              [buttonGroupMaxChildren]C.cui_bridge_node
	text                  []byte
	required, count       C.uint32_t
	previousSet, valueSet []C.cui_bridge_data_table_selection_pair_v1
}

func (a *App) readButtonGroupNotificationV1(enabled C.uint32_t, allowLargeText bool) (*buttonGroupRecordV1, error) {
	record := &buttonGroupRecordV1{}
	var err error
	if enabled&C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 != 0 {
		err = a.readCollectionNotificationV1(record, enabled, allowLargeText)
	} else {
		record.text, err = readNotificationTextV1(func(buffer []byte) (uint32, uint32, error) {
			record.required = 0
			code := C.go_button_group_poll(a.ptr, enabled, &record.raw, (*C.char)(unsafe.Pointer(&buffer[0])),
				C.uint32_t(len(buffer)), &record.required, &record.selected[0], buttonGroupMaxChildren, &record.count)
			if code != C.CUI_BRIDGE_OK && code != C.CUI_BRIDGE_EMPTY &&
				!(code == C.CUI_BRIDGE_CAPACITY && allowLargeText) {
				return 0, 0, result(code)
			}
			if record.count > buttonGroupMaxChildren {
				return 0, 0, errors.New("invalid ButtonGroup notification capacity")
			}
			return uint32(code), uint32(record.required), nil
		})
	}
	if err != nil || record.text == nil {
		return nil, err
	}
	raw := record.raw
	notification := raw.notification
	length := notification.text_length
	if raw.schema_version != 1 || raw.struct_size != C.sizeof_cui_bridge_button_group_notification_v1 ||
		notification.schema_version != 1 || notification.struct_size != C.sizeof_cui_bridge_notification_v1 ||
		length >= C.uint32_t(len(record.text)) || notification.legacy.text_length != length ||
		record.text[length] != 0 || record.count != raw.change.selected_count {
		return nil, errors.New("invalid ButtonGroup notification layout")
	}
	return record, nil
}

// readCollectionNotificationV1 retries once for both selection spans and text.
func (a *App) readCollectionNotificationV1(record *buttonGroupRecordV1, enabled C.uint32_t, allowLargeText bool) error {
	buffer := make([]byte, 4097)
	for attempt := 0; attempt < 2; attempt++ {
		var before, after C.uint32_t
		status := C.go_collection_poll(a.ptr, enabled, &record.raw,
			(*C.char)(unsafe.Pointer(&buffer[0])), C.uint32_t(len(buffer)), &record.required,
			&record.selected[0], buttonGroupMaxChildren, &record.count,
			unsafe.SliceData(record.previousSet), C.uint32_t(len(record.previousSet)),
			unsafe.SliceData(record.valueSet), C.uint32_t(len(record.valueSet)), &before, &after)
		if status == C.CUI_BRIDGE_EMPTY {
			return nil
		}
		if before > dataTableSelectionLimit || after > dataTableSelectionLimit || record.count > buttonGroupMaxChildren {
			return errors.New("invalid collection notification capacity")
		}
		if status == C.CUI_BRIDGE_OK {
			record.previousSet, record.valueSet = record.previousSet[:before], record.valueSet[:after]
			record.text = buffer
			return nil
		}
		if status != C.CUI_BRIDGE_CAPACITY || (!allowLargeText && record.required > C.uint32_t(len(buffer))) {
			return result(status)
		}
		if record.required > notificationTextLimitV1 {
			return ErrNotificationPayloadLimit
		}
		if attempt != 0 || (record.required <= C.uint32_t(len(buffer)) && before == 0 && after == 0) {
			return errors.New("inconsistent collection notification capacity")
		}
		record.previousSet = make([]C.cui_bridge_data_table_selection_pair_v1, before)
		record.valueSet = make([]C.cui_bridge_data_table_selection_pair_v1, after)
		if record.required > C.uint32_t(len(buffer)) {
			buffer = make([]byte, record.required)
		}
	}
	panic("unreachable")
}

func (a *App) decodeDataTableSelectionSetV1(record *buttonGroupRecordV1, enabled C.uint32_t) (DataTableSelectionSetNotificationV1, error) {
	raw := record.raw.notification
	text, err := decodeValueNotificationTextV1(raw, record.text, uint32(record.required), enabled)
	if err != nil {
		return DataTableSelectionSetNotificationV1{}, err
	}
	wire := C.go_selection_set_notice(&raw)
	mode := TableSelectionMode(wire.mode)
	previous := DataTableSelectionPair{uint32(wire.previous_row), uint32(wire.previous_column)}
	primary := DataTableSelectionPair{uint32(wire.row), uint32(wire.column)}
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || raw.node_kind != C.CUI_BRIDGE_DATA_TABLE ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		raw.text_length != 0 || raw.legacy.checked != 0 || raw.legacy.value != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) ||
		record.raw.change != (C.cui_bridge_button_group_change_v1{}) ||
		mode > SelectCells || wire.reserved != ([3]C.uint8_t{}) ||
		(previous != (DataTableSelectionPair{}) && !previous.valid(mode, 16)) ||
		(primary != (DataTableSelectionPair{}) && !primary.valid(mode, 16)) ||
		!validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index) {
		return DataTableSelectionSetNotificationV1{}, errors.New("invalid DataTable selection-set notification")
	}
	before := copyDataTableSelectionSet(record.previousSet)
	after := copyDataTableSelectionSet(record.valueSet)
	for _, pairs := range [][]DataTableSelectionPair{before, after} {
		for i, pair := range pairs {
			if !pair.valid(mode, 16) || (i > 0 && !pairs[i-1].before(pair)) {
				return DataTableSelectionSetNotificationV1{}, errors.New("invalid DataTable selection snapshot")
			}
		}
	}
	if previous == primary && slices.Equal(before, after) {
		return DataTableSelectionSetNotificationV1{}, errors.New("unchanged DataTable selection snapshot")
	}
	legacy := copyLegacySnapshotV1(raw.legacy, text)
	out := DataTableSelectionSetNotificationV1{
		Handle: legacy.Handle, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind),
		Frame: legacy.Frame, Legacy: legacy, Mode: mode, PreviousPrimary: previous, Primary: primary,
		Previous: before, Value: after, Source: ActivationSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		out.EventIndex = &index
	}
	return out, nil
}

func (a *App) decodeButtonGroupChangeV1(event Event, nodeKind C.uint32_t, record *buttonGroupRecordV1) (*ButtonGroupChange, error) {
	change := record.raw.change
	selected, count := &record.selected, record.count
	const sourceFlag = C.CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1
	const indexFlag = C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1
	if event.Type != int(C.CUI_BRIDGE_EVENT_CHANGE) || nodeKind != buttonGroupKind ||
		event.Node.buttonGroup == nil || change.mode == C.CUI_BRIDGE_BUTTON_GROUP_ACTION_V1 ||
		change.activated.slot == 0 || change.activated.generation == 0 ||
		change.flags & ^C.uint32_t(sourceFlag|indexFlag) != 0 ||
		(change.flags&sourceFlag != 0 && (change.source < C.CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1 ||
			change.source > C.CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1)) {
		return nil, errors.New("invalid ButtonGroup Change")
	}
	mode := ButtonGroupMode(change.mode)
	handles, buttons, err := a.decodeButtonGroupSelection(mode, selected[:], count)
	if err != nil {
		return nil, err
	}
	value := &ButtonGroupChange{Event: event, Mode: mode, SelectedHandles: handles, SelectedButtons: buttons,
		ActivatedHandle: Handle{uint32(change.activated.slot), uint32(change.activated.generation)},
		ActivatedButton: a.nodes[keyID(change.activated)]}
	if change.flags&sourceFlag != 0 {
		value.Source, value.HasSource = ButtonGroupSource(change.source), true
	}
	if change.flags&indexFlag != 0 {
		value.EventIndex, value.HasEventIndex = uint32(change.event_index), true
	}
	return value, nil
}

var interactionValueCategoriesV1 = [...]struct {
	mask     C.uint32_t
	category InteractionNotificationCategoryV1
}{
	{C.CUI_BRIDGE_VALUE_SCALAR_V1, InteractionScalarV1},
	{C.CUI_BRIDGE_VALUE_TEXT_V1, InteractionTextV1},
	{C.CUI_BRIDGE_VALUE_SELECTION_V1, InteractionSelectionV1},
	{C.CUI_BRIDGE_VALUE_ATTACHMENT_ACTION_V1, InteractionAttachmentActionV1},
	{C.CUI_BRIDGE_VALUE_DIALOG_ACTION_V1, InteractionDialogActionV1},
	{C.CUI_BRIDGE_VALUE_DIALOG_CLOSE_V1, InteractionDialogCloseV1},
	{C.CUI_BRIDGE_VALUE_COMBOBOX_V1, InteractionComboBoxChangeV1},
	{C.CUI_BRIDGE_VALUE_MENU_COMMAND_V1, InteractionMenuCommandV1},
	{C.CUI_BRIDGE_VALUE_DATE_V1, InteractionDateChangeV1},
	{C.CUI_BRIDGE_VALUE_TIME_V1, InteractionTimeChangeV1},
	{C.CUI_BRIDGE_VALUE_COLOR_RGBA_V1, InteractionColorChangeV1},
	{C.CUI_BRIDGE_VALUE_COMMAND_V1, InteractionCommandV1},
	{C.CUI_BRIDGE_VALUE_TREE_V1, InteractionTreeChangeV1},
	{C.CUI_BRIDGE_VALUE_TREE_ACTIVATION_V1, InteractionTreeActivationV1},
	{C.CUI_BRIDGE_VALUE_INPUT_SUBMIT_V1, InteractionInputSubmitV1},
	{C.CUI_BRIDGE_VALUE_DISCLOSURE_V1, InteractionDisclosureChangeV1},
	{C.CUI_BRIDGE_VALUE_DATA_TABLE_INTERACTION_V1, InteractionDataTableV1},
	{C.CUI_BRIDGE_VALUE_DATA_TABLE_GEOMETRY_V1, InteractionDataTableColumnV1},
	{C.CUI_BRIDGE_VALUE_DATA_TABLE_ROW_HEADER_V1, InteractionDataTableRowHeaderV1},
	{C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1, InteractionDataTableSelectionSetV1},
}

func (a *App) interactionNotificationMaskV1() (C.uint32_t, error) {
	if err := a.check(); err != nil {
		return 0, err
	}
	var wanted, enabled C.uint32_t
	for _, category := range interactionValueCategoriesV1 {
		wanted |= category.mask
	}
	wanted &^= C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1
	code := C.go_interaction_value_categories(wanted, &enabled)
	if code == C.CUI_BRIDGE_OK && C.go_table_selection_capture_supported(enabled) != 0 {
		enabled |= C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1
	}
	return enabled, result(code)
}

func (a *App) requirePickerCallbacks(requested pickerCallbackMask) error {
	if requested == 0 {
		return nil
	}
	enabled, err := a.interactionNotificationMaskV1()
	if err != nil {
		return err
	}
	missing := requested &^ pickerCallbackMask(enabled)
	for _, category := range interactionValueCategoriesV1 {
		if missing&pickerCallbackMask(category.mask) != 0 {
			return fmt.Errorf("%w: %s", ErrPickerCallbacksUnavailable, category.category)
		}
	}
	return nil
}

func hasInteractionGroupV1() bool {
	return C.go_button_group_versions()&C.CUI_BRIDGE_BUTTON_GROUP_SELECTION_V1 != 0
}

// InteractionNotificationCategoriesV1 lists the optional categories this
// provider can deliver. An empty list still allows ordinary records. An
// incompatible provider returns an error without consuming queued records.
func (a *App) InteractionNotificationCategoriesV1() ([]InteractionNotificationCategoryV1, error) {
	enabled, err := a.interactionNotificationMaskV1()
	if err != nil {
		return nil, err
	}
	categories := make([]InteractionNotificationCategoryV1, 0, len(interactionValueCategoriesV1)+1)
	for _, category := range interactionValueCategoriesV1 {
		if enabled&category.mask != 0 {
			categories = append(categories, category.category)
		}
	}
	if hasInteractionGroupV1() {
		categories = append(categories, InteractionButtonGroupChangeV1)
	}
	return categories, nil
}

// PollInteractionNotificationV1 consumes one snapshot after Step. It uses the
// same FIFO as Dispatch and the other polls and never calls a handler.
func (a *App) PollInteractionNotificationV1() (InteractionNotificationV1, bool, error) {
	enabled, err := a.interactionNotificationMaskV1()
	if err != nil {
		return InteractionNotificationV1{}, false, err
	}
	if !hasInteractionGroupV1() && enabled&C.CUI_BRIDGE_COLLECTION_DATA_TABLE_SET_V1 == 0 {
		raw, text, present, err := a.readValueNotificationMaskedV1(enabled, 0, 1, true)
		if !present || err != nil {
			return InteractionNotificationV1{}, false, err
		}
		return a.decodeInteractionValueV1(raw, text)
	}
	record, err := a.readButtonGroupNotificationV1(enabled, true)
	if record == nil || err != nil {
		return InteractionNotificationV1{}, false, err
	}
	raw := record.raw.notification
	if raw.payload_kind == C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_SET {
		notice, err := a.decodeDataTableSelectionSetV1(record, enabled)
		return InteractionNotificationV1{DataTableSelectionSet: &notice}, err == nil, err
	}
	text, err := decodeValueNotificationTextV1(raw, record.text, uint32(record.required), enabled)
	if err != nil {
		return InteractionNotificationV1{}, false, err
	}
	if record.raw.change.mode == 0 {
		if record.raw.change != (C.cui_bridge_button_group_change_v1{}) {
			return InteractionNotificationV1{}, false, errors.New("invalid empty ButtonGroup change")
		}
		return a.decodeInteractionValueV1(raw, text)
	}
	change, err := a.decodeInteractionButtonGroupV1(record)
	if err != nil {
		return InteractionNotificationV1{}, false, err
	}
	return InteractionNotificationV1{ButtonGroupChange: &change}, true, nil
}

func (a *App) decodeInteractionButtonGroupV1(record *buttonGroupRecordV1) (ButtonGroupNotificationV1, error) {
	raw, change := record.raw.notification, record.raw.change
	expected := C.cui_bridge_node{}
	if change.mode == C.CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 {
		expected = change.activated
	}
	if raw.payload_kind != C.CUI_BRIDGE_PAYLOAD_LEGACY || raw.node.slot == 0 ||
		raw.node.generation == 0 || raw.frame_sequence == 0 || raw.text_length != 0 ||
		raw.legacy.checked != 0 || raw.legacy.value != C.double(record.count) ||
		raw.legacy.selected != expected ||
		(change.mode == C.CUI_BRIDGE_BUTTON_GROUP_SINGLE_V1 && (record.count != 1 || record.selected[0] != expected)) ||
		!validActivationEvidenceV1(change.source, change.flags, change.event_index) {
		return ButtonGroupNotificationV1{}, errors.New("invalid ButtonGroup interaction")
	}
	event, err := a.legacyEvent(raw.legacy, "")
	if err != nil {
		return ButtonGroupNotificationV1{}, err
	}
	value, err := a.decodeButtonGroupChangeV1(event, raw.node_kind, record)
	if err != nil {
		return ButtonGroupNotificationV1{}, err
	}
	legacy := copyLegacySnapshotV1(raw.legacy, "")
	return ButtonGroupNotificationV1{Handle: legacy.Handle, Legacy: legacy, ButtonGroupChange: *value}, nil
}

func (a *App) decodeInteractionValueV1(raw C.cui_bridge_notification_v1, text string) (InteractionNotificationV1, bool, error) {
	var notice InteractionNotificationV1
	var err error
	switch raw.payload_kind {
	case C.CUI_BRIDGE_PAYLOAD_ATTACHMENT_ACTION:
		var value AttachmentActionNotificationV1
		value, err = decodeAttachmentAction(raw, C.go_notification_attachment(&raw), a.nodes[keyID(raw.node)])
		notice.AttachmentAction = &value
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_ROW_HEADER:
		var value DataTableRowHeaderNotificationV1
		value, err = a.decodeDataTableRowHeaderV1(raw)
		notice.DataTableRowHeader = &value
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_GEOMETRY:
		var value DataTableColumnNotificationV1
		value, err = a.decodeDataTableColumnV1(raw)
		notice.DataTableColumn = &value
	case C.CUI_BRIDGE_PAYLOAD_DATA_TABLE_INTERACTION:
		var value DataTableInteractionNotificationV1
		value, err = a.decodeDataTableInteractionV1(raw)
		notice.DataTableInteraction = &value
	case C.CUI_BRIDGE_PAYLOAD_DISCLOSURE:
		var value DisclosureChangeNotificationV1
		value, err = a.decodeDisclosureChangeNotificationV1(raw)
		notice.DisclosureChange = &value
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_ACTION:
		var value DialogActionNotificationV1
		value, err = a.decodeDialogActionNotificationV1(raw)
		notice.DialogAction = &value
	case C.CUI_BRIDGE_PAYLOAD_DIALOG_CLOSE:
		var value DialogCloseNotificationV1
		value, err = a.decodeDialogCloseNotificationV1(raw)
		notice.DialogClose = &value
	case C.CUI_BRIDGE_PAYLOAD_COMBOBOX:
		var value ComboBoxChangeNotificationV1
		value, err = a.decodeComboBoxChangeNotificationV1(raw, text)
		notice.ComboBoxChange = &value
	case C.CUI_BRIDGE_PAYLOAD_MENU_COMMAND:
		var value MenuCommandNotificationV1
		value, err = a.decodeMenuCommandNotificationV1(raw, text)
		notice.MenuCommand = &value
	case C.CUI_BRIDGE_PAYLOAD_DATE, C.CUI_BRIDGE_PAYLOAD_TIME, C.CUI_BRIDGE_PAYLOAD_COLOR_RGBA:
		return a.decodePickerNotificationV1(raw, text)
	case C.CUI_BRIDGE_PAYLOAD_COMMAND:
		var value CommandNotificationV1
		value, err = a.decodeCommandNotificationV1(raw, text)
		notice.Command = &value
	case C.CUI_BRIDGE_PAYLOAD_TREE:
		var value TreeChangeNotificationV1
		value, err = a.decodeTreeChangeNotificationV1(raw)
		notice.TreeChange = &value
	case C.CUI_BRIDGE_PAYLOAD_TREE_ACTIVATION:
		var value TreeActivationNotificationV1
		value, err = a.decodeTreeActivationNotificationV1(raw)
		notice.TreeActivation = &value
	case C.CUI_BRIDGE_PAYLOAD_INPUT_SUBMIT:
		var value InputSubmitNotificationV1
		value, err = a.decodeInputSubmit(raw, text)
		notice.InputSubmit = &value
	default:
		value, present, err := a.decodeValueNotificationV1(raw, text)
		if !present || err != nil {
			return InteractionNotificationV1{}, false, err
		}
		notice.Value = &value
	}
	if err != nil {
		return InteractionNotificationV1{}, false, err
	}
	return notice, true, nil
}

func (a *App) decodeInputSubmit(raw C.cui_bridge_notification_v1, text string) (InputSubmitNotificationV1, error) {
	wire := C.go_notification_input_submit(&raw)
	const hasText = C.CUI_BRIDGE_INPUT_SUBMIT_HAS_TEXT_V1
	const hasIndex = C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1
	const modifiers = ModShift | ModCtrl | ModAlt | ModMeta
	if raw.kind != C.CUI_BRIDGE_NOTIFY_SUBMIT ||
		(raw.node_kind != C.CUI_BRIDGE_INPUT && raw.node_kind != C.CUI_BRIDGE_INPUT_GROUP) ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		raw.legacy.checked != 0 || raw.legacy.value != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) || raw.text_length > 4096 ||
		(wire.source != 0 && wire.source != C.CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1) ||
		!validActivationEvidenceV1(wire.source, wire.flags&^hasText, wire.event_index) ||
		wire.modifiers&^C.uint32_t(modifiers) != 0 ||
		(wire.flags&hasIndex == 0 && wire.modifiers != 0) ||
		(wire.flags&hasText == 0 && raw.text_length != 0) {
		return InputSubmitNotificationV1{}, errors.New("invalid Input submit notification")
	}
	notice := InputSubmitNotificationV1{
		Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)},
		Node:   a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind), Frame: uint64(raw.frame_sequence),
		Legacy: copyLegacySnapshotV1(raw.legacy, text), Source: ActivationSourceV1(wire.source),
	}
	if wire.flags&hasText != 0 {
		notice.Text = &text
	}
	if wire.flags&hasIndex != 0 {
		index, modifiers := uint32(wire.event_index), uint32(wire.modifiers)
		notice.EventIndex, notice.Modifiers = &index, &modifiers
	}
	return notice, nil
}

func (a *App) decodeCommandNotificationV1(raw C.cui_bridge_notification_v1, text string) (CommandNotificationV1, error) {
	wire := C.go_notification_command(&raw)
	related, selected := wire.related, raw.legacy.selected
	if raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		raw.legacy.checked != 0 || (related.slot == 0) != (related.generation == 0) ||
		(selected.slot == 0) != (selected.generation == 0) || related == raw.node {
		return CommandNotificationV1{}, errors.New("invalid Command notification")
	}

	reason := CommandReasonV1(wire.reason)
	var query *string
	switch reason {
	case CommandQueryV1, CommandSelectionV1:
		if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || raw.node_kind != C.CUI_BRIDGE_COMMAND ||
			raw.text_length > 4096 || (reason == CommandSelectionV1 &&
			(related.slot == 0 || related != selected || raw.legacy.value != C.double(related.slot))) {
			return CommandNotificationV1{}, errors.New("invalid Command change notification")
		}
		query = &text
	case CommandActivateV1:
		if raw.kind != C.CUI_BRIDGE_NOTIFY_ACTIVATE || raw.node_kind != C.CUI_BRIDGE_ITEM ||
			related.slot == 0 || raw.text_length != 0 || selected.slot != 0 || raw.legacy.value != 0 {
			return CommandNotificationV1{}, errors.New("invalid Command activation notification")
		}
	default:
		return CommandNotificationV1{}, errors.New("invalid Command notification reason")
	}

	validEvidence := validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index)
	if wire.source == C.CUI_BRIDGE_COMMAND_SOURCE_PROGRAMMATIC_V1 {
		validEvidence = reason != CommandActivateV1 && wire.flags == C.CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 && wire.event_index == 0
	}
	if !validEvidence {
		return CommandNotificationV1{}, errors.New("invalid Command notification evidence")
	}
	n := CommandNotificationV1{
		Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)}, Node: a.nodes[keyID(raw.node)],
		NodeKind: uint32(raw.node_kind), Frame: uint64(raw.frame_sequence),
		Legacy: copyLegacySnapshotV1(raw.legacy, text), Reason: reason, Query: query,
		RelatedHandle: Handle{uint32(related.slot), uint32(related.generation)},
		RelatedNode:   a.nodes[keyID(related)], Source: CommandSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		n.EventIndex = &index
	}
	return n, nil
}

func (a *App) decodeTreeChangeNotificationV1(raw C.cui_bridge_notification_v1) (TreeChangeNotificationV1, error) {
	wire := C.go_notification_tree(&raw)
	related, selected := wire.related, raw.legacy.selected
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || raw.node.slot == 0 || raw.node.generation == 0 ||
		raw.frame_sequence == 0 || raw.text_length != 0 || (related.slot == 0) != (related.generation == 0) ||
		related == raw.node || !validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index) {
		return TreeChangeNotificationV1{}, errors.New("invalid Tree notification")
	}
	legacy := copyLegacySnapshotV1(raw.legacy, "")
	n := TreeChangeNotificationV1{
		Handle: legacy.Handle, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind),
		Frame: uint64(raw.frame_sequence), Legacy: legacy, Source: ActivationSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		n.EventIndex = &index
	}
	switch wire.reason {
	case C.CUI_BRIDGE_TREE_SELECTION_V1:
		if raw.node_kind != C.CUI_BRIDGE_TREE || selected.slot == 0 || selected.generation == 0 ||
			selected == related || selected == raw.node || raw.legacy.checked != 0 ||
			raw.legacy.value != C.double(selected.slot) {
			return TreeChangeNotificationV1{}, errors.New("invalid Tree selection notification")
		}
		n.Selection = &TreeSelectionChangeV1{
			PreviousHandle: Handle{uint32(related.slot), uint32(related.generation)},
			PreviousNode:   a.nodes[keyID(related)], SelectedHandle: legacy.SelectedHandle,
			SelectedNode: a.nodes[keyID(selected)],
		}
	case C.CUI_BRIDGE_TREE_EXPANSION_V1:
		if raw.node_kind != C.CUI_BRIDGE_ITEM || related.slot == 0 || selected != (C.cui_bridge_node{}) ||
			raw.legacy.value != 0 || raw.legacy.checked > 1 {
			return TreeChangeNotificationV1{}, errors.New("invalid Tree expansion notification")
		}
		n.Expansion = &TreeExpansionChangeV1{
			TreeHandle: Handle{uint32(related.slot), uint32(related.generation)},
			TreeNode:   a.nodes[keyID(related)], Expanded: raw.legacy.checked == 1,
		}
	default:
		return TreeChangeNotificationV1{}, errors.New("invalid Tree notification reason")
	}
	return n, nil
}

func (a *App) decodeTreeActivationNotificationV1(raw C.cui_bridge_notification_v1) (TreeActivationNotificationV1, error) {
	wire := C.go_notification_tree_activation(&raw)
	tree := wire.tree
	if raw.kind != C.CUI_BRIDGE_NOTIFY_ACTIVATE || raw.node_kind != C.CUI_BRIDGE_ITEM ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		tree.slot == 0 || tree.generation == 0 || tree == raw.node ||
		raw.text_length != 0 || raw.legacy.checked != 0 || raw.legacy.value != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) ||
		!validActivationEvidenceV1(wire.source, wire.flags, wire.event_index) {
		return TreeActivationNotificationV1{}, errors.New("invalid Tree activation notification")
	}
	legacy := copyLegacySnapshotV1(raw.legacy, "")
	n := TreeActivationNotificationV1{
		Handle: legacy.Handle, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind),
		Frame: uint64(raw.frame_sequence), Legacy: legacy, Source: ActivationSourceV1(wire.source),
		TreeHandle: Handle{uint32(tree.slot), uint32(tree.generation)}, TreeNode: a.nodes[keyID(tree)],
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		n.EventIndex = &index
	}
	return n, nil
}

func (a *App) decodeDataTableRowHeaderV1(raw C.cui_bridge_notification_v1) (DataTableRowHeaderNotificationV1, error) {
	wire := C.go_notification_row_header(&raw)
	activate := wire.reason == C.CUI_BRIDGE_DATA_TABLE_ROW_HEADER_ACTIVATE_V1 &&
		raw.kind == C.CUI_BRIDGE_NOTIFY_ACTIVATE
	context := wire.reason == C.CUI_BRIDGE_DATA_TABLE_ROW_HEADER_CONTEXT_V1 &&
		raw.kind == C.CUI_BRIDGE_NOTIFY_REQUEST &&
		(wire.source == 0 || wire.source == C.CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1)
	if (!activate && !context) || raw.node_kind != C.CUI_BRIDGE_DATA_TABLE ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		raw.text_length != 0 || raw.legacy.checked != 0 || raw.legacy.value != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) || wire.row == 0 || wire.reserved != 0 ||
		!validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index) {
		return DataTableRowHeaderNotificationV1{}, errors.New("invalid DataTable row-header notification")
	}
	legacy := copyLegacySnapshotV1(raw.legacy, "")
	notice := DataTableRowHeaderNotificationV1{
		Handle: legacy.Handle, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind),
		Frame: legacy.Frame, Legacy: legacy, RowKey: uint32(wire.row),
		Reason: DataTableRowHeaderReasonV1(wire.reason), Source: ActivationSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		notice.EventIndex = &index
	}
	return notice, nil
}

func (a *App) decodeDataTableColumnV1(raw C.cui_bridge_notification_v1) (DataTableColumnNotificationV1, error) {
	wire := C.go_notification_data_table_geometry(&raw)
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || raw.node_kind != C.CUI_BRIDGE_DATA_TABLE ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		raw.text_length != 0 || raw.legacy.checked != 0 || raw.legacy.value != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) || wire.column == 0 || wire.column > 16 ||
		wire.source == C.CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1 ||
		!validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index) {
		return DataTableColumnNotificationV1{}, errors.New("invalid DataTable column notification")
	}
	legacy := copyLegacySnapshotV1(raw.legacy, "")
	notice := DataTableColumnNotificationV1{
		Handle: legacy.Handle, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind),
		Frame: legacy.Frame, Legacy: legacy, Column: uint8(wire.column), Source: ActivationSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		notice.EventIndex = &index
	}
	switch wire.reason {
	case C.CUI_BRIDGE_DATA_TABLE_COLUMN_WIDTH_V1:
		previous, width := float32(wire.previous_width), float32(wire.width)
		if previous != width && previous >= 16 && previous <= 65536 && width >= 16 && width <= 65536 {
			notice.Width = &DataTableColumnWidthV1{PreviousWidth: previous, Width: width}
			return notice, nil
		}
	case C.CUI_BRIDGE_DATA_TABLE_COLUMN_MOVE_V1:
		previous, index := uint32(wire.previous_index), uint32(wire.index)
		if previous != index && max(previous, index) < 16 {
			notice.Move = &DataTableColumnMoveV1{PreviousIndex: previous, Index: index}
			return notice, nil
		}
	}
	return DataTableColumnNotificationV1{}, errors.New("invalid DataTable column change")
}

func (a *App) decodeDataTableInteractionV1(raw C.cui_bridge_notification_v1) (DataTableInteractionNotificationV1, error) {
	const maxColumns = 16 // Retained DataTable V1 column capacity.
	wire := C.go_notification_data_table_interaction(&raw)
	if raw.node_kind != C.CUI_BRIDGE_DATA_TABLE || raw.node.slot == 0 || raw.node.generation == 0 ||
		raw.frame_sequence == 0 || raw.text_length != 0 || raw.legacy.checked != 0 ||
		raw.legacy.value != 0 || raw.legacy.selected != (C.cui_bridge_node{}) ||
		wire.reserved != 0 || wire.value_reserved != 0 || wire.column > maxColumns ||
		wire.previous_column > maxColumns ||
		!validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index) {
		return DataTableInteractionNotificationV1{}, errors.New("invalid DataTable interaction notification")
	}
	legacy := copyLegacySnapshotV1(raw.legacy, "")
	notice := DataTableInteractionNotificationV1{
		Handle: legacy.Handle, Node: a.nodes[keyID(raw.node)], NodeKind: uint32(raw.node_kind),
		Frame: legacy.Frame, Legacy: legacy, Source: ActivationSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		notice.EventIndex = &index
	}
	switch wire.reason {
	case C.CUI_BRIDGE_DATA_TABLE_SELECTION_V1:
		if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || TableSelectionMode(wire.mode) > SelectCells {
			return DataTableInteractionNotificationV1{}, errors.New("invalid DataTable selection notification")
		}
		notice.Selection = &DataTableSelectionChangeV1{
			PreviousRowKey: uint32(wire.previous_row), RowKey: uint32(wire.row),
			PreviousColumn: uint8(wire.previous_column), Column: uint8(wire.column),
			Mode: TableSelectionMode(wire.mode),
		}
	case C.CUI_BRIDGE_DATA_TABLE_SORT_V1:
		previous, direction := DataTableSortDirectionV1(wire.previous_direction), DataTableSortDirectionV1(wire.direction)
		if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || wire.column == 0 ||
			previous > DataTableSortDescendingV1 || direction > DataTableSortDescendingV1 {
			return DataTableInteractionNotificationV1{}, errors.New("invalid DataTable sort notification")
		}
		notice.Sort = &DataTableSortChangeV1{
			PreviousColumn: uint8(wire.previous_column), Column: uint8(wire.column),
			PreviousDirection: previous, Direction: direction,
		}
	case C.CUI_BRIDGE_DATA_TABLE_ACTIVATE_V1:
		if raw.kind != C.CUI_BRIDGE_NOTIFY_ACTIVATE || wire.area != C.CUI_BRIDGE_DATA_TABLE_CELL_V1 ||
			wire.row == 0 || wire.column == 0 {
			return DataTableInteractionNotificationV1{}, errors.New("invalid DataTable activation notification")
		}
		notice.Activation = &DataTableCellActivationV1{RowKey: uint32(wire.row), Column: uint8(wire.column)}
	case C.CUI_BRIDGE_DATA_TABLE_CONTEXT_V1:
		cell := wire.area == C.CUI_BRIDGE_DATA_TABLE_CELL_V1
		if raw.kind != C.CUI_BRIDGE_NOTIFY_REQUEST || wire.column == 0 ||
			(!cell && wire.area != C.CUI_BRIDGE_DATA_TABLE_COLUMN_HEADER_V1) || (wire.row != 0) != cell {
			return DataTableInteractionNotificationV1{}, errors.New("invalid DataTable context request")
		}
		notice.Context = &DataTableContextRequestV1{
			RowKey: uint32(wire.row), Column: uint8(wire.column), Area: DataTableContextAreaV1(wire.area),
		}
	default:
		return DataTableInteractionNotificationV1{}, errors.New("unknown DataTable interaction")
	}
	return notice, nil
}

func (a *App) decodeDisclosureChangeNotificationV1(raw C.cui_bridge_notification_v1) (DisclosureChangeNotificationV1, error) {
	wire := C.go_notification_disclosure(&raw)
	standalone := wire.owner == raw.node
	originKind, ownerKind := C.uint32_t(C.CUI_BRIDGE_ITEM), C.CUI_BRIDGE_ACCORDION
	if standalone {
		originKind, ownerKind = C.CUI_BRIDGE_COLLAPSIBLE, C.CUI_BRIDGE_COLLAPSIBLE
	}
	node, owner := a.nodes[keyID(raw.node)], a.nodes[keyID(wire.owner)]
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || raw.node_kind != originKind ||
		raw.node.slot == 0 || raw.node.generation == 0 || raw.frame_sequence == 0 ||
		wire.owner.slot == 0 || wire.owner.generation == 0 || raw.text_length != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) || wire.previous > 1 || wire.expanded > 1 ||
		raw.legacy.checked != C.uint32_t(wire.expanded) || (!standalone && wire.previous == wire.expanded) ||
		(owner != nil && owner.kind != ownerKind) ||
		!validActivationEvidenceV1(C.uint32_t(wire.source), C.uint32_t(wire.flags), wire.event_index) {
		return DisclosureChangeNotificationV1{}, errors.New("invalid disclosure change notification")
	}
	legacy := copyLegacySnapshotV1(raw.legacy, "")
	notice := DisclosureChangeNotificationV1{
		Handle: legacy.Handle, Node: node, NodeKind: uint32(raw.node_kind), Frame: legacy.Frame, Legacy: legacy,
		OwnerHandle: Handle{uint32(wire.owner.slot), uint32(wire.owner.generation)}, OwnerNode: owner,
		Previous: wire.previous == 1, Expanded: wire.expanded == 1, Source: ActivationSourceV1(wire.source),
	}
	if wire.flags&C.CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1 != 0 {
		index := uint32(wire.event_index)
		notice.EventIndex = &index
	}
	return notice, nil
}

func (a *App) decodePickerNotificationV1(raw C.cui_bridge_notification_v1, text string) (InteractionNotificationV1, bool, error) {
	if raw.kind != C.CUI_BRIDGE_NOTIFY_CHANGE || raw.node.slot == 0 ||
		raw.node.generation == 0 || raw.frame_sequence == 0 || raw.legacy.checked != 0 ||
		raw.legacy.selected != (C.cui_bridge_node{}) {
		return InteractionNotificationV1{}, false, errors.New("invalid picker notification identity")
	}
	metadata := PickerNotificationMetadataV1{
		Handle: Handle{uint32(raw.node.slot), uint32(raw.node.generation)}, Node: a.nodes[keyID(raw.node)],
		NodeKind: uint32(raw.node_kind), Frame: uint64(raw.frame_sequence),
		Legacy: copyLegacySnapshotV1(raw.legacy, text),
	}
	switch raw.payload_kind {
	case C.CUI_BRIDGE_PAYLOAD_DATE:
		wire := C.go_notification_date(&raw)
		date := Date{int32(wire.year), int32(wire.month), int32(wire.day)}
		if (raw.node_kind != C.CUI_BRIDGE_CALENDAR && raw.node_kind != C.CUI_BRIDGE_DATE_PICKER) ||
			!validDate(date) || raw.legacy.value != C.double(date.Year*10000+date.Month*100+date.Day) {
			return InteractionNotificationV1{}, false, errors.New("invalid Date change notification")
		}
		value := DateChangeNotificationV1{PickerNotificationMetadataV1: metadata, Date: date}
		return InteractionNotificationV1{DateChange: &value}, true, nil
	case C.CUI_BRIDGE_PAYLOAD_TIME:
		wire := C.go_notification_time(&raw)
		if raw.node_kind != C.CUI_BRIDGE_TIME_FIELD || wire.hour > 23 || wire.minute > 59 || wire.second > 59 {
			return InteractionNotificationV1{}, false, errors.New("invalid Time change notification")
		}
		value := TimeChangeNotificationV1{PickerNotificationMetadataV1: metadata,
			Time: Time{uint32(wire.hour), uint32(wire.minute), uint32(wire.second)}}
		return InteractionNotificationV1{TimeChange: &value}, true, nil
	case C.CUI_BRIDGE_PAYLOAD_COLOR_RGBA:
		color := C.go_notification_color(&raw)
		if raw.node_kind != C.CUI_BRIDGE_COLOR_PICKER || raw.legacy.value != C.double(color) {
			return InteractionNotificationV1{}, false, errors.New("invalid Color change notification")
		}
		value := ColorChangeNotificationV1{PickerNotificationMetadataV1: metadata, RGBA: uint32(color)}
		return InteractionNotificationV1{ColorChange: &value}, true, nil
	default:
		return InteractionNotificationV1{}, false, errors.New("unknown picker notification payload")
	}
}
