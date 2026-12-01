/* SPDX-License-Identifier: MIT */
#define CUI_BRIDGE_BUILD 1
#include "../../src/bridge/cui_bridge.c"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node group, picker, neighbor, card;
    cui_id trigger;
} picker_fixture;

static const uint32_t color_mask =
    CUI_BRIDGE_VALUE_COLOR_RGBA_V1 | CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1;

static picker_fixture setup_root(uint32_t capacity, int width, int height, cui_bridge_node *root) {
    picker_fixture f = {0};
    cui_bridge_status status;
    f.app = cui_bridge_create(&(cui_bridge_options){.struct_size = sizeof(cui_bridge_options),
                                                    .abi_version = CUI_BRIDGE_ABI_VERSION,
                                                    .width = width,
                                                    .height = height,
                                                    .max_events = capacity},
                              &status);
    assert(f.app && status == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", root) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, *root, CUI_BRIDGE_BUTTON, "Save", &f.neighbor) ==
           CUI_BRIDGE_OK);
    return f;
}

static picker_fixture setup_with_notification(uint32_t capacity, bool notification) {
    cui_bridge_node root;
    picker_fixture f =
        setup_root(capacity, notification ? 210 : 460, notification ? 500 : 460, &root);
    cui_bridge_node parent = root;
    if (notification) {
        assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_NOTIFICATION, "card", &f.card) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_set_text(f.app, f.card, "Choose an accent") == CUI_BRIDGE_OK);
        assert(cui_bridge_notification_slot_create_v1(f.app, f.card,
                                                      CUI_BRIDGE_NOTIFICATION_BODY_V1, "body",
                                                      &parent) == CUI_BRIDGE_OK);
        assert(cui_bridge_set_open(f.app, f.card, 1) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_node_create(f.app, parent, CUI_BRIDGE_COLLAPSIBLE, "Appearance", &f.group) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_checked(f.app, f.group, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, f.group, CUI_BRIDGE_COLOR_PICKER, "accent", &f.picker) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(f.app, f.picker, "Accent color") == CUI_BRIDGE_OK);
    f.trigger = f.app->nodes[f.picker.slot].id;
    return f;
}

static picker_fixture setup(uint32_t capacity) {
    return setup_with_notification(capacity, false);
}

static void step(picker_fixture *f) {
    assert(cui_bridge_step(f->app, .016f) == CUI_BRIDGE_OK);
}

static const cui_semantic *semantic(picker_fixture *f, cui_role role, const char *name) {
    size_t count;
    size_t length = strlen(name);
    const cui_semantic *items = cui_semantics(f->app->ui, &count);
    for (size_t i = 0; i < count; ++i)
        if (items[i].role == role && items[i].name.length == length &&
            !memcmp(items[i].name.data, name, length))
            return &items[i];
    return NULL;
}

