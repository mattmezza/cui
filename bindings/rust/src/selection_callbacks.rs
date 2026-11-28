use std::collections::HashMap;

use crate::{
    checked_value_notification_functions_v1, App, Builder, Error, Kind, MetadataV1, Node,
    NotificationRawV1, RawNode, Result, SelectionChangeV1, ValueNotificationPollV1,
    NOTIFICATION_PROTOCOL_ERROR,
};

pub(super) const PAYLOAD_V1: u32 = 4;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

/// Applied selection captured at enqueue, including the Item's full handle.
/// The live Item is optional. Clone the snapshot to keep it after delivery.
#[derive(Clone, Debug)]
pub struct SelectionChangeNotificationV1 {
    pub metadata: MetadataV1,
    pub selection: SelectionChangeV1,
}

type Handler = Box<dyn FnMut(&SelectionChangeNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashMap<RawNode, Kind>,
    pub(super) callbacks: HashMap<RawNode, Handler>,
    poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if matches!(
            kind,
            Kind::RadioGroup | Kind::Tabs | Kind::Select | Kind::List | Kind::Stepper
        ) {
            self.owners.insert(node, kind);
        }
    }

    pub(super) fn removed(&mut self, still_live: impl Fn(&RawNode) -> bool) {
        self.owners.retain(|node, _| still_live(node));
        self.callbacks.retain(|node, _| still_live(node));
    }

    pub(super) fn dispatch_poll(&self) -> Option<ValueNotificationPollV1> {
        self.poll.filter(|_| !self.callbacks.is_empty())
    }
}

impl Error {
    /// The provider lacks the V1 selection notification category.
    pub const SELECTION_CHANGE_CALLBACKS_UNAVAILABLE: Self = Self(9);
}

fn checked_poll() -> Result<ValueNotificationPollV1> {
    let (enabled, poll) = checked_value_notification_functions_v1()?;
    if enabled & CATEGORY_V1 == 0 {
        return Err(Error::SELECTION_CHANGE_CALLBACKS_UNAVAILABLE);
    }
    Ok(poll)
}

pub(super) fn selected_handle(raw: &NotificationRawV1) -> Result<RawNode> {
    let selected = unsafe { raw.payload.selected };
    if raw.kind != 2
        || selected != raw.legacy.selected
        || ((selected.slot == 0) != (selected.generation == 0))
    {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    Ok(selected)
}

impl App {
    /// Probe the provider for the exact V1 layout and SELECTION category.
    pub fn supports_selection_change_callbacks(&self) -> bool {
        checked_poll().is_ok()
    }

    fn check_selection_change_owner(&self, node: Node) -> Result<RawNode> {
        let raw = self.check_callback_node(node)?;
        if !self.selection_callbacks.owners.contains_key(&raw) {
            return Err(Error(8));
        }
        Ok(raw)
    }

    /// Observe applied Item selection after step in place of ordinary Change.
    pub fn on_selection_change(
        &mut self,
        node: Node,
        callback: impl FnMut(&SelectionChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let raw = self.check_selection_change_owner(node)?;
        self.selection_callbacks.poll = Some(checked_poll()?);
        self.selection_callbacks
            .callbacks
            .insert(raw, Box::new(callback));
        Ok(self)
    }

    /// Restore ordinary Change on this owner.
    pub fn clear_selection_change_handler(&mut self, node: Node) -> Result<&mut Self> {
        let raw = self.check_selection_change_owner(node)?;
        self.selection_callbacks.callbacks.remove(&raw);
        Ok(self)
    }

    pub(super) fn decode_selection_change(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<SelectionChangeNotificationV1> {
        let selected = selected_handle(&raw)?;
        if self
            .selection_callbacks
            .owners
            .get(&raw.node)
            .map(|kind| *kind as u32)
            != Some(raw.node_kind)
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.text_length != 0
            || raw.legacy.value != f64::from(selected.slot)
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(SelectionChangeNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            selection: SelectionChangeV1 {
                handle: selected.into(),
                node: self.value_notification_node_v1(selected),
            },
        })
    }
}

impl Builder<'_> {
    /// Observe applied selection on a RadioGroup, Tabs, Select, List or Stepper.
    pub fn on_selection_change(
        self,
        callback: impl FnMut(&SelectionChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_selection_change(self.node, callback)?;
        Ok(self)
    }
}
