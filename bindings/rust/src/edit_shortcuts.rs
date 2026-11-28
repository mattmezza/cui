use super::{check, App, Builder, Error, Node, RawNode, Result};
use std::ffi::c_void;
use std::ptr;

/// Keys that can be queued or suppressed by the retained text editing API.
#[repr(u32)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum EditShortcutKey {
    Left = 5,
    Right = 6,
    Up = 7,
    Down = 8,
    Home = 9,
    End = 10,
    Backspace = 11,
    Delete = 12,
    A = 13,
    Z = 14,
    Y = 15,
    C = 16,
    X = 17,
    V = 18,
    PageUp = 19,
    PageDown = 20,
}

/// A key-down with exactly the given Shift (1), Ctrl (2), Alt (4), and Meta (8) bits.
#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct EditKeyChord {
    pub key: EditShortcutKey,
    pub modifiers: u32,
}

const _: [(); 8] = [(); std::mem::size_of::<EditKeyChord>()];
const MAX_SUPPRESSED_EDIT_KEYS: usize = 32;

type Setter = unsafe extern "C" fn(*mut c_void, RawNode, *const EditKeyChord, u32) -> u32;

#[cfg(cui_bridge_static)]
fn setter() -> Option<Setter> {
    extern "C" {
        fn cui_bridge_set_suppressed_edit_keys_v1(
            app: *mut c_void,
            node: RawNode,
            keys: *const EditKeyChord,
            count: u32,
        ) -> u32;
    }
    Some(cui_bridge_set_suppressed_edit_keys_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn setter() -> Option<Setter> {
    unsafe {
        let address =
            super::notification_symbol_v1(c"cui_bridge_set_suppressed_edit_keys_v1".as_ptr());
        (!address.is_null()).then(|| std::mem::transmute::<*mut c_void, Setter>(address))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn setter() -> Option<Setter> {
    None
}

impl Error {
    /// The loaded provider predates retained shortcut overrides and extended keys.
    pub const EDIT_SHORTCUTS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Report whether the provider supports overrides and extended editing keys.
    pub fn supports_edit_shortcuts(&self) -> bool {
        setter().is_some()
    }

    /// Copy and replace this field's list of up to 32 exact key-down chords,
    /// including repeats. An empty list restores the defaults on supported providers.
    /// Supports Input, Textarea, Editor, InputGroup and NumberInput, including
    /// their use as Form controls. Settings fields have their own policy.
    pub fn suppress_edit_keys(&mut self, node: Node, chords: &[EditKeyChord]) -> Result<&mut Self> {
        let node = self.valid(node)?;
        if chords.len() > MAX_SUPPRESSED_EDIT_KEYS {
            return Err(Error(3));
        }
        let set = setter().ok_or(Error::EDIT_SHORTCUTS_UNAVAILABLE)?;
        let keys = if chords.is_empty() {
            ptr::null()
        } else {
            chords.as_ptr()
        };
        check(unsafe { set(self.raw, node, keys, chords.len() as u32) })?;
        Ok(self)
    }

    /// Queue an editing key from a headless or custom host. Arrow keys also
    /// work on older providers. Other identities require the capability probe.
    pub fn edit_key(
        &mut self,
        down: bool,
        key: EditShortcutKey,
        modifiers: u32,
        repeat: bool,
    ) -> Result<()> {
        if key as u32 > EditShortcutKey::Down as u32 && !self.supports_edit_shortcuts() {
            return Err(Error::EDIT_SHORTCUTS_UNAVAILABLE);
        }
        self.queue_key_code(down, key as u32, modifiers, repeat)
    }
}

impl Builder<'_> {
    /// Copy the replacement shortcut list. An empty list restores defaults.
    pub fn suppress_edit_keys(self, chords: &[EditKeyChord]) -> Result<Self> {
        self.app.suppress_edit_keys(self.node, chords)?;
        Ok(self)
    }
}