static void click(picker_fixture *f, cui_id id) {
    cui_rect b = cui_bounds(f->app->ui, id);
    assert(b.w > 0 && b.h > 0);
    float x = b.x + b.w / 2, y = b.y + b.h / 2;
    assert(cui_bridge_queue_pointer(f->app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(f->app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void key(picker_fixture *f, cui_bridge_key key, unsigned mods) {
    assert(cui_bridge_queue_key(f->app, CUI_BRIDGE_KEY_DOWN, key, mods, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_key(f->app, CUI_BRIDGE_KEY_UP, key, mods, 0) == CUI_BRIDGE_OK);
}

static void activate(picker_fixture *f, cui_id id) {
    assert(cui_queue_event(f->app->ui,
                           (cui_event){.type = CUI_EVENT_ACCESSIBILITY_ACTION,
                                       .accessibility_target = id,
                                       .accessibility_action = CUI_ACCESSIBILITY_ACTIVATE}));
}

static void configure(picker_fixture *f, bool capture) {
    const cui_bridge_color_picker_popup_config_v1 config = {
        .struct_size = sizeof config,
        .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_HSLA_V1 |
                 (capture ? CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1 : 0),
        .palette_count = 2,
        .palette_rgba = {UINT32_C(0x008866ff), UINT32_C(0x9e63f680)}};
    assert(cui_bridge_color_picker_set_popup_v1(f->app, f->picker, &config) == CUI_BRIDGE_OK);
    /* The editor and swatches survive the lifetime of the stack config. */
}

static uint32_t color(picker_fixture *f) {
    uint32_t rgba;
    assert(cui_bridge_get_color_rgba(f->app, f->picker, &rgba) == CUI_BRIDGE_OK);
    return rgba;
}

static void empty(picker_fixture *f) {
    char text[16];
    uint32_t required;
    cui_bridge_notification_v1 event;
    assert(cui_bridge_poll_value_notification_v1(f->app, sizeof event, color_mask, &event, text,
                                                 sizeof text, &required) == CUI_BRIDGE_EMPTY);
}

static cui_bridge_notification_v1 take(picker_fixture *f, uint32_t kind, uint32_t payload,
                                       const char *expected) {
    char text[16];
    uint32_t required;
    cui_bridge_notification_v1 event;
    assert(cui_bridge_poll_value_notification_v1(f->app, sizeof event, color_mask, &event, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.kind == kind && event.payload_kind == payload &&
           event.node.slot == f->picker.slot && event.node.generation == f->picker.generation &&
           event.node_kind == CUI_BRIDGE_COLOR_PICKER &&
           event.flags == CUI_BRIDGE_NOTIFY_HAS_FRAME && event.frame_sequence != 0);
    assert(text[0] == expected[0] && !strcmp(text, expected) && required == strlen(expected) + 1);
    return event;
}

static cui_bridge_color_picker_popup_notice_v1 notice(picker_fixture *f, uint32_t kind,
                                                      uint8_t reason, bool open, uint8_t source,
                                                      uint32_t event_index) {
    cui_bridge_notification_v1 event = take(f, kind, CUI_BRIDGE_PAYLOAD_COLOR_PICKER_POPUP, "");
    assert(event.legacy.type == (kind == CUI_BRIDGE_NOTIFY_COMMIT ? CUI_BRIDGE_EVENT_COMMIT
                                                                  : CUI_BRIDGE_EVENT_LIFECYCLE));
    cui_bridge_color_picker_popup_notice_v1 item = event.payload.color_picker_popup;
    assert(item.reason == reason && item.open == open && item.source == source &&
           item.flags ==
               (CUI_BRIDGE_ACTIVATION_HAS_SOURCE_V1 | CUI_BRIDGE_ACTIVATION_HAS_INDEX_V1) &&
           item.event_index == event_index);
    return item;
}

static void open_a11y(picker_fixture *f) {
    activate(f, f->trigger);
    step(f);
    notice(f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1, true,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    const cui_semantic *textbox = semantic(f, CUI_ROLE_TEXTBOX, "Hex color");
    assert(textbox && cui_focused(f->app->ui) == textbox->id);
}

static void queue_hex(picker_fixture *f, const char *text) {
    key(f, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL);
    assert(cui_bridge_queue_text(f->app, text) == CUI_BRIDGE_OK);
    key(f, CUI_BRIDGE_KEY_ENTER, 0);
}

static void replace_hex(picker_fixture *f, const char *text) {
    queue_hex(f, text);
    step(f);
}

static void observed_colors(void) {
    picker_fixture f = setup(16);
    const uint32_t initial = UINT32_C(0x008866ff);
    const uint32_t purple = UINT32_C(0x9e63f680);
    assert(cui_bridge_set_color_rgba(f.app, f.picker, initial) == CUI_BRIDGE_OK);
    step(&f);
    cui_bridge_rect inline_part;
    assert(cui_bridge_color_part_bounds(f.app, f.picker, 3, &inline_part) == CUI_BRIDGE_OK);

    configure(&f, true);
    const cui_bridge_color_picker_popup_config_v1 bad = {
        .struct_size = sizeof bad, .palette_count = CUI_BRIDGE_COLOR_PICKER_PALETTE_LIMIT_V1 + 1};
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, &bad) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.neighbor, NULL) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_color_part_bounds(f.app, f.picker, 3, &inline_part) ==
           CUI_BRIDGE_INVALID_STATE);
    assert(cui_bridge_set_design_size(f.app, f.picker, CUI_BRIDGE_SIZE_SM) == CUI_BRIDGE_OK);
    step(&f);
    empty(&f);

    click(&f, f.trigger);
    step(&f);
    cui_bridge_notification_v1 held;
    uint32_t need = 0;
    assert(cui_bridge_poll_value_notification_v1(f.app, sizeof held, color_mask, &held, NULL, 0,
                                                 &need) == CUI_BRIDGE_CAPACITY &&
           need == 1);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1, true,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    const cui_semantic *purple_swatch = semantic(&f, CUI_ROLE_RADIO, "#9E63F680");
    assert(purple_swatch);
    activate(&f, purple_swatch->id);
    step(&f);
    assert(color(&f) == purple && cui_focused(f.app->ui) == f.trigger);
    /* Later model writes cannot change queued values. */
    assert(cui_bridge_set_color_rgba(f.app, f.picker, initial) == CUI_BRIDGE_OK);
    assert(take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#9E63F680")
               .payload.color_rgba == purple);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    cui_bridge_color_picker_popup_notice_v1 committed =
        notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(committed.previous_rgba == initial && committed.rgba == purple &&
           committed.swatch_index == 1);
    empty(&f);

    open_a11y(&f);
    replace_hex(&f, "#00");
    assert(color(&f) == initial && semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    empty(&f);
    replace_hex(&f, "#008866");
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_HEX_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 3);
    committed = notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_HEX_V1, false,
                       CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 3);
    assert(committed.previous_rgba == initial && committed.rgba == initial &&
           !committed.swatch_index);
    empty(&f);

    open_a11y(&f);
    const cui_semantic *tab = semantic(&f, CUI_ROLE_TAB, "HSLA");
    assert(tab);
    activate(&f, tab->id);
    step(&f);
    const cui_semantic *alpha = semantic(&f, CUI_ROLE_SLIDER, "Alpha");
    const cui_accessibility_set_value_v1 numeric = {1, 0, .42};
    assert(alpha &&
           cui_queue_accessibility_set_value_v1(f.app->ui, alpha->id, sizeof numeric, &numeric));
    step(&f);
    assert(color(&f) == UINT32_C(0x0088666b));
    assert(take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#0088666B")
               .payload.color_rgba == color(&f));
    empty(&f);
    key(&f, CUI_BRIDGE_KEY_ESCAPE, 0);
    step(&f);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_ESCAPE_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color") && color(&f) == UINT32_C(0x0088666b));
    empty(&f);

    open_a11y(&f);
    replace_hex(&f, "#11");
    assert(cui_bridge_set_color_rgba(f.app, f.picker, purple) == CUI_BRIDGE_OK);
    cui_edit *editor = f.app->nodes[f.picker.slot].color_popup->state.entry.edit;
    const cui_bridge_color_picker_popup_config_v1 theme_palette = {
        .struct_size = sizeof theme_palette, .flags = CUI_BRIDGE_COLOR_PICKER_POPUP_CAPTURE_V1};
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, &theme_palette) == CUI_BRIDGE_OK);
    step(&f);
    assert(semantic(&f, CUI_ROLE_DIALOG, "Accent color") &&
           f.app->nodes[f.picker.slot].color_popup->state.entry.edit == editor);
    empty(&f);
    key(&f, CUI_BRIDGE_KEY_ENTER, 0);
    step(&f);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_HEX_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    committed = notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_HEX_V1, false,
                       CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 0);
    assert(committed.previous_rgba == purple && committed.rgba == purple && color(&f) == purple);
    empty(&f);

    open_a11y(&f);
    click(&f, f.app->nodes[f.neighbor.slot].id);
    step(&f);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_OUTSIDE_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 0);
    empty(&f); /* The same press must not click through. */

    open_a11y(&f);
    f.app->height = 24;
    step(&f);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    empty(&f);
    f.app->height = 460;
    step(&f);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    open_a11y(&f);
    assert(cui_bridge_set_disabled(f.app, f.picker, 1) == CUI_BRIDGE_OK);
    step(&f);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    empty(&f);

    assert(cui_bridge_set_disabled(f.app, f.picker, 0) == CUI_BRIDGE_OK);
    step(&f);
    open_a11y(&f);
    assert(cui_bridge_set_checked(f.app, f.group, 0) == CUI_BRIDGE_OK);
    step(&f);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    assert(cui_bridge_set_checked(f.app, f.group, 1) == CUI_BRIDGE_OK);
    step(&f);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    empty(&f);

    open_a11y(&f);
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, NULL) == CUI_BRIDGE_OK);
    step(&f);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    assert(cui_bridge_color_part_bounds(f.app, f.picker, 3, &inline_part) == CUI_BRIDGE_OK);
    empty(&f);
    configure(&f, true);
    step(&f);
    activate(&f, f.trigger);
    step(&f);
    assert(cui_bridge_node_remove(f.app, f.picker) == CUI_BRIDGE_OK);
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, NULL) == CUI_BRIDGE_STALE_HANDLE);
    empty(&f);
    step(&f);
    assert(!semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    cui_bridge_destroy(f.app);
}

