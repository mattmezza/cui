//! Named columns for retained Notification content.
use super::{check, string, App, Builder, Error, Kind, Node, RawNode, Result};
use std::ffi::{c_char, c_void};

/// A body or action column mounted directly in a retained Notification.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum NotificationSlot {
    /// Follows the built-in title and message.
    Body = 1,
    /// Follows the complete body. Shares the action position with a single Button.
    Actions = 2,
}

type Create = unsafe extern "C" fn(*mut c_void, RawNode, u32, *const c_char, *mut RawNode) -> u32;
type KindQuery = unsafe extern "C" fn(u32) -> u32;

#[cfg(cui_bridge_static)]
fn factory() -> Option<Create> {
    extern "C" {
        fn cui_bridge_notification_slot_create_v1(
            app: *mut c_void,
            parent: RawNode,
            role: u32,
            key: *const c_char,
            out: *mut RawNode,
        ) -> u32;
    }
    Some(cui_bridge_notification_slot_create_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn factory() -> Option<Create> {
    unsafe {
        let symbol =
            super::notification_symbol_v1(c"cui_bridge_notification_slot_create_v1".as_ptr());
        (!symbol.is_null()).then(|| std::mem::transmute::<*mut c_void, Create>(symbol))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn factory() -> Option<Create> {
    None
}

#[cfg(cui_bridge_static)]
fn kind_query() -> Option<KindQuery> {
    extern "C" {
        fn cui_bridge_notification_slot_supports_kind_v1(kind: u32) -> u32;
    }
    Some(cui_bridge_notification_slot_supports_kind_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn kind_query() -> Option<KindQuery> {
    unsafe {
        let symbol = super::notification_symbol_v1(
            c"cui_bridge_notification_slot_supports_kind_v1".as_ptr(),
        );
        (!symbol.is_null()).then(|| std::mem::transmute::<*mut c_void, KindQuery>(symbol))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn kind_query() -> Option<KindQuery> {
    None
}

impl Error {
    /// The loaded bridge lacks the retained Notification slot factory.
    pub const NOTIFICATION_SLOTS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Whether the loaded bridge offers Body and Actions columns.
    pub fn supports_notification_slots(&self) -> bool {
        factory().is_some()
    }

    /// Whether an ordinary kind is eligible inside either Notification slot.
    /// Normal parent, factory and capacity rules still apply. Shared providers
    /// with the slot factory alone support the original set of inline kinds.
    pub fn supports_notification_slot_kind(&self, kind: Kind) -> bool {
        if !self.supports_notification_slots() {
            return false;
        }
        if let Some(query) = kind_query() {
            return unsafe { query(kind as u32) == 1 };
        }
        matches!(
            kind,
            Kind::Row
                | Kind::Column
                | Kind::Label
                | Kind::Badge
                | Kind::Avatar
                | Kind::Kbd
                | Kind::Tag
                | Kind::Icon
                | Kind::Image
                | Kind::Button
                | Kind::Checkbox
                | Kind::Switch
                | Kind::Toggle
                | Kind::Slider
                | Kind::Progress
                | Kind::Input
                | Kind::Textarea
                | Kind::NumberInput
                | Kind::Spinner
                | Kind::Skeleton
        )
    }

    /// Create the named column under a retained Notification. Add children
    /// using [Self::child] or [Self::build_child]. Children use ordinary
    /// styling and callbacks. Removing the column or the card removes them.
    pub fn create_notification_slot(
        &mut self,
        notification: Node,
        slot: NotificationSlot,
        key: &str,
    ) -> Result<Node> {
        let parent = self.valid(notification)?;
        let create = factory().ok_or(Error::NOTIFICATION_SLOTS_UNAVAILABLE)?;
        let key = string(key)?;
        let mut raw = RawNode::default();
        check(unsafe { create(self.raw, parent, slot as u32, key.as_ptr(), &mut raw) })?;
        Ok(Node {
            raw,
            app_id: self.id,
        })
    }

    /// Create the column and borrow the app for its ordinary fluent properties.
    pub fn build_notification_slot(
        &mut self,
        notification: Node,
        slot: NotificationSlot,
        key: &str,
    ) -> Result<Builder<'_>> {
        let node = self.create_notification_slot(notification, slot, key)?;
        Ok(Builder { app: self, node })
    }
}
