/* SPDX-License-Identifier: MIT */
#include <cui/cui_bridge.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void require(cui_bridge_app *app, cui_bridge_status status) {
    if (status == CUI_BRIDGE_OK)
        return;
    fprintf(stderr, "System preferences example failed (%d)\n", (int)status);
    cui_bridge_destroy(app);
    exit(EXIT_FAILURE);
}

int main(int argc, char **argv) {
    const int smoke = argc == 3 && strcmp(argv[2], "--smoke") == 0;
    if (argc != 2 && !smoke) {
        fprintf(stderr, "Usage: %s FONT_PATH [--smoke]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const cui_bridge_options options = {
        .struct_size = sizeof options,
        .abi_version = CUI_BRIDGE_ABI_VERSION,
        .backend = CUI_BRIDGE_BACKEND_SDL,
        .title_utf8 = "Workspace preferences",
        .width = 500,
        .height = 240,
        .font_path_utf8 = argv[1],
    };
    cui_bridge_status status;
    cui_bridge_app *app = cui_bridge_create(&options, &status);
    require(app, status);
    require(app, cui_bridge_follow_system_accessibility_v1(
                     app, CUI_BRIDGE_SYSTEM_HIGH_CONTRAST | CUI_BRIDGE_SYSTEM_REDUCED_MOTION));

    cui_bridge_node root, label, input;
    require(app, cui_bridge_node_create(app, (cui_bridge_node){0}, CUI_BRIDGE_COLUMN, "workspace",
                                        &root));
    const cui_bridge_container_layout_v1 layout = {
        .struct_size = sizeof layout,
        .schema_version = CUI_BRIDGE_CONTAINER_LAYOUT_V1,
        .padding_left = 24,
        .padding_right = 24,
        .padding_top = 24,
        .padding_bottom = 24,
    };
    require(app, cui_bridge_set_container_layout_v1(app, root, &layout));
    require(app, cui_bridge_set_gap(app, root, 12));
    require(app, cui_bridge_node_create(app, root, CUI_BRIDGE_LABEL, "name-label", &label));
    require(app, cui_bridge_set_text(app, label, "Workspace name"));
    require(app, cui_bridge_node_create(app, root, CUI_BRIDGE_INPUT, "Workspace name", &input));
    require(app, cui_bridge_set_text(app, input, "Atlas"));

    status = smoke ? cui_bridge_step(app, 0) : cui_bridge_run(app, NULL, NULL);
    if (status != CUI_BRIDGE_CLOSED)
        require(app, status);
    cui_bridge_destroy(app);
    return EXIT_SUCCESS;
}