static void palette_keyboard(void) {
    picker_fixture f = setup(16);
    const uint32_t green = UINT32_C(0x008866ff);
    const uint32_t purple = UINT32_C(0x9e63f680);
    assert(cui_bridge_set_color_rgba(f.app, f.picker, green) == CUI_BRIDGE_OK);
    configure(&f, true);
    step(&f);
    open_a11y(&f);
    key(&f, CUI_BRIDGE_KEY_TAB, 0);
    step(&f);
    const cui_semantic *first = semantic(&f, CUI_ROLE_RADIO, "#008866");
    assert(first && first->id == cui_focused(f.app->ui));
    key(&f, CUI_BRIDGE_KEY_RIGHT, 0);
    key(&f, CUI_BRIDGE_KEY_ENTER, 0);
    step(&f);
    assert(color(&f) == purple && cui_focused(f.app->ui) == f.trigger);
    assert(take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#9E63F680")
               .payload.color_rgba == purple);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2);
    cui_bridge_color_picker_popup_notice_v1 committed =
        notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
               CUI_BRIDGE_ACTIVATION_SOURCE_KEYBOARD_V1, 2);
    assert(committed.swatch_index == 1 && committed.previous_rgba == green &&
           committed.rgba == purple);
    empty(&f);
    cui_bridge_destroy(f.app);
}

