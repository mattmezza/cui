use crate::{
    dialog::decode_activation_evidence_v1, ActivationSourceV1, App, Kind, MetadataV1, Node,
    NotificationRawV1, RawHandle, RawNode, Result, NOTIFICATION_PROTOCOL_ERROR,
};

pub(crate) const PAYLOAD_V1: u32 = 17;

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct TreeRawV1 {
    related: RawNode,
    reason: u32,
    source: u16,
    flags: u16,
    event_index: u32,
}

/// The final Tree change committed in a single step. Resolved nodes can later
/// become stale. Copied handles remain available after removal.
#[derive(Clone, Debug)]
#[non_exhaustive]
pub enum TreeChangeV1 {
    /// The notification origin is the Tree.
    Selection {
        /// Slot and generation are zero if there was no prior selection.
        previous_handle: RawHandle,
        previous_node: Option<Node>,
        selected_handle: RawHandle,
        selected_node: Option<Node>,
    },
    /// The notification origin is the branch Item.
    Expansion {
        tree_handle: RawHandle,
        tree_node: Option<Node>,
        expanded: bool,
    },
}

/// An owned net Tree change from the shared retained queue.
#[derive(Clone, Debug)]
pub struct TreeChangeNotificationV1 {
    pub metadata: MetadataV1,
    pub change: TreeChangeV1,
    pub source: Option<ActivationSourceV1>,
    /// The frame-local index can be present even if the source is unknown.
    pub event_index: Option<u32>,
}

impl App {
    pub(super) fn decode_tree_change(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<TreeChangeNotificationV1> {
        let wire = unsafe { raw.payload.tree };
        let related = wire.related;
        let selected = raw.legacy.selected;
        if raw.kind != 2
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || (related.slot == 0) != (related.generation == 0)
            || related == raw.node
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let (source, event_index) = decode_activation_evidence_v1(
            u32::from(wire.source),
            u32::from(wire.flags),
            wire.event_index,
        )?;
        let change = match wire.reason {
            1 => {
                if raw.node_kind != Kind::Tree as u32
                    || selected.slot == 0
                    || selected.generation == 0
                    || selected == related
                    || selected == raw.node
                    || raw.legacy.checked != 0
                    || raw.legacy.value != f64::from(selected.slot)
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                TreeChangeV1::Selection {
                    previous_handle: related.into(),
                    previous_node: self.value_notification_node_v1(related),
                    selected_handle: selected.into(),
                    selected_node: self.value_notification_node_v1(selected),
                }
            }
            2 => {
                if raw.node_kind != Kind::Item as u32
                    || related.slot == 0
                    || selected != RawNode::default()
                    || raw.legacy.value != 0.
                    || raw.legacy.checked > 1
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                TreeChangeV1::Expansion {
                    tree_handle: related.into(),
                    tree_node: self.value_notification_node_v1(related),
                    expanded: raw.legacy.checked == 1,
                }
            }
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        Ok(TreeChangeNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            change,
            source,
            event_index,
        })
    }
}
