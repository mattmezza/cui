/* SPDX-License-Identifier: MIT */
#include "cui/cui_bridge.h"
#include "cui/cui_text.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HEADLINE_FACE = 7, CONDENSED_HEADLINE_FACE = 8 };

typedef struct {
    cui_bridge_app *app;
    cui_bridge_node header, title, note, toggle, width_toggle;
    bool large, condensed;
} workspace;

static void require(cui_bridge_status status) {
    if (status != CUI_BRIDGE_OK) {
        fprintf(stderr, "%s\n", cui_bridge_status_message(status));
        exit(EXIT_FAILURE);
    }
}

static void verify(bool value, const char *message) {
    if (!value) {
        fprintf(stderr, "%s\n", message);
        exit(EXIT_FAILURE);
    }
}

static cui_bridge_node add(cui_bridge_app *app, cui_bridge_node parent, cui_bridge_kind kind,
                           const char *key, const char *text) {
    cui_bridge_node node;
    require(cui_bridge_node_create(app, parent, kind, key, &node));
    if (text)
        require(cui_bridge_set_text(app, node, text));
    return node;
}

static cui_bridge_status set_heading(const workspace *view) {
    const cui_bridge_text_defaults_v2 typography = {
        .struct_size = sizeof typography,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = view->condensed ? CONDENSED_HEADLINE_FACE : HEADLINE_FACE,
        .font_size = view->large ? 30 : 24,
        .line_height = view->large ? 40 : 32};
    return cui_bridge_set_text_defaults_v2(view->app, view->header, &typography);
}

static void set_comparison_width(workspace *view, float width) {
    const cui_bridge_label_layout_v2 layout = {.struct_size = sizeof layout,
                                               .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V2,
                                               .width = width,
                                               .max_lines = 3};
    require(cui_bridge_label_configure_layout_v2(view->app, view->title, &layout));
}

static void build(workspace *view, bool compare_widths) {
    cui_bridge_app *app = view->app;
    cui_bridge_node root = add(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "root", NULL);
    require(cui_bridge_set_gap(app, root, 10));
    view->header = add(app, root, CUI_BRIDGE_COLUMN, "header", NULL);
    require(set_heading(view));
    const char *title =
        compare_widths ? "Workspace overview and release notes" : "Workspace overview";
    view->title = add(app, view->header, CUI_BRIDGE_LABEL, "title", title);
    if (compare_widths) {
        require(cui_bridge_set_visual_size(app, view->header, -1, 0));
        set_comparison_width(view, -1);
    }

    cui_bridge_node notes = add(app, root, CUI_BRIDGE_COLUMN, "notes", NULL);
    const cui_bridge_text_defaults_v2 body = {.struct_size = sizeof body,
                                              .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
                                              .fields = CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
                                              .line_height = 24};
    require(cui_bridge_set_text_defaults_v2(app, notes, &body));
    (void)add(app, notes, CUI_BRIDGE_LABEL, "caption", "Release note");
    view->note = add(app, notes, CUI_BRIDGE_TEXTAREA, "draft", "Prepare the next update.");

    cui_bridge_node counts = add(app, root, CUI_BRIDGE_COLUMN, "counts", NULL);
    const cui_bridge_text_defaults_v2 table_type = {
        .struct_size = sizeof table_type,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = HEADLINE_FACE,
        .font_size = 15,
        .line_height = 23,
    };
    require(cui_bridge_set_text_defaults_v2(app, counts, &table_type));
    cui_bridge_node table = add(app, counts, CUI_BRIDGE_TABLE, "Release queue", NULL);
    require(cui_bridge_set_visual_size(app, table, 360, 0));
    cui_bridge_node columns = add(app, table, CUI_BRIDGE_ITEM, "columns", NULL);
    (void)add(app, columns, CUI_BRIDGE_ITEM, "team", "Team");
    (void)add(app, columns, CUI_BRIDGE_ITEM, "pending", "Pending");
    cui_bridge_node row = add(app, table, CUI_BRIDGE_ITEM, "platform", NULL);
    (void)add(app, row, CUI_BRIDGE_ITEM, "name", "Platform");
    (void)add(app, row, CUI_BRIDGE_ITEM, "count", "3 updates");
    view->toggle = add(app, root, CUI_BRIDGE_BUTTON, "scale", "Change heading size");
    if (compare_widths)
        view->width_toggle = add(app, root, CUI_BRIDGE_BUTTON, "width", "Use condensed heading");
}

