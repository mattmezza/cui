use std::collections::HashMap;

use crate::{
    checked_value_notification_functions_v1, App, Builder, Error, Kind, MetadataV1, Node,
    NotificationRawV1, RawNode, Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};

pub(super) const PAYLOAD_V1: u32 = 3;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

/// The copied text and metadata of an applied retained field change.
/// Clone the snapshot to keep it after the handler returns.
#[derive(Clone, Debug)]
pub struct TextChangeNotificationV1 {
    pub metadata: MetadataV1,
}

impl TextChangeNotificationV1 {
    /// The final plain text of this field submission, including an empty value.
    pub fn text(&self) -> &str {
        &self.metadata.legacy.text
    }
}

type Handler = Box<dyn FnMut(&TextChangeNotificationV1)>;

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
            Kind::Input | Kind::Textarea | Kind::Editor | Kind::InputGroup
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
    /// The provider lacks the V1 text notification category.
    pub const TEXT_CHANGE_CALLBACKS_UNAVAILABLE: Self = Self(9);
}

fn checked_poll() -> Result<ValueNotificationPollV1> {
    let (enabled, poll) = checked_value_notification_functions_v1()?;
    if enabled & CATEGORY_V1 == 0 {
        return Err(Error::TEXT_CHANGE_CALLBACKS_UNAVAILABLE);
    }
    Ok(poll)
}

impl App {
    /// Probe the provider for the exact V1 layout and TEXT category.
    pub fn supports_text_change_callbacks(&self) -> bool {
        checked_poll().is_ok()
    }

    fn check_text_change_owner(&self, node: Node) -> Result<RawNode> {
        let raw = self.check_callback_node(node)?;
        if !self.text_callbacks.owners.contains_key(&raw) {
            return Err(Error(8));
        }
        Ok(raw)
    }

    /// Observe applied plain text after step in place of ordinary Change.
    pub fn on_text_change(
        &mut self,
        node: Node,
        callback: impl FnMut(&TextChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let raw = self.check_text_change_owner(node)?;
        self.text_callbacks.poll = Some(checked_poll()?);
        self.text_callbacks
            .callbacks
            .insert(raw, Box::new(callback));
        Ok(self)
    }

    /// Restore ordinary Change for this field.
    pub fn clear_text_change_handler(&mut self, node: Node) -> Result<&mut Self> {
        let raw = self.check_text_change_owner(node)?;
        self.text_callbacks.callbacks.remove(&raw);
        Ok(self)
    }

    pub(super) fn decode_text_change(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<TextChangeNotificationV1> {
        if self
            .text_callbacks
            .owners
            .get(&raw.node)
            .map(|kind| *kind as u32)
            != Some(raw.node_kind)
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.kind != 2
            || raw.text_length > 4096
            || raw.legacy.selected != RawNode::default()
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(TextChangeNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
        })
    }
}

impl Builder<'_> {
    /// Observe applied text on an Input, Textarea, Editor or InputGroup.
    pub fn on_text_change(
        self,
        callback: impl FnMut(&TextChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_text_change(self.node, callback)?;
        Ok(self)
    }
}
