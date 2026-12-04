/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdlib.h>
static int fail_part_allocation;
static size_t part_heap_calls;
static void *part_test_malloc(size_t size) {
    ++part_heap_calls;
    return malloc(size);
}
static void *part_test_calloc(size_t count, size_t size) {
    ++part_heap_calls;
    if (fail_part_allocation) {
        fail_part_allocation = 0;
        return NULL;
    }
    return calloc(count, size);
}
#define calloc part_test_calloc
#define malloc part_test_malloc
#define main shadow_root_test_main
#include "test_bridge_shadows.c"
#undef main
#undef calloc
#undef malloc

static cui_bridge_shadow_target_v1 target(uint32_t role) {
    return (cui_bridge_shadow_target_v1){16, 1, role, 0};
}
static cui_bridge_status set_part(cui_bridge_app *app, cui_bridge_node n, uint32_t role,
                                  const cui_bridge_box_shadows_v1 *style) {
    cui_bridge_shadow_target_v1 t = target(role);
    return cui_bridge_set_target_box_shadows_v1(app, n, 16, &t, 224, style);
}
static void reset_part(cui_bridge_app *app, cui_bridge_node n, uint32_t role) {
    cui_bridge_shadow_target_v1 t = target(role);
    assert(cui_bridge_reset_target_box_shadows_v1(app, n, 16, &t) == 0);
}
static bool current_id(cui_context *ui, cui_id id) {
    size_t required = 0;
    (void)cui_debug_layout_export(ui, CUI_DEBUG_LAYOUT_JSON, NULL, 0, &required);
    assert(required);
    char *json = malloc(required);
    assert(json);
    assert(cui_debug_layout_export(ui, CUI_DEBUG_LAYOUT_JSON, json, required, &required));
    char needle[64];
    snprintf(needle, sizeof needle, "\"id\":\"%llu\"", (unsigned long long)id);
    bool found = strstr(json, needle) != NULL;
    free(json);
    return found;
}
typedef struct {
    cui_draw_command command;
    char bytes[128];
} part_text_snapshot;
static bool part_text_style_equal(cui_text_style a, cui_text_style b) {
    return a.weight == b.weight && a.italic == b.italic && a.monospace == b.monospace &&
           a.family == b.family && a.letter_spacing == b.letter_spacing;
}
static void text_style_comparison(void) {
    cui_text_style a, b;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    a.weight = b.weight = CUI_TEXT_WEIGHT_MEDIUM;
    a.italic = b.italic = true;
    a.monospace = b.monospace = false;
    a.family = b.family = 42;
    a.letter_spacing = b.letter_spacing = -.125f;
    /* Padding after the bools differs on the Windows/Linux ABI. It is not style. */
    size_t gap = offsetof(cui_text_style, monospace) + sizeof a.monospace;
    for (size_t i = gap; i < offsetof(cui_text_style, family); ++i)
        ((unsigned char *)&b)[i] = 0xa5;
    assert(part_text_style_equal(a, b));
    if (gap < offsetof(cui_text_style, family))
        assert(memcmp(&a, &b, sizeof a));
    b.weight = CUI_TEXT_WEIGHT_BOLD;
    assert(!part_text_style_equal(a, b));
    b.weight = a.weight;
    b.italic = !a.italic;
    assert(!part_text_style_equal(a, b));
    b.italic = a.italic;
    b.monospace = !a.monospace;
    assert(!part_text_style_equal(a, b));
    b.monospace = a.monospace;
    b.family = a.family + 1;
    assert(!part_text_style_equal(a, b));
    b.family = a.family;
    b.letter_spacing = a.letter_spacing + 1;
    assert(!part_text_style_equal(a, b));
}
static size_t capture_part_text(cui_draw_list list, part_text_snapshot out[16]) {
    size_t count = 0;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT) {
            assert(count < 16 && list.commands[i].text.length < sizeof out[count].bytes);
            out[count].command = list.commands[i];
            memcpy(out[count].bytes, list.commands[i].text.data, list.commands[i].text.length);
            ++count;
        }
    return count;
}
static void check_part_text(cui_draw_list list, const part_text_snapshot expected[16],
                            size_t count) {
    size_t matched = 0;
    for (size_t i = 0; i < list.count; ++i)
        if (list.commands[i].type == CUI_DRAW_TEXT) {
            assert(matched < count);
            const cui_draw_command *a = &expected[matched].command, *b = &list.commands[i];
            assert(a->bounds.x == b->bounds.x && a->bounds.y == b->bounds.y &&
                   a->bounds.w == b->bounds.w && a->bounds.h == b->bounds.h);
            assert(a->font_size == b->font_size);
            assert(part_text_style_equal(a->text_style, b->text_style));
            assert(a->color.r == b->color.r && a->color.g == b->color.g &&
                   a->color.b == b->color.b && a->color.a == b->color.a);
            assert(a->text.length == b->text.length &&
                   !memcmp(expected[matched].bytes, b->text.data, a->text.length));
            assert(a->text_color_count == b->text_color_count &&
                   a->text_paint.kind == b->text_paint.kind);
            ++matched;
        }
    assert(matched == count);
}
static void part_roots(void) {
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_CHECKBOX, CUI_BRIDGE_RADIO, CUI_BRIDGE_SWITCH,
                                     CUI_BRIDGE_SLIDER};
    for (unsigned k = 0; k < 4; ++k) {
        cui_bridge_node n;
        cui_bridge_app *app = create(kinds[k], &n);
        cui_bridge_node_record *node = &app->nodes[n.slot];
        cui_bridge_box_shadows_v1 style = mixed();
        cui_set_layout_debug(app->ui, true);
        cui_software *renderer = cui_software_create(360, 240, NULL);
        assert(renderer);
        /* Keep the full 345600-byte pixel oracle off the stack across Debug render calls. */
        const size_t baseline_bytes = 360u * 240u * 4u;
        unsigned char *baseline_pixels = malloc(baseline_bytes);
        assert(baseline_pixels);
        cui_draw_list original = render(app, 0);
        part_text_snapshot text[16];
        size_t text_count = capture_part_text(original, text);
        assert(text_count);
        cui_rect row = cui_bounds(app->ui, node->id);
        size_t semantics;
        (void)cui_semantics(app->ui, &semantics);
        assert(!node->part_shadows);
        assert(render_paint(renderer, &original));
        memcpy(baseline_pixels, cui_software_pixels(renderer, NULL, NULL), baseline_bytes);
        if (k < 2)
            assert(!current_id(app->ui, bridge_indicator_id(node)));
        unsigned baseline = shadows(original, CUI_DRAW_DROP_SHADOW);
        cui_bridge_shadow_target_v1 main = target(CUI_BRIDGE_SHADOW_MAIN);
        cui_bridge_shadow_target_info_v1 info;
        assert(cui_bridge_shadow_target_query_v1(app, n, 16, &main, 16, &info) == 0);
        uint32_t physical = k < 2 ? CUI_BRIDGE_SHADOW_INDICATOR : CUI_BRIDGE_SHADOW_TRACK;
        assert(info.flags & CUI_BRIDGE_SHADOW_SUPPORTED);
        assert(info.canonical_role == physical);
        fail_part_allocation = 1;
        assert(set_part(app, n, CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_OUT_OF_MEMORY);
        assert(!node->part_shadows && !node->shadows.schema_version);
        assert(set_part(app, n, CUI_BRIDGE_SHADOW_MAIN, &style) == 0);
        const cui_bridge_box_shadows_v1 *saved = bridge_target_style(node, physical);
        assert(saved && saved->count == 2);
        style.layers[0].sigma = NAN;
        assert(set_part(app, n, physical, &style) == CUI_BRIDGE_INVALID_ARGUMENT);
        assert(saved->layers[0].sigma == 0);
        style = mixed();
        cui_draw_list part_only = render(app, 0);
        check_part_text(part_only, text, text_count);
        assert(shadows(part_only, CUI_DRAW_DROP_SHADOW) == baseline + 1);
        assert(render_paint(renderer, &part_only));
        assert(memcmp(baseline_pixels, cui_software_pixels(renderer, NULL, NULL), baseline_bytes));
        assert(set_part(app, n, CUI_BRIDGE_SHADOW_ROOT, &style) == 0);
        assert(cui_bridge_set_box_shadows_v1(app, n, 224, &style) == CUI_BRIDGE_INVALID_ARGUMENT);
        cui_draw_list list = render(app, 0);
        check_part_text(list, text, text_count);
        assert(shadows(list, CUI_DRAW_DROP_SHADOW) == baseline + 2);
        assert(render_paint(renderer, &list));
        assert(memcmp(baseline_pixels, cui_software_pixels(renderer, NULL, NULL), baseline_bytes));
        cui_rect after = cui_bounds(app->ui, node->id);
        assert(!memcmp(&row, &after, sizeof row));
        size_t after_semantics;
        (void)cui_semantics(app->ui, &after_semantics);
        assert(semantics == after_semantics);
        cui_id part = k < 2    ? bridge_indicator_id(node)
                      : k == 2 ? cui_switch_track_id(node->id)
                               : cui_slider_track_id(node->id);
        cui_rect caster = cui_bounds(app->ui, part);
        assert(caster.w > 0 && caster.h > 0 && caster.w < row.w);
        if (k == 2) {
            assert(set_part(app, n, CUI_BRIDGE_SHADOW_THUMB, &style) == 0);
            list = render(app, 0);
            assert(shadows(list, CUI_DRAW_DROP_SHADOW) == baseline + 3);
            reset_part(app, n, CUI_BRIDGE_SHADOW_THUMB);
        } else {
            assert(set_part(app, n, CUI_BRIDGE_SHADOW_THUMB, &style) ==
                   CUI_BRIDGE_INVALID_ARGUMENT);
        }
        list = render(app, 1);
        assert(shadows(list, CUI_DRAW_DROP_SHADOW) == baseline + 2);
        list = render(app, 2);
        assert(!shadows(list, CUI_DRAW_DROP_SHADOW));
        list = render(app, 3);
        assert(!shadows(list, CUI_DRAW_DROP_SHADOW) && bridge_target_style(node, physical));
        style.count = 0;
        assert(set_part(app, n, physical, &style) == 0);
        assert(bridge_target_style(node, physical));
        reset_part(app, n, CUI_BRIDGE_SHADOW_ROOT);
        list = render(app, 0);
        assert(!shadows(list, CUI_DRAW_DROP_SHADOW));
        reset_part(app, n, CUI_BRIDGE_SHADOW_MAIN);
        assert(!node->part_shadows);
        list = render(app, 0);
        assert(shadows(list, CUI_DRAW_DROP_SHADOW) == baseline);
        assert(render_paint(renderer, &list));
        assert(!memcmp(baseline_pixels, cui_software_pixels(renderer, NULL, NULL), baseline_bytes));
        if (k < 2)
            assert(!current_id(app->ui, bridge_indicator_id(node)));
        free(baseline_pixels);
        cui_software_destroy(renderer);
        assert(set_part(app, n, physical, &style) == 0);
        assert(cui_bridge_node_remove(app, n) == 0);
        cui_bridge_node replacement, root = {app->root, app->nodes[app->root].generation};
        assert(cui_bridge_node_create(app, root, kinds[k], "reused", &replacement) == 0);
        assert(replacement.slot == n.slot && !app->nodes[replacement.slot].part_shadows);
        assert(set_part(app, n, physical, &style) == CUI_BRIDGE_STALE_HANDLE);
        cui_bridge_destroy(app);
    }
}
static void part_shadow_caster(cui_draw_list list, cui_context *ui, cui_id part, uint8_t red,
                               bool painted) {
    cui_rect bounds = cui_bounds(ui, part);
    unsigned drops = 0, insets = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *command = &list.commands[i];
        if ((command->type != CUI_DRAW_DROP_SHADOW && command->type != CUI_DRAW_INSET_SHADOW) ||
            command->shadow.layer.color.r != red)
            continue;
        assert(!memcmp(&command->shadow.caster, &bounds, sizeof bounds));
        drops += command->type == CUI_DRAW_DROP_SHADOW;
        insets += command->type == CUI_DRAW_INSET_SHADOW;
    }
    assert(drops == painted && insets == painted);
}

