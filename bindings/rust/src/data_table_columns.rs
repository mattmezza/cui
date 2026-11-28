// SPDX-License-Identifier: MIT
use crate::{
    check, checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1, string,
    ActivationSourceV1, App, Builder, Error, Kind, MetadataV1, Node, NotificationRawV1, RawNode,
    Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};
use std::{
    collections::HashMap,
    ffi::{c_char, c_void},
    mem::size_of,
    ptr,
};

pub(super) const PAYLOAD_V1: u32 = 22;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;
const MAX_COLUMNS: u32 = 16;
const WIDTH_RANGE: std::ops::RangeInclusive<f32> = 16.0..=65536.0;
const RESIZABLE: u32 = 1;
const MOVABLE: u32 = 2;

/// Layout options for one source column. Zero maximum allows widths up to
/// 65536. A column that cannot move limits neighboring moves.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct DataTableColumnLayout {
    pub width: f32,
    pub minimum: f32,
    pub maximum: f32,
    pub resizable: bool,
    pub movable: bool,
}

impl DataTableColumnLayout {
    /// Construct a fixed column with the default bounds.
    pub const fn fixed(width: f32) -> Self {
        Self {
            width,
            minimum: 0.0,
            maximum: 0.0,
            resizable: false,
            movable: false,
        }
    }
}

/// Applied layout and current zero-based display index.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct DataTableColumnState {
    pub layout: DataTableColumnLayout,
    pub display_index: u32,
}

/// The applied change. Move indices are zero-based display positions.
#[derive(Clone, Copy, Debug, PartialEq)]
#[non_exhaustive]
pub enum DataTableColumnChangeV1 {
    Width { previous_width: f32, width: f32 },
    Move { previous_index: u32, index: u32 },
}

/// An owning column change from a completed step. Column is a one-based
/// source key. Input source and frame-local event index may be independently
/// absent. The historical node reference can become stale.
#[derive(Clone, Debug)]
pub struct DataTableColumnNotificationV1 {
    pub metadata: MetadataV1,
    pub column: u8,
    pub source: Option<ActivationSourceV1>,
    pub event_index: Option<u32>,
    pub change: DataTableColumnChangeV1,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct LayoutWire {
    width: f32,
    minimum: f32,
    maximum: f32,
    flags: u32,
}

impl TryFrom<LayoutWire> for DataTableColumnLayout {
    type Error = Error;

