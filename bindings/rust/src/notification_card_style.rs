//! Copied paint overrides for the retained Notification surface.
use crate::{check, App, Builder, CornerRadii, Error, Node, RawNode, Result};
use std::{ffi::c_void, mem::size_of, ptr, sync::OnceLock};

/// Per-card paint. Omitted fields use the theme. Colors use numeric 0xRRGGBBAA.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct NotificationCardStyle {
    pub fill_rgba: Option<u32>,
    pub border_rgba: Option<u32>,
    /// Whole logical pixels from 0 to 4096.
    pub border_width: Option<u32>,
    pub corners: Option<CornerRadii>,
}

#[derive(Clone, Copy, Default)]
#[repr(C)]
struct Wire {
    size: u32,
    version: u32,
    fields: u32,
    reserved: u32,
    fill_rgba: u32,
    border_rgba: u32,
    border_width: u32,
    reserved_tail: u32,
    corners: [f32; 4],
}

const WIRE_SIZE: u32 = size_of::<Wire>() as u32;
const _: () = assert!(WIRE_SIZE == 48);

impl NotificationCardStyle {
    fn wire(&self) -> Result<Wire> {
        let mut wire = Wire {
            size: WIRE_SIZE,
            version: 1,
            ..Wire::default()
        };
        if let Some(color) = self.fill_rgba {
            wire.fields |= 1 << 0;
            wire.fill_rgba = color;
        }
        if let Some(color) = self.border_rgba {
            wire.fields |= 1 << 1;
            wire.border_rgba = color;
        }
        if let Some(width) = self.border_width {
            if width > 4096 {
                return Err(Error(3));
            }
            wire.fields |= 1 << 2;
            wire.border_width = width;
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
            wire.fields |= 1 << 3;
            wire.corners = radii.map(|r| r as f32);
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
        fn cui_bridge_notification_set_card_style_v1(
            app: *mut c_void,
            node: RawNode,
            size: u32,
            style: *const Wire,
        ) -> u32;
    }
    Some(cui_bridge_notification_set_card_style_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn resolve() -> Option<Set> {
    unsafe {
        let load = crate::notification_symbol_v1;
        let size = load(c"cui_bridge_notification_card_style_v1_size".as_ptr());
        let set = load(c"cui_bridge_notification_set_card_style_v1".as_ptr());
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
    /// The provider lacks a compatible retained Notification card style API.
    pub const NOTIFICATION_CARD_STYLE_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Report whether the provider supports retained card paint.
    pub fn supports_notification_card_style(&self) -> bool {
        setter().is_some()
    }

    /// Copy a replacement card style. None or an empty style restores the theme.
    pub fn set_notification_card_style(
        &mut self,
        node: Node,
        style: Option<&NotificationCardStyle>,
    ) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let set = setter().ok_or(Error::NOTIFICATION_CARD_STYLE_UNAVAILABLE)?;
        let wire = style
            .map(NotificationCardStyle::wire)
            .transpose()?
            .filter(|w| w.fields != 0);
        let (size, raw) = wire.as_ref().map_or((0, ptr::null()), |w| (WIRE_SIZE, w));
        check(unsafe { set(self.raw, node, size, raw) })?;
        Ok(self)
    }
}

impl Builder<'_> {
    /// Copy the card style in a retained builder chain.
    pub fn notification_card_style(self, style: &NotificationCardStyle) -> Result<Self> {
        self.app
            .set_notification_card_style(self.node, Some(style))?;
        Ok(self)
    }
}
