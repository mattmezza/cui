//! Retained joined Buttons and owning selection snapshots.
use super::{
    attachment, check, combobox_notifications, command_notifications, cui_bridge_get_text,
    cui_bridge_node_create, data_table_columns, data_table_interactions, data_table_row_headers,
    data_table_selection,
    dialog, disclosure, input_submit, interaction_notifications, menu_command_notifications, string,
    tree_notifications, App, Builder, ButtonFocusMode, Error, EventEx, MetadataV1, Node,
    NotificationRawV1, NotificationV1, RawNode, Result, SelectionChangeV1, ValueNotificationPollV1,
    NOTIFICATION_PAYLOAD_LIMIT, NOTIFICATION_PROTOCOL_ERROR, NOTIFICATION_TEXT_LIMIT,
};
use std::{
    collections::HashMap,
    ffi::{c_char, c_void},
    mem::size_of,
};

const KIND: u32 = 83;
const MAX_CHILDREN: usize = 256;
#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
const PRESENTATION_V1: u32 = 1;
#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
const SELECTION_V1: u32 = 2;
const HAS_INDEX: u32 = 1 << 1;
const HAS_SOURCE: u32 = 1 << 2;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(u32)]
pub enum ButtonGroupOrientation {
    #[default]
    Horizontal = 0,
    Vertical = 1,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(u32)]
pub enum ButtonGroupMode {
    #[default]
    Action = 0,
    Single = 1,
    Multiple = 2,
}