static void content_frame_shadows(void) {
    const cui_bridge_kind kinds[] = {CUI_BRIDGE_ALERT, CUI_BRIDGE_BUBBLE, CUI_BRIDGE_GROUP_BOX,
                                     CUI_BRIDGE_TOGGLE};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; ++i) {
        cui_bridge_node handle;
        cui_bridge_app *app = create(kinds[i], &handle);
        const cui_id id = bridge_node(app, handle)->id;
        if (kinds[i] == CUI_BRIDGE_GROUP_BOX) {
            cui_bridge_node button;
            assert(cui_bridge_node_create(app, handle, CUI_BRIDGE_BUTTON, "inspect", &button) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_text(app, button, "Inspect checks") == CUI_BRIDGE_OK);
        }
        if (kinds[i] == CUI_BRIDGE_ALERT || kinds[i] == CUI_BRIDGE_BUBBLE)
            assert(cui_bridge_set_severity_v1(app, handle, CUI_BRIDGE_SEVERITY_WARNING_V1) ==
                   CUI_BRIDGE_OK);
        const cui_id caster =
            kinds[i] == CUI_BRIDGE_BUBBLE ? cui_bubble_part_id(id, CUI_BUBBLE_PART_SURFACE) : id;
        part_text_snapshot text[16];
        const size_t text_count = capture_part_text(render(app, 0), text);
        const cui_rect original = cui_bounds(app->ui, caster);
        assert(text_count && original.w > 0 && original.h > 0);
        if (kinds[i] == CUI_BRIDGE_BUBBLE)
            assert(original.w < cui_bounds(app->ui, id).w);

        const cui_bridge_shadow_target_v1 main = target(CUI_BRIDGE_SHADOW_MAIN);
        cui_bridge_shadow_target_info_v1 info;
        assert(cui_bridge_shadow_target_query_v1(app, handle, sizeof main, &main, sizeof info,
                                                 &info) == CUI_BRIDGE_OK);
        assert(info.canonical_role == CUI_BRIDGE_SHADOW_ROOT &&
               info.flags == CUI_BRIDGE_SHADOW_SUPPORTED);
        cui_bridge_box_shadows_v1 style = mixed();
        style.layers[0].rgba = 0x891234ff;
        style.layers[1].rgba = 0x894565ff;
        assert(!cui_bridge_box_shadows_supported_v1(kinds[i]));
        assert(cui_bridge_set_box_shadows_v1(app, handle, sizeof style, &style) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
        assert(set_part(app, handle, CUI_BRIDGE_SHADOW_POPUP, &style) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
        assert(!cui_needs_redraw(app->ui));
        assert(set_part(app, handle, CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_OK);
        assert(cui_needs_redraw(app->ui));
        memset(&style, 0, sizeof style);
        const cui_draw_list painted = render(app, 0);
        check_part_text(painted, text, text_count);
        part_shadow_caster(painted, app->ui, caster, 0x89, true);
        part_shadow_caster(render(app, 1), app->ui, caster, 0x89, true);
        part_shadow_caster(render(app, 2), app->ui, caster, 0x89, false);
        part_shadow_caster(render(app, 3), app->ui, caster, 0x89, false);
        part_shadow_caster(render(app, 0), app->ui, caster, 0x89, true);
        reset_part(app, handle, CUI_BRIDGE_SHADOW_ROOT);
        assert(cui_needs_redraw(app->ui));
        part_shadow_caster(render(app, 0), app->ui, caster, 0x89, false);
        cui_bridge_destroy(app);
    }
}

static void progress_shadows(void) {
    cui_bridge_node handle;
    cui_bridge_app *app = create(CUI_BRIDGE_PROGRESS, &handle);
    const cui_id track = bridge_node(app, handle)->id;
    const cui_id fill = cui_progress_part_id(track, CUI_PROGRESS_FILL);
    const cui_bridge_shadow_target_v1 main = target(CUI_BRIDGE_SHADOW_MAIN);
    const cui_bridge_shadow_target_v1 fill_target = target(CUI_BRIDGE_SHADOW_FILL);
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, handle, sizeof main, &main, sizeof info, &info) ==
           CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_TRACK &&
           info.flags == CUI_BRIDGE_SHADOW_SUPPORTED);
    assert(cui_bridge_shadow_target_query_v1(app, handle, sizeof fill_target, &fill_target,
                                             sizeof info, &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_FILL &&
           info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));

    cui_bridge_box_shadows_v1 style = mixed();
    style.layers[0].rgba = 0x8e1234ff;
    style.layers[1].rgba = 0x8e3456ff;
    fail_part_allocation = 1;
    assert(set_part(app, handle, CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!bridge_node(app, handle)->part_shadows);
    assert(set_part(app, handle, CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_OK);
    style.layers[0].rgba = 0x8f1234ff;
    style.layers[1].rgba = 0x8f3456ff;
    assert(set_part(app, handle, CUI_BRIDGE_SHADOW_FILL, &style) == CUI_BRIDGE_OK);
    memset(&style, 0, sizeof style);
    cui_draw_list list = render(app, 0);
    part_shadow_caster(list, app->ui, track, 0x8e, true);
    part_shadow_caster(list, app->ui, fill, 0x8f, false);
    assert(cui_bounds(app->ui, fill).w == 0);
    assert(cui_bridge_set_value(app, handle, .5) == CUI_BRIDGE_OK);
    list = render(app, 0);
    part_shadow_caster(list, app->ui, track, 0x8e, true);
    part_shadow_caster(list, app->ui, fill, 0x8f, true);
    assert(cui_bounds(app->ui, fill).w == cui_bounds(app->ui, track).w / 2);

    assert(cui_bridge_progress_set_motion_v1(app, handle, CUI_BRIDGE_PROGRESS_INDETERMINATE_V1,
                                             0) == CUI_BRIDGE_OK);
    list = render(app, 0);
    part_shadow_caster(list, app->ui, fill, 0x8f, true);
    reset_part(app, handle, CUI_BRIDGE_SHADOW_TRACK);
    list = render(app, 0);
    part_shadow_caster(list, app->ui, track, 0x8e, false);
    part_shadow_caster(list, app->ui, fill, 0x8f, true);
    reset_part(app, handle, CUI_BRIDGE_SHADOW_FILL);
    assert(!bridge_node(app, handle)->part_shadows);
    part_shadow_caster(render(app, 0), app->ui, fill, 0x8f, false);
    cui_bridge_destroy(app);
}

static void editing_root_shadows(void) {
    cui_bridge_node parent, group, action, notes, number;
    cui_bridge_app *app = create(CUI_BRIDGE_COLUMN, &parent);
    assert(cui_bridge_set_visual_size(app, parent, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, parent, CUI_BRIDGE_INPUT_GROUP, "Draft", &group) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "Apply", &action) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, action, "Apply") == CUI_BRIDGE_OK);
    assert(cui_bridge_set_step_status(app, action, CUI_INPUT_GROUP_INLINE_END) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_visual_size(app, group, -1, 0) == CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, parent, CUI_BRIDGE_TEXTAREA, "Notes", &notes) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_node_create(app, parent, CUI_BRIDGE_NUMBER_INPUT, "Days", &number) ==
           CUI_BRIDGE_OK);
    const cui_bridge_node nodes[] = {group, action, notes, number};
    const cui_id number_frame = cui_numeric_part_id(bridge_node(app, number)->id, 0);
    const cui_bridge_shadow_target_v1 main = target(CUI_BRIDGE_SHADOW_MAIN);
    const cui_bridge_shadow_target_v1 indicator = target(CUI_BRIDGE_SHADOW_INDICATOR);
    const cui_id frames[] = {bridge_node(app, group)->id, bridge_node(app, action)->id,
                             bridge_node(app, notes)->id, number_frame};
    cui_bridge_shadow_target_info_v1 info;
    for (unsigned i = 0; i < 4; ++i) {
        assert(cui_bridge_shadow_target_query_v1(app, nodes[i], sizeof main, &main, sizeof info,
                                                 &info) == CUI_BRIDGE_OK);
        assert(info.canonical_role == CUI_BRIDGE_SHADOW_ROOT &&
               info.flags ==
                   (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
        assert(cui_bridge_shadow_target_query_v1(app, nodes[i], sizeof indicator, &indicator,
                                                 sizeof info, &info) == CUI_BRIDGE_OK);
        assert(!info.flags);
        assert(!cui_bridge_box_shadows_supported_v1(bridge_node(app, nodes[i])->kind));
        cui_bridge_box_shadows_v1 style = mixed();
        style.layers[0].rgba = ((uint32_t)(0x90 + i) << 24) | 0x001234ff;
        style.layers[1].rgba = style.layers[0].rgba ^ 0x00401000;
        assert(cui_bridge_set_box_shadows_v1(app, nodes[i], sizeof style, &style) ==
               CUI_BRIDGE_INVALID_ARGUMENT);
        assert(set_part(app, nodes[i], CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_OK);
        style.layers[0].rgba = 0;
    }
    const cui_draw_list painted = render(app, 0);
    assert(cui_bounds(app->ui, number_frame).w >
           cui_bounds(app->ui, bridge_node(app, number)->id).w);
    for (unsigned i = 0; i < 4; ++i)
        part_shadow_caster(painted, app->ui, frames[i], (uint8_t)(0x90 + i), true);
    const cui_draw_list inert = render(app, 1);
    for (unsigned i = 0; i < 4; ++i)
        part_shadow_caster(inert, app->ui, frames[i], (uint8_t)(0x90 + i), true);
    const cui_draw_list measuring = render(app, 2);
    for (unsigned i = 0; i < 4; ++i)
        part_shadow_caster(measuring, app->ui, frames[i], (uint8_t)(0x90 + i), false);

    app->width = 33;
    const cui_draw_list collapsed = render(app, 0);
    part_shadow_caster(collapsed, app->ui, frames[0], 0x90, false);
    part_shadow_caster(collapsed, app->ui, frames[1], 0x91, false);
    app->width = 310;
    const cui_draw_list restored = render(app, 0);
    assert(cui_bounds(app->ui, frames[0]).w == app->width - 32);
    part_shadow_caster(restored, app->ui, frames[0], 0x90, true);
    part_shadow_caster(restored, app->ui, frames[1], 0x91, true);
    reset_part(app, action, CUI_BRIDGE_SHADOW_ROOT);
    const cui_draw_list reset = render(app, 0);
    part_shadow_caster(reset, app->ui, frames[0], 0x90, true);
    part_shadow_caster(reset, app->ui, frames[1], 0x91, false);
    cui_bridge_destroy(app);
}

static void typed_slider_shadows(void) {
    cui_bridge_node parent, node;
    cui_bridge_app *app = create(CUI_BRIDGE_COLUMN, &parent);
    const cui_bridge_slider_queue_options_v1 queue = {sizeof queue, 1, 64, 0};
    assert(cui_bridge_slider_queue_enable_v1(app, sizeof queue, &queue) == CUI_BRIDGE_OK);
    const cui_bridge_slider_config_v1 config = {.struct_size = sizeof config,
                                                .schema_version = 1,
                                                .flags = CUI_BRIDGE_SLIDER_REQUESTS |
                                                         CUI_BRIDGE_SLIDER_REDUCED_MOTION,
                                                .source_generation = 1,
                                                .domain = {0, 100, 1, CUI_BRIDGE_SLIDER_LINEAR, 0},
                                                .rem = 16,
                                                .length = 200};
    cui_bridge_slider_value_v1 range = {CUI_BRIDGE_SLIDER_RANGE, 0, 20, 70};
    assert(cui_bridge_slider_model_create_v1(app, parent, "typed", sizeof config, &config,
                                             sizeof range, &range, &node) == CUI_BRIDGE_OK);
    cui_bridge_node_record *slider = &app->nodes[node.slot];
    const uint32_t roles[] = {CUI_BRIDGE_SHADOW_ROOT, CUI_BRIDGE_SHADOW_MAIN,
                              CUI_BRIDGE_SHADOW_FILL, CUI_BRIDGE_SHADOW_START_THUMB,
                              CUI_BRIDGE_SHADOW_END_THUMB};
    const uint32_t canonical[] = {CUI_BRIDGE_SHADOW_ROOT, CUI_BRIDGE_SHADOW_TRACK,
                                  CUI_BRIDGE_SHADOW_FILL, CUI_BRIDGE_SHADOW_START_THUMB,
                                  CUI_BRIDGE_SHADOW_THUMB};
    const cui_id parts[] = {slider->id,
                            cui_base_slider_model_part_id_v1(slider->id, CUI_SLIDER_MODEL_TRACK),
                            cui_base_slider_model_part_id_v1(slider->id, CUI_SLIDER_MODEL_FILL),
                            cui_styled_slider_model_part_id_v1(slider->id, CUI_SLIDER_MODEL_START,
                                                               CUI_STYLED_SLIDER_SURFACE),
                            cui_styled_slider_model_part_id_v1(slider->id, CUI_SLIDER_MODEL_END,
                                                               CUI_STYLED_SLIDER_SURFACE)};

    cui_software *renderer = cui_software_create(360, 240, NULL);
    const size_t pixel_bytes = 360u * 240u * 4u;
    unsigned char *baseline = malloc(pixel_bytes);
    assert(renderer && baseline);
    cui_draw_list list = render(app, 0);
    assert(render_paint(renderer, &list));
    memcpy(baseline, cui_software_pixels(renderer, NULL, NULL), pixel_bytes);
    size_t semantic_count;
    (void)cui_semantics(app->ui, &semantic_count);
    cui_rect end_target = cui_bounds(
        app->ui, cui_base_slider_model_part_id_v1(slider->id, CUI_SLIDER_MODEL_END_THUMB));

    cui_bridge_box_shadows_v1 style = mixed();
    fail_part_allocation = 1;
    assert(set_part(app, node, CUI_BRIDGE_SHADOW_START_THUMB, &style) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(slider->part_shadows == NULL);
    for (size_t i = 0; i < sizeof roles / sizeof *roles; ++i) {
        const cui_bridge_shadow_target_v1 request = target(roles[i]);
        cui_bridge_shadow_target_info_v1 info;
        assert(cui_bridge_shadow_target_query_v1(app, node, sizeof request, &request, sizeof info,
                                                 &info) == CUI_BRIDGE_OK);
        assert(info.canonical_role == canonical[i] && (info.flags & CUI_BRIDGE_SHADOW_SUPPORTED));
        assert(!!(info.flags & CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION) == (i >= 3));
        uint32_t rgba = ((uint32_t)(0x20 + i) << 24) | 0x004040ffu;
        style.layers[0].rgba = style.layers[1].rgba = rgba;
        assert(set_part(app, node, roles[i], &style) == CUI_BRIDGE_OK);
    }
    assert(cui_bridge_set_box_shadows_v1(app, node, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    list = render(app, 0);
    for (size_t i = 0; i < sizeof parts / sizeof *parts; ++i)
        part_shadow_caster(list, app->ui, parts[i], (uint8_t)(0x20 + i), true);
    assert(render_paint(renderer, &list));
    assert(memcmp(baseline, cui_software_pixels(renderer, NULL, NULL), pixel_bytes));
    size_t after_semantics;
    (void)cui_semantics(app->ui, &after_semantics);
    cui_rect after = cui_bounds(
        app->ui, cui_base_slider_model_part_id_v1(slider->id, CUI_SLIDER_MODEL_END_THUMB));
    assert(!memcmp(&end_target, &after, sizeof after) && after_semantics == semantic_count);
    assert(cui_bounds(app->ui, parts[4]).w == end_target.w - 2);

    assert(cui_bridge_set_disabled(app, node, 1) == CUI_BRIDGE_OK);
    list = render(app, 0);
    for (size_t i = 0; i < sizeof parts / sizeof *parts; ++i)
        part_shadow_caster(list, app->ui, parts[i], (uint8_t)(0x20 + i), i < 3);
    assert(cui_bridge_set_disabled(app, node, 0) == CUI_BRIDGE_OK);
    const cui_bridge_slider_value_v1 single = {CUI_BRIDGE_SLIDER_SINGLE, 0, 0, 70};
    assert(cui_bridge_slider_model_configure_v1(app, node, sizeof config, &config, sizeof single,
                                                &single) == CUI_BRIDGE_OK);
    list = render(app, 0);
    part_shadow_caster(list, app->ui, parts[3], 0x23, false);
    part_shadow_caster(list, app->ui, parts[4], 0x24, true);
    assert(cui_bridge_slider_model_configure_v1(app, node, sizeof config, &config, sizeof range,
                                                &range) == CUI_BRIDGE_OK);
    list = render(app, 0);
    part_shadow_caster(list, app->ui, parts[3], 0x23, true);
    assert(!shadows(render(app, 2), CUI_DRAW_DROP_SHADOW));
    assert(!shadows(render(app, 3), CUI_DRAW_DROP_SHADOW));

    reset_part(app, node, CUI_BRIDGE_SHADOW_TRACK);
    reset_part(app, node, CUI_BRIDGE_SHADOW_THUMB);
    list = render(app, 0);
    part_shadow_caster(list, app->ui, parts[1], 0x21, false);
    part_shadow_caster(list, app->ui, parts[2], 0x22, true);
    part_shadow_caster(list, app->ui, parts[4], 0x24, false);
    reset_part(app, node, CUI_BRIDGE_SHADOW_FILL);
    reset_part(app, node, CUI_BRIDGE_SHADOW_START_THUMB);
    reset_part(app, node, CUI_BRIDGE_SHADOW_ROOT);
    assert(!slider->part_shadows);
    list = render(app, 0);
    assert(render_paint(renderer, &list));
    assert(!memcmp(baseline, cui_software_pixels(renderer, NULL, NULL), pixel_bytes));

    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_focus(app->ui, cui_base_slider_model_part_id_v1(slider->id, CUI_SLIDER_MODEL_END_THUMB));
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_RIGHT, 0, 0) ==
           CUI_BRIDGE_OK);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_OK);
    cui_bridge_slider_request_v1 request;
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK &&
           request.phase == CUI_BRIDGE_SLIDER_BEGIN);
    assert(cui_bridge_poll_slider_request_v1(app, sizeof request, &request) == CUI_BRIDGE_OK &&
           request.phase == CUI_BRIDGE_SLIDER_UPDATE && request.requested.end == 71);
    assert(set_part(app, node, CUI_BRIDGE_SHADOW_END_THUMB, &style) == CUI_BRIDGE_OK);
    assert(cui_bridge_accept_slider_request_v1(app, sizeof request.receipt, &request.receipt,
                                               sizeof request.requested,
                                               &request.requested) == CUI_BRIDGE_OK);
    free(baseline);
    cui_software_destroy(renderer);
    cui_bridge_destroy(app);
}

static void group_parts(void) {
    cui_bridge_node group;
    cui_bridge_app *app = create(CUI_BRIDGE_RADIO_GROUP, &group);
    cui_bridge_node a, b;
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "a", &a) == 0);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, "b", &b) == 0);
    assert(cui_bridge_set_text(app, a, "First") == 0 && cui_bridge_set_text(app, b, "Second") == 0);
    cui_bridge_box_shadows_v1 style = mixed();
    assert(set_part(app, group, CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(set_part(app, a, CUI_BRIDGE_SHADOW_INDICATOR, &style) == 0);
    assert(set_part(app, b, CUI_BRIDGE_SHADOW_ROOT, &style) == 0);
    cui_draw_list list = render(app, 0);
    assert(shadows(list, CUI_DRAW_DROP_SHADOW) == 2);
    /* All peers are named by the C group route, even the unstyled second indicator. */
    assert(cui_bounds(app->ui, bridge_indicator_id(&app->nodes[a.slot])).w > 0);
    assert(cui_bounds(app->ui, bridge_indicator_id(&app->nodes[b.slot])).w > 0);
    /* Exercise the real owner's captured slot map under reordered retained links. */
    app->nodes[group.slot].first_child = b.slot;
    app->nodes[group.slot].last_child = a.slot;
    app->nodes[b.slot].next_sibling = a.slot;
    app->nodes[a.slot].next_sibling = 0;
    app->nodes[group.slot].value = a.slot;
    list = render(app, 0);
    assert(shadows(list, CUI_DRAW_DROP_SHADOW) == 2 && app->nodes[group.slot].value == a.slot);
    assert(bridge_target_style(&app->nodes[a.slot], CUI_BRIDGE_SHADOW_INDICATOR));
    assert(!bridge_target_style(&app->nodes[b.slot], CUI_BRIDGE_SHADOW_INDICATOR));
    reset_part(app, a, CUI_BRIDGE_SHADOW_MAIN);
    assert(!app->nodes[a.slot].part_shadows);
    list = render(app, 0);
    assert(shadows(list, CUI_DRAW_DROP_SHADOW) == 1);
    cui_bridge_node root = {app->root, app->nodes[app->root].generation}, tabs, item;
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_TABS, "tabs", &tabs) == 0);
    assert(cui_bridge_node_create(app, tabs, CUI_BRIDGE_ITEM, "item", &item) == 0);
    assert(set_part(app, item, CUI_BRIDGE_SHADOW_INDICATOR, &style) == CUI_BRIDGE_INVALID_ARGUMENT);
    cui_bridge_shadow_target_v1 t = target(CUI_BRIDGE_SHADOW_INDICATOR);
    cui_bridge_shadow_target_info_v1 info = {0};
    assert(cui_bridge_shadow_target_query_v1(app, item, 16, &t, 16, &info) == 0);
    assert(!info.flags && info.canonical_role == UINT32_MAX);
    cui_bridge_destroy(app);
}
static void old_root_topology_unchanged(void) {
    cui_bridge_node group, button;
    cui_bridge_app *app = create(CUI_BRIDGE_GROUP_BOX, &group);
    assert(cui_bridge_node_create(app, group, CUI_BRIDGE_BUTTON, "nested", &button) == 0);
    cui_bridge_box_shadows_v1 style = mixed();
    assert(set_part(app, button, CUI_BRIDGE_SHADOW_ROOT, &style) == CUI_BRIDGE_INVALID_ARGUMENT);
    assert(!app->nodes[button.slot].part_shadows);
    assert(cui_bridge_set_box_shadows_v1(app, button, 224, &style) == 0);
    cui_draw_list list = render(app, 0);
    assert(shadows(list, CUI_DRAW_DROP_SHADOW) == 1);
    cui_bridge_destroy(app);
}
static void whole_group64(void) {
    cui_bridge_status status;
    cui_bridge_app *app =
        cui_bridge_create(&(cui_bridge_options){.struct_size = sizeof(cui_bridge_options),
                                                .abi_version = 1,
                                                .max_nodes = 80,
                                                .width = 360,
                                                .height = 240},
                          &status);
    assert(app && status == 0);
    cui_bridge_node root, group, items[64];
    assert(cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", &root) ==
           0);
    assert(cui_bridge_node_create(app, root, CUI_BRIDGE_RADIO_GROUP, "g", &group) == 0);
    for (unsigned i = 0; i < 64; ++i) {
        char key[24];
        snprintf(key, sizeof key, "item-%u", i);
        assert(cui_bridge_node_create(app, group, CUI_BRIDGE_ITEM, key, &items[i]) == 0);
    }
    cui_set_layout_debug(app->ui, true);
    cui_bridge_box_shadows_v1 style = mixed();
    assert(set_part(app, items[0], CUI_BRIDGE_SHADOW_ROOT, &style) == 0);
    render(app, 0);
    for (unsigned i = 0; i < 64; ++i)
        assert(!current_id(app->ui, bridge_indicator_id(&app->nodes[items[i].slot])));
    /* Empty still opts into naming every peer; capability query never allocates. */
    style.count = 0;
    cui_bridge_shadow_target_v1 t = target(CUI_BRIDGE_SHADOW_MAIN);
    cui_bridge_shadow_target_info_v1 info;
    fail_part_allocation = 1;
    size_t heap_before_query = part_heap_calls;
    for (unsigned i = 0; i < 64; ++i)
        assert(cui_bridge_shadow_target_query_v1(app, items[i], 16, &t, 16, &info) == 0 &&
               info.flags == 3);
    assert(fail_part_allocation == 1 && part_heap_calls == heap_before_query);
    fail_part_allocation = 0;
    assert(set_part(app, items[0], CUI_BRIDGE_SHADOW_MAIN, &style) == 0);
    render(app, 0);
    for (unsigned i = 0; i < 64; ++i)
        assert(current_id(app->ui, bridge_indicator_id(&app->nodes[items[i].slot])));
    reset_part(app, items[0], CUI_BRIDGE_SHADOW_INDICATOR);
    render(app, 0);
    for (unsigned i = 0; i < 64; ++i)
        assert(!current_id(app->ui, bridge_indicator_id(&app->nodes[items[i].slot])));
    assert(set_part(app, items[63], CUI_BRIDGE_SHADOW_MAIN, &style) == 0);
    assert(cui_bridge_node_remove(app, items[63]) == 0);
    render(app, 0);
    for (unsigned i = 0; i < 63; ++i)
        assert(!current_id(app->ui, bridge_indicator_id(&app->nodes[items[i].slot])));
    cui_bridge_destroy(app);
}
static cui_size measure_parts(void *user, cui_str text, float font) {
    (void)text;
    cui_bridge_app *app = user;
    assert(!cui_frame_paint_enabled(app->ui));
    bridge_apply_parts(app, &app->nodes[2]);
    return (cui_size){font * 4, font};
}
static void part_input_errors(void) {
    cui_bridge_node n;
    cui_bridge_app *app = create(CUI_BRIDGE_CHECKBOX, &n);
    cui_bridge_box_shadows_v1 style = mixed();
    assert(set_part(app, n, CUI_BRIDGE_SHADOW_INDICATOR, &style) == 0);
    cui_destroy(app->ui);
    app->ui = cui_create((cui_config){.measure = measure_parts, .measure_user = app});
    assert(app->ui);
    assert(cui_bridge_step(app, .016f) == 0);
    cui_bridge_rect b;
    assert(cui_bridge_node_bounds(app, n, &b) == 0);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, b.x + b.width / 2,
                                    b.y + b.height / 2) == 0);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, b.x + b.width / 2,
                                    b.y + b.height / 2) == 0);
    assert(cui_bridge_step(app, .016f) == 0);
    assert(app->nodes[n.slot].checked);
    app->run_dispatching = true;
    assert(set_part(app, n, CUI_BRIDGE_SHADOW_MAIN, &style) == 0);
    app->run_dispatching = false;
    assert(cui_begin_frame(app->ui, 360, 240, .016f));
    app->frame_error = CUI_BRIDGE_OK;
    bridge_apply_parts(app, &app->nodes[n.slot]);
    assert(app->frame_error == CUI_BRIDGE_CORE_ERROR);
    (void)cui_end_frame(app->ui);
    cui_clear_error(app->ui);
    render(app, 0);
    cui_destroy(app->ui);
    app->ui =
        cui_create((cui_config){.max_elements = 2, .measure = bridge_measure, .measure_user = app});
    assert(app->ui);
    assert(cui_bridge_step(app, .016f) == CUI_BRIDGE_CORE_ERROR);
    assert(bridge_target_style(&app->nodes[n.slot], CUI_BRIDGE_SHADOW_INDICATOR));
    cui_destroy(app->ui);
    app->ui = cui_create((cui_config){.measure = bridge_measure, .measure_user = app});
    assert(app->ui);
    render(app, 0);
    cui_bridge_shadow_target_v1 t = target(CUI_BRIDGE_SHADOW_MAIN);
    t.reserved = 1;
    assert(cui_bridge_set_target_box_shadows_v1(app, n, 16, &t, 224, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    app->stepping = true;
    assert(cui_bridge_set_target_box_shadows_v1(app, (cui_bridge_node){999, 999}, 0, NULL, 0,
                                                NULL) == CUI_BRIDGE_INVALID_STATE);
    app->stepping = false;
    cui_bridge_destroy(app);
}
static void click_control(cui_bridge_app *app, cui_id id) {
    cui_rect bounds = cui_bounds(app->ui, id);
    assert(bounds.w > 0 && bounds.h > 0);
    float x = bounds.x + bounds.w * .5f, y = bounds.y + bounds.h * .5f;
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_DOWN, x, y) == CUI_BRIDGE_OK);
    assert(cui_bridge_queue_pointer(app, CUI_BRIDGE_POINTER_UP, x, y) == CUI_BRIDGE_OK);
}