static void legacy_projection(bool capture) {
    picker_fixture f = setup(16);
    configure(&f, capture);
    step(&f);
    activate(&f, f.trigger);
    step(&f);
    if (!capture)
        empty(&f);
    replace_hex(&f, "#12345678");
    char text[16];
    uint32_t required;
    cui_bridge_event_ex event;
    assert(cui_bridge_poll_event_ex(f.app, &event, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.value == UINT32_C(0x12345678) &&
           !strcmp(text, "#12345678"));
    assert(cui_bridge_poll_event_ex(f.app, &event, text, sizeof text, &required) ==
           CUI_BRIDGE_EMPTY);
    cui_bridge_destroy(f.app);
}

static void overflow(void) {
    picker_fixture f = setup(2);
    configure(&f, true);
    step(&f);
    open_a11y(&f);
    activate(&f, semantic(&f, CUI_ROLE_RADIO, "#9E63F680")->id);
    assert(cui_bridge_step(f.app, .016f) == CUI_BRIDGE_CAPACITY);
    assert(color(&f) == UINT32_C(0x9e63f680) && !semantic(&f, CUI_ROLE_DIALOG, "Accent color"));
    take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#9E63F680");
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    empty(&f);
    step(&f);
    empty(&f);
    cui_bridge_destroy(f.app);
}

static void assert_palette_placement(picker_fixture *f, const cui_overlay *overlay) {
    assert(overlay->open && !overlay->modal);
    cui_rect panel = cui_bounds(f->app->ui, overlay->id);
    cui_id close = cui_notification_part_id(
        BRIDGE_NOTIFICATION_SCOPE, (cui_notification_id){1, f->app->nodes[f->card.slot].id},
        CUI_NOTIFICATION_PART_CLOSE);
    assert(panel.x >= 0 && panel.y >= 0 && panel.w > 0 && panel.h > 0);
    assert(panel.x + panel.w <= f->app->width && panel.y + panel.h <= f->app->height);
    cui_id protected[] = {close, f->trigger};
    for (size_t i = 0; i < sizeof protected / sizeof *protected; i++) {
        cui_rect control = cui_bounds(f->app->ui, protected[i]);
        assert(control.w > 0 && control.h > 0);
        assert(panel.y + panel.h <= control.y || panel.y >= control.y + control.h);
    }
}

static void notification_palette(void) {
    assert(cui_bridge_notification_slot_supports_kind_v1(CUI_BRIDGE_COLOR_PICKER));
    picker_fixture f = setup_with_notification(16, true);
    const uint32_t initial = UINT32_C(0x008866ff), purple = UINT32_C(0x9e63f680);
    assert(cui_bridge_set_color_rgba(f.app, f.picker, initial) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, f.picker, 370, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_step(f.app, .4f) == CUI_BRIDGE_OK);
    step(&f);
    cui_bridge_rect alpha;
    assert(cui_bridge_color_part_bounds(f.app, f.picker, 3, &alpha) == CUI_BRIDGE_OK);
    assert(alpha.width > 0 && alpha.x + alpha.width <= f.app->width);
    empty(&f);

    configure(&f, true);
    step(&f);
    open_a11y(&f);
    cui_color_picker_popup_state *state = &f.app->nodes[f.picker.slot].color_popup->state;
    cui_overlay *overlay = &state->overlay;
    assert_palette_placement(&f, overlay);
    f.app->width = 184;
    f.app->height = 190;
    step(&f);
    step(&f);
    assert_palette_placement(&f, overlay);
    cui_rect panel = cui_bounds(f.app->ui, overlay->id);
    assert(cui_queue_event(f.app->ui, (cui_event){.type = CUI_EVENT_SCROLL,
                                                  .x = panel.x + panel.w / 2,
                                                  .y = panel.y + panel.h / 2,
                                                  .dy = -1}));
    step(&f);
    assert(state->scroll.y > 0);
    f.app->height = 500;
    step(&f);
    step(&f);
    assert_palette_placement(&f, overlay);
    const cui_semantic *hex = semantic(&f, CUI_ROLE_TEXTBOX, "Hex color");
    assert(hex && hex->bounds.h > 0);
    cui_focus(f.app->ui, hex->id);

    /* A routed outside press wins over an older queued commit. The receiving
       Button still observes both its touch activation and focus. */
    queue_hex(&f, "#11223344");
    cui_id neighbor = f.app->nodes[f.neighbor.slot].id;
    cui_rect target = cui_bounds(f.app->ui, neighbor);
    cui_event press = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = target.x + target.w / 2,
                       .y = target.y + target.h / 2,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 1};
    assert(cui_queue_event(f.app->ui, press));
    press.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.app->ui, press));
    step(&f);
    cui_bridge_event_ex click_event;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(f.app, &click_event, text, sizeof text, &required) ==
           CUI_BRIDGE_OK);
    assert(click_event.type == CUI_BRIDGE_EVENT_CLICK && click_event.node.slot == f.neighbor.slot);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_OUTSIDE_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 5);
    assert(color(&f) == initial && !overlay->open && cui_focused(f.app->ui) == neighbor);
    empty(&f);

    open_a11y(&f);
    click(&f, f.trigger);
    step(&f);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    assert(!overlay->open && cui_focused(f.app->ui) == f.trigger);
    open_a11y(&f);
    const cui_semantic *swatch = semantic(&f, CUI_ROLE_RADIO, "#9E63F680");
    assert(swatch);
    activate(&f, swatch->id);
    step(&f);
    take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#9E63F680");
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
                  CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0)
               .rgba == purple);
    assert(cui_focused(f.app->ui) == f.trigger);

    open_a11y(&f);
    queue_hex(&f, "#11223344");
    assert(cui_bridge_set_checked(f.app, f.group, 0) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && color(&f) == purple);
    empty(&f);
    assert(cui_bridge_set_checked(f.app, f.group, 1) == CUI_BRIDGE_OK);
    step(&f);
    open_a11y(&f);
    queue_hex(&f, "#44332211");
    assert(cui_bridge_set_open(f.app, f.card, 0) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && !semantic(&f, CUI_ROLE_TEXTBOX, "Hex color") && color(&f) == purple);
    empty(&f);
    assert(cui_bridge_step(f.app, .4f) == CUI_BRIDGE_OK);
    assert(cui_bridge_poll_event_ex(f.app, &click_event, text, sizeof text, &required) ==
           CUI_BRIDGE_OK);
    assert(click_event.type == CUI_BRIDGE_EVENT_CLOSE && click_event.node.slot == f.card.slot);
    empty(&f);
    cui_bridge_destroy(f.app);
}

