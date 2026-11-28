use crate::{
    checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1,
    ActivationSourceV1, App, Builder, Error, Kind, MetadataV1, Node, RawHandle, RawNode, Result,
    ValueNotificationPollV1, ValueNotificationV1, NOTIFICATION_PROTOCOL_ERROR,
};
use std::collections::{HashMap, HashSet};

pub(crate) const PAYLOAD_V1: u32 = 12;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

type CommandHandler = Box<dyn FnMut(&MenuCommandNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashSet<RawNode>,
    pub(super) callbacks: HashMap<RawNode, CommandHandler>,
    poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if matches!(kind, Kind::Menu | Kind::DropdownButton) {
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

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct CommandRawV1 {
    command: RawNode,
    source: u32,
    flags: u32,
    event_index: u32,
}

/// A copied activation of a retained Menu or DropdownButton Item.
#[derive(Clone, Debug)]
pub struct MenuCommandNotificationV1 {
    pub metadata: MetadataV1,
    /// The Item's historical identity, including its generation.
    pub command_handle: RawHandle,
    /// The Item resolved when dequeued. It may later become stale.
    pub command_node: Option<Node>,
    pub source: Option<ActivationSourceV1>,
    pub event_index: Option<u32>,
}

/// A command or an ordinary value notification from the same queue.
#[derive(Clone, Debug)]
pub enum MenuNotificationV1 {
    Value(ValueNotificationV1),
    Command(MenuCommandNotificationV1),
}

impl Error {
    /// The provider lacks the exact V1 Menu command category.
    pub const MENU_COMMAND_NOTIFICATIONS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Check the optional command category and exact V1 layout.
    pub fn supports_menu_command_notifications(&self) -> bool {
        checked_value_notification_functions_v1()
            .is_ok_and(|(categories, _)| categories & CATEGORY_V1 != 0)
    }

    /// Observe accepted commands after stepping, in place of ordinary Change
    /// for this Menu or DropdownButton. Manual polling invokes no handlers.
    /// The snapshot is borrowed for the call and can be cloned.
    pub fn on_menu_command(
        &mut self,
        owner: Node,
        handler: impl FnMut(&MenuCommandNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let owner = self.check_menu_callback_node(owner)?;
        let (categories, poll) = checked_value_notification_functions_v1()?;
        if categories & CATEGORY_V1 == 0 {
            return Err(Error::MENU_COMMAND_NOTIFICATIONS_UNAVAILABLE);
        }
        self.menu_callbacks.poll = Some(poll);
        self.menu_callbacks
            .callbacks
            .insert(owner, Box::new(handler));
        Ok(self)
    }

    /// Restore ordinary Change delivery on this Menu or DropdownButton.
    pub fn clear_menu_command_handler(&mut self, owner: Node) -> Result<&mut Self> {
        let owner = self.check_menu_callback_node(owner)?;
        self.menu_callbacks.callbacks.remove(&owner);
        Ok(self)
    }

    fn check_menu_callback_node(&self, owner: Node) -> Result<RawNode> {
        let owner = self.check_callback_node(owner)?;
        if !self.menu_callbacks.owners.contains(&owner) {
            return Err(Error(8));
        }
        Ok(owner)
    }

    /// Consume one shared-queue record after `step` without invoking handlers.
    /// An unavailable category leaves the queue intact.
    pub fn poll_menu_command_notification_v1(&mut self) -> Result<Option<MenuNotificationV1>> {
        let Some((raw, text)) = self.read_value_notification_v1(CATEGORY_V1)? else {
            return Ok(None);
        };
        if raw.payload_kind != PAYLOAD_V1 {
            return self
                .decode_value_notification_v1(raw, text)
                .map(MenuNotificationV1::Value)
                .map(Some);
        }

        self.decode_menu_command(raw, text)
            .map(MenuNotificationV1::Command)
            .map(Some)
    }

    pub(super) fn decode_menu_command(
        &self,
        raw: crate::NotificationRawV1,
        text: String,
    ) -> Result<MenuCommandNotificationV1> {
        let wire = unsafe { raw.payload.menu_command };
        let command = wire.command;
        if raw.kind != 1
            || (raw.node_kind != Kind::Menu as u32 && raw.node_kind != Kind::DropdownButton as u32)
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.value != f64::from(command.slot)
            || command.slot == 0
            || command.generation == 0
            || command != raw.legacy.selected
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source, wire.flags, wire.event_index)?;
        Ok(MenuCommandNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            command_handle: command.into(),
            command_node: self.value_notification_node_v1(command),
            source,
            event_index,
        })
    }
}

impl<'a> Builder<'a> {
    /// Observe accepted commands on a Menu or DropdownButton after step.
    pub fn on_menu_command(
        self,
        handler: impl FnMut(&MenuCommandNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_menu_command(self.node, handler)?;
        Ok(self)
    }
}
