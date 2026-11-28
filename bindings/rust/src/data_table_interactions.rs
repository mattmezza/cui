// SPDX-License-Identifier: MIT
use crate::{
    check, checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1,
    ActivationSourceV1, App, Builder, DataTableSelectionMode, Error, Kind, MetadataV1, Node,
    NotificationRawV1, RawNode, Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};
use std::{collections::HashMap, ffi::c_void};

pub(super) const PAYLOAD_V1: u32 = 21;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;
pub(super) const REQUEST_KIND: u32 = 5;
const MAX_COLUMNS: u8 = 16;

#[repr(C)]
#[derive(Clone, Copy)]
struct SelectionRaw {
    previous_row: u32,
    row: u32,
    previous_column: u8,
    column: u8,
    mode: u8,
    reserved: u8,
}

#[repr(C)]
#[derive(Clone, Copy)]
struct SortRaw {
    previous_column: u8,
    column: u8,
    previous_direction: u8,
    direction: u8,
}

#[repr(C)]
#[derive(Clone, Copy)]
struct TargetRaw {
    row: u32,
    column: u8,
    area: u8,
    reserved: u16,
}

#[repr(C)]
#[derive(Clone, Copy)]
union OperationRaw {
    selection: SelectionRaw,
    sort: SortRaw,
    target: TargetRaw,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(super) struct InteractionRawV1 {
    event_index: u32,
    reason: u8,
    source: u8,
    flags: u8,
    reserved: u8,
    value: OperationRaw,
}

const _: [(); 20] = [(); std::mem::size_of::<InteractionRawV1>()];

/// The observed sort state for a DataTable column.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DataTableSortDirectionV1 {
    Default,
    Ascending,
    Descending,
}

impl DataTableSortDirectionV1 {
    fn from_wire(direction: u8) -> Result<Self> {
        match direction {
            0 => Ok(Self::Default),
            1 => Ok(Self::Ascending),
            2 => Ok(Self::Descending),
            _ => Err(NOTIFICATION_PROTOCOL_ERROR),
        }
    }
}

/// Stable target of a request to open context actions.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DataTableContextTargetV1 {
    Cell { row_key: u32, column: u8 },
    ColumnHeader { column: u8 },
}

/// One DataTable operation. Columns are one-based and row keys are stable.
/// Zero in a selection or previous column means no row or column.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum DataTableInteractionV1 {
    /// An applied selection transition.
    Selection {
        previous_row_key: u32,
        row_key: u32,
        previous_column: u8,
        column: u8,
        mode: DataTableSelectionMode,
    },
    /// An applied change of sort state. The app owns row ordering.
    Sort {
        previous_column: u8,
        column: u8,
        previous_direction: DataTableSortDirectionV1,
        direction: DataTableSortDirectionV1,
    },
    /// An accepted invocation of a body cell.
    Activation { row_key: u32, column: u8 },
    /// The app may open context actions for this target.
    Context(DataTableContextTargetV1),
}

/// An owning observation from a completed step. Event index and activation
/// source can be absent independently. The node reference can become stale.
/// Legacy metadata describes the wire envelope. Exact records have no legacy event.
#[derive(Clone, Debug)]
pub struct DataTableInteractionNotificationV1 {
    pub metadata: MetadataV1,
    pub source: Option<ActivationSourceV1>,
    pub event_index: Option<u32>,
    pub interaction: DataTableInteractionV1,
}

type Handler = Box<dyn FnMut(&DataTableInteractionNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    pub(super) poll: Option<ValueNotificationPollV1>,
    pub(super) callbacks: HashMap<RawNode, Handler>,
}

type Setter = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;