static cui_bridge_status after_frame(void *user) {
    workspace *view = user;
    cui_bridge_event event;
    cui_bridge_status status;
    while ((status = cui_bridge_poll_event(view->app, &event)) == CUI_BRIDGE_OK) {
        if (event.type != CUI_BRIDGE_EVENT_CLICK)
            continue;
        if (event.node.slot == view->toggle.slot) {
            view->large = !view->large;
            status = set_heading(view);
            if (status != CUI_BRIDGE_OK)
                return status;
        } else if (event.node.slot == view->width_toggle.slot) {
            view->condensed = !view->condensed;
            status = set_heading(view);
            if (status != CUI_BRIDGE_OK)
                return status;
            status = cui_bridge_set_text(view->app, view->width_toggle,
                                         view->condensed ? "Use regular heading"
                                                         : "Use condensed heading");
            if (status != CUI_BRIDGE_OK)
                return status;
        }
    }
    return status == CUI_BRIDGE_EMPTY ? CUI_BRIDGE_OK : status;
}

static cui_bridge_rect bounds(workspace *view, cui_bridge_node node) {
    cui_bridge_rect rect;
    require(cui_bridge_node_bounds(view->app, node, &rect));
    return rect;
}

static void click(workspace *view, cui_bridge_node node) {
    const cui_bridge_rect button = bounds(view, node);
    const float x = button.x + button.width / 2, y = button.y + button.height / 2;
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_DOWN, x, y));
    require(cui_bridge_queue_pointer(view->app, CUI_BRIDGE_POINTER_UP, x, y));
    require(cui_bridge_step(view->app, .016f));
    require(after_frame(view));
    require(cui_bridge_step(view->app, .016f));
}

static void check_headless(workspace *view) {
    require(cui_bridge_step(view->app, .016f));
    const cui_bridge_rect title = bounds(view, view->title);
    click(view, view->toggle);
    const cui_bridge_rect large = bounds(view, view->title);
    verify(title.height == 32 && large.height == 40 && large.width > title.width,
           "The heading did not reflow after activation.");
    char text[64];
    uint32_t length;
    require(cui_bridge_get_text(view->app, view->note, text, sizeof text, &length));
    verify(!strcmp(text, "Prepare the next update."), "The edit model changed during reflow.");
}

static void check_native(workspace *view, const char *regular, const char *alternate) {
    require(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE,
                                             CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, regular));
    require(cui_bridge_step(view->app, .016f));
    const cui_bridge_rect initial = bounds(view, view->title);
    require(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE,
                                             CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, alternate));
    require(cui_bridge_step(view->app, .016f));
    const cui_bridge_rect updated = bounds(view, view->title);
    verify(initial.width != updated.width && initial.height == 32 && updated.height == 32,
           "Replacing the native face did not refresh text measurement.");
    verify(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL,
                                            0, 0, "") == CUI_BRIDGE_INVALID_ARGUMENT,
           "An empty font path was accepted.");
    verify(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL,
                                            0, 0,
                                            "cui-missing-test-font.otf") == CUI_BRIDGE_CORE_ERROR,
           "An unreadable font path was accepted.");
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).width == updated.width,
           "A rejected font replacement changed the active face.");

    require(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_THIN,
                                             0, 0, regular));
    require(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE,
                                             CUI_BRIDGE_FONT_WEIGHT_NORMAL, 1, 0, alternate));
    cui_bridge_text_defaults_v2 weight = {
        .struct_size = sizeof weight,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_WEIGHT |
                  CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE | CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT,
        .family = HEADLINE_FACE,
        .weight = CUI_BRIDGE_FONT_WEIGHT_THIN,
        .font_size = 24,
        .line_height = 32};
    require(cui_bridge_set_text_defaults_v2(view->app, view->header, &weight));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).width == initial.width, "Thin selected the wrong face.");
    weight.fields |= CUI_BRIDGE_TEXT_DEFAULT_ITALIC;
    weight.weight = CUI_BRIDGE_FONT_WEIGHT_NORMAL;
    weight.italic = 1;
    require(cui_bridge_set_text_defaults_v2(view->app, view->header, &weight));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).width == updated.width, "Italic selected the wrong face.");
    weight.weight = CUI_BRIDGE_FONT_WEIGHT_COUNT;
    verify(cui_bridge_set_text_defaults_v2(view->app, view->header, &weight) ==
               CUI_BRIDGE_INVALID_ARGUMENT,
           "An invalid weight was accepted.");
    require(set_heading(view));

    for (uint32_t family = 100; family < 161; ++family)
        require(cui_bridge_register_font_face_v1(view->app, family, CUI_BRIDGE_FONT_WEIGHT_BOLD, 0,
                                                 0, regular));
    verify(cui_bridge_register_font_face_v1(view->app, 161, CUI_BRIDGE_FONT_WEIGHT_BOLD, 0, 0,
                                            regular) == CUI_BRIDGE_CAPACITY,
           "The retained font registry exceeded its limit.");
    require(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE,
                                             CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, regular));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).width == initial.width,
           "Replacing an existing face at capacity failed.");

    const cui_bridge_text_defaults_v2 tracked = {
        .struct_size = sizeof tracked,
        .schema_version = CUI_BRIDGE_TEXT_DEFAULTS_V2,
        .fields = CUI_BRIDGE_TEXT_DEFAULT_FAMILY | CUI_BRIDGE_TEXT_DEFAULT_FONT_SIZE |
                  CUI_BRIDGE_TEXT_DEFAULT_LINE_HEIGHT | CUI_BRIDGE_TEXT_DEFAULT_LETTER_SPACING,
        .family = HEADLINE_FACE,
        .font_size = 24,
        .line_height = 32,
        .letter_spacing = 2};
    cui_bridge_status status = cui_bridge_set_text_defaults_v2(view->app, view->header, &tracked);
    if (status == CUI_BRIDGE_BACKEND_UNAVAILABLE && !getenv("CUI_TEST_BRIDGE_TRACKING"))
        return;
    require(status);
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).width > initial.width + 10,
           "Native tracking did not expand the heading.");
}

