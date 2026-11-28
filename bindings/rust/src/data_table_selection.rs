// SPDX-License-Identifier: MIT
use crate::{
    button_group::RawNotification, check, checked_value_notification_functions_v1,
    data_table_interactions, dialog::decode_activation_evidence_v1, ActivationSourceV1, App,
    Builder, DataTableSelectionMode, Error, Kind, MetadataV1, Node, NotificationRawV1, RawNode,
    Result, NOTIFICATION_PROTOCOL_ERROR,
};
use std::{
    collections::HashMap,
    ffi::{c_char, c_void},
    mem::size_of,
    ptr,
};

pub(super) const PAYLOAD_V1: u32 = 23;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;
pub(super) const MAX_PAIRS: usize = 4096;

/// A stable row key and a one-based source column. Row selection uses column
/// zero. Column selection uses row key zero. Cell selection uses both axes.
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, PartialOrd, Ord)]
pub struct DataTableSelectionPair {
    pub row_key: u32,
    pub column: u32,
}

impl DataTableSelectionPair {
    fn valid(self, mode: DataTableSelectionMode) -> bool {
        match mode {
            DataTableSelectionMode::Row => self.row_key != 0 && self.column == 0,
            DataTableSelectionMode::Column => self.row_key == 0 && (1..=16).contains(&self.column),
            DataTableSelectionMode::Cell => self.row_key != 0 && (1..=16).contains(&self.column),
        }
    }
}

/// Owning snapshots, sorted by row key and then source column. Either primary
/// may be outside its set. An all-zero primary means there was none.
#[derive(Clone, Debug)]
pub struct DataTableSelectionSetNotificationV1 {
    pub metadata: MetadataV1,
    pub mode: DataTableSelectionMode,
    pub previous_primary: DataTableSelectionPair,
    pub primary: DataTableSelectionPair,
    pub previous: Vec<DataTableSelectionPair>,
    pub value: Vec<DataTableSelectionPair>,
    pub source: Option<ActivationSourceV1>,
    pub event_index: Option<u32>,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(super) struct NoticeWire {
    event_index: u32,
    previous_row: u32,
    row: u32,
    previous_column: u8,
    column: u8,
    mode: u8,
    source: u8,
    flags: u8,
    reserved: [u8; 3],
}

const _: [(); 20] = [(); size_of::<NoticeWire>()];
const _: [(); 8] = [(); size_of::<DataTableSelectionPair>()];

#[repr(C)]
pub(super) struct SetBuffers {
    previous: *mut DataTableSelectionPair,
    value: *mut DataTableSelectionPair,
    previous_capacity: u32,
    value_capacity: u32,
    required_previous_count: u32,
    required_value_count: u32,
}

impl SetBuffers {
    pub(super) fn new(
        previous: &mut [DataTableSelectionPair],
        value: &mut [DataTableSelectionPair],
    ) -> Self {
        Self {
            previous: slice_ptr(previous),
            value: slice_ptr(value),
            previous_capacity: previous.len() as u32,
            value_capacity: value.len() as u32,
            required_previous_count: 0,
            required_value_count: 0,
        }
    }