static void data_table_palette(void) {
    cui_bridge_node root, table, column;
    picker_fixture f = setup_root(16, 460, 420, &root);
    const char *headers[] = {"Workspace", "Accent", "Owner"};
    const char *cells[] = {"Design", "Green",   "Ali",    "Operations", "Blue",
                           "Jo",     "Reports", "Orange", "Sam"};
    const uint32_t rows[] = {11, 22, 33}, moved[] = {22, 11, 33};
    const cui_bridge_data_table_column_layout_v1 columns[] = {
        {100, 100, 100, 0}, {210, 210, 210, 0}, {200, 200, 200, 0}};
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_DATA_TABLE, "Workspaces", &table) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, table, 322, 128) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_keyed(f.app, table, headers, 3, cells, rows, 3) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_configure_columns_v1(f.app, table, columns, 3, sizeof *columns) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_set_pinned_column_count_v1(f.app, table, 1) == CUI_BRIDGE_OK);
    assert(cui_bridge_data_table_cell_live_content_create_v1(
               f.app, table, rows[0], 1, "Accent controls", &f.group) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, f.group, CUI_BRIDGE_COLUMN, "Design", &column) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, column, CUI_BRIDGE_COLOR_PICKER, "Accent color",
                                  &f.picker) == CUI_BRIDGE_OK);
    cui_bridge_node_record *record = bridge_node(f.app, f.picker);
    f.trigger = record->id;
    assert(record->size == CUI_BRIDGE_SIZE_XS && record->color_popup);
    cui_overlay *overlay = &record->color_popup->state.overlay;
    const uint32_t green = UINT32_C(0x008866ff), purple = UINT32_C(0x9e63f680);
    assert(cui_bridge_set_color_rgba(f.app, f.picker, green) == CUI_BRIDGE_OK);
    step(&f);
    const cui_id table_id = bridge_node(f.app, table)->id;
    const cui_id cell_id = cui_table_cell_id(table_id, rows[0], 2);
    assert(cui_semantic_parent(f.app->ui, f.trigger) == cell_id);
    cui_rect trigger = cui_bounds(f.app->ui, f.trigger);
    const cui_rect grid = cui_bounds(f.app->ui, table_id);
    assert(trigger.w == 120);
    click(&f, f.trigger);
    step(&f);
    assert(overlay->open && !overlay->modal && semantic(&f, CUI_ROLE_TEXTBOX, "Hex color"));
    key(&f, CUI_BRIDGE_KEY_ESCAPE, 0);
    step(&f);
    assert(!overlay->open && cui_focused(f.app->ui) == f.trigger);
    empty(&f);

    configure(&f, true);
    cui_event touch = {.type = CUI_EVENT_POINTER_DOWN,
                       .x = trigger.x + trigger.w / 2,
                       .y = trigger.y + trigger.h / 2,
                       .pointer_type = CUI_POINTER_TOUCH,
                       .pointer_id = 1};
    assert(cui_queue_event(f.app->ui, touch));
    touch.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.app->ui, touch));
    step(&f);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1, true,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    const cui_rect panel = cui_bounds(f.app->ui, overlay->id);
    assert(overlay->open && !overlay->modal && panel.x + panel.w > grid.x + grid.w);
    assert(panel.y >= trigger.y + trigger.h);

    cui_id neighbor = bridge_node(f.app, f.neighbor)->id;
    queue_hex(&f, "#11223344");
    click(&f, neighbor);
    step(&f);
    cui_bridge_event_ex click_event;
    char text[1];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(f.app, &click_event, text, sizeof text, &required) ==
           CUI_BRIDGE_OK);
    assert(click_event.type == CUI_BRIDGE_EVENT_CLICK && click_event.node.slot == f.neighbor.slot);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_OUTSIDE_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 5);
    assert(!overlay->open && color(&f) == green && cui_focused(f.app->ui) == neighbor);
    empty(&f);

    open_a11y(&f);
    const cui_semantic *swatch = semantic(&f, CUI_ROLE_RADIO, "#9E63F680");
    assert(swatch);
    activate(&f, swatch->id);
    step(&f);
    take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#9E63F680");
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
                  CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0)
               .rgba == purple);
    assert(!overlay->open && cui_focused(f.app->ui) == f.trigger);
    uint32_t selected_row, selected_column, sort_column, sort_direction;
    assert(cui_bridge_data_table_get_state(f.app, table, &selected_row, &selected_column,
                                           &sort_column, &sort_direction) == CUI_BRIDGE_OK);
    assert(!selected_row && !selected_column);

    open_a11y(&f);
    cui_text_input_state input;
    assert(cui_get_text_input_config(f.app->ui, &input) && input.owner == cui_focused(f.app->ui));
    key(&f, CUI_BRIDGE_KEY_A, CUI_BRIDGE_MOD_CTRL);
    assert(cui_bridge_queue_text(f.app, "#12") == CUI_BRIDGE_OK);
    step(&f);
    cui_str draft = cui_edit_get_text(record->color_popup->state.entry.edit);
    assert(draft.length == 3 && !memcmp(draft.data, "#12", 3));
    assert(color(&f) == purple);
    empty(&f);
    queue_hex(&f, "#44332211");
    assert(cui_bridge_data_table_set_keyed(f.app, table, headers, 3, cells, moved, 3) ==
           CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && color(&f) == purple && !cui_get_text_input_config(f.app->ui, &input));
    empty(&f);
    step(&f);
    const cui_rect moved_trigger = cui_bounds(f.app->ui, f.trigger);
    assert(moved_trigger.y > trigger.y);
    cui_bridge_node owner;
    uint32_t row, source_column;
    assert(cui_bridge_data_table_cell_control_address_v1(f.app, f.picker, &owner, &row,
                                                         &source_column) == CUI_BRIDGE_OK);
    assert(owner.slot == table.slot && owner.generation == table.generation && row == rows[0] &&
           source_column == 1);

    open_a11y(&f);
    draft = cui_edit_get_text(record->color_popup->state.entry.edit);
    assert(draft.length == 9 && !memcmp(draft.data, "#9E63F680", 9));
    const cui_bridge_color_picker_popup_config_v1 invalid = {
        .struct_size = sizeof invalid,
        .palette_count = CUI_BRIDGE_COLOR_PICKER_PALETTE_LIMIT_V1 + 1};
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, &invalid) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(overlay->open);
    swatch = semantic(&f, CUI_ROLE_RADIO, "#008866");
    assert(swatch);
    activate(&f, swatch->id);
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, NULL) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && record->color_popup->palette_count == 0 && color(&f) == purple);
    empty(&f);

    configure(&f, true);
    open_a11y(&f);
    queue_hex(&f, "#11223344");
    assert(cui_bridge_queue_scroll(f.app, grid.x + 8, moved_trigger.y + 4, -5, 0) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && !semantic(&f, CUI_ROLE_BUTTON, "Accent color") &&
           !cui_get_text_input_config(f.app->ui, &input) && color(&f) == purple);
    empty(&f);
    step(&f);
    step(&f);
    assert(!cui_needs_redraw(f.app->ui));
    assert(cui_bridge_queue_scroll(f.app, grid.x + 8, moved_trigger.y + 4, 5, 0) == CUI_BRIDGE_OK);
    step(&f);
    step(&f);
    open_a11y(&f);
    queue_hex(&f, "#11223344");
    assert(cui_bridge_data_table_set_loading_v1(f.app, table, 1) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && !semantic(&f, CUI_ROLE_TEXTBOX, "Hex color") && color(&f) == purple);
    empty(&f);
    assert(cui_bridge_data_table_set_loading_v1(f.app, table, 0) == CUI_BRIDGE_OK);
    step(&f);
    step(&f);
    open_a11y(&f);
    swatch = semantic(&f, CUI_ROLE_RADIO, "#008866");
    assert(swatch);
    activate(&f, swatch->id);
    assert(cui_bridge_set_disabled(f.app, f.picker, 1) == CUI_BRIDGE_OK);
    step(&f);
    const cui_semantic *disabled = semantic(&f, CUI_ROLE_BUTTON, "Accent color");
    assert(disabled && disabled->disabled && !overlay->open && color(&f) == purple);
    empty(&f);
    cui_bridge_destroy(f.app);
}