static void set_test_heading(workspace *view, const char *fallback) {
    const char *fallbacks[] = {fallback};
    require(cui_bridge_set_font_fallbacks(view->app, fallbacks, 1));
    require(cui_bridge_set_text(view->app, view->title, "WW WW"));
    const cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout, .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1, .width = 68};
    require(cui_bridge_label_configure_layout_v1(view->app, view->title, &layout));
}

static void register_heading_widths(workspace *view, const char *path, const char *body) {
    const char *fallbacks[] = {body};
    require(cui_bridge_set_font_fallbacks(view->app, fallbacks, 1));
    const cui_bridge_font_axis_v1 normal = {CUI_FONT_AXIS_TAG('w', 'd', 't', 'h'), 100};
    const cui_bridge_font_axis_v1 condensed = {normal.tag, 75};
    require(cui_bridge_register_font_face_with_axes_v1(
        view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path, &normal, 1));
    require(cui_bridge_register_font_face_with_axes_v1(view->app, CONDENSED_HEADLINE_FACE,
                                                       CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path,
                                                       &condensed, 1));
}

static void check_width_toggle(workspace *view) {
    require(cui_bridge_step(view->app, .016f));
    const cui_bridge_rect responsive = bounds(view, view->title);
    verify(responsive.width > 360 && responsive.height > 0,
           "The comparison heading did not fill the available width.");

    require(cui_bridge_set_text(view->app, view->title, "WW WW"));
    require(cui_bridge_set_text(view->app, view->note, "Keep this draft while changing fonts."));
    const cui_bridge_label_layout_v1 layout = {
        .struct_size = sizeof layout, .schema_version = CUI_BRIDGE_LABEL_LAYOUT_V1, .width = 60};
    require(cui_bridge_label_configure_layout_v1(view->app, view->title, &layout));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 64, "Regular heading should wrap to two rows.");
    click(view, view->width_toggle);
    verify(view->condensed && bounds(view, view->title).height == 32,
           "The condensed heading should fit on one row at the same size.");
    click(view, view->width_toggle);
    verify(!view->condensed && bounds(view, view->title).height == 64,
           "The regular heading should wrap again after switching back.");
    char text[64];
    uint32_t length;
    require(cui_bridge_get_text(view->app, view->note, text, sizeof text, &length));
    verify(!strcmp(text, "Keep this draft while changing fonts."),
           "Font switch changed the draft.");
}