    fn try_from(wire: LayoutWire) -> Result<Self> {
        let upper = if wire.maximum == 0.0 {
            65536.0
        } else {
            wire.maximum
        };
        if !(0.0..=65536.0).contains(&wire.minimum)
            || !(16.0..=65536.0).contains(&upper)
            || !(wire.minimum.max(16.0)..=upper).contains(&wire.width)
            || wire.flags & !(RESIZABLE | MOVABLE) != 0
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(Self {
            width: wire.width,
            minimum: wire.minimum,
            maximum: wire.maximum,
            resizable: wire.flags & RESIZABLE != 0,
            movable: wire.flags & MOVABLE != 0,
        })
    }
}

impl From<DataTableColumnLayout> for LayoutWire {
    fn from(column: DataTableColumnLayout) -> Self {
        Self {
            width: column.width,
            minimum: column.minimum,
            maximum: column.maximum,
            flags: u32::from(column.resizable) * RESIZABLE | u32::from(column.movable) * MOVABLE,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
union ChangeWire {
    widths: [f32; 2],
    indices: [u32; 2],
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(super) struct GeometryWire {
    event_index: u32,
    reason: u8,
    source: u8,
    flags: u8,
    column: u8,
    value: ChangeWire,
}

const _: [(); 16] = [(); size_of::<LayoutWire>()];
const _: [(); 16] = [(); size_of::<GeometryWire>()];

type Handler = Box<dyn FnMut(&DataTableColumnNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    pub(super) poll: Option<ValueNotificationPollV1>,
    pub(super) callbacks: HashMap<RawNode, Handler>,
}

type Configure = unsafe extern "C" fn(*mut c_void, RawNode, *const LayoutWire, u32, u32) -> u32;
type Get = unsafe extern "C" fn(*mut c_void, RawNode, u32, u32, *mut LayoutWire, *mut u32) -> u32;
type Capture = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;
type SetPinnedCount = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;
type GetPinnedCount = unsafe extern "C" fn(*mut c_void, RawNode, *mut u32) -> u32;
type SetLoading = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;
type CreateContent =
    unsafe extern "C" fn(*mut c_void, RawNode, u32, u32, *const c_char, *mut RawNode) -> u32;

#[cfg(cui_bridge_static)]
extern "C" {
    fn cui_bridge_data_table_content_create_v1(
        app: *mut c_void,
        table: RawNode,
        row_key: u32,
        source_column: u32,
        key: *const c_char,
        out: *mut RawNode,
    ) -> u32;
    fn cui_bridge_data_table_set_loading_v1(app: *mut c_void, table: RawNode, loading: u32) -> u32;
    fn cui_bridge_data_table_configure_columns_v1(
        app: *mut c_void,
        table: RawNode,
        columns: *const LayoutWire,
        count: u32,
        element_size: u32,
    ) -> u32;
    fn cui_bridge_data_table_get_column_layout_v1(
        app: *mut c_void,
        table: RawNode,
        source: u32,
        element_size: u32,
        out: *mut LayoutWire,
        display: *mut u32,
    ) -> u32;
    fn cui_bridge_data_table_set_pinned_column_count_v1(
        app: *mut c_void,
        table: RawNode,
        count: u32,
    ) -> u32;
    fn cui_bridge_data_table_get_pinned_column_count_v1(
        app: *mut c_void,
        table: RawNode,
        count: *mut u32,
    ) -> u32;
    fn cui_bridge_data_table_set_column_events_v1(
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

fn layout_api() -> Option<(Configure, Get)> {
    Some((
        symbol!(cui_bridge_data_table_configure_columns_v1, Configure)?,
        symbol!(cui_bridge_data_table_get_column_layout_v1, Get)?,
    ))
}

fn pinning_api() -> Option<(SetPinnedCount, GetPinnedCount)> {
    Some((
        symbol!(
            cui_bridge_data_table_set_pinned_column_count_v1,
            SetPinnedCount
        )?,
        symbol!(
            cui_bridge_data_table_get_pinned_column_count_v1,
            GetPinnedCount
        )?,
    ))
}

fn capture_api() -> Option<(Capture, ValueNotificationPollV1)> {
    let set = symbol!(cui_bridge_data_table_set_column_events_v1, Capture)?;
    let (mask, poll) = checked_value_notification_functions_v1().ok()?;
    (mask & CATEGORY_V1 != 0).then_some((set, poll))
}

impl Error {
    /// The provider lacks the optional DataTable content factory.
    pub const DATA_TABLE_CONTENT_UNAVAILABLE: Self = Self(9);
    /// The provider lacks the optional DataTable loading setter.
    pub const DATA_TABLE_LOADING_UNAVAILABLE: Self = Self(9);
    /// The provider lacks the pair of column layout exports.
    pub const DATA_TABLE_COLUMNS_UNAVAILABLE: Self = Self(9);
    /// The provider lacks the pinned-prefix layout exports.
    pub const DATA_TABLE_COLUMN_PINNING_UNAVAILABLE: Self = Self(9);
    /// The provider lacks column capture or typed polling.
    pub const DATA_TABLE_COLUMN_EVENTS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Check whether the provider can mount passive cell or heading content.
    pub fn supports_data_table_content(&self) -> bool {
        symbol!(cui_bridge_data_table_content_create_v1, CreateContent).is_some()
    }

    /// Create an owned Row for passive content in a bound DataTable.
    /// Use a stable nonzero row key for a keyed body cell or zero for a
    /// column heading. The source column is zero-based. Matrix text stays the
    /// accessible name and becomes visible again when the slot is removed.
    pub fn build_data_table_content(
        &mut self,
        table: Node,
        row_key: u32,
        source_column: u32,
        key: &str,
    ) -> Result<Builder<'_>> {
        let table = self.valid(table)?;
        let create = symbol!(cui_bridge_data_table_content_create_v1, CreateContent)
            .ok_or(Error::DATA_TABLE_CONTENT_UNAVAILABLE)?;
        let key = string(key)?;
        let mut raw = RawNode::default();
        check(unsafe {
            create(
                self.raw,
                table,
                row_key,
                source_column,
                key.as_ptr(),
                &mut raw,
            )
        })?;
        let node = Node {
            raw,
            app_id: self.id,
        };
        Ok(Builder { app: self, node })
    }

    /// Check for the optional busy-state setter.
    pub fn supports_data_table_loading(&self) -> bool {
        symbol!(cui_bridge_data_table_set_loading_v1, SetLoading).is_some()
    }

    /// Replace body rows with a busy status and pause paging until cleared.
    pub fn set_data_table_loading(&mut self, table: Node, loading: bool) -> Result<&mut Self> {
        let raw = self.valid(table)?;
        if let Some(set) = symbol!(cui_bridge_data_table_set_loading_v1, SetLoading) {
            check(unsafe { set(self.raw, raw, u32::from(loading)) })?;
        } else if loading {
            return Err(Error::DATA_TABLE_LOADING_UNAVAILABLE);
        } else {
            self.data_table_state(table)?;
        }
        Ok(self)
    }

    /// Check the optional column configuration and query exports.
    pub fn supports_data_table_columns(&self) -> bool {
        layout_api().is_some()
    }

    /// Check for independent pinned-prefix layout support.
    pub fn supports_data_table_column_pinning(&self) -> bool {
        pinning_api().is_some()
    }

    /// Freeze the first count columns in display order. Pass zero to unpin all.
    pub fn pin_table_columns(&mut self, table: Node, count: u32) -> Result<&mut Self> {
        let raw = self.valid(table)?;
        if count > MAX_COLUMNS {
            return Err(Error(3));
        }
        if let Some((set, _)) = pinning_api() {
            check(unsafe { set(self.raw, raw, count) })?;
        } else if count != 0 {
            return Err(Error::DATA_TABLE_COLUMN_PINNING_UNAVAILABLE);
        } else {
            self.data_table_state(table)?;
        }
        Ok(self)
    }

    /// Read the applied pinned prefix length.
    pub fn table_pinned_column_count(&self, table: Node) -> Result<u32> {
        let raw = self.valid(table)?;
        let (_, get) = pinning_api().ok_or(Error::DATA_TABLE_COLUMN_PINNING_UNAVAILABLE)?;
        let mut count = 0;
        check(unsafe { get(self.raw, raw, &mut count) })?;
        if count > MAX_COLUMNS {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(count)
    }

    /// Check for independent capture and the matching V1 notification category.
    pub fn supports_data_table_column_events(&self) -> bool {
        capture_api().is_some()
    }

    /// Copy one layout per bound column in source order. None resets the
    /// layout and display order. Same-column-count keyed updates keep both.
    pub fn configure_table_columns(
        &mut self,
        table: Node,
        columns: Option<&[DataTableColumnLayout]>,
    ) -> Result<&mut Self> {
        let table = self.valid(table)?;
        let (configure, _) = layout_api().ok_or(Error::DATA_TABLE_COLUMNS_UNAVAILABLE)?;
        let mut wire = [LayoutWire::default(); MAX_COLUMNS as usize];
        let (data, count) = if let Some(columns) = columns {
            if columns.is_empty() || columns.len() > wire.len() {
                return Err(Error(3));
            }
            for (target, &column) in wire.iter_mut().zip(columns) {
                *target = column.into();
                DataTableColumnLayout::try_from(*target).map_err(|_| Error(3))?;
            }
            (wire.as_ptr(), columns.len() as u32)
        } else {
            (ptr::null(), 0)
        };
        check(unsafe { configure(self.raw, table, data, count, size_of::<LayoutWire>() as u32) })?;
        Ok(self)
    }

    /// Read live layout and display position for a zero-based source column.
    pub fn table_column_layout(
        &self,
        table: Node,
        source_column: u32,
    ) -> Result<DataTableColumnState> {
        let table = self.valid(table)?;
        let (_, get) = layout_api().ok_or(Error::DATA_TABLE_COLUMNS_UNAVAILABLE)?;
        let mut wire = LayoutWire::default();
        let mut display_index = 0;
        check(unsafe {
            get(
                self.raw,
                table,
                source_column,
                size_of::<LayoutWire>() as u32,
                &mut wire,
                &mut display_index,
            )
        })?;
        if display_index >= MAX_COLUMNS {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(DataTableColumnState {
            layout: wire.try_into()?,
            display_index,
        })
    }

    /// Enable or disable future capture. Disabling preserves queued changes.
    pub fn set_data_table_column_event_capture(
        &mut self,
        table: Node,
        enabled: bool,
    ) -> Result<&mut Self> {
        let table = self.valid(table)?;
        let (set, poll) = capture_api().ok_or(Error::DATA_TABLE_COLUMN_EVENTS_UNAVAILABLE)?;
        check(unsafe { set(self.raw, table, u32::from(enabled)) })?;
        if enabled {
            self.data_table_column_handlers.poll = Some(poll);
        }
        Ok(self)
    }

    /// Enable capture and register an after-step handler. Clone the snapshot to
    /// retain it. Apps can also poll the shared queue without a handler.
    pub fn on_data_table_column_event(
        &mut self,
        table: Node,
        handler: impl FnMut(&DataTableColumnNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_data_table_column_event_capture(table, true)?;
        self.data_table_column_handlers
            .callbacks
            .insert(table.raw, Box::new(handler));
        Ok(self)
    }

    /// Remove the handler while leaving capture and manual polling available.
    pub fn clear_data_table_column_event_handler(&mut self, table: Node) -> Result<&mut Self> {
        self.data_table_state(table)?;
        self.data_table_column_handlers.callbacks.remove(&table.raw);
        Ok(self)
    }

    pub(super) fn decode_data_table_column(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<DataTableColumnNotificationV1> {
        let wire = unsafe { raw.payload.data_table_geometry };
        if raw.kind != 2
            || raw.node_kind != Kind::DataTable as u32
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.value != 0.0
            || raw.legacy.selected != RawNode::default()
            || !(1..=MAX_COLUMNS).contains(&u32::from(wire.column))
            || wire.source == 4
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source.into(), wire.flags.into(), wire.event_index)?;
        let change = match wire.reason {
            1 => {
                let [previous_width, width] = unsafe { wire.value.widths };
                if previous_width == width
                    || !WIDTH_RANGE.contains(&previous_width)
                    || !WIDTH_RANGE.contains(&width)
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                DataTableColumnChangeV1::Width {
                    previous_width,
                    width,
                }
            }
            2 => {
                let [previous_index, index] = unsafe { wire.value.indices };
                if previous_index == index || previous_index.max(index) >= MAX_COLUMNS {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                DataTableColumnChangeV1::Move {
                    previous_index,
                    index,
                }
            }
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        Ok(DataTableColumnNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            column: wire.column,
            source,
            event_index,
            change,
        })
    }
}

impl Builder<'_> {
    /// Show or clear the busy status after binding the DataTable matrix.
    pub fn table_loading(self, loading: bool) -> Result<Self> {
        self.app.set_data_table_loading(self.node, loading)?;
        Ok(self)
    }

    /// Configure layout once the DataTable has a matrix.
    pub fn configure_table_columns(
        self,
        columns: Option<&[DataTableColumnLayout]>,
    ) -> Result<Self> {
        self.app.configure_table_columns(self.node, columns)?;
        Ok(self)
    }

    /// Freeze a leading display prefix after binding the matrix.
    pub fn pin_table_columns(self, count: u32) -> Result<Self> {
        self.app.pin_table_columns(self.node, count)?;
        Ok(self)
    }

    /// Enable or disable future capture after binding the matrix.
    pub fn capture_data_table_column_events(self, enabled: bool) -> Result<Self> {
        self.app
            .set_data_table_column_event_capture(self.node, enabled)?;
        Ok(self)
    }

    /// Enable capture and register a typed after-step handler.
    pub fn on_data_table_column_event(
        self,
        handler: impl FnMut(&DataTableColumnNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_data_table_column_event(self.node, handler)?;
        Ok(self)
    }
}
