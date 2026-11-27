//! Optional viewport and editing policy for retained Textarea nodes.
use super::{check, App, Builder, Error, Node, RawNode, Result};
use std::{ffi::c_void, mem::size_of, ptr};

/// Retained Textarea dimensions are in logical pixels.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TextareaLayout {
    /// -1 fills the available space. Zero uses 280 pixels.
    pub width: f32,
    /// A positive value overrides row sizing. Zero uses row sizing.
    pub height: f32,
    /// Zero uses three rows without auto-grow.
    pub rows: u32,
    /// Auto-grow minimum. Zero uses one row.
    pub min_rows: u32,
    /// Auto-grow maximum. Zero uses ten rows or the minimum, whichever is greater.
    pub max_rows: u32,
    pub auto_grow: bool,
    pub no_wrap: bool,
    /// Allow selection and navigation, while ignoring edits.
    pub readonly: bool,
    /// Let Tab move focus.
    pub no_indent: bool,
}

#[repr(C)]
struct Raw {
    struct_size: u32,
    schema_version: u32,
    width: f32,
    height: f32,
    rows: u32,
    min_rows: u32,
    max_rows: u32,
    flags: u32,
}
const _: [(); 32] = [(); size_of::<Raw>()];

impl From<TextareaLayout> for Raw {
    fn from(layout: TextareaLayout) -> Self {
        Self {
            struct_size: size_of::<Self>() as u32,
            schema_version: 1,
            width: layout.width,
            height: layout.height,
            rows: layout.rows,
            min_rows: layout.min_rows,
            max_rows: layout.max_rows,
            flags: u32::from(layout.auto_grow)
                | (u32::from(layout.no_wrap) << 1)
                | (u32::from(layout.readonly) << 2)
                | (u32::from(layout.no_indent) << 3),
        }
    }
}

type Configure = unsafe extern "C" fn(*mut c_void, RawNode, *const Raw) -> u32;

#[cfg(cui_bridge_static)]
fn setter() -> Option<Configure> {
    extern "C" {
        fn cui_bridge_textarea_configure_layout_v1(
            app: *mut c_void,
            node: RawNode,
            layout: *const Raw,
        ) -> u32;
    }
    Some(cui_bridge_textarea_configure_layout_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn setter() -> Option<Configure> {
    unsafe {
        let p = super::notification_symbol_v1(c"cui_bridge_textarea_configure_layout_v1".as_ptr());
        (!p.is_null()).then(|| std::mem::transmute::<*mut c_void, Configure>(p))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn setter() -> Option<Configure> {
    None
}

impl Error {
    /// The loaded provider predates retained Textarea layout support.
    pub const TEXTAREA_LAYOUT_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Probe for retained layout options and placeholder support.
    pub fn supports_textarea_layout(&self) -> bool {
        setter().is_some()
    }

    /// Replace layout options. Pass None to restore the default layout.
    /// Neither operation changes the document, selection, history or edit events.
    pub fn textarea_layout(
        &mut self,
        node: Node,
        layout: Option<TextareaLayout>,
    ) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let set = setter().ok_or(Error::TEXTAREA_LAYOUT_UNAVAILABLE)?;
        let raw = layout.map(Raw::from);
        check(unsafe {
            set(
                self.raw,
                node,
                raw.as_ref().map_or(ptr::null(), ptr::from_ref),
            )
        })?;
        Ok(self)
    }
}

impl Builder<'_> {
    /// Apply copied layout options to a Textarea. Pass None to restore defaults.
    pub fn textarea_layout(self, layout: Option<TextareaLayout>) -> Result<Self> {
        self.app.textarea_layout(self.node, layout)?;
        Ok(self)
    }
}
