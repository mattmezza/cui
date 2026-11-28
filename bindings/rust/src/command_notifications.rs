use crate::{
    checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1,
    ActivationSourceV1, App, Builder, Error, Kind, MetadataV1, Node, NotificationRawV1, RawHandle,
    RawNode, Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};
use std::collections::{HashMap, HashSet};

pub(crate) const PAYLOAD_V1: u32 = 16;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

type Handler = Box<dyn FnMut(&CommandNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashSet<RawNode>,
    changes: HashMap<RawNode, Handler>,
    activations: HashMap<RawNode, Handler>,
    poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if kind == Kind::Command {
            self.owners.insert(node);
        }
    }

    pub(super) fn removed(&mut self, still_live: impl Fn(&RawNode) -> bool) {
        self.owners.retain(&still_live);
        self.changes.retain(|node, _| still_live(node));
        self.activations.retain(|node, _| still_live(node));
    }

    pub(super) fn clear(&mut self) {
        self.changes.clear();
        self.activations.clear();
    }

    pub(super) fn dispatch_poll(&self) -> Option<ValueNotificationPollV1> {
        self.poll
            .filter(|_| !self.changes.is_empty() || !self.activations.is_empty())
    }

    pub(super) fn route(&self, event: &CommandNotificationV1) -> Option<RawNode> {
        let origin = event.metadata.node?.raw;
        let (owner, callbacks) = if event.reason == CommandReasonV1::Activate {
            (event.related_node?.raw, &self.activations)
        } else {
            (origin, &self.changes)
        };
        callbacks.contains_key(&owner).then_some(owner)
    }

    pub(super) fn dispatch(&mut self, owner: RawNode, event: &CommandNotificationV1) -> bool {
        let callbacks = if event.reason == CommandReasonV1::Activate {
            &mut self.activations
        } else {
            &mut self.changes
        };
        if let Some(handler) = callbacks.get_mut(&owner) {
            handler(event);
            true
        } else {
            false
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct CommandRawV1 {
    related: RawNode,
    reason: u32,
    source: u16,
    flags: u16,
    event_index: u32,
}

/// Distinguishes query edits, Item selection and Item invocation.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum CommandReasonV1 {
    Query,
    Selection,
    Activate,
}

/// The origin of a retained Command event when one was established.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum CommandSourceV1 {
    Programmatic,
    Pointer,
    Keyboard,
    Accessibility,
}

/// An owned Command or Item event from the ordinary retained queue.
#[derive(Clone, Debug)]
pub struct CommandNotificationV1 {
    pub metadata: MetadataV1,
    pub reason: CommandReasonV1,
    /// Selected Item for a change, or owning Command for an activation.
    /// An empty selection is represented by slot and generation zero.
    pub related_handle: RawHandle,
    /// Optional resolved node at poll time, which can later become stale.
    pub related_node: Option<Node>,
    pub source: Option<CommandSourceV1>,
    /// Index within the triggering frame, when available.
    pub event_index: Option<u32>,
}

impl CommandNotificationV1 {
    /// The copied UTF-8 query for Query and Selection. Activations have no query.
    pub fn query(&self) -> Option<&str> {
        (self.reason != CommandReasonV1::Activate).then_some(self.metadata.legacy.text.as_str())
    }
}

impl Error {
    /// The provider lacks the exact V1 Command category.
    pub const COMMAND_NOTIFICATIONS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Check the optional Command category and exact V1 layout.
    pub fn supports_command_notifications(&self) -> bool {
        checked_value_notification_functions_v1()
            .is_ok_and(|(categories, _)| categories & CATEGORY_V1 != 0)
    }

