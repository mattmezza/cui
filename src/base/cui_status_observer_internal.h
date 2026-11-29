/* SPDX-License-Identifier: MIT */
#ifndef CUI_STATUS_OBSERVER_INTERNAL_H
#define CUI_STATUS_OBSERVER_INTERNAL_H
#include "cui/cui_status.h"

/* The private retained observer borrows the completed entry's userdata. */
cui_notification_advance cui_notification_update_retained(cui_notification_state *, cui_id,
                                                          double now, bool paused,
                                                          cui_notification_close_handler,
                                                          cui_notification_close_fn retained_close);
#endif
