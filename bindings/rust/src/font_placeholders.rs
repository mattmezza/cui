//! Optional native font placeholder policy.
use super::{check, App, Error, Result};
use std::ffi::c_void;

type Query = unsafe extern "C" fn(*mut c_void, *mut u32) -> u32;
type Set = unsafe extern "C" fn(*mut c_void, u32) -> u32;

#[cfg(cui_bridge_static)]
fn api() -> Option<(Query, Set)> {
    extern "C" {
        fn cui_bridge_font_placeholders_supported_v1(app: *mut c_void, supported: *mut u32) -> u32;
        fn cui_bridge_set_font_placeholders_v1(app: *mut c_void, enabled: u32) -> u32;
    }
    Some((
        cui_bridge_font_placeholders_supported_v1,
        cui_bridge_set_font_placeholders_v1,
    ))
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn api() -> Option<(Query, Set)> {
    unsafe {
        let query =
            super::notification_symbol_v1(c"cui_bridge_font_placeholders_supported_v1".as_ptr());
        let set = super::notification_symbol_v1(c"cui_bridge_set_font_placeholders_v1".as_ptr());
        if query.is_null() || set.is_null() {
            return None;
        }
        Some((
            std::mem::transmute::<*mut c_void, Query>(query),
            std::mem::transmute::<*mut c_void, Set>(set),
        ))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn api() -> Option<(Query, Set)> {
    None
}

impl App {
    /// Reports whether this native SDL app can draw missing-glyph placeholders.
    pub fn supports_font_placeholders(&self) -> Result<bool> {
        let Some((query, _)) = api() else {
            return Ok(false);
        };
        let mut supported = 0;
        check(unsafe { query(self.raw, &mut supported) })?;
        Ok(supported != 0)
    }

    /// Configure placeholders after trying registered fallbacks. Call between
    /// frames. Passing false restores strict coverage.
    pub fn font_placeholders(&mut self, enabled: bool) -> Result<&mut Self> {
        let (_, set) = api().ok_or(Error::FONT_PLACEHOLDERS_UNAVAILABLE)?;
        check(unsafe { set(self.raw, u32::from(enabled)) })?;
        Ok(self)
    }
}

impl Error {
    pub const FONT_PLACEHOLDERS_UNAVAILABLE: Self = Self(9);
}