    pub(super) fn required(&self) -> [usize; 2] {
        [
            self.required_previous_count as usize,
            self.required_value_count as usize,
        ]
    }
}

fn slice_ptr(items: &mut [DataTableSelectionPair]) -> *mut DataTableSelectionPair {
    if items.is_empty() {
        ptr::null_mut()
    } else {
        items.as_mut_ptr()
    }
}

type Handler = Box<dyn FnMut(&DataTableSelectionSetNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    pub(super) poll: Option<CollectionPoll>,
    pub(super) callbacks: HashMap<RawNode, Handler>,
}

type Configure = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;
type Get =
    unsafe extern "C" fn(*mut c_void, RawNode, *mut DataTableSelectionPair, u32, *mut u32) -> u32;
type Replace =
    unsafe extern "C" fn(*mut c_void, RawNode, *const DataTableSelectionPair, u32) -> u32;
pub(super) type CollectionPoll = unsafe extern "C" fn(
    *mut c_void,
    u32,
    u32,
    *mut RawNotification,
    *mut c_char,
    u32,
    *mut u32,
    *mut RawNode,
    u32,
    *mut u32,
    *mut SetBuffers,
) -> u32;

#[cfg(cui_bridge_static)]
extern "C" {
    fn cui_bridge_data_table_configure_multi_selection_v1(
        app: *mut c_void,
        table: RawNode,
        capacity: u32,
    ) -> u32;
    fn cui_bridge_data_table_get_selection_set_v1(
        app: *mut c_void,
        table: RawNode,
        items: *mut DataTableSelectionPair,
        capacity: u32,
        required: *mut u32,
    ) -> u32;
    fn cui_bridge_data_table_replace_selection_set_v1(
        app: *mut c_void,
        table: RawNode,
        items: *const DataTableSelectionPair,
        count: u32,
    ) -> u32;
    fn cui_bridge_data_table_set_selection_set_events_v1(
        app: *mut c_void,
        table: RawNode,
        enabled: u32,
    ) -> u32;
    fn cui_bridge_poll_collection_notification_v1(
        app: *mut c_void,
        size: u32,
        enabled: u32,
        out: *mut RawNotification,
        text: *mut c_char,
        text_capacity: u32,
        required: *mut u32,
        selected: *mut RawNode,
        selection_capacity: u32,
        required_selection: *mut u32,
        table_sets: *mut SetBuffers,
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

fn state_api() -> Option<(Configure, Get, Replace)> {
    Some((
        symbol!(
            cui_bridge_data_table_configure_multi_selection_v1,
            Configure
        )?,
        symbol!(cui_bridge_data_table_get_selection_set_v1, Get)?,
        symbol!(cui_bridge_data_table_replace_selection_set_v1, Replace)?,
    ))
}

fn capture_api() -> Option<(Configure, CollectionPoll)> {
    let (mask, _) = checked_value_notification_functions_v1().ok()?;
    if mask & data_table_interactions::CATEGORY_V1 == 0 {
        return None;
    }
    Some((
        symbol!(cui_bridge_data_table_set_selection_set_events_v1, Configure)?,
        symbol!(cui_bridge_poll_collection_notification_v1, CollectionPoll)?,
    ))
}

pub(super) fn collection_poll() -> Option<CollectionPoll> {
    capture_api().map(|(_, poll)| poll)
}

impl Error {
    /// The provider lacks the live multi-selection exports.
    pub const DATA_TABLE_MULTI_SELECTION_UNAVAILABLE: Self = Self(9);
    /// The provider lacks selection-set capture or collection polling.
    pub const DATA_TABLE_SELECTION_SET_EVENTS_UNAVAILABLE: Self = Self(9);
}

impl App {
    pub fn supports_data_table_multi_selection(&self) -> bool {
        state_api().is_some()
    }

    pub fn supports_data_table_selection_set_events(&self) -> bool {
        capture_api().is_some()
    }

    /// Enable up to 4096 pairs on a bound table. Zero returns to single
    /// selection. Same-column-count keyed updates retain surviving pairs.
    pub fn configure_table_multi_selection(
        &mut self,
        table: Node,
        capacity: u32,
    ) -> Result<&mut Self> {
        let table = self.valid(table)?;
        let (configure, _, _) = state_api().ok_or(Error::DATA_TABLE_MULTI_SELECTION_UNAVAILABLE)?;
        check(unsafe { configure(self.raw, table, capacity) })?;
        Ok(self)
    }

    /// Copy the current set. Membership matters while the order is unspecified.
    pub fn table_selection_set(&self, table: Node) -> Result<Vec<DataTableSelectionPair>> {
        let table = self.valid(table)?;
        let (_, get, _) = state_api().ok_or(Error::DATA_TABLE_MULTI_SELECTION_UNAVAILABLE)?;
        let mut required = 0;
        let status = unsafe { get(self.raw, table, ptr::null_mut(), 0, &mut required) };
        match status {
            0 if required == 0 => return Ok(Vec::new()),
            5 if (1..=MAX_PAIRS).contains(&(required as usize)) => {}
            0 | 5 => return Err(NOTIFICATION_PROTOCOL_ERROR),
            _ => return Err(Error(status)),
        }
        let mut pairs = vec![DataTableSelectionPair::default(); required as usize];
        let capacity = required;
        check(unsafe { get(self.raw, table, pairs.as_mut_ptr(), capacity, &mut required) })?;
        if required != capacity {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(pairs)
    }

    /// Replace the set without enqueuing a change. The final pair becomes the
    /// primary and range anchor. An empty slice clears the set.
    pub fn replace_table_selection_set(
        &mut self,
        table: Node,
        pairs: &[DataTableSelectionPair],
    ) -> Result<&mut Self> {
        let table = self.valid(table)?;
        let (_, _, replace) = state_api().ok_or(Error::DATA_TABLE_MULTI_SELECTION_UNAVAILABLE)?;
        if pairs.len() > MAX_PAIRS {
            return Err(Error(5));
        }
        let items = if pairs.is_empty() {
            ptr::null()
        } else {
            pairs.as_ptr()
        };
        check(unsafe { replace(self.raw, table, items, pairs.len() as u32) })?;
        Ok(self)
    }

    /// Capture future applied set changes. Disabling leaves queued snapshots readable.
    pub fn set_data_table_selection_set_capture(
        &mut self,
        table: Node,
        enabled: bool,
    ) -> Result<&mut Self> {
        let table = self.valid(table)?;
        let (set, poll) =
            capture_api().ok_or(Error::DATA_TABLE_SELECTION_SET_EVENTS_UNAVAILABLE)?;
        check(unsafe { set(self.raw, table, u32::from(enabled)) })?;
        if enabled {
            self.data_table_selection_handlers.poll = Some(poll);
        }
        Ok(self)
    }

    /// Enable capture and deliver copied changes during dispatch after step.
    pub fn on_data_table_selection_set(
        &mut self,
        table: Node,
        handler: impl FnMut(&DataTableSelectionSetNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_data_table_selection_set_capture(table, true)?;
        self.data_table_selection_handlers
            .callbacks
            .insert(table.raw, Box::new(handler));
        Ok(self)
    }

    /// Clear the handler. Capture remains available for explicit polling.
    pub fn clear_data_table_selection_set_handler(&mut self, table: Node) -> Result<&mut Self> {
        self.data_table_state(table)?;
        self.data_table_selection_handlers
            .callbacks
            .remove(&table.raw);
        Ok(self)
    }

    pub(super) fn decode_data_table_selection_set(
        &self,
        raw: NotificationRawV1,
        text: String,
        previous: Vec<DataTableSelectionPair>,
        value: Vec<DataTableSelectionPair>,
    ) -> Result<DataTableSelectionSetNotificationV1> {
        let wire = unsafe { raw.payload.data_table_set };
        let mode = match wire.mode {
            0 => DataTableSelectionMode::Row,
            1 => DataTableSelectionMode::Column,
            2 => DataTableSelectionMode::Cell,
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        let previous_primary = DataTableSelectionPair {
            row_key: wire.previous_row,
            column: wire.previous_column.into(),
        };
        let primary = DataTableSelectionPair {
            row_key: wire.row,
            column: wire.column.into(),
        };
        if raw.kind != 2
            || raw.node_kind != Kind::DataTable as u32
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || !text.is_empty()
            || raw.legacy.checked != 0
            || raw.legacy.value != 0.
            || raw.legacy.selected != RawNode::default()
            || wire.reserved != [0; 3]
            || [previous_primary, primary]
                .into_iter()
                .any(|pair| pair != DataTableSelectionPair::default() && !pair.valid(mode))
            || [&previous, &value].into_iter().any(|pairs| {
                pairs.iter().any(|pair| !pair.valid(mode))
                    || pairs.windows(2).any(|pair| pair[0] >= pair[1])
            })
            || (previous_primary == primary && previous == value)
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source.into(), wire.flags.into(), wire.event_index)?;
        Ok(DataTableSelectionSetNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            mode,
            previous_primary,
            primary,
            previous,
            value,
            source,
            event_index,
        })
    }
}

impl Builder<'_> {
    pub fn configure_table_multi_selection(self, capacity: u32) -> Result<Self> {
        self.app
            .configure_table_multi_selection(self.node, capacity)?;
        Ok(self)
    }

    pub fn replace_table_selection_set(self, pairs: &[DataTableSelectionPair]) -> Result<Self> {
        self.app.replace_table_selection_set(self.node, pairs)?;
        Ok(self)
    }

    pub fn capture_data_table_selection_sets(self, enabled: bool) -> Result<Self> {
        self.app
            .set_data_table_selection_set_capture(self.node, enabled)?;
        Ok(self)
    }

    pub fn on_data_table_selection_set(
        self,
        handler: impl FnMut(&DataTableSelectionSetNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_data_table_selection_set(self.node, handler)?;
        Ok(self)
    }
}
