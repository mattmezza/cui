#include "cui.h"
#include "cui_platform.h"
#ifdef CUI_DISTRIBUTION_CONTROLS
#include "cui_components.h"
#endif
int main(void) {
    cui_context *ui = cui_create((cui_config){.width = 200, .height = 100});
    if (!ui)
        return 1;
    if (!cui_set_edit_clipboard(ui, &(cui_platform){0}))
        return 1;
    if (!cui_begin_frame(ui, 200, 100, 0))
        return 2;
    cui_begin_box(ui, cui_id_from(ui, "root"), (cui_box){.width = -1, .height = -1});
#ifdef CUI_DISTRIBUTION_CONTROLS
    cui_theme theme = cui_theme_light();
    cui_button(ui, cui_id_from(ui, "button"), &theme, cui_string("Vendored button"), false);
    cui_kbd(ui, cui_id_from(ui, "shortcut"), &theme, cui_string("Ctrl+K"));
    bool open = false;
    cui_collapsible(ui, cui_id_from(ui, "disclosure"), &theme, cui_string("More"), &open, false,
                    NULL, NULL);
    cui_choice_item item = {cui_id_from(ui, "tab"), cui_string("Tab"), false};
    cui_id selected = item.id;
    cui_tabs(ui, cui_id_from(ui, "tabs"), &theme, &item, 1, &selected, (cui_tabs_options){0}, NULL,
             NULL);
#else
    cui_text(ui, cui_string("Standalone C11 header"), 14, (cui_color){255, 255, 255, 255});
#endif
    cui_end_box(ui);
    cui_draw_list list = cui_end_frame(ui);
    int result = !list.count || cui_last_error(ui) != CUI_OK;
    cui_destroy(ui);
    return result;
}
