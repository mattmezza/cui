use crate::{
    attachment, checked_value_notification_functions_v1, combobox_notifications, dialog,
    menu_command_notifications, App, AttachmentActionNotificationV1, ButtonGroupChange,
    ComboBoxChangeNotificationV1, DialogActionNotificationV1, DialogCloseNotificationV1,
    MenuCommandNotificationV1, NotificationRawV1, Result, ValueNotificationV1,
};

/// An optional payload supported by the bridge and this wrapper.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum InteractionNotificationCategoryV1 {
    Scalar,
    Text,
    Selection,
    AttachmentAction,
    DialogAction,
    DialogClose,
    ComboBoxChange,
    MenuCommand,
    ButtonGroupChange,
}

const VALUE_CATEGORIES: &[(u32, InteractionNotificationCategoryV1)] = {
    use InteractionNotificationCategoryV1::*;
    &[
        (1 << 2, Scalar),
        (1 << 3, Text),
        (1 << 4, Selection),
        (attachment::ACTION_MASK_V1, AttachmentAction),
        (1 << dialog::ACTION_PAYLOAD_V1, DialogAction),
        (1 << dialog::CLOSE_PAYLOAD_V1, DialogClose),
        (1 << combobox_notifications::PAYLOAD_V1, ComboBoxChange),
        (1 << menu_command_notifications::PAYLOAD_V1, MenuCommand),
    ]
};

fn known_value_mask(advertised: u32) -> u32 {
    advertised & VALUE_CATEGORIES.iter().fold(0, |mask, (bit, _)| mask | bit)
}

/// One owning snapshot of a retained interaction. Node references are optional
/// and can become stale. Captured text and historical handles remain usable.
#[derive(Clone, Debug)]
#[non_exhaustive]
pub enum InteractionNotificationV1 {
    Value(ValueNotificationV1),
    AttachmentAction(AttachmentActionNotificationV1),
    DialogAction(DialogActionNotificationV1),
    DialogClose(DialogCloseNotificationV1),
    ComboBoxChange(ComboBoxChangeNotificationV1),
    MenuCommand(MenuCommandNotificationV1),
    ButtonGroupChange(ButtonGroupChange),
}

impl App {
    /// List negotiated optional categories. An empty list still permits
    /// ordinary records. An incompatible provider returns an error and keeps
    /// the queue intact.
    pub fn interaction_notification_categories_v1(
        &self,
    ) -> Result<Vec<InteractionNotificationCategoryV1>> {
        let (advertised, _) = checked_value_notification_functions_v1()?;
        let mut categories: Vec<_> = VALUE_CATEGORIES
            .iter()
            .filter_map(|&(mask, category)| (advertised & mask != 0).then_some(category))
            .collect();
        if self.supports_button_group_selection() {
            categories.push(InteractionNotificationCategoryV1::ButtonGroupChange);
        }
        Ok(categories)
    }

    /// Consume one snapshot after `step` from the same queue as `dispatch`
    /// and the other polls. This never invokes a handler.
    pub fn poll_interaction_notification_v1(
        &mut self,
    ) -> Result<Option<InteractionNotificationV1>> {
        let (advertised, poll) = checked_value_notification_functions_v1()?;
        let enabled = known_value_mask(advertised);
        if self.supports_button_group_selection() {
            return self.poll_interaction_group_v1(enabled);
        }
        let Some((raw, text)) = self.read_value_notification_with_mask_v1(poll, enabled)? else {
            return Ok(None);
        };
        self.decode_interaction_value_v1(raw, text).map(Some)
    }

    pub(super) fn decode_interaction_value_v1(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<InteractionNotificationV1> {
        use InteractionNotificationV1::*;
        match raw.payload_kind {
            attachment::ACTION_PAYLOAD_V1 => {
                attachment::decode_action(raw, self.value_metadata_v1(raw, text))
                    .map(AttachmentAction)
            }
            dialog::ACTION_PAYLOAD_V1 => self.decode_dialog_action(raw, text).map(DialogAction),
            dialog::CLOSE_PAYLOAD_V1 => self.decode_dialog_close(raw, text).map(DialogClose),
            combobox_notifications::PAYLOAD_V1 => {
                self.decode_combobox_change(raw, text).map(ComboBoxChange)
            }
            menu_command_notifications::PAYLOAD_V1 => {
                self.decode_menu_command(raw, text).map(MenuCommand)
            }
            _ => self.decode_value_notification_v1(raw, text).map(Value),
        }
    }
}
