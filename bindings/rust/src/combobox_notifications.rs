use crate::{
    checked_value_notification_functions_v1, App, Builder, Error, Kind, MetadataV1, Node,
    RawHandle, RawNode, Result, ValueNotificationPollV1, ValueNotificationV1,
    NOTIFICATION_PROTOCOL_ERROR,
};

use std::collections::{HashMap, HashSet};

pub(crate) const PAYLOAD_V1: u32 = 11;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

type Handler = Box<dyn FnMut(&ComboBoxChangeNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashSet<RawNode>,
    pub(super) callbacks: HashMap<RawNode, Handler>,
    poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if kind == Kind::ComboBox {
            self.owners.insert(node);
        }
    }

    pub(super) fn removed(&mut self, still_live: impl Fn(&RawNode) -> bool) {
        self.owners.retain(&still_live);
        self.callbacks.retain(|node, _| still_live(node));
    }

    pub(super) fn dispatch_poll(&self) -> Option<ValueNotificationPollV1> {
        self.poll.filter(|_| !self.callbacks.is_empty())
    }
}

impl Error {
    /// The provider lacks the exact V1 ComboBox change category.
    pub const COMBOBOX_NOTIFICATIONS_UNAVAILABLE: Self = Self(9);
}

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

    /// Observe applied query and selection after step. The borrowed snapshot
    /// can be cloned. The handler replaces ordinary Change for this owner.
    pub fn on_combobox_change(
        &mut self,
        combo: Node,
        callback: impl FnMut(&ComboBoxChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let raw = self.check_combobox_callback_node(combo)?;
        let (categories, poll) = checked_value_notification_functions_v1()?;
        if categories & CATEGORY_V1 == 0 {
            return Err(Error::COMBOBOX_NOTIFICATIONS_UNAVAILABLE);
        }
        self.combobox_callbacks.poll = Some(poll);
        self.combobox_callbacks
            .callbacks
            .insert(raw, Box::new(callback));
        Ok(self)
    }

    /// Restore ordinary Change for this ComboBox.
    pub fn clear_combobox_change_handler(&mut self, combo: Node) -> Result<&mut Self> {
        let raw = self.check_combobox_callback_node(combo)?;
        self.combobox_callbacks.callbacks.remove(&raw);
        Ok(self)
    }

    fn check_combobox_callback_node(&self, combo: Node) -> Result<RawNode> {
        let raw = self.check_callback_node(combo)?;
        if !self.combobox_callbacks.owners.contains(&raw) {
            return Err(Error(8));
        }
        Ok(raw)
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

impl Builder<'_> {
    /// Observe copied query and selection changes after step.
    pub fn on_combobox_change(
        self,
        callback: impl FnMut(&ComboBoxChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_combobox_change(self.node, callback)?;
        Ok(self)
    }
}
