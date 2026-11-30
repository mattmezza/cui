/* SPDX-License-Identifier: MIT */
#include "cui/cui_button_styles.h"
#include "cui/cui_hover_card_extended.h"
#include <type_traits>
static_assert(std::is_trivially_copyable<cui_hover_card_contact>::value, "caller workspace");
static_assert(std::is_trivially_copyable<cui_hover_lifecycle_event>::value, "copied event");
static_assert(std::is_trivially_copyable<cui_button_paint_patch>::value, "copied paint patch");
int main() {
    const auto result =
        cui_begin_hover_card_extended(nullptr, 0, nullptr, nullptr, {}, {}, nullptr, nullptr, {});
    const auto raw =
        cui_begin_hover_card_with_release(nullptr, 0, nullptr, nullptr, {}, {}, nullptr, nullptr,
                                          CUI_HOVER_CARD_RELEASE_RAW_PRIMARY, {});
    const auto scoped =
        cui_begin_hover_card_focus_v1(nullptr, 0, nullptr, nullptr, {}, {}, nullptr, nullptr, {});
    const auto routed = cui_begin_hover_card_routed_focus_v1(nullptr, 0, nullptr, nullptr, {}, {},
                                                             nullptr, nullptr, {});
    return result.lifecycle.valid || raw.lifecycle.valid || scoped.lifecycle.valid ||
                   routed.lifecycle.valid
               ? 1
               : 0;
}