static void static_table_palette(void) {
    cui_bridge_node root, table, row, cell;
    picker_fixture f = setup_root(16, 460, 420, &root);
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_TABLE, "Workspaces", &table) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, table, 108, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_design_size(f.app, table, CUI_BRIDGE_SIZE_LG) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, table, CUI_BRIDGE_ITEM, "Design", &row) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, row, CUI_BRIDGE_ITEM, "Accent", &cell) == CUI_BRIDGE_OK);
    assert(cui_bridge_table_cell_live_content_create_v1(f.app, cell, "Accent controls", &f.group) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, f.group, CUI_BRIDGE_COLOR_PICKER, "Accent color",
                                  &f.picker) == CUI_BRIDGE_OK);
    cui_bridge_node_record *record = bridge_node(f.app, f.picker);
    f.trigger = record->id;
    assert(record->size == CUI_BRIDGE_SIZE_XS && record->color_popup);
    cui_overlay *overlay = &record->color_popup->state.overlay;
    const uint32_t green = UINT32_C(0x008866ff), purple = UINT32_C(0x9e63f680);
    assert(cui_bridge_set_color_rgba(f.app, f.picker, green) == CUI_BRIDGE_OK);
    step(&f);
    assert(cui_semantic_parent(f.app->ui, f.trigger) == bridge_node(f.app, cell)->id);
    const cui_rect b = cui_bounds(f.app->ui, f.trigger);
    assert(b.w > 0 && b.w <= 108);
    click(&f, f.trigger);
    step(&f);
    assert(overlay->open && !overlay->modal && semantic(&f, CUI_ROLE_TEXTBOX, "Hex color"));
    key(&f, CUI_BRIDGE_KEY_ESCAPE, 0);
    step(&f);
    assert(!overlay->open && cui_focused(f.app->ui) == f.trigger);
    empty(&f);

    configure(&f, true);
    open_a11y(&f);
    const cui_semantic *swatch = semantic(&f, CUI_ROLE_RADIO, "#9E63F680");
    assert(swatch);
    activate(&f, swatch->id);
    step(&f);
    take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#9E63F680");
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
                  CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0)
               .rgba == purple);
    empty(&f);

    open_a11y(&f);
    queue_hex(&f, "#11223344");
    assert(cui_bridge_set_visual_size(f.app, table, 205, 0) == CUI_BRIDGE_OK);
    step(&f);
    cui_text_input_state input;
    assert(!overlay->open && !cui_get_text_input_config(f.app->ui, &input) && color(&f) == purple);
    empty(&f);
    step(&f);
    open_a11y(&f);
    cui_str draft = cui_edit_get_text(record->color_popup->state.entry.edit);
    assert(draft.length == 9 && !memcmp(draft.data, "#9E63F680", 9));
    queue_hex(&f, "#11223344");
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, NULL) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && record->color_popup->palette_count == 0 && color(&f) == purple);
    empty(&f);
    cui_bridge_destroy(f.app);
}

