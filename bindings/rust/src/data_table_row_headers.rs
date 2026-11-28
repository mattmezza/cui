// SPDX-License-Identifier: MIT
use crate::{
    check, checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1,
    ActivationSourceV1, App, Builder, Error, Kind, MetadataV1, Node, NotificationRawV1, RawNode,
    Rect, Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};
use std::{collections::HashMap, ffi::c_void, mem::size_of};

pub(super) const PAYLOAD_V1: u32 = 24;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;

/// The action on a stable DataTable row header.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum DataTableRowHeaderReasonV1 {
    Activate,
    ContextRequest,
}

/// A copied row-header interaction. Its node handle can become stale.
/// A header interaction can leave the table's selection unchanged.
#[derive(Clone, Debug)]
pub struct DataTableRowHeaderNotificationV1 {
    pub metadata: MetadataV1,
    pub row_key: u32,
    pub reason: DataTableRowHeaderReasonV1,
    pub source: Option<ActivationSourceV1>,
    pub event_index: Option<u32>,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(super) struct RowHeaderWire {
    event_index: u32,
    row: u32,
    reason: u8,
    source: u8,
    flags: u8,
    reserved: u8,
}

const _: [(); 12] = [(); size_of::<RowHeaderWire>()];

type Handler = Box<dyn FnMut(&DataTableRowHeaderNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    pub(super) poll: Option<ValueNotificationPollV1>,
    pub(super) callbacks: HashMap<RawNode, Handler>,
}

type Configure = unsafe extern "C" fn(*mut c_void, RawNode, u32, f32) -> u32;
type Bounds = unsafe extern "C" fn(*mut c_void, RawNode, u32, *mut Rect) -> u32;
type Capture = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;

#[cfg(cui_bridge_static)]
extern "C" {
    fn cui_bridge_data_table_configure_row_headers_v1(
        app: *mut c_void,
        table: RawNode,
        enabled: u32,
        width: f32,
    ) -> u32;
    fn cui_bridge_data_table_row_header_bounds_v1(
        app: *mut c_void,
        table: RawNode,
        row_key: u32,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_data_table_set_row_header_events_v1(
        app: *mut c_void,
        table: RawNode,
        enabled: u32,
    ) -> u32;
}

#[cfg(cui_bridge_static)]
macro_rules! symbol {
    ($func:ident, $ty:ty) => {
        Some($func as $ty)
    };
}
#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
macro_rules! symbol {
    ($func:ident, $ty:ty) => {{
        const NAME: &str = concat!(stringify!($func), "\0");
        unsafe {
            let address = super::notification_symbol_v1(NAME.as_ptr().cast());
            (!address.is_null()).then(|| std::mem::transmute::<*mut c_void, $ty>(address))
        }
    }};
}
#[cfg(not(any(cui_bridge_static, unix, windows)))]
macro_rules! symbol {
    ($func:ident, $ty:ty) => {
        None::<$ty>
    };
}

fn layout_api() -> Option<(Configure, Bounds)> {
    Some((
        symbol!(cui_bridge_data_table_configure_row_headers_v1, Configure)?,
        symbol!(cui_bridge_data_table_row_header_bounds_v1, Bounds)?,
    ))
}

fn capture_api() -> Option<(Capture, ValueNotificationPollV1)> {
    let set = symbol!(cui_bridge_data_table_set_row_header_events_v1, Capture)?;
    let (mask, poll) = checked_value_notification_functions_v1().ok()?;
    (mask & CATEGORY_V1 != 0).then_some((set, poll))
}

impl Error {
    /// The provider lacks the row-header layout and bounds exports.
    pub const DATA_TABLE_ROW_HEADERS_UNAVAILABLE: Self = Self(9);
    /// The provider lacks the row-header capture or typed poll category.
    pub const DATA_TABLE_ROW_HEADER_EVENTS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Check the optional layout and bounds exports.
    pub fn supports_data_table_row_headers(&self) -> bool {
        layout_api().is_some()
    }

    /// Check independently for capture and the V1 row-header category.
    pub fn supports_data_table_row_header_events(&self) -> bool {
        capture_api().is_some()
    }

    /// Configure the numbered leading band on a bound table. Width is zero
    /// for the default or 16 through 256 logical pixels. Disable with zero.
    pub fn configure_table_row_headers(
        &mut self,
        table: Node,
        enabled: bool,
        width: f32,
    ) -> Result<&mut Self> {
        let raw = self.valid(table)?;
        if width != 0.0 && (!enabled || !(16.0..=256.0).contains(&width)) {
            return Err(Error(3));
        }
        if let Some((configure, _)) = layout_api() {
            check(unsafe { configure(self.raw, raw, u32::from(enabled), width) })?;
        } else if enabled {
            return Err(Error::DATA_TABLE_ROW_HEADERS_UNAVAILABLE);
        } else {
            self.data_table_state(table)?;
        }
        Ok(self)
    }

    /// Query the last completed layout for a mounted header by stable row key.
    pub fn table_row_header_bounds(&self, table: Node, row_key: u32) -> Result<Rect> {
        let raw = self.valid(table)?;
        if row_key == 0 {
            return Err(Error(3));
        }
        let (_, bounds) = layout_api().ok_or(Error::DATA_TABLE_ROW_HEADERS_UNAVAILABLE)?;
        let mut out = Rect::default();
        check(unsafe { bounds(self.raw, raw, row_key, &mut out) })?;
        if ![out.x, out.y, out.width, out.height]
            .into_iter()
            .all(f32::is_finite)
            || out.width <= 0.0
            || out.height <= 0.0
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(out)
    }

    /// Control future events. Capture is off by default. Disabling preserves
    /// pending snapshots.
    pub fn set_data_table_row_header_event_capture(
        &mut self,
        table: Node,
        enabled: bool,
    ) -> Result<&mut Self> {
        let raw = self.valid(table)?;
        if let Some((set, poll)) = capture_api() {
            check(unsafe { set(self.raw, raw, u32::from(enabled)) })?;
            if enabled {
                self.data_table_row_header_handlers.poll = Some(poll);
            }
        } else if enabled {
            return Err(Error::DATA_TABLE_ROW_HEADER_EVENTS_UNAVAILABLE);
        } else {
            self.data_table_state(table)?;
        }
        Ok(self)
    }

    /// Enable capture and register an after-step callback. Clone a snapshot to
    /// keep it after the callback returns.
    pub fn on_data_table_row_header_event(
        &mut self,
        table: Node,
        handler: impl FnMut(&DataTableRowHeaderNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_data_table_row_header_event_capture(table, true)?;
        self.data_table_row_header_handlers
            .callbacks
            .insert(table.raw, Box::new(handler));
        Ok(self)
    }

    /// Remove the handler while leaving capture and manual polling available.
    pub fn clear_data_table_row_header_event_handler(&mut self, table: Node) -> Result<&mut Self> {
        self.data_table_state(table)?;
        self.data_table_row_header_handlers
            .callbacks
            .remove(&table.raw);
        Ok(self)
    }

    pub(super) fn decode_data_table_row_header(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<DataTableRowHeaderNotificationV1> {
        let wire = unsafe { raw.payload.data_table_row_header };
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source.into(), wire.flags.into(), wire.event_index)?;
        let reason = match (raw.kind, wire.reason) {
            (1, 1) => DataTableRowHeaderReasonV1::Activate,
            (crate::data_table_interactions::REQUEST_KIND, 2)
                if matches!(source, None | Some(ActivationSourceV1::Pointer)) =>
            {
                DataTableRowHeaderReasonV1::ContextRequest
            }
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        if raw.node_kind != Kind::DataTable as u32
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.value != 0.0
            || raw.legacy.selected != RawNode::default()
            || wire.row == 0
            || wire.reserved != 0
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(DataTableRowHeaderNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            row_key: wire.row,
            reason,
            source,
            event_index,
        })
    }
}

impl Builder<'_> {
    /// Configure the numbered leading band after binding the matrix.
    pub fn configure_table_row_headers(self, enabled: bool, width: f32) -> Result<Self> {
        self.app
            .configure_table_row_headers(self.node, enabled, width)?;
        Ok(self)
    }

    /// Set capture after binding the matrix.
    pub fn capture_data_table_row_header_events(self, enabled: bool) -> Result<Self> {
        self.app
            .set_data_table_row_header_event_capture(self.node, enabled)?;
        Ok(self)
    }

    /// Enable capture and register a typed after-step callback.
    pub fn on_data_table_row_header_event(
        self,
        handler: impl FnMut(&DataTableRowHeaderNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app
            .on_data_table_row_header_event(self.node, handler)?;
        Ok(self)
    }
}
