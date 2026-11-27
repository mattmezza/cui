use crate::{
    checked_value_notification_functions_v1, App, Kind, MetadataV1, Node, RawHandle, RawNode,
    Result, ValueNotificationV1, NOTIFICATION_PROTOCOL_ERROR,
};

pub(crate) const PAYLOAD_V1: u32 = 11;
const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct ChangeRawV1 {
    reason: u32,
    selected: RawNode,
}

/// Which committed aggregate produced this retained ComboBox change.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ComboBoxChangeReason {
    Query,
    Selection,
}

/// A copied query and historical selection. Node references may become stale.
#[derive(Clone, Debug)]
pub struct ComboBoxChangeNotificationV1 {
    pub metadata: MetadataV1,
    pub reason: ComboBoxChangeReason,
    pub selected_handle: RawHandle,
    pub selected_node: Option<Node>,
}

impl ComboBoxChangeNotificationV1 {
    /// The query copied when the notification was enqueued.
    pub fn query(&self) -> &str {
        &self.metadata.legacy.text
    }
}

#[derive(Clone, Debug)]
pub enum ComboBoxNotificationV1 {
    Value(ValueNotificationV1),
    Change(ComboBoxChangeNotificationV1),
}

impl App {
    /// Check the optional reason category and exact V1 layout.
    pub fn supports_combobox_notifications(&self) -> bool {
        checked_value_notification_functions_v1()
            .is_ok_and(|(categories, _)| categories & CATEGORY_V1 != 0)
    }

    /// Consume one shared-queue record after `step`, without invoking handlers.
    /// A provider without the category returns an error and leaves the queue intact.
    pub fn poll_combobox_notification_v1(&mut self) -> Result<Option<ComboBoxNotificationV1>> {
        let Some((raw, text)) = self.read_value_notification_v1(CATEGORY_V1)? else {
            return Ok(None);
        };
        if raw.payload_kind != PAYLOAD_V1 {
            return self
                .decode_value_notification_v1(raw, text)
                .map(ComboBoxNotificationV1::Value)
                .map(Some);
        }

        self.decode_combobox_change(raw, text)
            .map(ComboBoxNotificationV1::Change)
            .map(Some)
    }

    pub(super) fn decode_combobox_change(
        &self,
        raw: crate::NotificationRawV1,
        text: String,
    ) -> Result<ComboBoxChangeNotificationV1> {
        let wire = unsafe { raw.payload.combobox };
        let selected = wire.selected;
        if raw.kind != 2
            || raw.node_kind != Kind::ComboBox as u32
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length > 4096
            || raw.legacy.checked != 0
            || raw.legacy.value != f64::from(selected.slot)
            || selected != raw.legacy.selected
            || ((selected.slot == 0) != (selected.generation == 0))
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let reason = match wire.reason {
            1 => ComboBoxChangeReason::Query,
            2 if selected.slot != 0 => ComboBoxChangeReason::Selection,
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        Ok(ComboBoxChangeNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            reason,
            selected_handle: selected.into(),
            selected_node: self.value_notification_node_v1(selected),
        })
    }
}