static void take_dock_change(picker_fixture *f, cui_bridge_node dock) {
    cui_bridge_notification_v1 event;
    char text[16];
    uint32_t required;
    assert(cui_bridge_poll_value_notification_v1(f->app, sizeof event, color_mask, &event, text,
                                                 sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.legacy.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == dock.slot &&
           event.node.generation == dock.generation);
    empty(f);
}

static void dock_toolbar_palette(void) {
    cui_bridge_node root, dock, report, log, tools, label;
    picker_fixture f = setup_root(16, 580, 480, &root);
    assert(cui_bridge_node_create(f.app, root, CUI_BRIDGE_DOCK, "Workspace", &dock) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(f.app, dock, 540, 410) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, dock, CUI_BRIDGE_ITEM, "Report", &report) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, dock, CUI_BRIDGE_ITEM, "Log", &log) == CUI_BRIDGE_OK);
    assert(cui_bridge_dock_panel_toolbar_create_v1(f.app, report, "Report tools", &tools) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, tools, CUI_BRIDGE_LABEL, "Appearance", &label) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(f.app, tools, CUI_BRIDGE_COLOR_PICKER, "Accent color",
                                  &f.picker) == CUI_BRIDGE_OK);
    cui_bridge_node_record *record = bridge_node(f.app, f.picker);
    f.trigger = record->id;
    assert(record->size == CUI_BRIDGE_SIZE_XS && record->color_popup);
    cui_overlay *overlay = &record->color_popup->state.overlay;
    const uint32_t green = UINT32_C(0x008866ff), purple = UINT32_C(0x9e63f680);
    assert(cui_bridge_set_color_rgba(f.app, f.picker, green) == CUI_BRIDGE_OK);
    step(&f);

    cui_rect trigger = cui_bounds(f.app->ui, f.trigger);
    assert(trigger.w == 120 && cui_core_previous_pointer_region(f.app->ui, f.trigger));
    click(&f, f.trigger);
    step(&f);
    assert(overlay->open && !overlay->modal && semantic(&f, CUI_ROLE_TEXTBOX, "Hex color"));
    key(&f, CUI_BRIDGE_KEY_ESCAPE, 0);
    step(&f);
    assert(!overlay->open && cui_focused(f.app->ui) == f.trigger);
    empty(&f);

    configure(&f, true);
    cui_event tap = {.type = CUI_EVENT_POINTER_DOWN,
                     .x = trigger.x + trigger.w / 2,
                     .y = trigger.y + trigger.h / 2,
                     .pointer_type = CUI_POINTER_TOUCH,
                     .pointer_id = 1};
    assert(cui_queue_event(f.app->ui, tap));
    tap.type = CUI_EVENT_POINTER_UP;
    assert(cui_queue_event(f.app->ui, tap));
    step(&f);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_TRIGGER_V1, true,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 1);
    const cui_rect bar = cui_bounds(f.app->ui, bridge_node(f.app, tools)->id);
    const cui_rect panel = cui_bounds(f.app->ui, overlay->id);
    assert(overlay->open && !overlay->modal && panel.y >= bar.y + bar.h - 4);
    const cui_id neighbor = bridge_node(f.app, f.neighbor)->id;
    click(&f, neighbor);
    step(&f);
    cui_bridge_event button;
    assert(cui_bridge_poll_event(f.app, &button) == CUI_BRIDGE_OK &&
           button.type == CUI_BRIDGE_EVENT_CLICK && button.node.slot == f.neighbor.slot);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_OUTSIDE_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_POINTER_V1, 0);
    assert(!overlay->open && cui_focused(f.app->ui) == neighbor);
    empty(&f);

    open_a11y(&f);
    const cui_semantic *swatch = semantic(&f, CUI_ROLE_RADIO, "#9E63F680");
    assert(swatch);
    activate(&f, swatch->id);
    step(&f);
    assert(take(&f, CUI_BRIDGE_NOTIFY_CHANGE, CUI_BRIDGE_PAYLOAD_COLOR_RGBA, "#9E63F680")
               .payload.color_rgba == purple);
    notice(&f, CUI_BRIDGE_NOTIFY_LIFECYCLE, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
           CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    const cui_bridge_color_picker_popup_notice_v1 commit =
        notice(&f, CUI_BRIDGE_NOTIFY_COMMIT, CUI_BRIDGE_COLOR_PICKER_POPUP_SWATCH_V1, false,
               CUI_BRIDGE_ACTIVATION_SOURCE_ACCESSIBILITY_V1, 0);
    assert(commit.previous_rgba == green && commit.rgba == purple && commit.swatch_index == 1);
    assert(cui_focused(f.app->ui) == f.trigger);
    empty(&f);

    open_a11y(&f);
    queue_hex(&f, "#11223344");
    assert(cui_bridge_dock_activate(f.app, dock, log) == CUI_BRIDGE_OK);
    step(&f);
    cui_text_input_state input;
    assert(!overlay->open && !semantic(&f, CUI_ROLE_BUTTON, "Accent color") &&
           !cui_get_text_input_config(f.app->ui, &input) && color(&f) == purple);
    take_dock_change(&f, dock);
    assert(cui_bridge_dock_activate(f.app, dock, report) == CUI_BRIDGE_OK);
    step(&f);
    step(&f);
    take_dock_change(&f, dock);
    open_a11y(&f);
    cui_str draft = cui_edit_get_text(record->color_popup->state.entry.edit);
    assert(draft.length == 9 && !memcmp(draft.data, "#9E63F680", 9));

    queue_hex(&f, "#44332211");
    assert(cui_bridge_dock_move_split(f.app, dock, report, log, 1, .52, 0) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && !cui_get_text_input_config(f.app->ui, &input) && color(&f) == purple);
    empty(&f);
    step(&f);
    open_a11y(&f);
    queue_hex(&f, "#44332211");
    assert(cui_bridge_set_disabled(f.app, tools, 1) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && !semantic(&f, CUI_ROLE_TEXTBOX, "Hex color") && color(&f) == purple);
    empty(&f);
    assert(cui_bridge_set_disabled(f.app, tools, 0) == CUI_BRIDGE_OK);
    step(&f);

    open_a11y(&f);
    swatch = semantic(&f, CUI_ROLE_RADIO, "#008866");
    assert(swatch);
    activate(&f, swatch->id);
    assert(cui_bridge_color_picker_set_popup_v1(f.app, f.picker, NULL) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && record->color_popup->palette_count == 0 && color(&f) == purple);
    empty(&f);

    configure(&f, true);
    open_a11y(&f);
    queue_hex(&f, "#44332211");
    assert(cui_bridge_set_gap(f.app, tools, 600) == CUI_BRIDGE_OK);
    step(&f);
    assert(!overlay->open && !cui_core_previous_pointer_region(f.app->ui, f.trigger) &&
           color(&f) == purple);
    empty(&f);
    assert(cui_bridge_node_remove(f.app, tools) == CUI_BRIDGE_OK);
    step(&f);
    uint32_t value;
    assert(cui_bridge_get_color_rgba(f.app, f.picker, &value) == CUI_BRIDGE_STALE_HANDLE);
    empty(&f);
    cui_bridge_destroy(f.app);
}

int main(void) {
    dock_toolbar_palette();
    assert(cui_bridge_notification_value_payloads_v1() & CUI_BRIDGE_VALUE_COLOR_PICKER_POPUP_V1);
    observed_colors();
    palette_keyboard();
    legacy_projection(false);
    legacy_projection(true);
    overflow();
    notification_palette();
    data_table_palette();
    static_table_palette();
    return 0;
}
