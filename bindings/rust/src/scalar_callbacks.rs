use std::collections::HashMap;

use crate::{
    checked_value_notification_functions_v1, App, Builder, Error, Kind, MetadataV1, Node,
    NotificationRawV1, RawNode, Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};

pub(super) const PAYLOAD_V1: u32 = 2;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

/// The applied value of a retained Slider, NumberInput, Rating or Pagination.
/// Clone the snapshot to keep it after the handler returns.
#[derive(Clone, Debug)]
pub struct ScalarChangeNotificationV1 {
    pub metadata: MetadataV1,
    pub value: f64,
}

type Handler = Box<dyn FnMut(&ScalarChangeNotificationV1)>;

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
            Kind::Slider | Kind::NumberInput | Kind::Rating | Kind::Pagination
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
    /// The provider lacks the V1 scalar notification category.
    pub const SCALAR_CHANGE_CALLBACKS_UNAVAILABLE: Self = Self(9);
}

fn checked_poll() -> Result<ValueNotificationPollV1> {
    let (enabled, poll) = checked_value_notification_functions_v1()?;
    if enabled & CATEGORY_V1 == 0 {
        return Err(Error::SCALAR_CHANGE_CALLBACKS_UNAVAILABLE);
    }
    Ok(poll)
}

pub(super) fn notification_value(raw: &NotificationRawV1) -> Result<f64> {
    let value = unsafe { raw.payload.scalar };
    if raw.kind != 2 || !value.is_finite() || value != raw.legacy.value {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    Ok(value)
}

impl App {
    /// Probe the provider for the exact V1 layout and scalar category.
    pub fn supports_scalar_change_callbacks(&self) -> bool {
        checked_poll().is_ok()
    }

    fn check_scalar_change_owner(&self, node: Node) -> Result<RawNode> {
        let raw = self.check_callback_node(node)?;
        if !self.scalar_callbacks.owners.contains_key(&raw) {
            return Err(Error(8));
        }
        Ok(raw)
    }

    /// Observe an applied numeric value after step in place of ordinary Change.
    pub fn on_scalar_change(
        &mut self,
        node: Node,
        callback: impl FnMut(&ScalarChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let raw = self.check_scalar_change_owner(node)?;
        self.scalar_callbacks.poll = Some(checked_poll()?);
        self.scalar_callbacks
            .callbacks
            .insert(raw, Box::new(callback));
        Ok(self)
    }

    /// Restore ordinary Change for this control.
    pub fn clear_scalar_change_handler(&mut self, node: Node) -> Result<&mut Self> {
        let raw = self.check_scalar_change_owner(node)?;
        self.scalar_callbacks.callbacks.remove(&raw);
        Ok(self)
    }

    pub(super) fn decode_scalar_change(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<ScalarChangeNotificationV1> {
        if self
            .scalar_callbacks
            .owners
            .get(&raw.node)
            .map(|kind| *kind as u32)
            != Some(raw.node_kind)
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.text_length != 0
            || raw.legacy.selected != RawNode::default()
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(ScalarChangeNotificationV1 {
            value: notification_value(&raw)?,
            metadata: self.value_metadata_v1(raw, text),
        })
    }
}

impl Builder<'_> {
    pub fn on_scalar_change(
        self,
        callback: impl FnMut(&ScalarChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_scalar_change(self.node, callback)?;
        Ok(self)
    }
}