static void check_variable(workspace *view, const char *path, const char *fallback) {
    set_test_heading(view, fallback);
    const cui_bridge_font_axis_v1 narrow = {0x77647468u, 60}; /* wdth */
    const cui_bridge_font_axis_v1 wide = {narrow.tag, 140};
    require(cui_bridge_register_font_face_with_axes_v1(
        view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path, &narrow, 1));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 32, "Condensed instance did not fit.");
    verify(cui_bridge_register_font_face_with_axes_v1(view->app, HEADLINE_FACE,
                                                      CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path,
                                                      NULL, 1) == CUI_BRIDGE_INVALID_ARGUMENT,
           "A missing axis list was accepted.");
    const cui_bridge_font_axis_v1 invalid = {narrow.tag, 160};
    verify(cui_bridge_register_font_face_with_axes_v1(view->app, HEADLINE_FACE,
                                                      CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path,
                                                      &invalid, 1) == CUI_BRIDGE_CORE_ERROR,
           "An out-of-range axis was accepted.");
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 32, "An invalid axis changed the active face.");
    require(cui_bridge_register_font_face_with_axes_v1(
        view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path, &wide, 1));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 64, "Wide instance did not reflow the heading.");
    require(cui_bridge_register_font_face_with_axes_v1(
        view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path, &narrow, 1));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 32, "Restoring the compact face did not reflow.");
}

static void check_collection(workspace *view, const char *path, const char *fallback) {
    set_test_heading(view, fallback);
    require(cui_bridge_register_font_face_v1(view->app, HEADLINE_FACE,
                                             CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 64, "Legacy registration did not use face zero.");
    require(cui_bridge_register_font_face_with_axes_v2(
        view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path, 1, 1, NULL, 0));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 32, "Named compact instance did not fit.");
    verify(cui_bridge_register_font_face_with_axes_v2(view->app, HEADLINE_FACE,
                                                      CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path, 2,
                                                      0, NULL, 0) == CUI_BRIDGE_CORE_ERROR,
           "An out-of-range face was accepted.");
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 32, "An invalid face changed the active layout.");
    const cui_bridge_font_axis_v1 wide = {0x77647468u, 140}; /* wdth */
    require(cui_bridge_register_font_face_with_axes_v2(
        view->app, HEADLINE_FACE, CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, path, 1, 1, &wide, 1));
    require(cui_bridge_step(view->app, .016f));
    verify(bounds(view, view->title).height == 64, "An axis override did not reflow the heading.");
}

int main(int argc, char **argv) {
    const bool variable = argc == 4 && !strcmp(argv[1], "--check-axes");
    const bool collection = argc == 4 && !strcmp(argv[1], "--check-collection");
    const bool check_width = argc == 4 && !strcmp(argv[1], "--check-width");
    const bool compare_widths = check_width || (argc == 4 && !strcmp(argv[1], "--native-width"));
    const bool hidden =
        variable || collection || check_width || (argc == 4 && !strcmp(argv[1], "--check-native"));
    const bool native = hidden || compare_widths || (argc == 4 && !strcmp(argv[1], "--native"));
    if (argc != 1 && !native) {
        fprintf(stderr,
                "Usage: %s [--native BODY_FONT HEADLINE_FONT]\n"
                "       %s --native-width BODY_FONT VARIABLE_FONT\n",
                argv[0], argv[0]);
        return EXIT_FAILURE;
    }
    const cui_bridge_options options = {.struct_size = sizeof options,
                                        .abi_version = CUI_BRIDGE_ABI_VERSION,
                                        .backend = native ? CUI_BRIDGE_BACKEND_SDL
                                                          : CUI_BRIDGE_BACKEND_NONE,
                                        .font_path_utf8 = native ? argv[2] : NULL,
                                        .title_utf8 = "Workspace typography",
                                        .width = 520,
                                        .height = 340};
    const cui_bridge_window_options window = {
        .struct_size = sizeof window, .version = 1, .initially_hidden = hidden};
    cui_bridge_status status;
    workspace view = {.app = cui_bridge_create_with_window_options(&options, &window, &status)};
    require(status);
    build(&view, compare_widths);
    if (compare_widths)
        register_heading_widths(&view, argv[3], argv[2]);
    if (check_width)
        check_width_toggle(&view);
    else if (variable)
        check_variable(&view, argv[3], argv[2]);
    else if (collection)
        check_collection(&view, argv[3], argv[2]);
    else if (hidden)
        check_native(&view, argv[2], argv[3]);
    else if (native) {
        if (!compare_widths)
            require(cui_bridge_register_font_face_v1(view.app, HEADLINE_FACE,
                                                     CUI_BRIDGE_FONT_WEIGHT_NORMAL, 0, 0, argv[3]));
        status = cui_bridge_run(view.app, after_frame, &view);
    } else
        check_headless(&view);
    cui_bridge_destroy(view.app);
    if (status != CUI_BRIDGE_CLOSED)
        require(status);
    return EXIT_SUCCESS;
}
