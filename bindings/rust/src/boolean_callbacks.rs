use std::collections::HashMap;

use crate::{
    check, checked_notification_poll_v1, decode_value_notification_text_v1, App, Builder, Error,
    Kind, MetadataV1, Node, NotificationPollV1, NotificationRawV1, RawNode, Result,
    NOTIFICATION_PROTOCOL_ERROR,
};

pub(super) const PAYLOAD_V1: u32 = 1;

/// The applied value captured for a retained Checkbox, Switch or Toggle.
/// A handler borrows the snapshot. Clone it to retain it after the call.
#[derive(Clone, Debug)]
pub struct BooleanChangeNotificationV1 {
    pub metadata: MetadataV1,
    pub value: bool,
}

type Handler = Box<dyn FnMut(&BooleanChangeNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashMap<RawNode, Kind>,
    pub(super) callbacks: HashMap<RawNode, Handler>,
    poll: Option<NotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if matches!(kind, Kind::Checkbox | Kind::Switch | Kind::Toggle) {
            self.owners.insert(node, kind);
        }
    }

    pub(super) fn removed(&mut self, still_live: impl Fn(&RawNode) -> bool) {
        self.owners.retain(|node, _| still_live(node));
        self.callbacks.retain(|node, _| still_live(node));
    }

    pub(super) fn dispatch_poll(&self) -> Option<NotificationPollV1> {
        self.poll.filter(|_| !self.callbacks.is_empty())
    }
}

impl Error {
    /// The provider does not expose the initial V1 notifications.
    pub const BOOLEAN_CHANGE_CALLBACKS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Probe the initial V1 notification symbols, version and exact layout.
    pub fn supports_boolean_change_callbacks(&self) -> bool {
        checked_notification_poll_v1().is_ok()
    }

    fn check_boolean_change_owner(&self, node: Node) -> Result<RawNode> {
        let raw = self.check_callback_node(node)?;
        if !self.boolean_callbacks.owners.contains_key(&raw) {
            return Err(Error(8));
        }
        Ok(raw)
    }

    /// Observe an applied Checkbox, Switch or Toggle value after step.
    /// Replaces ordinary Change for each delivered record.
    pub fn on_boolean_change(
        &mut self,
        node: Node,
        callback: impl FnMut(&BooleanChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let raw = self.check_boolean_change_owner(node)?;
        self.boolean_callbacks.poll = Some(checked_notification_poll_v1()?);
        self.boolean_callbacks
            .callbacks
            .insert(raw, Box::new(callback));
        Ok(self)
    }

    /// Restore ordinary Change for the given control.
    pub fn clear_boolean_change_handler(&mut self, node: Node) -> Result<&mut Self> {
        let raw = self.check_boolean_change_owner(node)?;
        self.boolean_callbacks.callbacks.remove(&raw);
        Ok(self)
    }

    pub(super) fn read_initial_dispatch_notification_v1(
        &self,
        poll: NotificationPollV1,
    ) -> Result<Option<(NotificationRawV1, String)>> {
        let mut raw: NotificationRawV1 = unsafe { std::mem::zeroed() };
        let mut text = vec![0; 4097];
        let mut required = 0;
        let status = unsafe {
            poll(
                self.raw,
                std::mem::size_of::<NotificationRawV1>() as u32,
                &mut raw,
                text.as_mut_ptr().cast(),
                text.len() as u32,
                &mut required,
            )
        };
        if status == 1 {
            return Ok(None);
        }
        check(status)?;
        let text = decode_value_notification_text_v1(&raw, text, required, 0)?;
        Ok(Some((raw, text)))
    }

    pub(super) fn decode_boolean_change(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<BooleanChangeNotificationV1> {
        let value = unsafe { raw.payload.boolean };
        if self
            .boolean_callbacks
            .owners
            .get(&raw.node)
            .map(|kind| *kind as u32)
            != Some(raw.node_kind)
            || raw.kind != 2
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.selected != RawNode::default()
            || value > 1
            || value != raw.legacy.checked
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(BooleanChangeNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            value: value == 1,
        })
    }
}

impl Builder<'_> {
    pub fn on_boolean_change(
        self,
        callback: impl FnMut(&BooleanChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_boolean_change(self.node, callback)?;
        Ok(self)
    }
}