#[cfg(cui_bridge_static)]
fn setter() -> Option<Setter> {
    extern "C" {
        fn cui_bridge_data_table_set_interactions_v1(
            app: *mut c_void,
            table: RawNode,
            enabled: u32,
        ) -> u32;
    }
    Some(cui_bridge_data_table_set_interactions_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn setter() -> Option<Setter> {
    unsafe {
        let address =
            super::notification_symbol_v1(c"cui_bridge_data_table_set_interactions_v1".as_ptr());
        (!address.is_null()).then(|| std::mem::transmute::<*mut c_void, Setter>(address))
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn setter() -> Option<Setter> {
    None
}

fn functions() -> Option<(Setter, ValueNotificationPollV1)> {
    let set = setter()?;
    let (categories, poll) = checked_value_notification_functions_v1().ok()?;
    (categories & CATEGORY_V1 != 0).then_some((set, poll))
}

impl Error {
    /// The provider lacks exact DataTable capture or typed polling.
    pub const DATA_TABLE_INTERACTIONS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Check for the capture setter and the exact V1 notification category.
    pub fn supports_data_table_interactions(&self) -> bool {
        functions().is_some()
    }

    /// Enable or disable future capture between steps on a DataTable with bound
    /// columns. Capture starts off and leaves existing summaries intact.
    /// Disabling preserves queued snapshots.
    pub fn set_data_table_interaction_capture(
        &mut self,
        table: Node,
        enabled: bool,
    ) -> Result<&mut Self> {
        let table = self.valid(table)?;
        let (set, poll) = functions().ok_or(Error::DATA_TABLE_INTERACTIONS_UNAVAILABLE)?;
        check(unsafe { set(self.raw, table, u32::from(enabled)) })?;
        if enabled {
            self.data_table_interaction_handlers.poll = Some(poll);
        }
        Ok(self)
    }

    /// Enable capture and register an owner-thread handler invoked by dispatch
    /// after the step. Clone the snapshot to retain it after the call.
    pub fn on_data_table_interaction(
        &mut self,
        table: Node,
        handler: impl FnMut(&DataTableInteractionNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_data_table_interaction_capture(table, true)?;
        self.data_table_interaction_handlers
            .callbacks
            .insert(table.raw, Box::new(handler));
        Ok(self)
    }

    /// Remove the callback. Capture stays available to manual interaction polling.
    pub fn clear_data_table_interaction_handler(&mut self, table: Node) -> Result<&mut Self> {
        self.data_table_state(table)?;
        self.data_table_interaction_handlers
            .callbacks
            .remove(&table.raw);
        Ok(self)
    }

    pub(super) fn decode_data_table_interaction(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<DataTableInteractionNotificationV1> {
        // The poll has checked the outer payload tag.
        let wire = unsafe { raw.payload.data_table_interaction };
        if raw.node_kind != Kind::DataTable as u32
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.value != 0.0
            || raw.legacy.selected != RawNode::default()
            || wire.reserved != 0
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source.into(), wire.flags.into(), wire.event_index)?;
        let interaction = match (wire.reason, raw.kind) {
            (1, 2) => {
                let value = unsafe { wire.value.selection };
                if value.reserved != 0
                    || value.previous_column > MAX_COLUMNS
                    || value.column > MAX_COLUMNS
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                let mode = match value.mode {
                    0 => DataTableSelectionMode::Row,
                    1 => DataTableSelectionMode::Column,
                    2 => DataTableSelectionMode::Cell,
                    _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
                };
                DataTableInteractionV1::Selection {
                    previous_row_key: value.previous_row,
                    row_key: value.row,
                    previous_column: value.previous_column,
                    column: value.column,
                    mode,
                }
            }
            (2, 2) => {
                let value = unsafe { wire.value.sort };
                if value.previous_column > MAX_COLUMNS || !(1..=MAX_COLUMNS).contains(&value.column)
                {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                DataTableInteractionV1::Sort {
                    previous_column: value.previous_column,
                    column: value.column,
                    previous_direction: DataTableSortDirectionV1::from_wire(
                        value.previous_direction,
                    )?,
                    direction: DataTableSortDirectionV1::from_wire(value.direction)?,
                }
            }
            (3, 1) | (4, REQUEST_KIND) => {
                let value = unsafe { wire.value.target };
                if value.reserved != 0 || !(1..=MAX_COLUMNS).contains(&value.column) {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                match (wire.reason, value.area, value.row) {
                    (3, 1, row_key) if row_key != 0 => DataTableInteractionV1::Activation {
                        row_key,
                        column: value.column,
                    },
                    (4, 1, row_key) if row_key != 0 => {
                        DataTableInteractionV1::Context(DataTableContextTargetV1::Cell {
                            row_key,
                            column: value.column,
                        })
                    }
                    (4, 2, 0) => {
                        DataTableInteractionV1::Context(DataTableContextTargetV1::ColumnHeader {
                            column: value.column,
                        })
                    }
                    _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
                }
            }
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        Ok(DataTableInteractionNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            source,
            event_index,
            interaction,
        })
    }
}

impl Builder<'_> {
    /// Enable or disable exact capture after binding the matrix.
    pub fn capture_data_table_interactions(self, enabled: bool) -> Result<Self> {
        self.app
            .set_data_table_interaction_capture(self.node, enabled)?;
        Ok(self)
    }

    /// Enable capture and register an after-step interaction handler.
    pub fn on_data_table_interaction(
        self,
        handler: impl FnMut(&DataTableInteractionNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_data_table_interaction(self.node, handler)?;
        Ok(self)
    }
}