    /// Handle Query and Selection after step in place of ordinary Command Change.
    /// The snapshot is borrowed for the call and can be cloned.
    pub fn on_command_change(
        &mut self,
        command: Node,
        handler: impl FnMut(&CommandNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let owner = self.check_command_callback_node(command)?;
        self.enable_command_callbacks()?;
        self.command_callbacks
            .changes
            .insert(owner, Box::new(handler));
        Ok(self)
    }

    /// Handle confirmed Items after step in place of their ordinary Click.
    /// The snapshot is borrowed for the call and can be cloned.
    pub fn on_command_activate(
        &mut self,
        command: Node,
        handler: impl FnMut(&CommandNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let owner = self.check_command_callback_node(command)?;
        self.enable_command_callbacks()?;
        self.command_callbacks
            .activations
            .insert(owner, Box::new(handler));
        Ok(self)
    }

    /// Restore ordinary Command Change for this palette.
    pub fn clear_command_change_handler(&mut self, command: Node) -> Result<&mut Self> {
        let owner = self.check_command_callback_node(command)?;
        self.command_callbacks.changes.remove(&owner);
        Ok(self)
    }

    /// Restore ordinary Item Click for confirmations in this palette.
    pub fn clear_command_activate_handler(&mut self, command: Node) -> Result<&mut Self> {
        let owner = self.check_command_callback_node(command)?;
        self.command_callbacks.activations.remove(&owner);
        Ok(self)
    }

    fn check_command_callback_node(&self, command: Node) -> Result<RawNode> {
        let node = self.check_callback_node(command)?;
        if !self.command_callbacks.owners.contains(&node) {
            return Err(Error(8));
        }
        Ok(node)
    }

    fn enable_command_callbacks(&mut self) -> Result<()> {
        let (categories, poll) = checked_value_notification_functions_v1()?;
        if categories & CATEGORY_V1 == 0 {
            return Err(Error::COMMAND_NOTIFICATIONS_UNAVAILABLE);
        }
        self.command_callbacks.poll = Some(poll);
        Ok(())
    }

    pub(super) fn decode_command(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<CommandNotificationV1> {
        let wire = unsafe { raw.payload.command };
        let related = wire.related;
        let selected = raw.legacy.selected;
        if raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.legacy.checked != 0
            || (related.slot == 0) != (related.generation == 0)
            || (selected.slot == 0) != (selected.generation == 0)
            || related == raw.node
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let reason = match wire.reason {
            1 => CommandReasonV1::Query,
            2 => CommandReasonV1::Selection,
            3 => CommandReasonV1::Activate,
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        match reason {
            CommandReasonV1::Query | CommandReasonV1::Selection => {
                if raw.kind != 2
                    || raw.node_kind != Kind::Command as u32
                    || raw.text_length > 4096
                    || (reason == CommandReasonV1::Selection
                        && (related.slot == 0
                            || related != selected
                            || raw.legacy.value != f64::from(related.slot)))
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
            }
            CommandReasonV1::Activate => {
                if raw.kind != 1
                    || raw.node_kind != Kind::Item as u32
                    || related.slot == 0
                    || raw.text_length != 0
                    || selected.slot != 0
                    || raw.legacy.value != 0.0
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
            }
        }

        let (source, event_index) = if wire.source == 1 {
            if reason == CommandReasonV1::Activate || wire.flags != 4 || wire.event_index != 0 {
                return Err(NOTIFICATION_PROTOCOL_ERROR);
            }
            (Some(CommandSourceV1::Programmatic), None)
        } else {
            let (source, index) = decode_activation_evidence_v1(
                u32::from(wire.source),
                u32::from(wire.flags),
                wire.event_index,
            )?;
            let source = source.map(|source| match source {
                ActivationSourceV1::Pointer => CommandSourceV1::Pointer,
                ActivationSourceV1::Keyboard => CommandSourceV1::Keyboard,
                ActivationSourceV1::Accessibility => CommandSourceV1::Accessibility,
            });
            (source, index)
        };
        Ok(CommandNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            reason,
            related_handle: related.into(),
            related_node: self.value_notification_node_v1(related),
            source,
            event_index,
        })
    }
}

impl Builder<'_> {
    /// Handle change snapshots emitted by this Command after step.
    pub fn on_command_change(
        self,
        handler: impl FnMut(&CommandNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_command_change(self.node, handler)?;
        Ok(self)
    }

    /// Handle Item confirmations emitted by this Command after step.
    pub fn on_command_activate(
        self,
        handler: impl FnMut(&CommandNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_command_activate(self.node, handler)?;
        Ok(self)
    }
}
