        // SPDX-License-Identifier: MIT
        if state.has_popup().is_some() {
            atspi_state.insert(State::HasPopup);
        }
        if let Some(expanded) = state.data().is_expanded() {
            atspi_state.insert(State::Expandable);
            if expanded {
                atspi_state.insert(State::Expanded);
            }
        }

        if state.is_disabled() {
            atspi_state.remove(State::Editable);
        } else {
            atspi_state.insert(State::Enabled | State::Sensitive);
        }
        if state.is_read_only_supported() && state.is_read_only() {
            atspi_state.insert(State::ReadOnly);
        }