impl ButtonGroupMode {
    fn decode(value: u32, count: usize) -> Result<Self> {
        match value {
            0 if count == 0 => Ok(Self::Action),
            1 if count <= 1 => Ok(Self::Single),
            2 if count <= MAX_CHILDREN => Ok(Self::Multiple),
            _ => Err(NOTIFICATION_PROTOCOL_ERROR),
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ButtonGroupSource {
    Pointer,
    Keyboard,
    Accessibility,
}

/// Current mode and live selected Buttons in child order.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct ButtonGroupSelection {
    pub mode: ButtonGroupMode,
    pub selected: Vec<Node>,
}

/// Owning committed snapshot. Removed children keep their captured handles
/// and have no live Node at delivery. Event indices apply only to this frame.
#[derive(Clone, Debug)]
pub struct ButtonGroupChange {
    pub metadata: MetadataV1,
    pub mode: ButtonGroupMode,
    pub selected: Vec<SelectionChangeV1>,
    pub activated: SelectionChangeV1,
    pub source: Option<ButtonGroupSource>,
    pub event_index: Option<u32>,
}

/// Owns one notification from the ordinary queue with group snapshots enabled.
#[derive(Clone, Debug)]
#[non_exhaustive]
pub enum ButtonGroupNotificationV1 {
    Ordinary(NotificationV1),
    Change(ButtonGroupChange),
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
type Query = unsafe extern "C" fn() -> u32;
type Configure = unsafe extern "C" fn(*mut c_void, RawNode, u32, u32) -> u32;
type Set = unsafe extern "C" fn(*mut c_void, RawNode, u32, *const RawNode, u32) -> u32;
type Get = unsafe extern "C" fn(*mut c_void, RawNode, *mut u32, *mut RawNode, u32, *mut u32) -> u32;
type Poll = unsafe extern "C" fn(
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
) -> u32;

#[derive(Clone, Copy)]
enum QueuePoll {
    Group(Poll),
    Collection(data_table_selection::CollectionPoll),
}

struct SelectionApi {
    set: Set,
    get: Get,
    poll: Poll,
}

#[repr(C)]
#[derive(Clone, Copy, Default, PartialEq, Eq)]
struct RawChange {
    activated: RawNode,
    mode: u32,
    selected_count: u32,
    source: u32,
    flags: u32,
    event_index: u32,
}

#[repr(C)]
pub(super) struct RawNotification {
    struct_size: u32,
    schema_version: u32,
    notification: NotificationRawV1,
    change: RawChange,
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
macro_rules! load {
    ($name:expr, $ty:ty) => {{
        let ptr = super::notification_symbol_v1($name.as_ptr());
        (!ptr.is_null()).then(|| std::mem::transmute::<*mut c_void, $ty>(ptr))
    }};
}

#[cfg(cui_bridge_static)]
fn presentation() -> Option<Configure> {
    extern "C" {
        fn cui_bridge_button_group_configure_v1(
            app: *mut c_void,
            group: RawNode,
            flags: u32,
            focus: u32,
        ) -> u32;
    }
    Some(cui_bridge_button_group_configure_v1)
}

#[cfg(cui_bridge_static)]
fn selection() -> Option<SelectionApi> {
    extern "C" {
        fn cui_bridge_button_group_set_selection_v1(
            app: *mut c_void,
            group: RawNode,
            mode: u32,
            selected: *const RawNode,
            count: u32,
        ) -> u32;
        fn cui_bridge_button_group_get_selection_v1(
            app: *mut c_void,
            group: RawNode,
            mode: *mut u32,
            selected: *mut RawNode,
            capacity: u32,
            required: *mut u32,
        ) -> u32;
        fn cui_bridge_poll_button_group_notification_v1(
            app: *mut c_void,
            size: u32,
            mask: u32,
            out: *mut RawNotification,
            text: *mut c_char,
            text_capacity: u32,
            required_text: *mut u32,
            selected: *mut RawNode,
            capacity: u32,
            required: *mut u32,
        ) -> u32;
    }
    Some(SelectionApi {
        set: cui_bridge_button_group_set_selection_v1,
        get: cui_bridge_button_group_get_selection_v1,
        poll: cui_bridge_poll_button_group_notification_v1,
    })
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn presentation() -> Option<Configure> {
    unsafe {
        let versions = load!(c"cui_bridge_button_group_versions", Query)?;
        if versions() & PRESENTATION_V1 == 0 {
            return None;
        }
        load!(c"cui_bridge_button_group_configure_v1", Configure)
    }
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn selection() -> Option<SelectionApi> {
    presentation()?;
    unsafe {
        let versions = load!(c"cui_bridge_button_group_versions", Query)?;
        let size = load!(c"cui_bridge_notification_v1_size", Query)?;
        if versions() & SELECTION_V1 == 0 || size() as usize != size_of::<NotificationRawV1>() {
            return None;
        }
        Some(SelectionApi {
            set: load!(c"cui_bridge_button_group_set_selection_v1", Set)?,
            get: load!(c"cui_bridge_button_group_get_selection_v1", Get)?,
            poll: load!(c"cui_bridge_poll_button_group_notification_v1", Poll)?,
        })
    }
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn presentation() -> Option<Configure> {
    None
}

#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn selection() -> Option<SelectionApi> {
    None
}

impl Error {
    pub const BUTTON_GROUP_UNAVAILABLE: Self = Self(9);
    pub const BUTTON_GROUP_SELECTION_UNAVAILABLE: Self = Self(9);
}

type Handler = Box<dyn FnMut(&ButtonGroupChange)>;

#[derive(Default)]
pub(super) struct Handlers {
    callbacks: HashMap<RawNode, Handler>,
    poll: Option<Poll>,
}

impl Handlers {
    pub(super) fn removed(&mut self, app: *mut c_void, removed: RawNode) {
        self.callbacks.retain(|node, _| {
            let mut required = 0;
            *node != removed
                && unsafe {
                    cui_bridge_get_text(app, *node, std::ptr::null_mut(), 0, &mut required)
                } != 4
        });
    }
}

pub(super) enum DispatchEvent {
    Legacy(EventEx, String),
    Group(RawNode, ButtonGroupChange),
    Submit(RawNode, super::InputSubmitNotificationV1),
    DialogAction(RawNode, super::DialogActionNotificationV1),
    DialogClose(RawNode, super::DialogCompletedCloseNotificationV1),
    ComboBoxChange(RawNode, super::ComboBoxChangeNotificationV1),
    BooleanChange(RawNode, super::BooleanChangeNotificationV1),
    ScalarChange(RawNode, super::ScalarChangeNotificationV1),
    TextChange(RawNode, super::TextChangeNotificationV1),
    SelectionChange(RawNode, super::SelectionChangeNotificationV1),
    PickerChange(RawNode, super::InteractionNotificationV1),
    MenuCommand(RawNode, super::MenuCommandNotificationV1),
    AttachmentAction(RawNode, super::AttachmentActionNotificationV1),
    DisclosureChange(RawNode, super::DisclosureChangeNotificationV1),
    DataTableColumn(RawNode, super::DataTableColumnNotificationV1),
    DataTableRowHeader(RawNode, super::DataTableRowHeaderNotificationV1),
    DataTableInteraction(RawNode, super::DataTableInteractionNotificationV1),
    DataTableSelectionSet(RawNode, super::DataTableSelectionSetNotificationV1),
    Command(RawNode, super::CommandNotificationV1),
    TreeChange(RawNode, super::TreeChangeNotificationV1),
    TreeActivation(RawNode, super::TreeActivationNotificationV1),
}

/// A copied native record with bounded storage for optional collections.
struct Queued {
    raw: RawNotification,
    text: String,
    selected: [RawNode; MAX_CHILDREN],
    previous_set: Vec<super::DataTableSelectionPair>,
    value_set: Vec<super::DataTableSelectionPair>,
}

impl Queued {
    fn decode_selection_set(
        self,
        app: &App,
    ) -> Result<super::DataTableSelectionSetNotificationV1> {
        if self.raw.change != RawChange::default() {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        app.decode_data_table_selection_set(
            self.raw.notification,
            self.text,
            self.previous_set,
            self.value_set,
        )
    }
}

fn selection_handles(
    mode: u32,
    count: u32,
    handles: &[RawNode; MAX_CHILDREN],
) -> Result<(ButtonGroupMode, &[RawNode])> {
    let count = count as usize;
    let mode = ButtonGroupMode::decode(mode, count)?;
    let handles = &handles[..count];
    if handles.iter().enumerate().any(|(index, handle)| {
        handle.slot == 0
            || handle.generation == 0
            || handles[..index].iter().any(|h| h.slot == handle.slot)
    }) {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    Ok((mode, handles))
}

impl App {
    pub fn supports_button_groups(&self) -> bool {
        presentation().is_some()
    }

    pub fn supports_button_group_selection(&self) -> bool {
        selection().is_some()
    }

    /// Add a group, horizontally joined with legacy focus paint by default.
    /// Use None for a root and add direct Buttons with the usual child builder.
    pub fn create_button_group(&mut self, parent: Option<Node>, key: &str) -> Result<Node> {
        presentation().ok_or(Error::BUTTON_GROUP_UNAVAILABLE)?;
        let parent = parent
            .map(|node| self.valid(node))
            .transpose()?
            .unwrap_or_default();
        let key = string(key)?;
        let mut raw = RawNode::default();
        check(unsafe { cui_bridge_node_create(self.raw, parent, KIND, key.as_ptr(), &mut raw) })?;
        Ok(Node {
            raw,
            app_id: self.id,
        })
    }

    pub fn build_button_group(&mut self, parent: Option<Node>, key: &str) -> Result<Builder<'_>> {
        let node = self.create_button_group(parent, key)?;
        Ok(Builder { app: self, node })
    }

    pub fn button_group_layout(
        &mut self,
        group: Node,
        orientation: ButtonGroupOrientation,
        focus: ButtonFocusMode,
    ) -> Result<&mut Self> {
        let group = self.valid(group)?;
        let configure = presentation().ok_or(Error::BUTTON_GROUP_UNAVAILABLE)?;
        check(unsafe { configure(self.raw, group, orientation as u32, focus as u32) })?;
        Ok(self)
    }

    /// Atomically set the group's mode and selected direct children. Emits no events.
    pub fn set_button_group_selection(
        &mut self,
        group: Node,
        mode: ButtonGroupMode,
        selected: &[Node],
    ) -> Result<&mut Self> {
        let group = self.valid(group)?;
        if selected.len() > MAX_CHILDREN {
            return Err(Error(3));
        }
        let api = selection().ok_or(Error::BUTTON_GROUP_SELECTION_UNAVAILABLE)?;
        let handles = selected
            .iter()
            .map(|node| self.valid(*node))
            .collect::<Result<Vec<_>>>()?;
        check(unsafe {
            (api.set)(
                self.raw,
                group,
                mode as u32,
                handles.as_ptr(),
                handles.len() as u32,
            )
        })?;
        Ok(self)
    }

    pub fn button_group_selection(&self, group: Node) -> Result<ButtonGroupSelection> {
        let group = self.valid(group)?;
        let api = selection().ok_or(Error::BUTTON_GROUP_SELECTION_UNAVAILABLE)?;
        self.read_button_group_selection(group, api.get)
    }

    fn read_button_group_selection(
        &self,
        group: RawNode,
        get: Get,
    ) -> Result<ButtonGroupSelection> {
        let mut mode = 0;
        let mut count = 0;
        let mut handles = [RawNode::default(); MAX_CHILDREN];
        check(unsafe {
            get(
                self.raw,
                group,
                &mut mode,
                handles.as_mut_ptr(),
                MAX_CHILDREN as u32,
                &mut count,
            )
        })?;
        let (mode, handles) = selection_handles(mode, count, &handles)?;
        let selected = handles
            .iter()
            .map(|&raw| Node {
                raw,
                app_id: self.id,
            })
            .collect();
        Ok(ButtonGroupSelection { mode, selected })
    }

    /// Register a post-step handler. Takes priority over ordinary on_change
    /// for group selection events, and borrows the owning snapshot for the call.
    pub fn on_button_group_change(
        &mut self,
        group: Node,
        handler: impl FnMut(&ButtonGroupChange) + 'static,
    ) -> Result<&mut Self> {
        let group = self.valid(group)?;
        let api = selection().ok_or(Error::BUTTON_GROUP_SELECTION_UNAVAILABLE)?;
        self.read_button_group_selection(group, api.get)?;
        self.button_groups.poll = Some(api.poll);
        self.button_groups
            .callbacks
            .insert(group, Box::new(handler));
        Ok(self)
    }

    /// Restore ordinary group callback delivery.
    pub fn clear_button_group_change_handler(&mut self, group: Node) -> Result<&mut Self> {
        let group = self.valid(group)?;
        self.button_groups.callbacks.remove(&group);
        Ok(self)
    }

    /// Consume one owning snapshot from the same queue as dispatch and the
    /// other pollers. No handler runs. Unsupported providers leave it queued.
    pub fn poll_button_group_notification_v1(
        &mut self,
    ) -> Result<Option<ButtonGroupNotificationV1>> {
        let api = selection().ok_or(Error::BUTTON_GROUP_SELECTION_UNAVAILABLE)?;
        let Some(event) = self.read_collection_event(QueuePoll::Group(api.poll), true, None)? else {
            return Ok(None);
        };
        if event.raw.change.mode == 0 {
            self.decode_notification_v1(event.raw.notification, event.text)
                .map(ButtonGroupNotificationV1::Ordinary)
                .map(Some)
        } else {
            self.decode_button_group_change(event)
                .map(ButtonGroupNotificationV1::Change)
                .map(Some)
        }
    }

    pub(super) fn poll_interaction_collection_v1(
        &self,
        enabled: u32,
        collection: Option<data_table_selection::CollectionPoll>,
    ) -> Result<Option<crate::InteractionNotificationV1>> {
        let (poll, enabled) = if let Some(poll) = collection {
            (QueuePoll::Collection(poll), enabled | data_table_selection::CATEGORY_V1)
        } else {
            let api = selection().ok_or(Error::BUTTON_GROUP_SELECTION_UNAVAILABLE)?;
            (QueuePoll::Group(api.poll), enabled)
        };
        let Some(event) = self.read_collection_event(poll, true, Some(enabled))? else {
            return Ok(None);
        };
        let raw = event.raw.notification;
        if raw.payload_kind == data_table_selection::PAYLOAD_V1 {
            return event
                .decode_selection_set(self)
                .map(crate::InteractionNotificationV1::DataTableSelectionSet)
                .map(Some);
        }
        let change = event.raw.change;
        if change.mode == 0 {
            return self.decode_interaction_value_v1(raw, event.text).map(Some);
        }
        let expected = if change.mode == ButtonGroupMode::Single as u32 {
            change.activated
        } else {
            RawNode::default()
        };
        if raw.payload_kind != 7
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.value != f64::from(change.selected_count)
            || raw.legacy.selected != expected
            || (change.mode == ButtonGroupMode::Single as u32
                && (change.selected_count != 1 || event.selected[0] != expected))
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        super::dialog::decode_activation_evidence_v1(
            change.source,
            change.flags,
            change.event_index,
        )?;
        self.decode_button_group_change(event)
            .map(crate::InteractionNotificationV1::ButtonGroupChange)
            .map(Some)
    }

    fn read_collection_event(
        &self,
        poll: QueuePoll,
        allow_large_text: bool,
        interaction_mask: Option<u32>,
    ) -> Result<Option<Queued>> {
        let mut raw: RawNotification = unsafe { std::mem::zeroed() };
        let mut selected = [RawNode::default(); MAX_CHILDREN];
        let mut count = 0;
        let mut required = 0;
        let mut buffer = vec![0; 4097];
        let mut previous_set = Vec::new();
        let mut value_set = Vec::new();
        let enabled = interaction_mask.unwrap_or(0);
        let size = size_of::<RawNotification>() as u32;
        for attempt in 0..2 {
            let mut sets = data_table_selection::SetBuffers::new(&mut previous_set, &mut value_set);
            // Both ABI envelopes have the same prefix and ButtonGroup descriptor.
            let status = unsafe {
                match poll {
                    QueuePoll::Group(poll) => poll(
                        self.raw,
                        size,
                        enabled,
                        &mut raw,
                        buffer.as_mut_ptr().cast(),
                        buffer.len() as u32,
                        &mut required,
                        selected.as_mut_ptr(),
                        MAX_CHILDREN as u32,
                        &mut count,
                    ),
                    QueuePoll::Collection(poll) => poll(
                        self.raw,
                        size,
                        enabled,
                        &mut raw,
                        buffer.as_mut_ptr().cast(),
                        buffer.len() as u32,
                        &mut required,
                        selected.as_mut_ptr(),
                        MAX_CHILDREN as u32,
                        &mut count,
                        &mut sets,
                    ),
                }
            };
            let [previous, value] = sets.required();
            if (interaction_mask.is_some() && count as usize > MAX_CHILDREN)
                || previous > data_table_selection::MAX_PAIRS
                || value > data_table_selection::MAX_PAIRS
            {
                return Err(NOTIFICATION_PROTOCOL_ERROR);
            }
            match status {
                0 => {
                    if previous > previous_set.len() || value > value_set.len() {
                        return Err(NOTIFICATION_PROTOCOL_ERROR);
                    }
                    previous_set.truncate(previous);
                    value_set.truncate(value);
                    break;
                }
                1 => return Ok(None),
                5 if allow_large_text || matches!(poll, QueuePoll::Collection(_)) => {
                    let required = required as usize;
                    if required > buffer.len() && !allow_large_text {
                        return Err(Error(5));
                    }
                    if required > NOTIFICATION_TEXT_LIMIT {
                        return Err(NOTIFICATION_PAYLOAD_LIMIT);
                    }
                    let grows = required > buffer.len()
                        || previous > previous_set.len()
                        || value > value_set.len();
                    if attempt != 0 || !grows {
                        return Err(NOTIFICATION_PROTOCOL_ERROR);
                    }
                    buffer.resize(buffer.len().max(required), 0);
                    previous_set.resize(previous, super::DataTableSelectionPair::default());
                    value_set.resize(value, super::DataTableSelectionPair::default());
                }
                _ => {
                    check(status)?;
                    unreachable!();
                }
            }
        }
        let notification = raw.notification;
        let legacy = notification.legacy;
        let length = notification.text_length as usize;
        if raw.struct_size as usize != size_of::<RawNotification>()
            || raw.schema_version != 1
            || notification.struct_size as usize != size_of::<NotificationRawV1>()
            || notification.schema_version != 1
            || notification.flags & !1 != 0
            || notification.node != legacy.node
            || notification.frame != legacy.frame
            || (interaction_mask.is_none() && notification.kind != legacy.kind)
            || !(1..=input_submit::SUBMIT_KIND).contains(&legacy.kind)
            || (legacy.kind == input_submit::SUBMIT_KIND && interaction_mask.is_none())
            || legacy.text_length as usize != length
            || length >= buffer.len()
            || buffer[length] != 0
            || required as usize != length + 1
            || count != raw.change.selected_count
            || (raw.change.mode == 0 && raw.change != RawChange::default())
            || (notification.payload_kind != data_table_selection::PAYLOAD_V1
                && (!previous_set.is_empty() || !value_set.is_empty()))
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let text = if let Some(enabled) = interaction_mask {
            super::decode_value_notification_text_v1(&notification, buffer, required, enabled)?
        } else {
            buffer.truncate(length);
            String::from_utf8(buffer).map_err(|_| Error(7))?
        };
        Ok(Some(Queued {
            raw,
            text,
            selected,
            previous_set,
            value_set,
        }))
    }

    fn decode_button_group_change(&self, event: Queued) -> Result<ButtonGroupChange> {
        let change = event.raw.change;
        let notification = event.raw.notification;
        let (mode, handles) =
            selection_handles(change.mode, change.selected_count, &event.selected)?;
        if mode == ButtonGroupMode::Action
            || notification.kind != 2
            || notification.node_kind != KIND
            || change.activated.slot == 0
            || change.activated.generation == 0
            || change.flags & !(HAS_INDEX | HAS_SOURCE) != 0
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let source = if change.flags & HAS_SOURCE == 0 {
            None
        } else {
            Some(match change.source {
                2 => ButtonGroupSource::Pointer,
                3 => ButtonGroupSource::Keyboard,
                4 => ButtonGroupSource::Accessibility,
                _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
            })
        };
        let decode = |raw: RawNode| SelectionChangeV1 {
            handle: raw.into(),
            node: self.value_notification_node_v1(raw),
        };
        Ok(ButtonGroupChange {
            metadata: self.value_metadata_v1(notification, event.text),
            mode,
            selected: handles.iter().copied().map(decode).collect(),
            activated: decode(change.activated),
            source,
            event_index: (change.flags & HAS_INDEX != 0).then_some(change.event_index),
        })
    }

    pub(super) fn next_retained_event(
        &self,
        dialog_mask: u32,
        combobox_poll: Option<ValueNotificationPollV1>,
        applied_values: Option<(ValueNotificationPollV1, u32)>,
        picker_poll: Option<(ValueNotificationPollV1, u32)>,
        menu_poll: Option<ValueNotificationPollV1>,
        attachment_poll: Option<ValueNotificationPollV1>,
        command_poll: Option<ValueNotificationPollV1>,
        tree_poll: Option<(ValueNotificationPollV1, u32)>,
    ) -> Result<Option<DispatchEvent>> {
        let submit_poll = self.input_submit.poll;
        let boolean_poll = self.boolean_callbacks.dispatch_poll();
        let mask = dialog_mask
            | submit_poll.map_or(0, |_| input_submit::CATEGORY_V1)
            | combobox_poll.map_or(0, |_| combobox_notifications::CATEGORY_V1)
            | applied_values.map_or(0, |(_, mask)| mask)
            | picker_poll.map_or(0, |(_, mask)| mask)
            | menu_poll.map_or(0, |_| menu_command_notifications::CATEGORY_V1)
            | attachment_poll.map_or(0, |_| attachment::ACTION_MASK_V1)
            | command_poll.map_or(0, |_| command_notifications::CATEGORY_V1)
            | tree_poll.map_or(0, |(_, mask)| mask);
        let group_poll = self
            .button_groups
            .poll
            .filter(|_| !self.button_groups.callbacks.is_empty());
        let collection = self.data_table_selection_handlers.poll;
        let Some(poll) = collection
            .map(QueuePoll::Collection)
            .or(group_poll.map(QueuePoll::Group))
        else {
            if let Some(poll) = submit_poll
                .or(self.dialog_callbacks.poll.filter(|_| dialog_mask != 0))
                .or(combobox_poll)
                .or(applied_values.map(|(poll, _)| poll))
                .or(picker_poll.map(|(poll, _)| poll))
                .or(menu_poll)
                .or(attachment_poll)
                .or(command_poll)
                .or(tree_poll.map(|(poll, _)| poll))
            {
                let Some((raw, text)) =
                    self.read_value_notification_with_mask_v1(poll, mask, submit_poll.is_some())?
                else {
                    return Ok(None);
                };
                return self.retained_value_for_dispatch(raw, text);
            }
            if let Some(poll) = boolean_poll {
                let Some((raw, text)) = self.read_initial_dispatch_notification_v1(poll)? else {
                    return Ok(None);
                };
                return self.retained_value_for_dispatch(raw, text);
            }
            return self
                .read_legacy_event()
                .map(|event| event.map(|(raw, text)| DispatchEvent::Legacy(raw, text)));
        };
        let mask = mask | collection.map_or(0, |_| data_table_selection::CATEGORY_V1);
        let Some(event) = self.read_collection_event(
            poll,
            collection.is_some() && group_poll.is_none() && submit_poll.is_some(),
            (mask != 0 || boolean_poll.is_some()).then_some(mask),
        )?
        else {
            return Ok(None);
        };
        let legacy = event.raw.notification.legacy;
        if event.raw.notification.payload_kind == data_table_selection::PAYLOAD_V1 {
            return event
                .decode_selection_set(self)
                .map(|change| Some(DispatchEvent::DataTableSelectionSet(legacy.node, change)));
        }
        if event.raw.change.mode != 0 && self.button_groups.callbacks.contains_key(&legacy.node) {
            return self
                .decode_button_group_change(event)
                .map(|change| Some(DispatchEvent::Group(legacy.node, change)));
        }
        self.retained_value_for_dispatch(event.raw.notification, event.text)
    }

    fn retained_value_for_dispatch(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<Option<DispatchEvent>> {
        if raw.payload_kind == input_submit::PAYLOAD_V1 {
            return self
                .decode_input_submit(raw, text)
                .map(|submit| Some(DispatchEvent::Submit(raw.node, submit)));
        }
        match raw.payload_kind {
            super::boolean_callbacks::PAYLOAD_V1
                if self.boolean_callbacks.callbacks.contains_key(&raw.node) =>
            {
                self.decode_boolean_change(raw, text)
                    .map(|change| Some(DispatchEvent::BooleanChange(raw.node, change)))
            }
            super::scalar_callbacks::PAYLOAD_V1
                if self.scalar_callbacks.callbacks.contains_key(&raw.node) =>
            {
                self.decode_scalar_change(raw, text)
                    .map(|change| Some(DispatchEvent::ScalarChange(raw.node, change)))
            }
            super::text_callbacks::PAYLOAD_V1
                if self.text_callbacks.callbacks.contains_key(&raw.node) =>
            {
                self.decode_text_change(raw, text)
                    .map(|change| Some(DispatchEvent::TextChange(raw.node, change)))
            }
            super::selection_callbacks::PAYLOAD_V1
                if self.selection_callbacks.callbacks.contains_key(&raw.node) =>
            {
                self.decode_selection_change(raw, text)
                    .map(|change| Some(DispatchEvent::SelectionChange(raw.node, change)))
            }
            command_notifications::PAYLOAD_V1 => {
                let command = self.decode_command(raw, text)?;
                Ok(Some(match self.command_callbacks.route(&command) {
                    Some(owner) => DispatchEvent::Command(owner, command),
                    None => DispatchEvent::Legacy(raw.legacy, command.metadata.legacy.text),
                }))
            }
            tree_notifications::PAYLOAD_V1 => {
                let change = self.decode_tree_change(raw, text)?;
                Ok(Some(match self.tree_callbacks.route_change(&change) {
                    Some(owner) => DispatchEvent::TreeChange(owner, change),
                    None => DispatchEvent::Legacy(raw.legacy, change.metadata.legacy.text),
                }))
            }
            tree_notifications::ACTIVATION_PAYLOAD_V1 => {
                let activation = self.decode_tree_activation(raw, text)?;
                Ok(Some(
                    match self.tree_callbacks.route_activation(&activation) {
                        Some(owner) => DispatchEvent::TreeActivation(owner, activation),
                        None => DispatchEvent::Legacy(raw.legacy, activation.metadata.legacy.text),
                    },
                ))
            }
            data_table_row_headers::PAYLOAD_V1 => self
                .decode_data_table_row_header(raw, text)
                .map(|header| Some(DispatchEvent::DataTableRowHeader(raw.node, header))),
            data_table_columns::PAYLOAD_V1 => self
                .decode_data_table_column(raw, text)
                .map(|column| Some(DispatchEvent::DataTableColumn(raw.node, column))),
            data_table_interactions::PAYLOAD_V1 => self
                .decode_data_table_interaction(raw, text)
                .map(|interaction| Some(DispatchEvent::DataTableInteraction(raw.node, interaction))),
            disclosure::PAYLOAD_V1 => {
                let change = self.decode_disclosure_change(raw, text)?;
                Ok(Some(match self.disclosure_callbacks.route(&change) {
                    Some(owner) => DispatchEvent::DisclosureChange(owner, change),
                    None => DispatchEvent::Legacy(raw.legacy, change.metadata.legacy.text),
                }))
            }
            tag if interaction_notifications::is_picker_payload(tag)
                && self.picker_callbacks.handles(raw.node, 1 << tag) =>
            {
                self.decode_picker(raw, text)
                    .map(|change| Some(DispatchEvent::PickerChange(raw.node, change)))
            }
            combobox_notifications::PAYLOAD_V1
                if self.combobox_callbacks.callbacks.contains_key(&raw.node) =>
            {
                self.decode_combobox_change(raw, text)
                    .map(|change| Some(DispatchEvent::ComboBoxChange(raw.node, change)))
            }
            menu_command_notifications::PAYLOAD_V1
                if self.menu_callbacks.callbacks.contains_key(&raw.node) =>
            {
                self.decode_menu_command(raw, text)
                    .map(|command| Some(DispatchEvent::MenuCommand(raw.node, command)))
            }
            attachment::ACTION_PAYLOAD_V1
                if self.attachment_callbacks.callbacks.contains_key(&raw.node) =>
            {
                self.decode_attachment_action(raw, text)
                    .map(|action| Some(DispatchEvent::AttachmentAction(raw.node, action)))
            }
            dialog::ACTION_PAYLOAD_V1 if self.dialog_callbacks.actions.contains_key(&raw.node) => {
                self.decode_dialog_action(raw, text)
                    .map(|action| Some(DispatchEvent::DialogAction(raw.node, action)))
            }
            dialog::CLOSE_PAYLOAD_V1 | dialog::SURFACE_PAYLOAD_V1
                if self.dialog_callbacks.closes.contains_key(&raw.node) =>
            {
                self.decode_completed_dialog_close(raw, text)
                    .map(|close| Some(DispatchEvent::DialogClose(raw.node, close)))
            }
            _ => Ok(Some(DispatchEvent::Legacy(raw.legacy, text))),
        }
    }

    pub(super) fn dispatch_button_group_change(
        &mut self,
        node: RawNode,
        event: &ButtonGroupChange,
    ) {
        if let Some(handler) = self.button_groups.callbacks.get_mut(&node) {
            handler(event);
        }
    }
}

impl Builder<'_> {
    pub fn button_group_layout(
        self,
        orientation: ButtonGroupOrientation,
        focus: ButtonFocusMode,
    ) -> Result<Self> {
        self.app
            .button_group_layout(self.node, orientation, focus)?;
        Ok(self)
    }
}
