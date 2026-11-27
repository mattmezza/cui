use super::{check, string, App, Builder, DesignSize, Error, Node, RawNode, Result};
use std::ffi::{c_char, c_void};
use std::{mem::size_of, ptr};

/// Alignment of a retained Input's value and placeholder.
#[repr(u32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum InputTextAlign {
    #[default]
    Start = 0,
    Center = 1,
    End = 2,
}

/// Replacement options for a retained single-line Input.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct InputLayout {
    /// Logical pixels. -1 fills available width and 0 uses 280.
    pub width: f32,
    /// Logical pixels. 0 follows the design size.
    pub height: f32,
    pub design_size: DesignSize,
    pub text_align: InputTextAlign,
    /// Preserve selection and navigation while preventing edits.
    pub readonly: bool,
}

impl Default for InputLayout {
    fn default() -> Self {
        Self {
            width: 0.,
            height: 0.,
            design_size: DesignSize::Inherit,
            text_align: InputTextAlign::Start,
            readonly: false,
        }
    }
}

#[repr(C)]
struct Raw {
    struct_size: u32,
    schema_version: u32,
    width: f32,
    height: f32,
    design_size: u32,
    flags: u32,
    text_align: u32,
    reserved: u32,
}
const _: [(); 32] = [(); size_of::<Raw>()];

impl From<InputLayout> for Raw {
    fn from(layout: InputLayout) -> Self {
        Self {
            struct_size: size_of::<Self>() as u32,
            schema_version: 1,
            width: layout.width,
            height: layout.height,
            design_size: layout.design_size as u32,
            flags: u32::from(layout.readonly),
            text_align: layout.text_align as u32,
            reserved: 0,
        }
    }
}

type Configure = unsafe extern "C" fn(*mut c_void, RawNode, *const Raw) -> u32;
type SetPlaceholder = unsafe extern "C" fn(*mut c_void, RawNode, *const c_char) -> u32;

#[cfg(cui_bridge_static)]
fn setters() -> Option<(Configure, SetPlaceholder)> {
    extern "C" {
        fn cui_bridge_input_configure_layout_v1(
            app: *mut c_void,
            node: RawNode,
            layout: *const Raw,
        ) -> u32;
        fn cui_bridge_input_set_placeholder_v1(
            app: *mut c_void,
            node: RawNode,
            text: *const c_char,
        ) -> u32;
    }
    Some((
        cui_bridge_input_configure_layout_v1,
        cui_bridge_input_set_placeholder_v1,
    ))
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn setters() -> Option<(Configure, SetPlaceholder)> {
    unsafe {
        let configure =
            super::notification_symbol_v1(c"cui_bridge_input_configure_layout_v1".as_ptr());
        let placeholder =
            super::notification_symbol_v1(c"cui_bridge_input_set_placeholder_v1".as_ptr());
        (!configure.is_null() && !placeholder.is_null()).then(|| {
            (
                std::mem::transmute::<*mut c_void, Configure>(configure),
                std::mem::transmute::<*mut c_void, SetPlaceholder>(placeholder),
            )
        })
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn setters() -> Option<(Configure, SetPlaceholder)> {
    None
}

impl Error {
    /// The loaded provider predates retained Input options.
    pub const INPUT_LAYOUT_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Probe for retained Input layout and placeholder support.
    pub fn supports_input_layout(&self) -> bool {
        setters().is_some()
    }

    /// Replace Input layout options. Pass None to restore defaults independently
    /// of the placeholder, edit value, selection and event stream.
    pub fn input_layout(&mut self, node: Node, layout: Option<InputLayout>) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let (configure, _) = setters().ok_or(Error::INPUT_LAYOUT_UNAVAILABLE)?;
        let raw = layout.map(Raw::from);
        check(unsafe {
            configure(
                self.raw,
                node,
                raw.as_ref().map_or(ptr::null(), ptr::from_ref),
            )
        })?;
        Ok(self)
    }

    /// Copy the Input hint. Pass an empty string to clear it.
    pub fn set_input_placeholder(&mut self, node: Node, text: &str) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let (_, set_placeholder) = setters().ok_or(Error::INPUT_LAYOUT_UNAVAILABLE)?;
        let text = string(text)?;
        check(unsafe { set_placeholder(self.raw, node, text.as_ptr()) })?;
        Ok(self)
    }
}

impl Builder<'_> {
    /// Apply copied options to a retained Input. Pass None to restore defaults.
    pub fn input_layout(self, layout: Option<InputLayout>) -> Result<Self> {
        self.app.input_layout(self.node, layout)?;
        Ok(self)
    }

    /// Copy an Input hint. Pass an empty string to clear it.
    pub fn placeholder(self, text: &str) -> Result<Self> {
        self.app.set_input_placeholder(self.node, text)?;
        Ok(self)
    }
}
