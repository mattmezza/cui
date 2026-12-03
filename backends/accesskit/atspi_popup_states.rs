        // SPDX-License-Identifier: MIT
        if state.has_popup().is_some() {
            atspi_state.insert(State::HasPopup);
            if let Some(expanded) = state.data().is_expanded() {
                atspi_state.insert(State::Expandable);
                if expanded {
                    atspi_state.insert(State::Expanded);
                }
            }
        }
