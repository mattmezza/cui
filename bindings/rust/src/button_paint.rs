//! Optional copied paint phases for retained Buttons.
use super::shadows::{number, radii, Layer};
use super::{check, App, BoxShadow, Builder, CornerRadii, Error, Node, RawNode, Result};
use std::ffi::c_void;
use std::mem::{offset_of, size_of};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u32)]
pub enum ButtonPaintPhase {
    Instance = 0,
    Hover,
    Active,
    Selected,
    Disabled,
    Focus,
}

/// Fields left at None inherit. Colors use 0xRRGGBBAA.
/// Some(&[]) clears inherited shadows. A default value clears the entire phase.
/// Explicit corners win over the uniform radius in the same phase.
#[derive(Clone, Copy, Debug, Default)]
pub struct ButtonPaint<'a> {
    pub background_rgba: Option<u32>,
    pub border_rgba: Option<u32>,
    pub foreground_rgba: Option<u32>,
    pub radius: Option<f64>,
    pub corners: Option<CornerRadii>,
    pub opacity: Option<f64>,
    pub shadows: Option<&'a [BoxShadow]>,
}

#[derive(Default)]
#[repr(C)]
struct Wire {
    struct_size: u32,
    schema_version: u32,
    fields: u32,
    reserved: u32,
    background: u32,
    border: u32,
    foreground: u32,
    shadow_count: u32,
    radius: f32,
    corners: [f32; 4],
    opacity: f32,
    shadows: [Layer; 8],
}

const _: () = {
    assert!(size_of::<Wire>() == 248);
    assert!(offset_of!(Wire, radius) == 32);
    assert!(offset_of!(Wire, opacity) == 52);
    assert!(offset_of!(Wire, shadows) == 56);
};

impl ButtonPaint<'_> {
    fn wire(self) -> Result<Wire> {
        let mut wire = Wire {
            struct_size: size_of::<Wire>() as u32,
            schema_version: 1,
            ..Wire::default()
        };
        for (bit, (value, field)) in [
            (self.background_rgba, &mut wire.background),
            (self.border_rgba, &mut wire.border),
            (self.foreground_rgba, &mut wire.foreground),
        ]
        .into_iter()
        .enumerate()
        {
            if let Some(value) = value {
                wire.fields |= 1 << bit;
                *field = value;
            }
        }
        if let Some(radius) = self.radius {
            wire.fields |= 1 << 3;
            wire.radius = number(radius, 0., 16384.)?;
        }
        if let Some(corners) = self.corners {
            wire.fields |= 1 << 4;
            wire.corners = radii(corners)?;
        }
        if let Some(opacity) = self.opacity {
            wire.fields |= 1 << 5;
            wire.opacity = number(opacity, 0., 1.)?;
        }
        if let Some(shadows) = self.shadows {
            if shadows.len() > wire.shadows.len() {
                return Err(Error(3));
            }
            wire.fields |= 1 << 6;
            wire.shadow_count = shadows.len() as u32;
            for (out, shadow) in wire.shadows.iter_mut().zip(shadows) {
                *out = shadow.wire()?;
            }
        }
        Ok(wire)
    }
}

type Setter = unsafe extern "C" fn(*mut c_void, RawNode, u32, *const Wire) -> u32;

#[cfg(cui_bridge_static)]
fn setter() -> Option<Setter> {
    extern "C" {
        fn cui_bridge_button_set_paint_v1(
            app: *mut c_void,
            node: RawNode,
            phase: u32,
            paint: *const Wire,
        ) -> u32;
    }
    Some(cui_bridge_button_set_paint_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn setter() -> Option<Setter> {
    unsafe {
        let symbol = super::notification_symbol_v1(c"cui_bridge_button_set_paint_v1".as_ptr());
        (!symbol.is_null()).then(|| std::mem::transmute::<*mut c_void, Setter>(symbol))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn setter() -> Option<Setter> {
    None
}

impl Error {
    pub const BUTTON_PAINT_UNAVAILABLE: Self = Self(9);
}

impl App {
    pub fn supports_button_paint(&self) -> bool {
        setter().is_some()
    }

    /// Copy or clear one phase between frames. The bridge borrows the input
    /// only during this call. Paint changes emit no interaction events.
    pub fn button_paint(
        &mut self,
        node: Node,
        phase: ButtonPaintPhase,
        paint: Option<ButtonPaint<'_>>,
    ) -> Result<&mut Self> {
        let raw = self.valid(node)?;
        let wire = paint.map(ButtonPaint::wire).transpose()?;
        let wire = wire.as_ref().filter(|wire| wire.fields != 0);
        if let Some(set) = setter() {
            check(unsafe {
                set(
                    self.raw,
                    raw,
                    phase as u32,
                    wire.map_or(std::ptr::null(), |p| p),
                )
            })?;
        } else if wire.is_some() {
            return Err(Error::BUTTON_PAINT_UNAVAILABLE);
        } else {
            self.check_callback_node(node)?;
        }
        Ok(self)
    }
}

impl Builder<'_> {
    /// Copy or clear one phase on this Button.
    pub fn button_paint(
        self,
        phase: ButtonPaintPhase,
        paint: Option<ButtonPaint<'_>>,
    ) -> Result<Self> {
        self.app.button_paint(self.node, phase, paint)?;
        Ok(self)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn explicit_zero_fields_and_explicit_empty_shadows() {
        let wire = ButtonPaint {
            background_rgba: Some(0),
            radius: Some(0.),
            corners: Some(CornerRadii {
                bottom_left: 3.,
                ..Default::default()
            }),
            opacity: Some(0.),
            shadows: Some(&[]),
            ..Default::default()
        }
        .wire()
        .unwrap();
        assert_eq!(
            (wire.struct_size, wire.fields, wire.shadow_count),
            (248, 121, 0)
        );
        assert_eq!((wire.background, wire.radius, wire.opacity), (0, 0., 0.));
        assert_eq!(wire.corners, [0., 0., 3., 0.]);
        assert_eq!(ButtonPaint::default().wire().unwrap().fields, 0);
    }
}
