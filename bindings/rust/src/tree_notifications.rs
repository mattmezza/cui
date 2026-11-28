use crate::{
    check, checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1,
    ActivationSourceV1, App, Builder, Error, Kind, MetadataV1, Node, NotificationRawV1, RawHandle,
    RawNode, Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};
use std::collections::{HashMap, HashSet};
use std::ffi::c_void;

pub(crate) const PAYLOAD_V1: u32 = 17;
pub(crate) const ACTIVATION_PAYLOAD_V1: u32 = 18;
const CHANGE_CATEGORY_V1: u32 = 1 << PAYLOAD_V1;
const ACTIVATION_CATEGORY_V1: u32 = 1 << ACTIVATION_PAYLOAD_V1;

type ChangeHandler = Box<dyn FnMut(&TreeChangeNotificationV1)>;
type ActivationHandler = Box<dyn FnMut(&TreeActivationNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashSet<RawNode>,
    pub(super) changes: HashMap<RawNode, ChangeHandler>,
    pub(super) activations: HashMap<RawNode, ActivationHandler>,
    poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if kind == Kind::Tree {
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

    pub(super) fn dispatch_poll(&self) -> Option<(ValueNotificationPollV1, u32)> {
        let mut mask = 0;
        if !self.changes.is_empty() {
            mask |= CHANGE_CATEGORY_V1;
        }
        if !self.activations.is_empty() {
            mask |= ACTIVATION_CATEGORY_V1;
        }
        self.poll.filter(|_| mask != 0).map(|poll| (poll, mask))
    }

    pub(super) fn route_change(&self, event: &TreeChangeNotificationV1) -> Option<RawNode> {
        let origin = event.metadata.node?;
        let owner = match event.change {
            TreeChangeV1::Selection { .. } => origin,
            TreeChangeV1::Expansion { tree_node, .. } => tree_node?,
        };
        self.changes.contains_key(&owner.raw).then_some(owner.raw)
    }

    pub(super) fn route_activation(&self, event: &TreeActivationNotificationV1) -> Option<RawNode> {
        event.metadata.node?;
        let owner = event.tree_node?.raw;
        self.activations.contains_key(&owner).then_some(owner)
    }
}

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

fn row_activation_api() -> Option<(SetRowActivation, ValueNotificationPollV1)> {
    let set = row_activation_symbol()?;
    let (categories, poll) = checked_value_notification_functions_v1().ok()?;
    (categories & ACTIVATION_CATEGORY_V1 != 0).then_some((set, poll))
}

impl Error {
    /// The provider lacks the exact V1 Tree selection and expansion category.
    pub const TREE_CHANGE_NOTIFICATIONS_UNAVAILABLE: Self = Self(9);
    pub const TREE_ROW_ACTIVATION_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Check the optional Tree change category and exact V1 layout.
    pub fn supports_tree_change_notifications(&self) -> bool {
        checked_value_notification_functions_v1()
            .is_ok_and(|(categories, _)| categories & CHANGE_CATEGORY_V1 != 0)
    }

    /// Check for both configuration and typed delivery.
    pub fn supports_tree_row_activation(&self) -> bool {
        row_activation_api().is_some()
    }

    /// Enable or disable Tree Item Clicks from row invocation between steps.
    /// Capture starts off. Disabling leaves pending records in the queue.
    pub fn set_tree_row_activation(&mut self, tree: Node, enabled: bool) -> Result<&mut Self> {
        let raw = self.valid(tree)?;
        let (set, _) = row_activation_api().ok_or(Error::TREE_ROW_ACTIVATION_UNAVAILABLE)?;
        check(unsafe { set(self.raw, raw, u32::from(enabled)) })?;
        Ok(self)
    }

    /// Handle net selection and expansion after step. The snapshot is borrowed
    /// for the call and can be cloned. The handler replaces ordinary Change.
    pub fn on_tree_change(
        &mut self,
        tree: Node,
        handler: impl FnMut(&TreeChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let owner = self.check_tree_callback_node(tree)?;
        let (categories, poll) = checked_value_notification_functions_v1()?;
        if categories & CHANGE_CATEGORY_V1 == 0 {
            return Err(Error::TREE_CHANGE_NOTIFICATIONS_UNAVAILABLE);
        }
        self.tree_callbacks.poll = Some(poll);
        self.tree_callbacks.changes.insert(owner, Box::new(handler));
        Ok(self)
    }

    /// Enable capture and handle invoked Items after step. The snapshot is
    /// borrowed for the call and can be cloned. The handler replaces Item Click.
    pub fn on_tree_activate(
        &mut self,
        tree: Node,
        handler: impl FnMut(&TreeActivationNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let owner = self.check_tree_callback_node(tree)?;
        let (set, poll) = row_activation_api().ok_or(Error::TREE_ROW_ACTIVATION_UNAVAILABLE)?;
        check(unsafe { set(self.raw, owner, 1) })?;
        self.tree_callbacks.poll = Some(poll);
        self.tree_callbacks
            .activations
            .insert(owner, Box::new(handler));
        Ok(self)
    }

    /// Restore ordinary Tree and branch Item Change for this owner.
    pub fn clear_tree_change_handler(&mut self, tree: Node) -> Result<&mut Self> {
        let owner = self.check_tree_callback_node(tree)?;
        self.tree_callbacks.changes.remove(&owner);
        Ok(self)
    }

    /// Restore ordinary Item Click while preserving the current capture setting.
    pub fn clear_tree_activate_handler(&mut self, tree: Node) -> Result<&mut Self> {
        let owner = self.check_tree_callback_node(tree)?;
        self.tree_callbacks.activations.remove(&owner);
        Ok(self)
    }

    fn check_tree_callback_node(&self, tree: Node) -> Result<RawNode> {
        let raw = self.check_callback_node(tree)?;
        if !self.tree_callbacks.owners.contains(&raw) {
            return Err(Error(8));
        }
        Ok(raw)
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

    /// Handle selection and expansion snapshots from this Tree after step.
    pub fn on_tree_change(
        self,
        handler: impl FnMut(&TreeChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_tree_change(self.node, handler)?;
        Ok(self)
    }

    /// Enable capture and handle invoked Items from this Tree after step.
    pub fn on_tree_activate(
        self,
        handler: impl FnMut(&TreeActivationNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_tree_activate(self.node, handler)?;
        Ok(self)
    }
}
