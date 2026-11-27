use crate::{
    dialog::decode_activation_evidence_v1, ActivationSourceV1, App, Kind, MetadataV1, Node,
    NotificationRawV1, RawHandle, RawNode, Result, NOTIFICATION_PROTOCOL_ERROR,
};

pub(crate) const PAYLOAD_V1: u32 = 16;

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

impl App {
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