static void popup_shadow_bounds(cui_draw_list list, cui_context *ui, cui_id root, cui_id popup) {
    size_t root_count = 0, popup_count = 0;
    for (size_t i = 0; i < list.count; ++i) {
        const cui_draw_command *draw = &list.commands[i];
        if (draw->type != CUI_DRAW_DROP_SHADOW || draw->shadow.layer.color.r != 0x2a)
            continue;
        bool is_root = draw->shadow.layer.color.g == 0x13;
        const cui_id id = is_root ? root : popup;
        assert(id);
        cui_rect box = cui_bounds(ui, id);
        cui_rect caster = draw->shadow.caster;
        assert(caster.x == box.x && caster.y == box.y && caster.w == box.w && caster.h == box.h);
        if (is_root)
            ++root_count;
        else
            ++popup_count;
    }
    assert(root_count == (root != 0));
    assert(popup_count == (popup != 0));
}

static void picker_parts(cui_bridge_kind kind, bool keyed) {
    cui_bridge_node picker, table = {0};
    cui_bridge_app *app = create(keyed ? CUI_BRIDGE_DATA_TABLE : kind, &picker);
    if (keyed) {
        table = picker;
        const char *const columns[] = {"Schedule"};
        const char *const cells[] = {"Appointment"};
        const uint32_t rows[] = {7};
        cui_bridge_node cell;
        assert(cui_bridge_data_table_set_keyed(app, table, columns, 1, cells, rows, 1) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_data_table_cell_live_content_create_v1(app, table, 7, 0, "Cell", &cell) ==
               CUI_BRIDGE_OK);
        assert(cui_bridge_node_create(app, cell, kind, "Appointment", &picker) == CUI_BRIDGE_OK);
    }

    cui_bridge_node_record *node = bridge_node(app, picker);
    const bool color = kind == CUI_BRIDGE_COLOR_PICKER;
    const cui_id trigger = node->id;
    const cui_bridge_shadow_target_v1 main = target(CUI_BRIDGE_SHADOW_MAIN);
    const cui_bridge_shadow_target_v1 panel = target(CUI_BRIDGE_SHADOW_POPUP);
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, picker, sizeof main, &main, sizeof info, &info) ==
           CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_ROOT);
    assert(info.flags ==
           (CUI_BRIDGE_SHADOW_SUPPORTED | (color ? CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION : 0)));
    assert(cui_bridge_shadow_target_query_v1(app, picker, sizeof panel, &panel, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_POPUP);
    assert(info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    assert(!cui_bridge_box_shadows_supported_v1(kind));
    cui_bridge_box_shadows_v1 style = mixed();
    style.count = 1;
    style.layers[0].rgba = 0x2a13ffff;
    assert(set_part(app, picker, CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_OK);
    style.layers[0].rgba = 0x2a27ffff;
    assert(set_part(app, picker, CUI_BRIDGE_SHADOW_POPUP, &style) == CUI_BRIDGE_OK);
    assert(set_part(app, picker, CUI_BRIDGE_SHADOW_TRACK, &style) == CUI_BRIDGE_INVALID_ARGUMENT);
    memset(&style, 0, sizeof style);
    const cui_bridge_color_picker_popup_config_v1 config = {.struct_size = sizeof config};
    if (color) {
        popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
        assert(cui_bridge_color_picker_set_popup_v1(app, picker, &config) == CUI_BRIDGE_OK);
    }
    popup_shadow_bounds(render(app, 0), app->ui, trigger, 0);
    const cui_id popup = bridge_popup_overlay(node)->id;
    assert(popup);
    click_control(app, trigger);
    popup_shadow_bounds(render(app, 0), app->ui, trigger, popup);
    assert(bridge_popup_overlay(node)->open && !app->event_count);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    popup_shadow_bounds(render(app, 0), app->ui, trigger, 0);
    assert(!bridge_popup_overlay(node)->open && cui_focused(app->ui) == trigger);
    assert(!app->event_count);

    click_control(app, trigger);
    popup_shadow_bounds(render(app, 0), app->ui, trigger, popup);
    if (keyed) {
        assert(cui_bridge_data_table_set_loading_v1(app, table, 1) == CUI_BRIDGE_OK);
        popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
        bridge_finish_bounded_choices(app);
        assert(!bridge_popup_overlay(node)->open);
        assert(cui_bridge_data_table_set_loading_v1(app, table, 0) == CUI_BRIDGE_OK);
        popup_shadow_bounds(render(app, 0), app->ui, trigger, 0);
        click_control(app, trigger);
        popup_shadow_bounds(render(app, 0), app->ui, trigger, popup);
    }
    if (color) {
        assert(cui_bridge_color_picker_set_popup_v1(app, picker, NULL) == CUI_BRIDGE_OK);
        popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
    }
    reset_part(app, picker, CUI_BRIDGE_SHADOW_ROOT);
    if (color) {
        assert(cui_bridge_color_picker_set_popup_v1(app, picker, &config) == CUI_BRIDGE_OK);
        popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
        click_control(app, trigger);
    }
    popup_shadow_bounds(render(app, 0), app->ui, 0, popup);
    reset_part(app, picker, CUI_BRIDGE_SHADOW_POPUP);
    popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
    assert(bridge_popup_overlay(node)->open && !app->event_count);
    cui_bridge_destroy(app);
}

static void assert_choice_popup_semantics(cui_context *ui, cui_bridge_kind kind, cui_id trigger,
                                          cui_id popup, bool expanded) {
    const cui_semantic_popup expected = kind == CUI_BRIDGE_COMBOBOX || kind == CUI_BRIDGE_SELECT
                                            ? CUI_SEMANTIC_POPUP_LISTBOX
                                            : CUI_SEMANTIC_POPUP_MENU;
    size_t count;
    const cui_semantic *nodes = cui_semantics(ui, &count);
    bool found = false;
    for (size_t i = 0; i < count; ++i) {
        if (nodes[i].id == trigger) {
            found = true;
            assert(cui_semantic_popup_v1(ui, i) == expected);
            assert(nodes[i].details.controls == popup);
            assert(nodes[i].details.expanded == expanded);
        }
    }
    assert(found);
}

static void choice_parts(cui_bridge_kind kind, bool keyed) {
    cui_bridge_node choice, table = {0};
    cui_bridge_app *app = create(keyed ? CUI_BRIDGE_DATA_TABLE : kind, &choice);
    if (keyed) {
        table = choice;
        const char *const columns[] = {"Workflow"};
        const char *const cells[] = {"Draft"};
        uint32_t rows[] = {7};
        assert(cui_bridge_data_table_set_keyed(app, table, columns, 1, cells, rows, 1) ==
               CUI_BRIDGE_OK);
        if (kind == CUI_BRIDGE_SELECT) {
            assert(cui_bridge_data_table_cell_select_create_v1(app, table, 7, 0, "Status",
                                                               &choice) == CUI_BRIDGE_OK);
        } else {
            cui_bridge_node cell;
            assert(cui_bridge_data_table_cell_live_content_create_v1(app, table, 7, 0, "Cell",
                                                                     &cell) == CUI_BRIDGE_OK);
            assert(cui_bridge_node_create(app, cell, CUI_BRIDGE_COMBOBOX, "Search", &choice) ==
                   CUI_BRIDGE_OK);
            assert(cui_bridge_set_visual_size(app, choice, 92, 20) == CUI_BRIDGE_OK);
        }
    }
    if (kind == CUI_BRIDGE_COMBOBOX)
        assert(cui_bridge_set_text(app, choice, "") == CUI_BRIDGE_OK);
    bool split = kind == CUI_BRIDGE_DROPDOWN_BUTTON;
    cui_bridge_node option;
    assert(cui_bridge_node_create(app, choice, CUI_BRIDGE_ITEM, "draft", &option) == CUI_BRIDGE_OK);
    assert(cui_bridge_set_text(app, option, "Draft") == CUI_BRIDGE_OK);
    if (kind != CUI_BRIDGE_MENU)
        assert(cui_bridge_set_detail_text(app, choice, "Choose status") == CUI_BRIDGE_OK);
    cui_bridge_node_record *node = bridge_node(app, choice);
    cui_id root = node->id, trigger = split ? root | (UINT64_C(1) << 60) : root;
    cui_id popup = split ? node->menu_state.overlay.id : node->choice_popup.overlay.id;
    cui_bridge_shadow_target_v1 main = target(CUI_BRIDGE_SHADOW_MAIN);
    cui_bridge_shadow_target_v1 panel = target(CUI_BRIDGE_SHADOW_POPUP);
    cui_bridge_shadow_target_info_v1 info;
    assert(cui_bridge_shadow_target_query_v1(app, choice, sizeof main, &main, sizeof info, &info) ==
           CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_ROOT &&
           info.flags == CUI_BRIDGE_SHADOW_SUPPORTED);
    assert(cui_bridge_shadow_target_query_v1(app, choice, sizeof panel, &panel, sizeof info,
                                             &info) == CUI_BRIDGE_OK);
    assert(info.canonical_role == CUI_BRIDGE_SHADOW_POPUP &&
           info.flags == (CUI_BRIDGE_SHADOW_SUPPORTED | CUI_BRIDGE_SHADOW_CONDITIONAL_SUBMISSION));
    cui_bridge_box_shadows_v1 style = mixed();
    style.count = 1;
    style.layers[0].rgba = 0x2a13ffff;
    assert(cui_bridge_set_box_shadows_v1(app, choice, sizeof style, &style) ==
           CUI_BRIDGE_INVALID_ARGUMENT);
    assert(set_part(app, choice, CUI_BRIDGE_SHADOW_MAIN, &style) == CUI_BRIDGE_OK);
    style.layers[0].rgba = 0x2a27ffff;
    fail_part_allocation = 1;
    assert(set_part(app, choice, CUI_BRIDGE_SHADOW_POPUP, &style) == CUI_BRIDGE_OUT_OF_MEMORY);
    assert(!node->part_shadows);
    assert(set_part(app, choice, CUI_BRIDGE_SHADOW_POPUP, &style) == CUI_BRIDGE_OK);
    style.layers[0].rgba = 0;
    popup_shadow_bounds(render(app, 0), app->ui, root, 0);
    assert_choice_popup_semantics(app->ui, kind, trigger, popup, false);
    click_control(app, trigger);
    popup_shadow_bounds(render(app, 0), app->ui, root, popup);
    assert_choice_popup_semantics(app->ui, kind, trigger, popup, true);
    if (kind == CUI_BRIDGE_SELECT && !keyed) {
        /* Model remains open while an invalid viewport skips both boxes. */
        float height = app->height;
        app->height = 4;
        popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
        assert(node->choice_popup.overlay.open);
        app->height = height;
        popup_shadow_bounds(render(app, 0), app->ui, root, popup);
    }
    assert(!app->event_count);
    assert(cui_bridge_queue_key(app, CUI_BRIDGE_KEY_DOWN, CUI_BRIDGE_KEY_ESCAPE, 0, 0) ==
           CUI_BRIDGE_OK);
    popup_shadow_bounds(render(app, 0), app->ui, root, 0);
    assert_choice_popup_semantics(app->ui, kind, trigger, popup, false);
    assert(cui_focused(app->ui) == trigger && !app->event_count);

    click_control(app, trigger);
    popup_shadow_bounds(render(app, 0), app->ui, root, popup);
    reset_part(app, choice, CUI_BRIDGE_SHADOW_ROOT);
    popup_shadow_bounds(render(app, 0), app->ui, 0, popup);
    if (table.slot) {
        assert(cui_bridge_data_table_set_loading_v1(app, table, 1) == CUI_BRIDGE_OK);
        popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
        bridge_finish_bounded_choices(app);
        assert(!node->choice_popup.overlay.open && node->part_shadows && !app->event_count);
        assert(cui_bridge_data_table_set_loading_v1(app, table, 0) == CUI_BRIDGE_OK);
        popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
        click_control(app, trigger);
    }
    popup_shadow_bounds(render(app, 0), app->ui, 0, popup);
    click_control(app, bridge_node(app, option)->id);
    popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
    assert(app->event_count == 1);
    cui_bridge_event_ex event;
    char text[512];
    uint32_t required;
    assert(cui_bridge_poll_event_ex(app, &event, text, sizeof text, &required) == CUI_BRIDGE_OK);
    assert(event.type == CUI_BRIDGE_EVENT_CHANGE && event.node.slot == choice.slot &&
           event.selected.slot == option.slot);
    click_control(app, trigger);
    popup_shadow_bounds(render(app, 0), app->ui, 0, popup);
    assert(cui_bridge_set_disabled(app, choice, 1) == CUI_BRIDGE_OK);
    popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
    assert(!app->event_count);
    assert(cui_bridge_set_disabled(app, choice, 0) == CUI_BRIDGE_OK);
    /* Publish the enabled hit region before sending the next click. */
    popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
    click_control(app, trigger);
    popup_shadow_bounds(render(app, 0), app->ui, 0, popup);
    popup_shadow_bounds(render(app, 2), app->ui, 0, 0);
    popup_shadow_bounds(render(app, 3), app->ui, 0, 0);
    assert(node->part_shadows);
    reset_part(app, choice, CUI_BRIDGE_SHADOW_POPUP);
    assert(!node->part_shadows);
    popup_shadow_bounds(render(app, 0), app->ui, 0, 0);
    assert(!app->event_count);
    cui_bridge_destroy(app);
}

int main(void) {
    text_style_comparison();
    picker_parts(CUI_BRIDGE_DATE_PICKER, false);
    picker_parts(CUI_BRIDGE_DATE_TIME_PICKER, false);
    picker_parts(CUI_BRIDGE_DATE_TIME_PICKER, true);
    picker_parts(CUI_BRIDGE_COLOR_PICKER, false);
    choice_parts(CUI_BRIDGE_SELECT, false);
    choice_parts(CUI_BRIDGE_COMBOBOX, false);
    choice_parts(CUI_BRIDGE_MENU, false);
    choice_parts(CUI_BRIDGE_DROPDOWN_BUTTON, false);
    choice_parts(CUI_BRIDGE_SELECT, true);
    choice_parts(CUI_BRIDGE_COMBOBOX, true);
    part_roots();
    typed_slider_shadows();
    progress_shadows();
    content_frame_shadows();
    editing_root_shadows();
    group_parts();
    old_root_topology_unchanged();
    whole_group64();
    part_input_errors();
    printf("part node bytes=%zu; pointer=%zu; payloads=%zu/%zu\n", sizeof(cui_bridge_node_record),
           sizeof(void *), sizeof(bridge_part_shadows) + 224, sizeof(bridge_part_shadows) + 448);
    return 0;
}
