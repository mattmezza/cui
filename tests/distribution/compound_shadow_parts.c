/* SPDX-License-Identifier: MIT */
/* Compile selective Status and Media implementations and check umbrella declarations. */
#ifdef CUI_COMPOUND_SHADOW_UMBRELLA
#include "cui_all.h"
#else
#define CUI_STATUS_IMPLEMENTATION
#define CUI_MEDIA_IMPLEMENTATION
#include "cui_content.h"
#include "cui_media.h"
#include "cui_message.h"
#include "cui_status.h"
#endif
#include "cui_media_events.h"
#include <assert.h>
int main(void) {
    assert(cui_bubble_part_id(1, CUI_BUBBLE_PART_SURFACE));
    assert(cui_message_part_id(1, CUI_MESSAGE_PART_HEADER));
    assert(cui_message_body_id(1, 255));
    assert(cui_message_scroller_part_id(1, CUI_MESSAGE_SCROLLER_PART_VIEWPORT));
    cui_message_scroller_state *s =
        cui_message_scroller_create((cui_message_scroller_config){2, 1, 20});
    assert(s && cui_message_scroller_row_id(1, s, 0));
    assert(!cui_message_scroller_row_id(1, s, 1));
    cui_message_scroller_destroy(s);
    assert(cui_notification_part_id(1, (cui_notification_id){1, 1}, CUI_NOTIFICATION_PART_CARD));
    assert(cui_attachment_part_id(1, CUI_ATTACHMENT_PART_MEDIA));
    assert(cui_attachment_child_part_id(1, 127, CUI_ATTACHMENT_CHILD_PART_RETRY));
    cui_attachment_options o = cui_attachment_options_default();
    cui_attachment_metadata_style typography = {0};
    assert(!cui_attachment_with_metadata(NULL, 1, NULL, NULL, o, typography).valid);
    assert(!cui_attachment_events_with_metadata(NULL, 1, NULL, NULL, o, typography,
                                                (cui_attachment_handler){0})
                .control.valid);
    return 0;
}
