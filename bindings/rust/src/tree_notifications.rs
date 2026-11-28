use crate::{
    check, checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1,
    ActivationSourceV1, App, Builder, Error, Kind, MetadataV1, Node, NotificationRawV1, RawHandle,
    RawNode, Result, NOTIFICATION_PROTOCOL_ERROR,
};
use std::ffi::c_void;

pub(crate) const PAYLOAD_V1: u32 = 17;
pub(crate) const ACTIVATION_PAYLOAD_V1: u32 = 18;

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct TreeRawV1 {
    related: RawNode,
    reason: u32,
    source: u16,
    flags: u16,
    event_index: u32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct TreeActivationRawV1 {
    tree: RawNode,
    source: u32,
    flags: u32,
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

/// An invoked Item and the historical identity of its Tree.
#[derive(Clone, Debug)]
pub struct TreeActivationNotificationV1 {
    pub metadata: MetadataV1,
    pub tree_handle: RawHandle,
    pub tree_node: Option<Node>,
    pub source: Option<ActivationSourceV1>,
    /// Frame-local input index, when available.
    pub event_index: Option<u32>,
}

type SetRowActivation = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;

#[cfg(cui_bridge_static)]
fn row_activation_symbol() -> Option<SetRowActivation> {
    extern "C" {
        fn cui_bridge_tree_set_row_activation_v1(
            app: *mut c_void,
            tree: RawNode,
            enabled: u32,
        ) -> u32;
    }
    Some(cui_bridge_tree_set_row_activation_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn row_activation_symbol() -> Option<SetRowActivation> {
    unsafe {
        let symbol =
            super::notification_symbol_v1(c"cui_bridge_tree_set_row_activation_v1".as_ptr());
        (!symbol.is_null()).then(|| std::mem::transmute::<*mut c_void, SetRowActivation>(symbol))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn row_activation_symbol() -> Option<SetRowActivation> {
    None
}

fn row_activation_setter() -> Option<SetRowActivation> {
    let set = row_activation_symbol()?;
    let (categories, _) = checked_value_notification_functions_v1().ok()?;
    (categories & (1 << ACTIVATION_PAYLOAD_V1) != 0).then_some(set)
}

impl Error {
    pub const TREE_ROW_ACTIVATION_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Check for both configuration and typed delivery.
    pub fn supports_tree_row_activation(&self) -> bool {
        row_activation_setter().is_some()
    }

    /// Enable or disable Tree Item Clicks from row invocation between steps.
    /// Capture starts off. Disabling leaves pending records in the queue.
    pub fn set_tree_row_activation(&mut self, tree: Node, enabled: bool) -> Result<&mut Self> {
        let raw = self.valid(tree)?;
        let set = row_activation_setter().ok_or(Error::TREE_ROW_ACTIVATION_UNAVAILABLE)?;
        check(unsafe { set(self.raw, raw, u32::from(enabled)) })?;
        Ok(self)
    }

    pub(super) fn decode_tree_activation(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<TreeActivationNotificationV1> {
        let wire = unsafe { raw.payload.tree_activation };
        if raw.kind != 1
            || raw.node_kind != Kind::Item as u32
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || wire.tree.slot == 0
            || wire.tree.generation == 0
            || wire.tree == raw.node
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.value != 0.
            || raw.legacy.selected != RawNode::default()
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source, wire.flags, wire.event_index)?;
        Ok(TreeActivationNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            tree_handle: wire.tree.into(),
            tree_node: self.value_notification_node_v1(wire.tree),
            source,
            event_index,
        })
    }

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

impl Builder<'_> {
    /// Opt this Tree into Item Clicks from row invocation.
    pub fn row_activation(self, enabled: bool) -> Result<Self> {
        self.app.set_tree_row_activation(self.node, enabled)?;
        Ok(self)
    }
}
