//! Copied paint and icon overrides for the retained Notification Close button.
use crate::{
    check, App, Builder, ButtonFocusMode, CornerRadii, Cursor, Error, Node, RawNode, Result,
};
use std::{ffi::c_void, mem::size_of, ptr, sync::OnceLock};

/// Optional Close appearance. Omitted fields use defaults. Colors use 0xRRGGBBAA.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct NotificationCloseStyle<'a> {
    pub fill_rgba: Option<u32>,
    pub hover_rgba: Option<u32>,
    pub pressed_rgba: Option<u32>,
    pub icon_rgba: Option<u32>,
    pub focus_rgba: Option<u32>,
    pub cursor: Option<Cursor>,
    pub focus_mode: Option<ButtonFocusMode>,
    pub corners: Option<CornerRadii>,
    /// An embedded catalog name or path of at most 63 UTF-8 bytes. Copied on set.
    pub icon: Option<&'a str>,
}

#[repr(C)]
struct Wire {
    size: u32,
    version: u32,
    fields: u32,
    reserved: u32,
    colors: [u32; 5],
    cursor: u32,
    focus_mode: u32,
    reserved_tail: u32,
    corners: [f32; 4],
    icon: [u8; 64],
}

const WIRE_SIZE: u32 = size_of::<Wire>() as u32;
const _: () = assert!(WIRE_SIZE == 128);

impl NotificationCloseStyle<'_> {
    fn wire(&self) -> Result<Wire> {
        let mut wire = Wire {
            size: WIRE_SIZE,
            version: 1,
            fields: 0,
            reserved: 0,
            colors: [0; 5],
            cursor: 0,
            focus_mode: 0,
            reserved_tail: 0,
            corners: [0.0; 4],
            icon: [0; 64],
        };
        for (i, color) in [
            self.fill_rgba,
            self.hover_rgba,
            self.pressed_rgba,
            self.icon_rgba,
            self.focus_rgba,
        ]
        .into_iter()
        .enumerate()
        {
            if let Some(color) = color {
                wire.fields |= 1 << i;
                wire.colors[i] = color;
            }
        }
        if let Some(cursor) = self.cursor {
            wire.fields |= 1 << 5;
            wire.cursor = cursor as u32;
        }
        if let Some(mode) = self.focus_mode {
            wire.fields |= 1 << 6;
            wire.focus_mode = mode as u32;
        }
        if let Some(corners) = self.corners {
            let radii = [
                corners.top_left,
                corners.top_right,
                corners.bottom_left,
                corners.bottom_right,
            ];
            if radii.iter().any(|r| !(0.0..=16384.0).contains(r)) {
                return Err(Error(3));
            }
            wire.fields |= 1 << 7;
            wire.corners = radii.map(|r| r as f32);
        }
        if let Some(icon) = self.icon {
            let bytes = icon.as_bytes();
            if bytes.is_empty() || bytes.len() >= wire.icon.len() || bytes.contains(&0) {
                return Err(Error(3));
            }
            wire.fields |= 1 << 8;
            wire.icon[..bytes.len()].copy_from_slice(bytes);
        }
        Ok(wire)
    }
}

type Set = unsafe extern "C" fn(*mut c_void, RawNode, u32, *const Wire) -> u32;

fn setter() -> Option<Set> {
    static SET: OnceLock<Option<Set>> = OnceLock::new();
    *SET.get_or_init(resolve)
}

#[cfg(cui_bridge_static)]
fn resolve() -> Option<Set> {
    extern "C" {
        fn cui_bridge_notification_set_close_style_v1(
            app: *mut c_void,
            node: RawNode,
            size: u32,
            style: *const Wire,
        ) -> u32;
    }
    Some(cui_bridge_notification_set_close_style_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn resolve() -> Option<Set> {
    unsafe {
        let load = crate::notification_symbol_v1;
        let size = load(c"cui_bridge_notification_close_style_v1_size".as_ptr());
        let set = load(c"cui_bridge_notification_set_close_style_v1".as_ptr());
        if size.is_null() || set.is_null() {
            return None;
        }
        let size = std::mem::transmute::<*mut c_void, unsafe extern "C" fn() -> u32>(size);
        if size() != WIRE_SIZE {
            return None;
        }
        Some(std::mem::transmute::<*mut c_void, Set>(set))
    }
}

#[cfg(not(any(cui_bridge_static, unix, windows)))]
fn resolve() -> Option<Set> {
    None
}

impl Error {
    /// The provider lacks a compatible retained Notification Close style API.
    pub const NOTIFICATION_CLOSE_STYLE_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Report whether the provider supports retained Close styling.
    pub fn supports_notification_close_style(&self) -> bool {
        setter().is_some()
    }

    /// Copy a replacement Close style. None or an empty style restores defaults.
    pub fn set_notification_close_style(
        &mut self,
        node: Node,
        style: Option<&NotificationCloseStyle<'_>>,
    ) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let set = setter().ok_or(Error::NOTIFICATION_CLOSE_STYLE_UNAVAILABLE)?;
        let wire = style
            .map(NotificationCloseStyle::wire)
            .transpose()?
            .filter(|w| w.fields != 0);
        let (size, raw) = wire.as_ref().map_or((0, ptr::null()), |w| (WIRE_SIZE, w));
        check(unsafe { set(self.raw, node, size, raw) })?;
        Ok(self)
    }
}

impl Builder<'_> {
    /// Copy the Close style in a retained builder chain.
    pub fn notification_close_style(self, style: &NotificationCloseStyle<'_>) -> Result<Self> {
        self.app
            .set_notification_close_style(self.node, Some(style))?;
        Ok(self)
    }
}
