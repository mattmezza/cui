use crate::{
    attachment, checked_value_notification_functions_v1, combobox_notifications,
    command_notifications, data_table_columns, data_table_interactions, data_table_row_headers,
    data_table_selection,
    dialog, disclosure, input_submit,
    menu_command_notifications, tree_notifications, App, AttachmentActionNotificationV1,
    ButtonGroupChange, ComboBoxChangeNotificationV1, CommandNotificationV1,
    DataTableColumnNotificationV1, DataTableInteractionNotificationV1,
    DataTableRowHeaderNotificationV1,
    DataTableSelectionSetNotificationV1, Date, DialogActionNotificationV1,
    DialogCloseNotificationV1, DisclosureChangeNotificationV1, InputSubmitNotificationV1, Kind,
    MenuCommandNotificationV1, MetadataV1, NotificationRawV1, RawNode, Result, Time,
    TreeActivationNotificationV1, TreeChangeNotificationV1, ValueNotificationV1,
    NOTIFICATION_PROTOCOL_ERROR,
};

pub(super) const DATE_PAYLOAD: u32 = 13;
pub(super) const TIME_PAYLOAD: u32 = 14;
pub(super) const COLOR_PAYLOAD: u32 = 15;

pub(super) fn is_picker_payload(tag: u32) -> bool {
    matches!(tag, DATE_PAYLOAD | TIME_PAYLOAD | COLOR_PAYLOAD)
}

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
    DateChange,
    TimeChange,
    ColorChange,
    Command,
    TreeChange,
    TreeActivation,
    InputSubmit,
    DisclosureChange,
    DataTableInteraction,
    DataTableColumn,
    DataTableRowHeader,
    DataTableSelectionSet,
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
        (1 << DATE_PAYLOAD, DateChange),
        (1 << TIME_PAYLOAD, TimeChange),
        (1 << COLOR_PAYLOAD, ColorChange),
        (1 << command_notifications::PAYLOAD_V1, Command),
        (1 << tree_notifications::PAYLOAD_V1, TreeChange),
        (
            1 << tree_notifications::ACTIVATION_PAYLOAD_V1,
            TreeActivation,
        ),
        (input_submit::CATEGORY_V1, InputSubmit),
        (disclosure::CATEGORY_V1, DisclosureChange),
        (data_table_interactions::CATEGORY_V1, DataTableInteraction),
        (data_table_columns::CATEGORY_V1, DataTableColumn),
        (data_table_row_headers::CATEGORY_V1, DataTableRowHeader),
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
    /// The single selected date from a Calendar or DatePicker.
    DateChange(MetadataV1, Date),
    /// The committed 24-hour time from a default TimeField.
    TimeChange(MetadataV1, Time),
    /// An unsigned packed RRGGBBAA from a ColorPicker.
    ColorChange(MetadataV1, u32),
    Command(CommandNotificationV1),
    TreeChange(TreeChangeNotificationV1),
    TreeActivation(TreeActivationNotificationV1),
    InputSubmit(InputSubmitNotificationV1),
    DisclosureChange(DisclosureChangeNotificationV1),
    DataTableInteraction(DataTableInteractionNotificationV1),
    DataTableColumn(DataTableColumnNotificationV1),
    DataTableRowHeader(DataTableRowHeaderNotificationV1),
    DataTableSelectionSet(DataTableSelectionSetNotificationV1),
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
        if self.supports_data_table_selection_set_events() {
            categories.push(InteractionNotificationCategoryV1::DataTableSelectionSet);
        }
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
        let collection = data_table_selection::collection_poll();
        if collection.is_some() || self.supports_button_group_selection() {
            return self.poll_interaction_collection_v1(enabled, collection);
        }
        let Some((raw, text)) = self.read_value_notification_with_mask_v1(poll, enabled, true)?
        else {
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
            DATE_PAYLOAD | TIME_PAYLOAD | COLOR_PAYLOAD => self.decode_picker(raw, text),
            command_notifications::PAYLOAD_V1 => self.decode_command(raw, text).map(Command),
            tree_notifications::PAYLOAD_V1 => self.decode_tree_change(raw, text).map(TreeChange),
            tree_notifications::ACTIVATION_PAYLOAD_V1 => {
                self.decode_tree_activation(raw, text).map(TreeActivation)
            }
            input_submit::PAYLOAD_V1 => self.decode_input_submit(raw, text).map(InputSubmit),
            disclosure::PAYLOAD_V1 => self
                .decode_disclosure_change(raw, text)
                .map(DisclosureChange),
            data_table_row_headers::PAYLOAD_V1 => self
                .decode_data_table_row_header(raw, text)
                .map(DataTableRowHeader),
            data_table_columns::PAYLOAD_V1 => self
                .decode_data_table_column(raw, text)
                .map(DataTableColumn),
            data_table_interactions::PAYLOAD_V1 => self
                .decode_data_table_interaction(raw, text)
                .map(DataTableInteraction),
            _ => self.decode_value_notification_v1(raw, text).map(Value),
        }
    }

    pub(super) fn decode_picker(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<InteractionNotificationV1> {
        if raw.kind != 2
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.legacy.checked != 0
            || raw.legacy.selected != RawNode::default()
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let metadata = self.value_metadata_v1(raw, text);
        use InteractionNotificationV1::*;
        match raw.payload_kind {
            DATE_PAYLOAD => {
                let date = unsafe { raw.payload.date };
                if (raw.node_kind != Kind::Calendar as u32
                    && raw.node_kind != Kind::DatePicker as u32)
                    || !valid_date(date)
                    || raw.legacy.value
                        != f64::from(date.year * 10000 + date.month * 100 + date.day)
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                Ok(DateChange(metadata, date))
            }
            TIME_PAYLOAD => {
                let time = unsafe { raw.payload.time };
                if raw.node_kind != Kind::TimeField as u32
                    || time.hour > 23
                    || time.minute > 59
                    || time.second > 59
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                Ok(TimeChange(metadata, time))
            }
            COLOR_PAYLOAD => {
                let rgba = unsafe { raw.payload.color_rgba };
                if raw.node_kind != Kind::ColorPicker as u32 || raw.legacy.value != f64::from(rgba)
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                Ok(ColorChange(metadata, rgba))
            }
            _ => Err(NOTIFICATION_PROTOCOL_ERROR),
        }
    }
}

fn valid_date(date: Date) -> bool {
    if !(1..=9999).contains(&date.year) || !(1..=12).contains(&date.month) || date.day < 1 {
        return false;
    }
    let days = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
    let leap = date.year % 4 == 0 && (date.year % 100 != 0 || date.year % 400 == 0);
    let adjustment = i32::from(date.month == 2 && leap);
    date.day <= days[(date.month - 1) as usize] + adjustment
}
