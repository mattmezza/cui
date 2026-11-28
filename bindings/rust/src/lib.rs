//! Owned Rust builders over the CUI bridge. All operations stay on the creating thread.
mod boolean_callbacks;
pub use boolean_callbacks::BooleanChangeNotificationV1;
mod scalar_callbacks;
pub use scalar_callbacks::ScalarChangeNotificationV1;
mod text_callbacks;
pub use text_callbacks::TextChangeNotificationV1;
mod selection_callbacks;
pub use selection_callbacks::SelectionChangeNotificationV1;
mod button_focus;
pub use button_focus::ButtonFocusMode;
mod button_paint;
pub use button_paint::{ButtonPaint, ButtonPaintPhase};
mod button_group;
pub use button_group::{
    ButtonGroupChange, ButtonGroupMode, ButtonGroupNotificationV1, ButtonGroupOrientation,
    ButtonGroupSelection, ButtonGroupSource,
};
mod combobox_notifications;
pub use combobox_notifications::{
    ComboBoxChangeNotificationV1, ComboBoxChangeReason, ComboBoxNotificationV1,
};
mod picker_callbacks;
pub use picker_callbacks::{
    ColorChangeNotificationV1, DateChangeNotificationV1, PickerChangeNotificationV1,
    TimeChangeNotificationV1,
};
mod menu_command_notifications;
pub use menu_command_notifications::{MenuCommandNotificationV1, MenuNotificationV1};
mod command_notifications;
pub use command_notifications::{CommandNotificationV1, CommandReasonV1, CommandSourceV1};
mod tree_notifications;
pub use tree_notifications::{TreeActivationNotificationV1, TreeChangeNotificationV1, TreeChangeV1};
mod data_table_row_headers;
pub use data_table_row_headers::{DataTableRowHeaderNotificationV1, DataTableRowHeaderReasonV1};
mod data_table_columns;
pub use data_table_columns::{
    DataTableColumnChangeV1, DataTableColumnLayout, DataTableColumnNotificationV1,
    DataTableColumnState,
};
mod data_table_interactions;
pub use data_table_interactions::{
    DataTableContextTargetV1, DataTableInteractionNotificationV1, DataTableInteractionV1,
    DataTableSortDirectionV1,
};
mod data_table_selection;
pub use data_table_selection::{DataTableSelectionPair, DataTableSelectionSetNotificationV1};
mod interaction_notifications;
pub use interaction_notifications::{InteractionNotificationCategoryV1, InteractionNotificationV1};
mod text_defaults;
pub use text_defaults::TextDefaults;
mod dialog;
pub use dialog::{
    ActivationSourceV1, DialogAction, DialogActionNotificationV1, DialogCloseCause,
    DialogCloseNotificationV1, DialogCompletedCloseNotificationV1, DialogNotificationV1,
    DialogOptions, DialogSlot,
};
mod popover_options;
pub use popover_options::{PointerButton, PopoverAnchor, PopoverOptions};
mod edit_shortcuts;
pub use edit_shortcuts::{EditKeyChord, EditShortcutKey};
mod input_submit;
pub use input_submit::InputSubmitNotificationV1;
mod input_layout;
pub use input_layout::{InputLayout, InputTextAlign};
mod textarea_layout;
pub use textarea_layout::TextareaLayout;
mod attachment;
mod notification_action;
mod notification_auto_hide;
mod font_placeholders;
mod notification_card_style;
pub use notification_card_style::NotificationCardStyle;
mod notification_close_style;
pub use notification_close_style::NotificationCloseStyle;
mod notification_slots;
pub use notification_slots::NotificationSlot;
pub use attachment::{
    AttachmentAction, AttachmentActionNotificationV1, AttachmentActionPart, AttachmentActionSource,
    AttachmentActions, AttachmentOptions, AttachmentSlot, AttachmentTextStyle,
    AttachmentTextWeight, AttachmentTypography,
};
mod kbd_style;
pub use kbd_style::{KbdBorder, KbdGradientStop, KbdPadding, KbdStyle, KbdTextGradient, KbdWeight};
mod kbd_stroke;
pub use kbd_stroke::{KbdModifiers, KbdStrokeOptions};
mod carousel;
pub use carousel::{CarouselAxis, CarouselControls, CarouselSlot};
mod disclosure;
/// Shared retained control pointer shape.
pub use disclosure::DisclosureCursor as Cursor;
pub use disclosure::{
    DisclosureAlignment, DisclosureCard, DisclosureChangeNotificationV1, DisclosureConfig,
    DisclosureCursor, DisclosureDivider, DisclosureHeading, DisclosureHeadingBox,
    DisclosureHeadingLayer, DisclosureTitleState, DisclosureTitleStyle, DisclosureTriggerStyle,
    DisclosureTypography, DisclosureWeight,
};
mod icon_resources;
mod pagination_options;
mod radio_motion;
mod responsive_notifications;
mod radio_paint;
pub use radio_paint::{RadioPaint, RadioPaintLayer};
mod shadows;
mod skeleton_presentation;
mod slider_model;
mod spinner_presentation;
mod stepper_fill;
mod time_localized;
mod virtual_list;
pub use icon_resources::{
    BadgeConfig, BadgeResult, BadgeSize, BadgeVariant, IconAlign, IconAvailability, IconBitmap,
    IconBoxStyle, IconCatalogEntry, IconConfig, IconConstraints, IconError, IconInfo, IconLimits,
    IconOptions, IconResource, IconResult, IconSize, IconSource, IconSourceKind, IconTransform,
    RatingConfig,
};
pub use pagination_options::{PaginationConfig, PaginationOptions};
pub use shadows::{BoxShadow, CornerRadii, ShadowKind, ShadowPreset, ShadowStyle};
pub use skeleton_presentation::{SkeletonConfig, SkeletonPresentation, SkeletonWidth};
pub use slider_model::{
    SliderConfig, SliderDomain, SliderInput, SliderLayout, SliderOrientation, SliderPart,
    SliderPhase, SliderPresentation, SliderReceipt, SliderReceiptInfo, SliderRequest,
    SliderRequestContext, SliderScale, SliderValue,
};
pub use spinner_presentation::{SpinnerConfig, SpinnerEasing, SpinnerPresentation, SpinnerSize};
use std::{
    cell::RefCell,
    collections::HashMap,
    ffi::{c_char, c_void, CString},
    marker::PhantomData,
    rc::Rc,
};
pub use time_localized::{
    TimeCycle, TimeFieldChange, TimeFieldConfig, TimeFieldResult, TimePrecision,
};
pub use virtual_list::{VirtualListAxis, VirtualListRow};

#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq, Hash)]
struct RawNode {
    slot: u32,
    generation: u32,
}
#[repr(C)]
struct ChartDatumRaw {
    label_utf8: *const c_char,
    value: f64,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ChartKind {
    Line = 0,
    Area = 1,
    Bar = 2,
    Pie = 3,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct Date {
    pub year: i32,
    pub month: i32,
    pub day: i32,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct Time {
    pub hour: u32,
    pub minute: u32,
    pub second: u32,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct Rect {
    pub x: f32,
    pub y: f32,
    pub width: f32,
    pub height: f32,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq)]
pub struct PlotPoint {
    pub x: f64,
    pub y: f64,
}
/// Native initial visibility. Default preserves visible creation.
#[derive(Clone, Copy, Default, Debug)]
pub struct WindowOptions {
    pub initially_hidden: bool,
}
#[repr(C)]
struct RawWindowOptions {
    struct_size: u32,
    version: u32,
    initially_hidden: u32,
}
#[repr(C)]
struct Options {
    struct_size: u32,
    abi_version: u32,
    backend: u32,
    max_nodes: u32,
    max_events: u32,
    width: f32,
    height: f32,
    title: *const c_char,
    font: *const c_char,
}
#[repr(C)]
#[derive(Clone, Copy, Default)]
struct EventEx {
    kind: u32,
    node: RawNode,
    frame: u64,
    checked: u32,
    value: f64,
    text_length: u32,
    selected: RawNode,
}
// V1 mirrors the exact C ABI; union alignment is native, never packed.
#[repr(C)]
#[derive(Clone, Copy, Default)]
struct TableNotificationRawV1 {
    reason: u32,
    row: u32,
    column: u32,
    sort_column: u32,
    sort_direction: u32,
}
#[repr(C)]
#[derive(Clone, Copy)]
union NotificationValueRawV1 {
    boolean: u32,
    scalar: f64,
    selected: RawNode,
    table: TableNotificationRawV1,
    surface: u32,
    attachment: attachment::ActionRawV1,
    dialog_action: dialog::ActionRawV1,
    dialog_close: dialog::CloseRawV1,
    combobox: combobox_notifications::ChangeRawV1,
    menu_command: menu_command_notifications::CommandRawV1,
    date: Date,
    time: Time,
    color_rgba: u32,
    command: command_notifications::CommandRawV1,
    tree: tree_notifications::TreeRawV1,
    tree_activation: tree_notifications::TreeActivationRawV1,
    input_submit: input_submit::SubmitRawV1,
    disclosure: disclosure::ChangeRawV1,
    data_table_geometry: data_table_columns::GeometryWire,
    data_table_row_header: data_table_row_headers::RowHeaderWire,
    data_table_interaction: data_table_interactions::InteractionRawV1,
    data_table_set: data_table_selection::NoticeWire,
}
#[repr(C)]
#[derive(Clone, Copy)]
struct NotificationRawV1 {
    struct_size: u32,
    schema_version: u32,
    kind: u32,
    payload_kind: u32,
    flags: u32,
    node_kind: u32,
    node: RawNode,
    frame: u64,
    text_length: u32,
    payload: NotificationValueRawV1,
    legacy: EventEx,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RawHandle {
    pub slot: u32,
    pub generation: u32,
}
impl From<RawNode> for RawHandle {
    fn from(n: RawNode) -> Self {
        Self {
            slot: n.slot,
            generation: n.generation,
        }
    }
}
#[derive(Clone, Debug)]
pub struct LegacySnapshotV1 {
    pub kind: u32,
    pub handle: RawHandle,
    pub frame: u64,
    pub checked_raw: u32,
    pub value: f64,
    pub text: String,
    pub selected_handle: RawHandle,
}
#[derive(Clone, Debug)]
pub struct MetadataV1 {
    pub handle: RawHandle,
    pub node: Option<Node>,
    pub node_kind: u32,
    pub frame: u64,
    pub has_frame: bool,
    pub legacy: LegacySnapshotV1,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct TableChangeV1 {
    pub reason: u32,
    pub row: u32,
    pub column: u32,
    pub sort_column: u32,
    pub sort_direction: u32,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SurfaceResultV1 {
    Accepted,
    Cancelled,
    Closed,
}
/// Owning queued notifications, not synchronous requests. Initial scalar/text/
/// selection and other producers remain Legacy; no callbacks are dispatched.
#[derive(Clone, Debug)]
pub enum NotificationV1 {
    Activation(MetadataV1),
    BooleanChange(MetadataV1, bool),
    TableChange(MetadataV1, TableChangeV1),
    SurfaceClose(MetadataV1, SurfaceResultV1),
    Legacy(MetadataV1),
}
/// Separate opt-in value view; the original NotificationV1 enum stays exhaustive.
#[derive(Clone, Debug)]
pub enum ValueNotificationV1 {
    Activation(MetadataV1),
    BooleanChange(MetadataV1, bool),
    TableChange(MetadataV1, TableChangeV1),
    SurfaceClose(MetadataV1, SurfaceResultV1),
    Legacy(MetadataV1),
    ScalarChange(MetadataV1, f64),
    TextChange(MetadataV1, String),
    SelectionChange(MetadataV1, SelectionChangeV1),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SelectionChangeV1 {
    pub handle: RawHandle,
    pub node: Option<Node>,
}
/// Owning projection of the ordinary event queue with opt-in component actions.
/// Each successful poll removes one event from that queue.
#[derive(Clone, Debug)]
#[non_exhaustive]
pub enum ComponentNotificationV1 {
    Value(ValueNotificationV1),
    AttachmentAction(AttachmentActionNotificationV1),
}
/// Text capacity policy is 1 MiB including NUL; this error leaves the live event queued.
pub const NOTIFICATION_PAYLOAD_LIMIT: Error = Error(0x10001);
pub const NOTIFICATION_PROTOCOL_ERROR: Error = Error(0x10002);
const NOTIFICATION_TEXT_LIMIT: usize = 1 << 20;
fn read_notification_text_v1(
    mut read: impl FnMut(&mut [u8]) -> (u32, u32),
) -> Result<Option<Vec<u8>>> {
    let mut text = vec![0; 4097];
    for attempt in 0..2 {
        let (status, required) = read(&mut text);
        match status {
            0 => return Ok(Some(text)),
            1 => return Ok(None),
            5 => {
                if required as usize > NOTIFICATION_TEXT_LIMIT {
                    return Err(NOTIFICATION_PAYLOAD_LIMIT);
                }
                if attempt != 0 || required as usize <= text.len() {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                text = vec![0; required as usize];
            }
            _ => {
                check(status)?;
                unreachable!()
            }
        }
    }
    unreachable!()
}
type NotificationQueryV1 = unsafe extern "C" fn() -> u32;
type NotificationPollV1 = unsafe extern "C" fn(
    *mut c_void,
    u32,
    *mut NotificationRawV1,
    *mut c_char,
    u32,
    *mut u32,
) -> u32;
type ValueNotificationPollV1 = unsafe extern "C" fn(
    *mut c_void,
    u32,
    u32,
    *mut NotificationRawV1,
    *mut c_char,
    u32,
    *mut u32,
) -> u32;
#[cfg(cui_bridge_static)]
fn notification_functions_v1(
) -> Option<(NotificationQueryV1, NotificationQueryV1, NotificationPollV1)> {
    extern "C" {
        fn cui_bridge_notification_v1_size() -> u32;
        fn cui_bridge_notification_versions() -> u32;
        fn cui_bridge_poll_notification_v1(
            app: *mut c_void,
            size: u32,
            out: *mut NotificationRawV1,
            text: *mut c_char,
            capacity: u32,
            required: *mut u32,
        ) -> u32;
    }
    Some((
        cui_bridge_notification_v1_size,
        cui_bridge_notification_versions,
        cui_bridge_poll_notification_v1,
    ))
}
#[cfg(cui_bridge_static)]
fn value_notification_functions_v1() -> Option<(
    NotificationQueryV1,
    NotificationQueryV1,
    NotificationQueryV1,
    ValueNotificationPollV1,
)> {
    extern "C" {
        fn cui_bridge_notification_v1_size() -> u32;
        fn cui_bridge_notification_versions() -> u32;
        fn cui_bridge_notification_value_payloads_v1() -> u32;
        fn cui_bridge_poll_value_notification_v1(
            app: *mut c_void,
            size: u32,
            enabled: u32,
            out: *mut NotificationRawV1,
            text: *mut c_char,
            capacity: u32,
            required: *mut u32,
        ) -> u32;
    }
    Some((
        cui_bridge_notification_v1_size,
        cui_bridge_notification_versions,
        cui_bridge_notification_value_payloads_v1,
        cui_bridge_poll_value_notification_v1,
    ))
}
#[cfg(all(not(cui_bridge_static), unix))]
unsafe fn notification_symbol_v1(name: *const c_char) -> *mut c_void {
    #[cfg_attr(target_os = "linux", link(name = "dl"))]
    extern "C" {
        fn dlsym(handle: *mut c_void, name: *const c_char) -> *mut c_void;
    }
    #[cfg(target_os = "macos")]
    let scope = (-2isize) as *mut c_void;
    #[cfg(not(target_os = "macos"))]
    let scope = std::ptr::null_mut();
    dlsym(scope, name)
}
#[cfg(all(not(cui_bridge_static), windows))]
unsafe fn notification_symbol_v1(name: *const c_char) -> *mut c_void {
    #[link(name = "kernel32")]
    extern "system" {
        fn GetModuleHandleExA(flags: u32, address: *const c_char, module: *mut *mut c_void) -> i32;
        fn GetProcAddress(module: *mut c_void, name: *const c_char) -> *mut c_void;
    }
    let mut module = std::ptr::null_mut();
    if GetModuleHandleExA(
        6,
        cui_bridge_abi_version as *const () as *const c_char,
        &mut module,
    ) == 0
    {
        return std::ptr::null_mut();
    }
    GetProcAddress(module, name)
}
#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn notification_functions_v1(
) -> Option<(NotificationQueryV1, NotificationQueryV1, NotificationPollV1)> {
    unsafe {
        let size = notification_symbol_v1(b"cui_bridge_notification_v1_size\0".as_ptr().cast());
        let versions =
            notification_symbol_v1(b"cui_bridge_notification_versions\0".as_ptr().cast());
        let poll = notification_symbol_v1(b"cui_bridge_poll_notification_v1\0".as_ptr().cast());
        if size.is_null() || versions.is_null() || poll.is_null() {
            return None;
        }
        Some((
            std::mem::transmute::<*mut c_void, NotificationQueryV1>(size),
            std::mem::transmute::<*mut c_void, NotificationQueryV1>(versions),
            std::mem::transmute::<*mut c_void, NotificationPollV1>(poll),
        ))
    }
}
#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn notification_functions_v1(
) -> Option<(NotificationQueryV1, NotificationQueryV1, NotificationPollV1)> {
    None
}

fn checked_notification_poll_v1() -> Result<NotificationPollV1> {
    let (size, versions, poll) =
        notification_functions_v1().ok_or(Error::BOOLEAN_CHANGE_CALLBACKS_UNAVAILABLE)?;
    if unsafe { versions() } & 1 == 0 {
        return Err(Error::BOOLEAN_CHANGE_CALLBACKS_UNAVAILABLE);
    }
    if unsafe { size() } as usize != std::mem::size_of::<NotificationRawV1>() {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    Ok(poll)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn value_notification_functions_v1() -> Option<(
    NotificationQueryV1,
    NotificationQueryV1,
    NotificationQueryV1,
    ValueNotificationPollV1,
)> {
    unsafe {
        let size = notification_symbol_v1(b"cui_bridge_notification_v1_size\0".as_ptr().cast());
        let versions =
            notification_symbol_v1(b"cui_bridge_notification_versions\0".as_ptr().cast());
        let poll =
            notification_symbol_v1(b"cui_bridge_poll_value_notification_v1\0".as_ptr().cast());
        let categories = notification_symbol_v1(
            b"cui_bridge_notification_value_payloads_v1\0"
                .as_ptr()
                .cast(),
        );
        if categories.is_null() || size.is_null() || versions.is_null() || poll.is_null() {
            return None;
        }
        Some((
            std::mem::transmute::<*mut c_void, NotificationQueryV1>(size),
            std::mem::transmute::<*mut c_void, NotificationQueryV1>(versions),
            std::mem::transmute::<*mut c_void, NotificationQueryV1>(categories),
            std::mem::transmute::<*mut c_void, ValueNotificationPollV1>(poll),
        ))
    }
}
#[cfg(all(not(cui_bridge_static), not(any(unix, windows))))]
fn value_notification_functions_v1() -> Option<(
    NotificationQueryV1,
    NotificationQueryV1,
    NotificationQueryV1,
    ValueNotificationPollV1,
)> {
    None
}
fn checked_value_notification_functions_v1() -> Result<(u32, ValueNotificationPollV1)> {
    let (size, versions, categories, poll) = value_notification_functions_v1().ok_or(Error(9))?;
    if unsafe { versions() } & 1 == 0 {
        return Err(Error(9));
    }
    if unsafe { size() } as usize != std::mem::size_of::<NotificationRawV1>() {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    Ok((unsafe { categories() }, poll))
}
fn decode_value_notification_text_v1(
    raw: &NotificationRawV1,
    text: Vec<u8>,
    required: u32,
    enabled: u32,
) -> Result<String> {
    if raw.struct_size as usize != std::mem::size_of::<NotificationRawV1>()
        || raw.schema_version != 1
        || raw.flags & !1 != 0
        || raw.text_length as usize >= text.len()
        || text[raw.text_length as usize] != 0
    {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    let table_request = raw.kind == data_table_interactions::REQUEST_KIND
        && matches!(
            raw.payload_kind,
            data_table_interactions::PAYLOAD_V1 | data_table_row_headers::PAYLOAD_V1
        );
    let legacy_kind = if raw.payload_kind == menu_command_notifications::PAYLOAD_V1 || table_request
    {
        2
    } else {
        raw.kind
    };
    if required != raw.text_length + 1
        || raw.legacy.text_length != raw.text_length
        || raw.legacy.frame != raw.frame
        || raw.legacy.node != raw.node
        || raw.legacy.kind != legacy_kind
        || (!(1..=input_submit::SUBMIT_KIND).contains(&raw.kind) && !table_request)
        || ((raw.kind == input_submit::SUBMIT_KIND)
            != (raw.payload_kind == input_submit::PAYLOAD_V1))
        || ((raw.flags & 1 != 0) != (raw.frame != 0))
        || (((2..=4).contains(&raw.payload_kind)
            || raw.payload_kind == attachment::ACTION_PAYLOAD_V1
            || raw.payload_kind == dialog::ACTION_PAYLOAD_V1
            || raw.payload_kind == dialog::CLOSE_PAYLOAD_V1
            || raw.payload_kind == combobox_notifications::PAYLOAD_V1
            || raw.payload_kind == menu_command_notifications::PAYLOAD_V1
            || interaction_notifications::is_picker_payload(raw.payload_kind)
            || raw.payload_kind == command_notifications::PAYLOAD_V1
            || raw.payload_kind == tree_notifications::PAYLOAD_V1
            || raw.payload_kind == tree_notifications::ACTIVATION_PAYLOAD_V1
            || raw.payload_kind == input_submit::PAYLOAD_V1
            || raw.payload_kind == disclosure::PAYLOAD_V1
            || raw.payload_kind == data_table_interactions::PAYLOAD_V1
            || raw.payload_kind == data_table_columns::PAYLOAD_V1
            || raw.payload_kind == data_table_row_headers::PAYLOAD_V1
            || raw.payload_kind == data_table_selection::PAYLOAD_V1)
            && enabled & (1 << raw.payload_kind) == 0)
    {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    String::from_utf8(text[..raw.text_length as usize].to_vec()).map_err(|_| Error(7))
}
#[derive(Clone, Debug)]
pub struct ChangeEvent {
    pub node: Node,
    pub frame: u64,
    pub checked: bool,
    pub checked_raw: u32,
    pub value: f64,
    pub text: String,
    pub selected: Option<Node>,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DataTableState {
    /// Selected row key, or zero. The legacy setter assigns one-based keys.
    pub row: u32,
    pub column: u32,
    pub sort_column: u32,
    pub sort_direction: u32,
}
/// Copied DataTable demand from a successful frame. The visible range is
/// half-open. The last row key is zero for an empty table.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DataTableLoadMore {
    pub frame_sequence: u64,
    pub row_count: u32,
    pub visible_begin: u32,
    pub visible_end: u32,
    pub last_row_key: u32,
    pub capacity: u32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct QuestionnaireState {
    pub current: Option<Node>,
    pub complete: bool,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DataTableSelectionMode {
    Row = 0,
    Column = 1,
    Cell = 2,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DockAxis {
    Horizontal = 0,
    Vertical = 1,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AttachmentStatus {
    Pending = 0,
    Uploading = 1,
    Processing = 2,
    Failed = 3,
    Complete = 4,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum TextViewFormat {
    Markdown = 0,
    Html = 1,
    Plain = 2,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SurfaceResult {
    Accepted,
    Cancelled,
    Closed,
}
impl ChangeEvent {
    pub fn surface_result(&self) -> Option<SurfaceResult> {
        match self.value as u32 {
            1 => Some(SurfaceResult::Accepted),
            2 => Some(SurfaceResult::Cancelled),
            3 => Some(SurfaceResult::Closed),
            _ => None,
        }
    }
}
/// Source Stepper visual density; shared DesignSize is an independent scale.
#[repr(u32)]
#[derive(Clone, Copy, Debug)]
pub enum StepperDensity {
    Md = 0,
    Xs = 1,
    Sm = 2,
    Lg = 3,
}
#[cfg_attr(not(cui_bridge_static), link(name = "cui_bridge"))]
extern "C" {
    fn cui_bridge_abi_version() -> u32;
    fn cui_bridge_theme_preset_count() -> u32;
    fn cui_bridge_set_root_padding(a: *mut c_void, n: RawNode, padding: f32) -> u32;
    fn cui_bridge_theme_preset_name(
        index: u32,
        destination: *mut c_char,
        capacity: u32,
        length: *mut u32,
    ) -> u32;
    fn cui_bridge_set_theme_preset(a: *mut c_void, index: u32) -> u32;
    fn cui_bridge_get_theme_preset(a: *const c_void, out: *mut u32) -> u32;
    fn cui_bridge_clipboard_set(a: *mut c_void, text: *const c_char) -> u32;
    fn cui_bridge_clipboard_get(
        a: *mut c_void,
        destination: *mut c_char,
        capacity: u32,
        length: *mut u32,
    ) -> u32;
    fn cui_bridge_speech_start(a: *mut c_void, n: RawNode) -> u32;
    fn cui_bridge_speech_report(
        a: *mut c_void,
        n: RawNode,
        text: *const c_char,
        final_phrase: u32,
    ) -> u32;
    fn cui_bridge_speech_finish(a: *mut c_void, n: RawNode) -> u32;
    fn cui_bridge_speech_transcript(
        a: *mut c_void,
        n: RawNode,
        destination: *mut c_char,
        capacity: u32,
        length: *mut u32,
    ) -> u32;
    fn cui_bridge_questionnaire_set_question(
        a: *mut c_void,
        question: RawNode,
        required: u32,
        multiple: u32,
    ) -> u32;
    fn cui_bridge_questionnaire_get_state(
        a: *mut c_void,
        form: RawNode,
        current: *mut RawNode,
        complete: *mut u32,
    ) -> u32;
    fn cui_bridge_questionnaire_choice_selected(
        a: *mut c_void,
        choice: RawNode,
        selected: *mut u32,
    ) -> u32;
    fn cui_bridge_questionnaire_next(a: *mut c_void, form: RawNode) -> u32;
    fn cui_bridge_questionnaire_previous(a: *mut c_void, form: RawNode) -> u32;
    fn cui_bridge_questionnaire_submit(a: *mut c_void, form: RawNode) -> u32;
    fn cui_bridge_dock_activate(a: *mut c_void, dock: RawNode, panel: RawNode) -> u32;
    fn cui_bridge_dock_move_split(
        a: *mut c_void,
        dock: RawNode,
        panel: RawNode,
        reference: RawNode,
        axis: u32,
        ratio: f64,
        before: u32,
    ) -> u32;
    fn cui_bridge_dock_get_active(a: *mut c_void, dock: RawNode, out: *mut RawNode) -> u32;
    fn cui_bridge_dock_panel_bounds(
        a: *mut c_void,
        dock: RawNode,
        panel: RawNode,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_dock_serialize(
        a: *mut c_void,
        dock: RawNode,
        destination: *mut c_char,
        capacity: u32,
        required: *mut u32,
    ) -> u32;
    fn cui_bridge_settings_set_query(
        a: *mut c_void,
        settings: RawNode,
        query: *const c_char,
    ) -> u32;
    fn cui_bridge_settings_get_page(a: *mut c_void, settings: RawNode, out: *mut RawNode) -> u32;
    fn cui_bridge_settings_set_page(a: *mut c_void, settings: RawNode, page: RawNode) -> u32;
    fn cui_bridge_settings_reset_page(a: *mut c_void, settings: RawNode, page: RawNode) -> u32;
    fn cui_bridge_settings_field_bounds(
        a: *mut c_void,
        settings: RawNode,
        field: RawNode,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_options_size() -> u32;
    fn cui_bridge_create(o: *const Options, status: *mut u32) -> *mut c_void;
    fn cui_bridge_create_with_window_options(
        o: *const Options,
        w: *const RawWindowOptions,
        status: *mut u32,
    ) -> *mut c_void;
    fn cui_bridge_set_window_visible(a: *mut c_void, visible: u32) -> u32;
    fn cui_bridge_get_window_visible(a: *mut c_void, visible: *mut u32) -> u32;
    fn cui_bridge_destroy(a: *mut c_void);
    fn cui_bridge_node_create(
        a: *mut c_void,
        p: RawNode,
        k: u32,
        key: *const c_char,
        out: *mut RawNode,
    ) -> u32;
    fn cui_bridge_node_remove(a: *mut c_void, n: RawNode) -> u32;
    fn cui_bridge_set_text(a: *mut c_void, n: RawNode, t: *const c_char) -> u32;
    fn cui_bridge_set_gap(a: *mut c_void, n: RawNode, g: f32) -> u32;
    fn cui_bridge_set_button_variant(a: *mut c_void, n: RawNode, v: u32) -> u32;
    fn cui_bridge_set_stepper_visual(
        a: *mut c_void,
        n: RawNode,
        enabled: u32,
        vertical: u32,
        density: u32,
    ) -> u32;
    fn cui_bridge_set_design_size(a: *mut c_void, n: RawNode, v: u32) -> u32;
    fn cui_bridge_set_avatar_identity(
        a: *mut c_void,
        n: RawNode,
        enabled: u32,
        custom_hue: u32,
        hue: u32,
    ) -> u32;
    fn cui_bridge_set_avatar_placeholder(
        a: *mut c_void,
        n: RawNode,
        enabled: u32,
        name: *const c_char,
    ) -> u32;
    fn cui_bridge_set_button_size(a: *mut c_void, n: RawNode, v: u32) -> u32;
    fn cui_bridge_set_button_rounding(a: *mut c_void, n: RawNode, v: u32, r: f32) -> u32;
    fn cui_bridge_set_button_disabled(a: *mut c_void, n: RawNode, v: u32) -> u32;
    fn cui_bridge_set_checked(a: *mut c_void, n: RawNode, v: u32) -> u32;
    fn cui_bridge_set_disabled(a: *mut c_void, n: RawNode, v: u32) -> u32;
    fn cui_bridge_set_value(a: *mut c_void, n: RawNode, v: f64) -> u32;
    fn cui_bridge_set_range(a: *mut c_void, n: RawNode, min: f64, max: f64, step: f64) -> u32;
    fn cui_bridge_get_checked(a: *mut c_void, n: RawNode, out: *mut u32) -> u32;
    fn cui_bridge_get_value(a: *mut c_void, n: RawNode, out: *mut f64) -> u32;
    fn cui_bridge_set_button_hover_rgba(
        a: *mut c_void,
        n: RawNode,
        r: u8,
        g: u8,
        b: u8,
        alpha: u8,
    ) -> u32;
    fn cui_bridge_queue_pointer(a: *mut c_void, p: u32, x: f32, y: f32) -> u32;
    fn cui_bridge_queue_key(a: *mut c_void, p: u32, k: u32, m: u32, r: u32) -> u32;
    fn cui_bridge_step(a: *mut c_void, dt: f32) -> u32;
    fn cui_bridge_poll_event_ex(
        a: *mut c_void,
        e: *mut EventEx,
        destination: *mut c_char,
        capacity: u32,
        required: *mut u32,
    ) -> u32;
    fn cui_bridge_get_text(
        a: *mut c_void,
        n: RawNode,
        destination: *mut c_char,
        capacity: u32,
        required: *mut u32,
    ) -> u32;
    fn cui_bridge_queue_text(a: *mut c_void, text: *const c_char) -> u32;
    fn cui_bridge_set_detail_text(a: *mut c_void, n: RawNode, text: *const c_char) -> u32;
    fn cui_bridge_set_open(a: *mut c_void, n: RawNode, open: u32) -> u32;
    fn cui_bridge_set_selected(a: *mut c_void, group: RawNode, item: RawNode) -> u32;
    fn cui_bridge_get_open(a: *mut c_void, n: RawNode, out: *mut u32) -> u32;
    fn cui_bridge_set_anchor(a: *mut c_void, surface: RawNode, anchor: RawNode) -> u32;
    fn cui_bridge_set_visual_size(a: *mut c_void, n: RawNode, width: f32, height: f32) -> u32;
    fn cui_bridge_set_total(a: *mut c_void, n: RawNode, total: u32) -> u32;
    fn cui_bridge_set_step_status(a: *mut c_void, n: RawNode, status: u32) -> u32;
    fn cui_bridge_set_scroll_extent(a: *mut c_void, n: RawNode, width: f32, height: f32) -> u32;
    fn cui_bridge_set_attachment_status(a: *mut c_void, n: RawNode, status: u32) -> u32;
    fn cui_bridge_set_time(a: *mut c_void, n: RawNode, value: Time) -> u32;
    fn cui_bridge_set_date(a: *mut c_void, n: RawNode, value: Date) -> u32;
    fn cui_bridge_get_date(a: *mut c_void, n: RawNode, out: *mut Date) -> u32;
    fn cui_bridge_calendar_day_bounds(a: *mut c_void, n: RawNode, day: Date, out: *mut Rect)
        -> u32;
    fn cui_bridge_set_color_rgba(a: *mut c_void, n: RawNode, color: u32) -> u32;
    fn cui_bridge_get_color_rgba(a: *mut c_void, n: RawNode, out: *mut u32) -> u32;
    fn cui_bridge_color_part_bounds(a: *mut c_void, n: RawNode, part: u32, out: *mut Rect) -> u32;
    fn cui_bridge_get_time(a: *mut c_void, n: RawNode, out: *mut Time) -> u32;
    fn cui_bridge_set_image_rgba(
        a: *mut c_void,
        n: RawNode,
        pixels: *const u8,
        width: u32,
        height: u32,
        stride: u32,
        byte_count: u32,
    ) -> u32;
    fn cui_bridge_queue_scroll(a: *mut c_void, x: f32, y: f32, dx: f32, dy: f32) -> u32;
    fn cui_bridge_numeric_part_bounds(a: *mut c_void, n: RawNode, part: u32, r: *mut Rect) -> u32;
    fn cui_bridge_get_selected(a: *mut c_void, group: RawNode, out: *mut RawNode) -> u32;
    fn cui_bridge_node_bounds(a: *mut c_void, n: RawNode, r: *mut Rect) -> u32;
    fn cui_bridge_dropdown_part_bounds(
        a: *mut c_void,
        n: RawNode,
        menu_part: u32,
        r: *mut Rect,
    ) -> u32;
    fn cui_bridge_set_font_fallbacks(
        a: *mut c_void,
        paths: *const *const c_char,
        count: u32,
    ) -> u32;
    fn cui_bridge_resizable_handle_bounds(
        a: *mut c_void,
        group: RawNode,
        item: RawNode,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_command_item_bounds(
        a: *mut c_void,
        command: RawNode,
        item: RawNode,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_virtual_list_item_bounds(
        a: *mut c_void,
        list: RawNode,
        item: RawNode,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_chart_set_data(
        a: *mut c_void,
        n: RawNode,
        data: *const ChartDatumRaw,
        count: u32,
    ) -> u32;
    fn cui_bridge_chart_set_kind(a: *mut c_void, n: RawNode, kind: u32) -> u32;
    fn cui_bridge_chart_get_datum(
        a: *mut c_void,
        n: RawNode,
        index: u32,
        label: *mut c_char,
        capacity: u32,
        required: *mut u32,
        value: *mut f64,
    ) -> u32;
    fn cui_bridge_data_table_set(
        a: *mut c_void,
        n: RawNode,
        headers: *const *const c_char,
        column_count: u32,
        cells: *const *const c_char,
        row_count: u32,
    ) -> u32;
    fn cui_bridge_data_table_get_cell(
        a: *mut c_void,
        n: RawNode,
        row: u32,
        column: u32,
        destination: *mut c_char,
        capacity: u32,
        required: *mut u32,
    ) -> u32;
    fn cui_bridge_data_table_get_state(
        a: *mut c_void,
        n: RawNode,
        row: *mut u32,
        column: *mut u32,
        sort_column: *mut u32,
        sort_direction: *mut u32,
    ) -> u32;
    fn cui_bridge_data_table_set_selection_mode(a: *mut c_void, n: RawNode, mode: u32) -> u32;
    fn cui_bridge_data_table_cell_bounds(
        a: *mut c_void,
        n: RawNode,
        row: u32,
        column: u32,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_data_table_header_bounds(
        a: *mut c_void,
        n: RawNode,
        column: u32,
        out: *mut Rect,
    ) -> u32;
    fn cui_bridge_plot_set_points(
        a: *mut c_void,
        n: RawNode,
        points: *const PlotPoint,
        count: u32,
    ) -> u32;
    fn cui_bridge_plot_get_point(
        a: *mut c_void,
        n: RawNode,
        index: u32,
        out: *mut PlotPoint,
    ) -> u32;
    fn cui_bridge_set_text_view_format(a: *mut c_void, n: RawNode, format: u32) -> u32;
    fn cui_bridge_text_view_select(a: *mut c_void, n: RawNode, anchor: u32, cursor: u32) -> u32;
    fn cui_bridge_text_view_copy_selection(
        a: *mut c_void,
        n: RawNode,
        destination: *mut c_char,
        capacity: u32,
        required: *mut u32,
    ) -> u32;
    fn cui_bridge_request_close(a: *mut c_void) -> u32;
}
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Error(pub u32);
pub type Result<T> = std::result::Result<T, Error>;
fn check(status: u32) -> Result<()> {
    if status == 0 {
        Ok(())
    } else {
        Err(Error(status))
    }
}
fn string(s: &str) -> Result<CString> {
    if s.len() > 4096 {
        return Err(Error(3));
    }
    CString::new(s).map_err(|_| Error(3))
}
type DataTableKeyedSetter = unsafe extern "C" fn(
    *mut c_void,
    RawNode,
    *const *const c_char,
    u32,
    *const *const c_char,
    *const u32,
    u32,
) -> u32;

#[cfg(cui_bridge_static)]
fn data_table_keyed_setter() -> Option<DataTableKeyedSetter> {
    extern "C" {
        fn cui_bridge_data_table_set_keyed(
            app: *mut c_void,
            node: RawNode,
            headers: *const *const c_char,
            column_count: u32,
            cells: *const *const c_char,
            row_keys: *const u32,
            row_count: u32,
        ) -> u32;
    }
    Some(cui_bridge_data_table_set_keyed)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn data_table_keyed_setter() -> Option<DataTableKeyedSetter> {
    // Rust links one bridge for the lifetime of the process.
    static SETTER: std::sync::OnceLock<Option<DataTableKeyedSetter>> = std::sync::OnceLock::new();
    *SETTER.get_or_init(|| unsafe {
        let symbol = notification_symbol_v1(b"cui_bridge_data_table_set_keyed\0".as_ptr().cast());
        if symbol.is_null() {
            return None;
        }
        Some(std::mem::transmute::<*mut c_void, DataTableKeyedSetter>(
            symbol,
        ))
    })
}

#[cfg(not(any(cui_bridge_static, unix, windows)))]
fn data_table_keyed_setter() -> Option<DataTableKeyedSetter> {
    None
}

const DATA_TABLE_DEFAULT_ROWS: u32 = 32;
const DATA_TABLE_MAX_ROWS: u32 = 10_000;
const DATA_TABLE_TEXT_BYTES: usize = 128;

type SetDataTableCapacity = unsafe extern "C" fn(
    *mut c_void,
    RawNode,
    *const *const c_char,
    u32,
    *const *const c_char,
    *const u32,
    u32,
    u32,
) -> u32;
type MaxDataTableCapacity = unsafe extern "C" fn() -> u32;

#[derive(Clone, Copy)]
struct DataTableCapacityApi {
    maximum: MaxDataTableCapacity,
    set: SetDataTableCapacity,
}

impl DataTableCapacityApi {
    fn usable_maximum(self) -> Option<u32> {
        let maximum = unsafe { (self.maximum)() }.min(DATA_TABLE_MAX_ROWS);
        (maximum != 0).then_some(maximum)
    }
}

#[cfg(cui_bridge_static)]
fn data_table_capacity_api() -> Option<DataTableCapacityApi> {
    extern "C" {
        fn cui_bridge_data_table_max_row_capacity_v1() -> u32;
        fn cui_bridge_data_table_set_keyed_capacity_v1(
            app: *mut c_void,
            node: RawNode,
            headers: *const *const c_char,
            column_count: u32,
            cells: *const *const c_char,
            row_keys: *const u32,
            row_count: u32,
            row_capacity: u32,
        ) -> u32;
    }
    Some(DataTableCapacityApi {
        maximum: cui_bridge_data_table_max_row_capacity_v1,
        set: cui_bridge_data_table_set_keyed_capacity_v1,
    })
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn data_table_capacity_api() -> Option<DataTableCapacityApi> {
    static API: std::sync::OnceLock<Option<DataTableCapacityApi>> = std::sync::OnceLock::new();
    *API.get_or_init(|| unsafe {
        let maximum = notification_symbol_v1(
            b"cui_bridge_data_table_max_row_capacity_v1\0"
                .as_ptr()
                .cast(),
        );
        let set = notification_symbol_v1(
            b"cui_bridge_data_table_set_keyed_capacity_v1\0"
                .as_ptr()
                .cast(),
        );
        if maximum.is_null() || set.is_null() {
            return None;
        }
        Some(DataTableCapacityApi {
            maximum: std::mem::transmute::<*mut c_void, MaxDataTableCapacity>(maximum),
            set: std::mem::transmute::<*mut c_void, SetDataTableCapacity>(set),
        })
    })
}

#[cfg(not(any(cui_bridge_static, unix, windows)))]
fn data_table_capacity_api() -> Option<DataTableCapacityApi> {
    None
}

enum DataTableSetter<'a> {
    Positional,
    Keyed(DataTableKeyedSetter, &'a [u32]),
    Capacity(SetDataTableCapacity, &'a [u32], u32),
}

fn read_data_table_state(app: *mut c_void, node: RawNode) -> Result<DataTableState> {
    let mut state = DataTableState {
        row: 0,
        column: 0,
        sort_column: 0,
        sort_direction: 0,
    };
    check(unsafe {
        cui_bridge_data_table_get_state(
            app,
            node,
            &mut state.row,
            &mut state.column,
            &mut state.sort_column,
            &mut state.sort_direction,
        )
    })?;
    Ok(state)
}

#[cfg(test)]
mod data_table_capacity_tests {
    use super::{App, Kind};

    #[test]
    fn removes_capacity_records_for_entire_subtrees() {
        let mut app = App::headless(480., 320.).unwrap();
        let root = app.root(Kind::Column, "root").unwrap();
        let group = app.child(root, Kind::Column, "group").unwrap();
        let nested = app.child(group, Kind::DataTable, "nested").unwrap();
        let peer = app.child(root, Kind::DataTable, "peer").unwrap();
        let headers = &["Subject"];
        app.data_table_keyed_capacity(nested, headers, &[], &[], 48)
            .unwrap();
        app.data_table_keyed_capacity(peer, headers, &[], &[], 64)
            .unwrap();
        assert_eq!(app.data_table_capacities.len(), 2);
        app.remove(group).unwrap();
        assert_eq!(app.data_table_capacities.len(), 1);
        assert_eq!(app.data_table_capacities.get(&peer.raw), Some(&64));
        app.remove(peer).unwrap();
        assert!(app.data_table_capacities.is_empty());
    }
}

#[repr(C)]
#[derive(Default)]
struct DataTableLoadMoreRaw {
    frame: u64,
    row_count: u32,
    visible_begin: u32,
    visible_end: u32,
    last_row_key: u32,
    capacity: u32,
    reserved: u32,
}
const DATA_TABLE_PAGING_V1_SIZE: u32 = 32;
const _: [(); DATA_TABLE_PAGING_V1_SIZE as usize] =
    [(); std::mem::size_of::<DataTableLoadMoreRaw>()];

type ConfigureDataTablePaging = unsafe extern "C" fn(*mut c_void, RawNode, u32, u32) -> u32;
type PollDataTablePaging =
    unsafe extern "C" fn(*mut c_void, RawNode, u32, *mut DataTableLoadMoreRaw) -> u32;

#[derive(Clone, Copy)]
struct DataTablePagingApi {
    configure: ConfigureDataTablePaging,
    poll: PollDataTablePaging,
}

#[cfg(cui_bridge_static)]
fn data_table_paging_api() -> Option<DataTablePagingApi> {
    extern "C" {
        fn cui_bridge_data_table_load_more_size_v1() -> u32;
        fn cui_bridge_data_table_configure_load_more_v1(
            app: *mut c_void,
            node: RawNode,
            enabled: u32,
            threshold: u32,
        ) -> u32;
        fn cui_bridge_data_table_poll_load_more_v1(
            app: *mut c_void,
            node: RawNode,
            size: u32,
            out: *mut DataTableLoadMoreRaw,
        ) -> u32;
    }
    (unsafe { cui_bridge_data_table_load_more_size_v1() } == DATA_TABLE_PAGING_V1_SIZE).then_some(
        DataTablePagingApi {
            configure: cui_bridge_data_table_configure_load_more_v1,
            poll: cui_bridge_data_table_poll_load_more_v1,
        },
    )
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn data_table_paging_api() -> Option<DataTablePagingApi> {
    // The linked provider stays loaded for the life of the process.
    static API: std::sync::OnceLock<Option<DataTablePagingApi>> = std::sync::OnceLock::new();
    *API.get_or_init(|| unsafe {
        let size =
            notification_symbol_v1(b"cui_bridge_data_table_load_more_size_v1\0".as_ptr().cast());
        let configure = notification_symbol_v1(
            b"cui_bridge_data_table_configure_load_more_v1\0"
                .as_ptr()
                .cast(),
        );
        let poll =
            notification_symbol_v1(b"cui_bridge_data_table_poll_load_more_v1\0".as_ptr().cast());
        if size.is_null() || configure.is_null() || poll.is_null() {
            return None;
        }
        let size = std::mem::transmute::<*mut c_void, unsafe extern "C" fn() -> u32>(size);
        (size() == DATA_TABLE_PAGING_V1_SIZE).then_some(DataTablePagingApi {
            configure: std::mem::transmute::<*mut c_void, ConfigureDataTablePaging>(configure),
            poll: std::mem::transmute::<*mut c_void, PollDataTablePaging>(poll),
        })
    })
}

#[cfg(not(any(cui_bridge_static, unix, windows)))]
fn data_table_paging_api() -> Option<DataTablePagingApi> {
    None
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Row = 1,
    Column = 2,
    Label = 3,
    Button = 4,
    Checkbox = 5,
    Radio = 6,
    Switch = 7,
    Toggle = 8,
    Slider = 9,
    Progress = 10,
    Badge = 11,
    Input = 12,
    Textarea = 13,
    NumberInput = 14,
    Collapsible = 15,
    Alert = 16,
    RadioGroup = 17,
    Tabs = 18,
    Accordion = 19,
    Item = 20,
    Select = 21,
    ComboBox = 22,
    DropdownButton = 23,
    Dialog = 24,
    AlertDialog = 25,
    Sheet = 26,
    Popover = 27,
    Tooltip = 28,
    HoverCard = 29,
    Avatar = 30,
    Bubble = 31,
    EmptyView = 32,
    GroupBox = 33,
    Kbd = 34,
    Skeleton = 35,
    Spinner = 36,
    Tag = 37,
    Marker = 38,
    Shimmer = 39,
    List = 40,
    Menu = 41,
    Pagination = 42,
    Rating = 43,
    Stepper = 44,
    DescriptionList = 45,
    Scrollable = 46,
    StatusBar = 47,
    Toolbar = 48,
    TitleBar = 49,
    Icon = 50,
    Message = 51,
    Attachment = 52,
    Image = 53,
    Tree = 54,
    TimeField = 55,
    ColorPicker = 56,
    Calendar = 57,
    DatePicker = 58,
    OtpInput = 59,
    Form = 60,
    InputGroup = 61,
    Notification = 62,
    FocusTrap = 63,
    MessageScroller = 64,
    Carousel = 65,
    Resizable = 66,
    TextView = 67,
    Editor = 68,
    Chart = 69,
    Table = 70,
    DataTable = 71,
    Plot = 72,
    Command = 73,
    VirtualList = 74,
    Sidebar = 75,
    RootView = 76,
    Speech = 77,
    Questionnaire = 78,
    Dock = 79,
    Settings = 80,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Variant {
    Primary = 0,
    Secondary = 1,
    Outline = 2,
    Ghost = 3,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Size {
    Inherit = 0,
    Xs = 1,
    Sm = 2,
    Base = 3,
    Md = 4,
    Lg = 5,
    Xl = 6,
    X2l = 7,
    X3l = 8,
    X4l = 9,
    X5l = 10,
    X6l = 11,
    X7l = 12,
    X8l = 13,
    X9l = 14,
}
/// Shared design scale for supported components, including Attachment.
pub type DesignSize = Size;
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Rounding {
    Theme,
    None,
    Small,
    Large,
    Custom(f32),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Key {
    Tab = 1,
    Enter = 2,
    Space = 3,
    Escape = 4,
    Left = 5,
    Right = 6,
    Up = 7,
    Down = 8,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Phase {
    Move = 0,
    Down = 1,
    Up = 2,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Node {
    raw: RawNode,
    app_id: u64,
}
static NEXT_ID: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(1);
type Callback = Box<dyn FnMut(&ChangeEvent)>;
/// UI owner storage remains local to its creating OS thread.
///
/// ```compile_fail
/// fn require_send<T: Send>() {}
/// require_send::<cui_builders::App>();
/// ```
/// ```compile_fail
/// fn require_sync<T: Sync>() {}
/// require_sync::<cui_builders::App>();
/// ```
pub struct App {
    raw: *mut c_void,
    id: u64,
    callbacks: HashMap<(RawNode, u32), Rc<RefCell<Callback>>>,
    button_groups: button_group::Handlers,
    input_submit: input_submit::Handlers,
    dialog_callbacks: dialog::Handlers,
    combobox_callbacks: combobox_notifications::Handlers,
    boolean_callbacks: boolean_callbacks::Handlers,
    scalar_callbacks: scalar_callbacks::Handlers,
    text_callbacks: text_callbacks::Handlers,
    selection_callbacks: selection_callbacks::Handlers,
    picker_callbacks: picker_callbacks::Handlers,
    menu_callbacks: menu_command_notifications::Handlers,
    attachment_callbacks: attachment::Handlers,
    command_callbacks: command_notifications::Handlers,
    tree_callbacks: tree_notifications::Handlers,
    disclosure_callbacks: disclosure::Handlers,
    data_table_column_handlers: data_table_columns::Handlers,
    data_table_row_header_handlers: data_table_row_headers::Handlers,
    data_table_interaction_handlers: data_table_interactions::Handlers,
    data_table_selection_handlers: data_table_selection::Handlers,
    data_table_capacities: HashMap<RawNode, u32>,
    // Older providers lack the setter's kind check. Match their live Radio handles locally.
    legacy_radio_nodes: HashMap<RawNode, radio_motion::LegacyRadioNode>,
    running: bool,
    slider: Option<slider_model::State>,
    time_localized: Option<time_localized::State>,
    _local: PhantomData<Rc<()>>,
}
type NativeRunner =
    unsafe extern "C" fn(*mut c_void, extern "C" fn(*mut c_void) -> u32, *mut c_void) -> u32;
struct RunContext<'a> {
    after_frame: &'a mut dyn FnMut(&mut App) -> Result<()>,
    app: *mut App,
    error: Option<Error>,
    panic: Option<Box<dyn std::any::Any + Send>>,
}
extern "C" fn run_after_frame(user: *mut c_void) -> u32 {
    let context = unsafe { &mut *user.cast::<RunContext>() };
    let outcome = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
        let app = unsafe { &mut *context.app };
        app.dispatch()?;
        (context.after_frame)(app)
    }));
    match outcome {
        Ok(Ok(_)) => 0,
        Ok(Err(error)) => {
            context.error = Some(error);
            3
        }
        Err(payload) => {
            context.panic = Some(payload);
            3
        }
    }
}
#[cfg(cui_bridge_static)]
fn native_runner() -> Option<NativeRunner> {
    extern "C" {
        fn cui_bridge_run(
            app: *mut c_void,
            callback: extern "C" fn(*mut c_void) -> u32,
            user: *mut c_void,
        ) -> u32;
    }
    Some(cui_bridge_run)
}
#[cfg(all(not(cui_bridge_static), target_os = "linux"))]
fn native_runner() -> Option<NativeRunner> {
    #[link(name = "dl")]
    extern "C" {
        fn dlsym(handle: *mut c_void, symbol: *const c_char) -> *mut c_void;
    }
    let symbol = unsafe { dlsym(std::ptr::null_mut(), b"cui_bridge_run\0".as_ptr().cast()) };
    if symbol.is_null() {
        None
    } else {
        Some(unsafe { std::mem::transmute::<*mut c_void, NativeRunner>(symbol) })
    }
}
#[cfg(all(not(cui_bridge_static), not(target_os = "linux")))]
fn native_runner() -> Option<NativeRunner> {
    None
}
impl Drop for App {
    fn drop(&mut self) {
        unsafe { cui_bridge_destroy(self.raw) }
    }
}
impl App {
    pub fn theme_presets() -> Result<Vec<String>> {
        let mut names = Vec::new();
        for index in 0..unsafe { cui_bridge_theme_preset_count() } {
            let mut buf = vec![0u8; 4097];
            let mut length = 0;
            check(unsafe {
                cui_bridge_theme_preset_name(
                    index,
                    buf.as_mut_ptr().cast(),
                    buf.len() as u32,
                    &mut length,
                )
            })?;
            names.push(String::from_utf8(buf[..length as usize].to_vec()).map_err(|_| Error(7))?);
        }
        Ok(names)
    }
    pub fn set_theme_preset(&mut self, index: u32) -> Result<&mut Self> {
        check(unsafe { cui_bridge_set_theme_preset(self.raw, index) })?;
        Ok(self)
    }
    pub fn theme_preset(&self) -> Result<Option<u32>> {
        let mut index = 0;
        let status = unsafe { cui_bridge_get_theme_preset(self.raw, &mut index) };
        if status == 1 {
            return Ok(None);
        }
        check(status)?;
        Ok(Some(index))
    }
    /// Owning UI thread, outside active stepping; after-frame callbacks are allowed.
    pub fn set_window_visible(&mut self, visible: bool) -> Result<&mut Self> {
        check(unsafe { cui_bridge_set_window_visible(self.raw, visible as u32) })?;
        Ok(self)
    }
    pub fn window_visible(&self) -> Result<bool> {
        let mut visible = 0;
        check(unsafe { cui_bridge_get_window_visible(self.raw, &mut visible) })?;
        Ok(visible != 0)
    }
    pub fn clipboard_set(&mut self, text: &str) -> Result<&mut Self> {
        if text.len() > 65536 {
            return Err(Error(3));
        }
        let text = CString::new(text).map_err(|_| Error(3))?;
        check(unsafe { cui_bridge_clipboard_set(self.raw, text.as_ptr()) })?;
        Ok(self)
    }
    pub fn clipboard_get(&self) -> Result<String> {
        let mut buf = vec![0u8; 65537];
        let mut length = 0;
        check(unsafe {
            cui_bridge_clipboard_get(
                self.raw,
                buf.as_mut_ptr().cast(),
                buf.len() as u32,
                &mut length,
            )
        })?;
        String::from_utf8(buf[..length as usize].to_vec()).map_err(|_| Error(7))
    }
    pub fn headless(width: f32, height: f32) -> Result<Self> {
        Self::new(width, height, None, None)
    }
    pub fn sdl(width: f32, height: f32, title: &str, font: &str) -> Result<Self> {
        Self::new(width, height, Some(title), Some(font))
    }
    pub fn sdl_with_window_options(
        width: f32,
        height: f32,
        title: &str,
        font: &str,
        options: WindowOptions,
    ) -> Result<Self> {
        Self::new_window(width, height, Some(title), Some(font), options)
    }
    fn new(width: f32, height: f32, title: Option<&str>, font: Option<&str>) -> Result<Self> {
        Self::new_window(width, height, title, font, WindowOptions::default())
    }
    fn new_window(
        width: f32,
        height: f32,
        title: Option<&str>,
        font: Option<&str>,
        window: WindowOptions,
    ) -> Result<Self> {
        unsafe {
            if cui_bridge_abi_version() != 1
                || cui_bridge_options_size() != std::mem::size_of::<Options>() as u32
            {
                return Err(Error(3));
            }
        }
        let title = title.map(string).transpose()?;
        let font = font.map(string).transpose()?;
        let o = Options {
            struct_size: std::mem::size_of::<Options>() as u32,
            abi_version: 1,
            backend: if font.is_some() { 1 } else { 0 },
            max_nodes: 0,
            max_events: 0,
            width,
            height,
            title: title.as_ref().map_or(std::ptr::null(), |x| x.as_ptr()),
            font: font.as_ref().map_or(std::ptr::null(), |x| x.as_ptr()),
        };
        let mut status = 0;
        let raw = if window.initially_hidden {
            let w = RawWindowOptions {
                struct_size: std::mem::size_of::<RawWindowOptions>() as u32,
                version: 1,
                initially_hidden: 1,
            };
            unsafe { cui_bridge_create_with_window_options(&o, &w, &mut status) }
        } else {
            unsafe { cui_bridge_create(&o, &mut status) }
        };
        if raw.is_null() {
            return Err(Error(status));
        }
        let id = NEXT_ID.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
        Ok(Self {
            raw,
            id,
            callbacks: HashMap::new(),
            button_groups: button_group::Handlers::default(),
            input_submit: input_submit::Handlers::default(),
            dialog_callbacks: dialog::Handlers::default(),
            combobox_callbacks: combobox_notifications::Handlers::default(),
            boolean_callbacks: boolean_callbacks::Handlers::default(),
            scalar_callbacks: scalar_callbacks::Handlers::default(),
            text_callbacks: text_callbacks::Handlers::default(),
            selection_callbacks: selection_callbacks::Handlers::default(),
            picker_callbacks: picker_callbacks::Handlers::default(),
            menu_callbacks: menu_command_notifications::Handlers::default(),
            attachment_callbacks: attachment::Handlers::default(),
            command_callbacks: command_notifications::Handlers::default(),
            tree_callbacks: tree_notifications::Handlers::default(),
            disclosure_callbacks: disclosure::Handlers::default(),
            data_table_column_handlers: data_table_columns::Handlers::default(),
            data_table_row_header_handlers: data_table_row_headers::Handlers::default(),
            data_table_interaction_handlers: data_table_interactions::Handlers::default(),
            data_table_selection_handlers: data_table_selection::Handlers::default(),
            data_table_capacities: HashMap::new(),
            legacy_radio_nodes: HashMap::new(),
            running: false,
            slider: None,
            time_localized: None,
            _local: PhantomData,
        })
    }
    fn valid(&self, n: Node) -> Result<RawNode> {
        if n.app_id != self.id {
            Err(Error(3))
        } else {
            Ok(n.raw)
        }
    }
    fn check_callback_node(&self, node: Node) -> Result<RawNode> {
        let node = self.valid(node)?;
        let mut required = 0;
        let status =
            unsafe { cui_bridge_get_text(self.raw, node, std::ptr::null_mut(), 0, &mut required) };
        if status != 5 {
            check(status)?;
        }
        Ok(node)
    }
    pub fn root(&mut self, kind: Kind, key: &str) -> Result<Node> {
        self.create(None, kind, key)
    }
    pub fn child(&mut self, parent: Node, kind: Kind, key: &str) -> Result<Node> {
        self.create(Some(parent), kind, key)
    }
    fn create(&mut self, parent: Option<Node>, kind: Kind, key: &str) -> Result<Node> {
        let p = parent
            .map(|n| self.valid(n))
            .transpose()?
            .unwrap_or_default();
        let key = string(key)?;
        let mut raw = RawNode::default();
        check(unsafe { cui_bridge_node_create(self.raw, p, kind as u32, key.as_ptr(), &mut raw) })?;
        self.track_legacy_radio_node(raw, p, kind);
        self.dialog_callbacks.created(raw, kind);
        self.combobox_callbacks.created(raw, kind);
        self.boolean_callbacks.created(raw, kind);
        self.scalar_callbacks.created(raw, kind);
        self.text_callbacks.created(raw, kind);
        self.selection_callbacks.created(raw, kind);
        self.picker_callbacks.created(raw, kind);
        self.menu_callbacks.created(raw, kind);
        self.attachment_callbacks.created(raw, kind);
        self.command_callbacks.created(raw, kind);
        self.tree_callbacks.created(raw, kind);
        self.disclosure_callbacks.created(raw, kind);
        Ok(Node {
            raw,
            app_id: self.id,
        })
    }
    pub fn remove(&mut self, n: Node) -> Result<()> {
        let raw = self.valid(n)?;
        check(unsafe { cui_bridge_node_remove(self.raw, raw) })?;
        let app = self.raw;
        // A successful parent removal retires every descendant generation.
        // Text support and previous-frame geometry do not establish liveness.
        const STALE_HANDLE: u32 = 4;
        let still_live = |node: &RawNode| {
            let mut required = 0;
            *node != raw
                && unsafe {
                    cui_bridge_get_text(app, *node, std::ptr::null_mut(), 0, &mut required)
                } != STALE_HANDLE
        };
        self.callbacks.retain(|(node, _), _| still_live(node));
        self.input_submit.callbacks.retain(|node, _| still_live(node));
        self.dialog_callbacks.removed(still_live);
        self.combobox_callbacks.removed(still_live);
        self.boolean_callbacks.removed(still_live);
        self.scalar_callbacks.removed(still_live);
        self.text_callbacks.removed(still_live);
        self.selection_callbacks.removed(still_live);
        self.picker_callbacks.removed(still_live);
        self.menu_callbacks.removed(still_live);
        self.attachment_callbacks.removed(still_live);
        self.command_callbacks.removed(still_live);
        self.tree_callbacks.removed(still_live);
        self.disclosure_callbacks.removed(still_live);
        self.data_table_column_handlers
            .callbacks
            .retain(|node, _| still_live(node));
        self.data_table_row_header_handlers
            .callbacks
            .retain(|node, _| still_live(node));
        self.data_table_interaction_handlers
            .callbacks
            .retain(|node, _| still_live(node));
        self.data_table_selection_handlers
            .callbacks
            .retain(|node, _| still_live(node));
        // Native removal also removes descendants. Check the generation of
        // every tracked table so a recycled slot cannot inherit a capacity.
        self.data_table_capacities
            .retain(|node, _| *node != raw && read_data_table_state(app, *node).is_ok());
        self.legacy_radio_nodes.retain(|node, _| {
            let mut required = 0;
            let status =
                unsafe { cui_bridge_get_text(app, *node, std::ptr::null_mut(), 0, &mut required) };
            status == 0 || status == 5
        });
        self.button_groups.removed(app, raw);
        self.slider_removed(raw);
        if let Some(state) = &mut self.time_localized {
            let app = self.raw;
            state.callbacks.retain(|node, _| {
                let mut required = 0;
                let status = unsafe {
                    cui_bridge_get_text(app, *node, std::ptr::null_mut(), 0, &mut required)
                };
                status == 0 || status == 5
            });
        }
        Ok(())
    }
    pub fn text(&mut self, n: Node, value: &str) -> Result<&mut Self> {
        let n = self.valid(n)?;
        let t = string(value)?;
        check(unsafe { cui_bridge_set_text(self.raw, n, t.as_ptr()) })?;
        Ok(self)
    }
    pub fn gap_px(&mut self, n: Node, g: f32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_gap(self.raw, n, g) })?;
        Ok(self)
    }
    pub fn gap_units(&mut self, n: Node, g: f32) -> Result<&mut Self> {
        self.gap_px(n, g * 4.)
    }
    pub fn variant(&mut self, n: Node, v: Variant) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_button_variant(self.raw, n, v as u32) })?;
        Ok(self)
    }
    pub fn size(&mut self, n: Node, v: Size) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_button_size(self.raw, n, v as u32) })?;
        Ok(self)
    }
    /// Shared scale for Button, Avatar and Stepper; other kinds return an error.
    pub fn stepper_visual(
        &mut self,
        n: Node,
        enabled: bool,
        vertical: bool,
        density: StepperDensity,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe {
            cui_bridge_set_stepper_visual(
                self.raw,
                n,
                enabled as u32,
                vertical as u32,
                density as u32,
            )
        })?;
        Ok(self)
    }
    pub fn design_size(&mut self, n: Node, v: DesignSize) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_design_size(self.raw, n, v as u32) })?;
        Ok(self)
    }
    pub fn identity_colors(
        &mut self,
        n: Node,
        enabled: bool,
        hue: Option<u8>,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        if hue.is_some_and(|h| h > 11) {
            return Err(Error(3));
        }
        check(unsafe {
            cui_bridge_set_avatar_identity(
                self.raw,
                n,
                enabled as u32,
                hue.is_some() as u32,
                hue.unwrap_or(0) as u32,
            )
        })?;
        Ok(self)
    }
    pub fn anonymous_icon(&mut self, n: Node, enabled: bool, name: &str) -> Result<&mut Self> {
        let n = self.valid(n)?;
        let name = string(name)?;
        check(unsafe {
            cui_bridge_set_avatar_placeholder(self.raw, n, enabled as u32, name.as_ptr())
        })?;
        Ok(self)
    }
    pub fn rounding(&mut self, n: Node, v: Rounding) -> Result<&mut Self> {
        let n = self.valid(n)?;
        let (k, r) = match v {
            Rounding::Theme => (0, 0.),
            Rounding::None => (1, 0.),
            Rounding::Small => (2, 0.),
            Rounding::Large => (3, 0.),
            Rounding::Custom(x) => (4, x),
        };
        check(unsafe { cui_bridge_set_button_rounding(self.raw, n, k, r) })?;
        Ok(self)
    }
    pub fn disabled(&mut self, n: Node, v: bool) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_button_disabled(self.raw, n, v as u32) })?;
        Ok(self)
    }
    pub fn hover_rgba(&mut self, n: Node, c: [u8; 4]) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_button_hover_rgba(self.raw, n, c[0], c[1], c[2], c[3]) })?;
        Ok(self)
    }
    pub fn on_click(&mut self, n: Node, mut f: impl FnMut() + 'static) -> Result<&mut Self> {
        let n = self.valid(n)?;
        self.callbacks
            .insert((n, 1), Rc::new(RefCell::new(Box::new(move |_| f()))));
        Ok(self)
    }
    pub fn checked(&mut self, n: Node, v: bool) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_checked(self.raw, n, v as u32) })?;
        Ok(self)
    }
    pub fn component_disabled(&mut self, n: Node, v: bool) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_disabled(self.raw, n, v as u32) })?;
        Ok(self)
    }
    pub fn value(&mut self, n: Node, v: f64) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_value(self.raw, n, v) })?;
        Ok(self)
    }
    pub fn range(&mut self, n: Node, min: f64, max: f64, step: f64) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_range(self.raw, n, min, max, step) })?;
        Ok(self)
    }
    pub fn is_checked(&self, n: Node) -> Result<bool> {
        let n = self.valid(n)?;
        let mut v = 0;
        check(unsafe { cui_bridge_get_checked(self.raw, n, &mut v) })?;
        Ok(v != 0)
    }
    pub fn current_value(&self, n: Node) -> Result<f64> {
        let n = self.valid(n)?;
        let mut v = 0.;
        check(unsafe { cui_bridge_get_value(self.raw, n, &mut v) })?;
        Ok(v)
    }
    pub fn on_change(&mut self, n: Node, mut f: impl FnMut() + 'static) -> Result<&mut Self> {
        self.on_change_event(n, move |_| f())
    }
    pub fn on_change_event(
        &mut self,
        n: Node,
        f: impl FnMut(&ChangeEvent) + 'static,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        self.callbacks
            .insert((n, 2), Rc::new(RefCell::new(Box::new(f))));
        Ok(self)
    }
    pub fn editable_text(&self, n: Node) -> Result<String> {
        let n = self.valid(n)?;
        let mut required = 0;
        let mut buf = vec![0u8; 4097];
        check(unsafe {
            cui_bridge_get_text(
                self.raw,
                n,
                buf.as_mut_ptr().cast(),
                buf.len() as u32,
                &mut required,
            )
        })?;
        String::from_utf8(buf[..required.saturating_sub(1) as usize].to_vec()).map_err(|_| Error(7))
    }
    pub fn text_view_format(&mut self, n: Node, format: TextViewFormat) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_text_view_format(self.raw, n, format as u32) })?;
        Ok(self)
    }
    pub fn text_view_select(&mut self, n: Node, anchor: u32, cursor: u32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_text_view_select(self.raw, n, anchor, cursor) })?;
        Ok(self)
    }
    pub fn text_view_selection(&self, n: Node) -> Result<String> {
        let n = self.valid(n)?;
        let mut required = 0;
        let mut buf = vec![0u8; 4097];
        check(unsafe {
            cui_bridge_text_view_copy_selection(
                self.raw,
                n,
                buf.as_mut_ptr().cast(),
                buf.len() as u32,
                &mut required,
            )
        })?;
        String::from_utf8(buf[..required.saturating_sub(1) as usize].to_vec()).map_err(|_| Error(7))
    }
    pub fn chart_data(&mut self, n: Node, data: &[(&str, f64)]) -> Result<&mut Self> {
        let n = self.valid(n)?;
        if data.len() > 64 {
            return Err(Error(3));
        }
        let labels: Vec<CString> = data
            .iter()
            .map(|(label, _)| string(label))
            .collect::<Result<_>>()?;
        let raw: Vec<ChartDatumRaw> = labels
            .iter()
            .zip(data.iter())
            .map(|(label, (_, value))| ChartDatumRaw {
                label_utf8: label.as_ptr(),
                value: *value,
            })
            .collect();
        check(unsafe { cui_bridge_chart_set_data(self.raw, n, raw.as_ptr(), raw.len() as u32) })?;
        Ok(self)
    }
    pub fn chart_kind(&mut self, n: Node, kind: ChartKind) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_chart_set_kind(self.raw, n, kind as u32) })?;
        Ok(self)
    }
    pub fn chart_datum(&self, n: Node, index: u32) -> Result<(String, f64)> {
        let n = self.valid(n)?;
        let mut buf = vec![0u8; 4097];
        let mut required = 0;
        let mut value = 0.;
        check(unsafe {
            cui_bridge_chart_get_datum(
                self.raw,
                n,
                index,
                buf.as_mut_ptr().cast(),
                buf.len() as u32,
                &mut required,
                &mut value,
            )
        })?;
        let label = String::from_utf8(buf[..required.saturating_sub(1) as usize].to_vec())
            .map_err(|_| Error(7))?;
        Ok((label, value))
    }
    pub fn data_table(&mut self, n: Node, headers: &[&str], rows: &[&[&str]]) -> Result<&mut Self> {
        self.set_data_table(n, headers, rows, None, None)
    }

    /// Whether the linked bridge can replace DataTable rows by key.
    pub fn supports_keyed_data_table(&self) -> bool {
        data_table_keyed_setter().is_some()
    }

    /// The usable opt-in row limit, or `None` if the linked provider lacks the
    /// capacity API. The ordinary setters accept up to 32 rows.
    pub fn data_table_max_row_capacity(&self) -> Option<u32> {
        data_table_capacity_api().and_then(DataTableCapacityApi::usable_maximum)
    }

    /// Whether the linked bridge provides the complete, compatible paging API.
    pub fn supports_data_table_paging(&self) -> bool {
        data_table_paging_api().is_some()
    }

    /// Set an opt-in threshold of 0 through 32 rows. Bind column headers first,
    /// even for an empty table. A provider without paging returns `Error(9)`.
    pub fn configure_data_table_load_more(
        &mut self,
        n: Node,
        enabled: bool,
        threshold: u32,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        if threshold > 32 {
            return Err(Error(3));
        }
        let api = data_table_paging_api().ok_or(Error(9))?;
        check(unsafe { (api.configure)(self.raw, n, u32::from(enabled), threshold) })?;
        Ok(self)
    }

    /// Consume a copied demand without dispatching callbacks. The application
    /// owns any in-flight request. The returned copy can outlive the app.
    pub fn poll_data_table_load_more(&mut self, n: Node) -> Result<Option<DataTableLoadMore>> {
        let n = self.valid(n)?;
        let api = data_table_paging_api().ok_or(Error(9))?;
        let mut raw = DataTableLoadMoreRaw::default();
        let status = unsafe { (api.poll)(self.raw, n, DATA_TABLE_PAGING_V1_SIZE, &mut raw) };
        if status == 1 {
            return Ok(None);
        }
        check(status)?;
        let capacity = self
            .data_table_capacities
            .get(&n)
            .copied()
            .unwrap_or(DATA_TABLE_DEFAULT_ROWS);
        if raw.reserved != 0
            || raw.frame == 0
            || raw.visible_begin > raw.visible_end
            || raw.visible_end > raw.row_count
            || raw.row_count >= raw.capacity
            || raw.capacity != capacity
            || (raw.row_count == 0) != (raw.last_row_key == 0)
        {
            return Err(Error(8));
        }
        Ok(Some(DataTableLoadMore {
            frame_sequence: raw.frame,
            row_count: raw.row_count,
            visible_begin: raw.visible_begin,
            visible_end: raw.visible_end,
            last_row_key: raw.last_row_key,
            capacity: raw.capacity,
        }))
    }

    /// Copy a matrix with a distinct nonzero key for each row. Replacement
    /// preserves the viewport and surviving selection and keyboard cursor.
    /// It emits no change event. Pass empty rows and keys to clear the table.
    /// An unavailable provider returns `Error(9)` and keeps the existing table.
    pub fn data_table_keyed(
        &mut self,
        n: Node,
        headers: &[&str],
        rows: &[&[&str]],
        row_keys: &[u32],
    ) -> Result<&mut Self> {
        self.set_data_table(n, headers, rows, Some(row_keys), None)
    }

    /// Replace the copied keyed matrix and capacity together. Use distinct,
    /// nonzero row keys that remain stable across updates. Pass empty rows and
    /// keys for an empty snapshot. A failed update leaves the previous matrix,
    /// selection, viewport and capacity active.
    ///
    /// The capacity must be positive and no greater than
    /// [App::data_table_max_row_capacity]. Providers without the extension
    /// return `Error(9)`.
    pub fn data_table_keyed_capacity(
        &mut self,
        n: Node,
        headers: &[&str],
        rows: &[&[&str]],
        row_keys: &[u32],
        row_capacity: u32,
    ) -> Result<&mut Self> {
        self.set_data_table(n, headers, rows, Some(row_keys), Some(row_capacity))
    }

    fn set_data_table(
        &mut self,
        n: Node,
        headers: &[&str],
        rows: &[&[&str]],
        row_keys: Option<&[u32]>,
        row_capacity: Option<u32>,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        let limit = row_capacity.unwrap_or(DATA_TABLE_DEFAULT_ROWS);
        if headers.is_empty()
            || headers.len() > 16
            || limit == 0
            || limit > DATA_TABLE_MAX_ROWS
            || rows.len() > limit as usize
            || rows.iter().any(|r| r.len() != headers.len())
            || row_keys.is_some_and(|keys| keys.len() != rows.len())
        {
            return Err(Error(3));
        }
        let setter = match (row_keys, row_capacity) {
            (Some(keys), Some(capacity)) => {
                let api = data_table_capacity_api().ok_or(Error(9))?;
                if capacity > api.usable_maximum().ok_or(Error(9))? {
                    return Err(Error(3));
                }
                if !self.data_table_capacities.contains_key(&n) {
                    self.data_table_capacities
                        .try_reserve(1)
                        .map_err(|_| Error(6))?;
                }
                DataTableSetter::Capacity(api.set, keys, capacity)
            }
            (Some(keys), None) => {
                DataTableSetter::Keyed(data_table_keyed_setter().ok_or(Error(9))?, keys)
            }
            (None, None) => DataTableSetter::Positional,
            (None, Some(_)) => return Err(Error(3)),
        };
        let count = headers.len() * (rows.len() + 1);
        let strings = headers
            .iter()
            .copied()
            .chain(rows.iter().flat_map(|r| r.iter().copied()));
        let bytes = strings.clone().try_fold(count, |bytes, text| {
            if text.len() > DATA_TABLE_TEXT_BYTES || text.as_bytes().contains(&0) {
                return Err(Error(3));
            }
            Ok(bytes + text.len())
        })?;
        let mut packed = Vec::new();
        packed.try_reserve_exact(bytes).map_err(|_| Error(6))?;
        for text in strings.clone() {
            packed.extend_from_slice(text.as_bytes());
            packed.push(0);
        }
        let mut pointers = Vec::new();
        pointers.try_reserve_exact(count).map_err(|_| Error(6))?;
        let mut offset = 0;
        for text in strings {
            pointers.push(packed[offset..].as_ptr().cast::<c_char>());
            offset += text.len() + 1;
        }
        // The packed bytes and both pointer ranges remain live until C returns.
        let header_ptrs = pointers.as_ptr();
        let cell_ptrs = if rows.is_empty() {
            std::ptr::null()
        } else {
            pointers[headers.len()..].as_ptr()
        };
        let columns = headers.len() as u32;
        let row_count = rows.len() as u32;
        check(unsafe {
            match setter {
                DataTableSetter::Capacity(set, keys, capacity) => set(
                    self.raw,
                    n,
                    header_ptrs,
                    columns,
                    cell_ptrs,
                    keys.as_ptr(),
                    row_count,
                    capacity,
                ),
                DataTableSetter::Keyed(set, keys) => set(
                    self.raw,
                    n,
                    header_ptrs,
                    columns,
                    cell_ptrs,
                    keys.as_ptr(),
                    row_count,
                ),
                DataTableSetter::Positional => cui_bridge_data_table_set(
                    self.raw,
                    n,
                    header_ptrs,
                    columns,
                    cell_ptrs,
                    row_count,
                ),
            }
        })?;
        if let Some(capacity) = row_capacity {
            self.data_table_capacities.insert(n, capacity);
        } else {
            self.data_table_capacities.remove(&n);
        }
        Ok(self)
    }
    pub fn data_table_cell(&self, n: Node, row: u32, column: u32) -> Result<String> {
        let n = self.valid(n)?;
        let mut buf = vec![0u8; 4097];
        let mut required = 0;
        check(unsafe {
            cui_bridge_data_table_get_cell(
                self.raw,
                n,
                row,
                column,
                buf.as_mut_ptr().cast(),
                buf.len() as u32,
                &mut required,
            )
        })?;
        String::from_utf8(buf[..required.saturating_sub(1) as usize].to_vec()).map_err(|_| Error(7))
    }
    pub fn data_table_state(&self, n: Node) -> Result<DataTableState> {
        read_data_table_state(self.raw, self.valid(n)?)
    }
    pub fn data_table_selection_mode(
        &mut self,
        n: Node,
        mode: DataTableSelectionMode,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_data_table_set_selection_mode(self.raw, n, mode as u32) })?;
        Ok(self)
    }
    pub fn root_padding(&mut self, n: Node, padding: f32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_root_padding(self.raw, n, padding) })?;
        Ok(self)
    }
    pub fn speech_start(&mut self, n: Node) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_speech_start(self.raw, n) })?;
        Ok(self)
    }
    pub fn speech_report(&mut self, n: Node, text: &str, final_phrase: bool) -> Result<&mut Self> {
        let n = self.valid(n)?;
        let text = string(text)?;
        check(unsafe {
            cui_bridge_speech_report(self.raw, n, text.as_ptr(), final_phrase as u32)
        })?;
        Ok(self)
    }
    pub fn speech_finish(&mut self, n: Node) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_speech_finish(self.raw, n) })?;
        Ok(self)
    }
    pub fn speech_transcript(&self, n: Node) -> Result<String> {
        let n = self.valid(n)?;
        let mut buf = vec![0u8; 4097];
        let mut length = 0;
        check(unsafe {
            cui_bridge_speech_transcript(
                self.raw,
                n,
                buf.as_mut_ptr().cast(),
                buf.len() as u32,
                &mut length,
            )
        })?;
        String::from_utf8(buf[..length as usize].to_vec()).map_err(|_| Error(7))
    }
    pub fn questionnaire_question(
        &mut self,
        question: Node,
        required: bool,
        multiple: bool,
    ) -> Result<&mut Self> {
        let question = self.valid(question)?;
        check(unsafe {
            cui_bridge_questionnaire_set_question(
                self.raw,
                question,
                required as u32,
                multiple as u32,
            )
        })?;
        Ok(self)
    }
    pub fn questionnaire_state(&self, form: Node) -> Result<QuestionnaireState> {
        let form = self.valid(form)?;
        let mut current = RawNode::default();
        let mut complete = 0;
        check(unsafe {
            cui_bridge_questionnaire_get_state(self.raw, form, &mut current, &mut complete)
        })?;
        Ok(QuestionnaireState {
            current: (current.slot != 0).then_some(Node {
                raw: current,
                app_id: self.id,
            }),
            complete: complete != 0,
        })
    }
    pub fn questionnaire_choice_selected(&self, choice: Node) -> Result<bool> {
        let choice = self.valid(choice)?;
        let mut selected = 0;
        check(unsafe {
            cui_bridge_questionnaire_choice_selected(self.raw, choice, &mut selected)
        })?;
        Ok(selected != 0)
    }
    pub fn questionnaire_next(&mut self, form: Node) -> Result<&mut Self> {
        let form = self.valid(form)?;
        check(unsafe { cui_bridge_questionnaire_next(self.raw, form) })?;
        Ok(self)
    }
    pub fn questionnaire_previous(&mut self, form: Node) -> Result<&mut Self> {
        let form = self.valid(form)?;
        check(unsafe { cui_bridge_questionnaire_previous(self.raw, form) })?;
        Ok(self)
    }
    pub fn questionnaire_submit(&mut self, form: Node) -> Result<&mut Self> {
        let form = self.valid(form)?;
        check(unsafe { cui_bridge_questionnaire_submit(self.raw, form) })?;
        Ok(self)
    }
    pub fn dock_activate(&mut self, dock: Node, panel: Node) -> Result<&mut Self> {
        let dock = self.valid(dock)?;
        let panel = self.valid(panel)?;
        check(unsafe { cui_bridge_dock_activate(self.raw, dock, panel) })?;
        Ok(self)
    }
    pub fn dock_move_split(
        &mut self,
        dock: Node,
        panel: Node,
        reference: Node,
        axis: DockAxis,
        ratio: f64,
        before: bool,
    ) -> Result<&mut Self> {
        let dock = self.valid(dock)?;
        let panel = self.valid(panel)?;
        let reference = self.valid(reference)?;
        check(unsafe {
            cui_bridge_dock_move_split(
                self.raw,
                dock,
                panel,
                reference,
                axis as u32,
                ratio,
                before as u32,
            )
        })?;
        Ok(self)
    }
    pub fn dock_active(&self, dock: Node) -> Result<Option<Node>> {
        let dock = self.valid(dock)?;
        let mut out = RawNode::default();
        check(unsafe { cui_bridge_dock_get_active(self.raw, dock, &mut out) })?;
        Ok((out.slot != 0).then_some(Node {
            raw: out,
            app_id: self.id,
        }))
    }
    pub fn dock_panel_bounds(&self, dock: Node, panel: Node) -> Result<Rect> {
        let dock = self.valid(dock)?;
        let panel = self.valid(panel)?;
        let mut out = Rect::default();
        check(unsafe { cui_bridge_dock_panel_bounds(self.raw, dock, panel, &mut out) })?;
        Ok(out)
    }
    pub fn dock_serialize(&self, dock: Node) -> Result<String> {
        let dock = self.valid(dock)?;
        let mut buf = vec![0u8; 65537];
        let mut required = 0;
        check(unsafe {
            cui_bridge_dock_serialize(
                self.raw,
                dock,
                buf.as_mut_ptr().cast(),
                buf.len() as u32,
                &mut required,
            )
        })?;
        String::from_utf8(buf[..required.saturating_sub(1) as usize].to_vec()).map_err(|_| Error(7))
    }
    pub fn settings_query(&mut self, settings: Node, query: &str) -> Result<&mut Self> {
        let settings = self.valid(settings)?;
        let query = string(query)?;
        check(unsafe { cui_bridge_settings_set_query(self.raw, settings, query.as_ptr()) })?;
        Ok(self)
    }
    pub fn settings_page(&self, settings: Node) -> Result<Option<Node>> {
        let settings = self.valid(settings)?;
        let mut out = RawNode::default();
        check(unsafe { cui_bridge_settings_get_page(self.raw, settings, &mut out) })?;
        Ok((out.slot != 0).then_some(Node {
            raw: out,
            app_id: self.id,
        }))
    }
    pub fn settings_set_page(&mut self, settings: Node, page: Node) -> Result<&mut Self> {
        let settings = self.valid(settings)?;
        let page = self.valid(page)?;
        check(unsafe { cui_bridge_settings_set_page(self.raw, settings, page) })?;
        Ok(self)
    }
    pub fn settings_reset_page(&mut self, settings: Node, page: Node) -> Result<&mut Self> {
        let settings = self.valid(settings)?;
        let page = self.valid(page)?;
        check(unsafe { cui_bridge_settings_reset_page(self.raw, settings, page) })?;
        Ok(self)
    }
    pub fn settings_field_bounds(&self, settings: Node, field: Node) -> Result<Rect> {
        let settings = self.valid(settings)?;
        let field = self.valid(field)?;
        let mut out = Rect::default();
        check(unsafe { cui_bridge_settings_field_bounds(self.raw, settings, field, &mut out) })?;
        Ok(out)
    }
    pub fn data_table_cell_bounds(&self, n: Node, row: u32, column: u32) -> Result<Rect> {
        let n = self.valid(n)?;
        let mut out = Rect::default();
        check(unsafe { cui_bridge_data_table_cell_bounds(self.raw, n, row, column, &mut out) })?;
        Ok(out)
    }
    pub fn data_table_header_bounds(&self, n: Node, column: u32) -> Result<Rect> {
        let n = self.valid(n)?;
        let mut out = Rect::default();
        check(unsafe { cui_bridge_data_table_header_bounds(self.raw, n, column, &mut out) })?;
        Ok(out)
    }
    pub fn plot_points(&mut self, n: Node, points: &[PlotPoint]) -> Result<&mut Self> {
        let n = self.valid(n)?;
        if points.len() > 256 {
            return Err(Error(3));
        }
        check(unsafe {
            cui_bridge_plot_set_points(self.raw, n, points.as_ptr(), points.len() as u32)
        })?;
        Ok(self)
    }
    pub fn plot_point(&self, n: Node, index: u32) -> Result<PlotPoint> {
        let n = self.valid(n)?;
        let mut out = PlotPoint::default();
        check(unsafe { cui_bridge_plot_get_point(self.raw, n, index, &mut out) })?;
        Ok(out)
    }
    pub fn date(&mut self, n: Node, value: Date) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_date(self.raw, n, value) })?;
        Ok(self)
    }
    pub fn current_date(&self, n: Node) -> Result<Date> {
        let n = self.valid(n)?;
        let mut value = Date::default();
        check(unsafe { cui_bridge_get_date(self.raw, n, &mut value) })?;
        Ok(value)
    }
    pub fn calendar_day_bounds(&self, n: Node, day: Date) -> Result<Rect> {
        let n = self.valid(n)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_calendar_day_bounds(self.raw, n, day, &mut r) })?;
        Ok(r)
    }
    pub fn color_rgba(&mut self, n: Node, color: u32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_color_rgba(self.raw, n, color) })?;
        Ok(self)
    }
    pub fn current_color_rgba(&self, n: Node) -> Result<u32> {
        let n = self.valid(n)?;
        let mut color = 0;
        check(unsafe { cui_bridge_get_color_rgba(self.raw, n, &mut color) })?;
        Ok(color)
    }
    pub fn color_part_bounds(&self, n: Node, part: u32) -> Result<Rect> {
        let n = self.valid(n)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_color_part_bounds(self.raw, n, part, &mut r) })?;
        Ok(r)
    }
    pub fn time(&mut self, n: Node, value: Time) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_time(self.raw, n, value) })?;
        Ok(self)
    }
    pub fn current_time(&self, n: Node) -> Result<Time> {
        let n = self.valid(n)?;
        let mut value = Time::default();
        check(unsafe { cui_bridge_get_time(self.raw, n, &mut value) })?;
        Ok(value)
    }
    pub fn image_rgba(
        &mut self,
        n: Node,
        pixels: &[u8],
        width: u32,
        height: u32,
        stride: u32,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        let count = u32::try_from(pixels.len()).map_err(|_| Error(3))?;
        check(unsafe {
            cui_bridge_set_image_rgba(self.raw, n, pixels.as_ptr(), width, height, stride, count)
        })?;
        Ok(self)
    }
    pub fn attachment_status(&mut self, n: Node, status: AttachmentStatus) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_attachment_status(self.raw, n, status as u32) })?;
        Ok(self)
    }
    pub fn scroll_extent(&mut self, n: Node, width: f32, height: f32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_scroll_extent(self.raw, n, width, height) })?;
        Ok(self)
    }
    pub fn scroll(&mut self, x: f32, y: f32, dx: f32, dy: f32) -> Result<()> {
        check(unsafe { cui_bridge_queue_scroll(self.raw, x, y, dx, dy) })
    }
    pub fn total(&mut self, n: Node, total: u32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_total(self.raw, n, total) })?;
        Ok(self)
    }
    pub fn step_status(&mut self, n: Node, status: u32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_step_status(self.raw, n, status) })?;
        Ok(self)
    }
    pub fn numeric_part_bounds(&self, n: Node, part: u32) -> Result<Rect> {
        let n = self.valid(n)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_numeric_part_bounds(self.raw, n, part, &mut r) })?;
        Ok(r)
    }
    pub fn visual_size(&mut self, n: Node, width: f32, height: f32) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_visual_size(self.raw, n, width, height) })?;
        Ok(self)
    }
    pub fn detail_text(&mut self, n: Node, text: &str) -> Result<&mut Self> {
        let n = self.valid(n)?;
        let text = string(text)?;
        check(unsafe { cui_bridge_set_detail_text(self.raw, n, text.as_ptr()) })?;
        Ok(self)
    }
    pub fn open(&mut self, n: Node, open: bool) -> Result<&mut Self> {
        let n = self.valid(n)?;
        check(unsafe { cui_bridge_set_open(self.raw, n, open as u32) })?;
        Ok(self)
    }
    pub fn is_open(&self, n: Node) -> Result<bool> {
        let n = self.valid(n)?;
        let mut open = 0;
        check(unsafe { cui_bridge_get_open(self.raw, n, &mut open) })?;
        Ok(open != 0)
    }
    pub fn anchor(&mut self, surface: Node, anchor: Node) -> Result<&mut Self> {
        let surface = self.valid(surface)?;
        let anchor = self.valid(anchor)?;
        check(unsafe { cui_bridge_set_anchor(self.raw, surface, anchor) })?;
        Ok(self)
    }
    pub fn on_close_event(
        &mut self,
        n: Node,
        f: impl FnMut(&ChangeEvent) + 'static,
    ) -> Result<&mut Self> {
        let n = self.valid(n)?;
        self.callbacks
            .insert((n, 3), Rc::new(RefCell::new(Box::new(f))));
        Ok(self)
    }
    pub fn select(&mut self, group: Node, item: Node) -> Result<&mut Self> {
        let group = self.valid(group)?;
        let item = self.valid(item)?;
        check(unsafe { cui_bridge_set_selected(self.raw, group, item) })?;
        Ok(self)
    }
    pub fn selected(&self, group: Node) -> Result<Option<Node>> {
        let group = self.valid(group)?;
        let mut item = RawNode::default();
        check(unsafe { cui_bridge_get_selected(self.raw, group, &mut item) })?;
        Ok((item.slot != 0).then_some(Node {
            raw: item,
            app_id: self.id,
        }))
    }
    pub fn queue_text(&mut self, text: &str) -> Result<()> {
        let text = string(text)?;
        check(unsafe { cui_bridge_queue_text(self.raw, text.as_ptr()) })
    }
    pub fn pointer(&mut self, p: Phase, x: f32, y: f32) -> Result<()> {
        check(unsafe { cui_bridge_queue_pointer(self.raw, p as u32, x, y) })
    }
    pub fn key(&mut self, down: bool, k: Key, modifiers: u32, repeat: bool) -> Result<()> {
        self.queue_key_code(down, k as u32, modifiers, repeat)
    }
    fn queue_key_code(&mut self, down: bool, key: u32, modifiers: u32, repeat: bool) -> Result<()> {
        check(unsafe {
            cui_bridge_queue_key(
                self.raw,
                if down { 0 } else { 1 },
                key,
                modifiers,
                repeat as u32,
            )
        })
    }
    pub fn step(&mut self, dt: f32) -> Result<()> {
        if self.running || self.slider_dispatching() || self.time_dispatching() {
            return Err(Error(8));
        }
        check(unsafe { cui_bridge_step(self.raw, dt) })
    }
    /// Manually drain the same queue as dispatch. No callbacks run, and returned
    /// strings/identities are owned snapshots. Old libraries return Error(9).
    pub fn poll_notification_v1(&mut self) -> Result<Option<NotificationV1>> {
        let poll = checked_notification_poll_v1()?;
        let mut raw: NotificationRawV1 = unsafe { std::mem::zeroed() };
        let text = read_notification_text_v1(|text| {
            let mut required = 0;
            let status = unsafe {
                poll(
                    self.raw,
                    std::mem::size_of::<NotificationRawV1>() as u32,
                    &mut raw,
                    text.as_mut_ptr().cast(),
                    text.len() as u32,
                    &mut required,
                )
            };
            (status, required)
        })?;
        let Some(text) = text else {
            return Ok(None);
        };
        if raw.struct_size as usize != std::mem::size_of::<NotificationRawV1>()
            || raw.schema_version != 1
            || raw.flags & !1 != 0
            || raw.text_length as usize >= text.len()
            || text[raw.text_length as usize] != 0
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let text =
            String::from_utf8(text[..raw.text_length as usize].to_vec()).map_err(|_| Error(7))?;
        self.decode_notification_v1(raw, text).map(Some)
    }
    fn decode_notification_v1(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<NotificationV1> {
        let old = raw.legacy;
        let meta = MetadataV1 {
            handle: raw.node.into(),
            node: (raw.node.slot != 0).then_some(Node {
                raw: raw.node,
                app_id: self.id,
            }),
            node_kind: raw.node_kind,
            frame: raw.frame,
            has_frame: raw.flags & 1 != 0,
            legacy: LegacySnapshotV1 {
                kind: old.kind,
                handle: old.node.into(),
                frame: old.frame,
                checked_raw: old.checked,
                value: old.value,
                text,
                selected_handle: old.selected.into(),
            },
        };
        match raw.payload_kind {
            0 if raw.kind == 1 => Ok(NotificationV1::Activation(meta)),
            1 if raw.kind == 2 => {
                let value = unsafe { raw.payload.boolean };
                if value > 1 {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                Ok(NotificationV1::BooleanChange(meta, value != 0))
            }
            5 if raw.kind == 2 => {
                let t = unsafe { raw.payload.table };
                Ok(NotificationV1::TableChange(
                    meta,
                    TableChangeV1 {
                        reason: t.reason,
                        row: t.row,
                        column: t.column,
                        sort_column: t.sort_column,
                        sort_direction: t.sort_direction,
                    },
                ))
            }
            6 if raw.kind == 3 => {
                let result = match unsafe { raw.payload.surface } {
                    1 => SurfaceResultV1::Accepted,
                    2 => SurfaceResultV1::Cancelled,
                    3 => SurfaceResultV1::Closed,
                    _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
                };
                Ok(NotificationV1::SurfaceClose(meta, result))
            }
            7 => Ok(NotificationV1::Legacy(meta)),
            _ => Err(NOTIFICATION_PROTOCOL_ERROR),
        }
    }
    /// Opt-in manual owning values on the same queue; no fallback drain or callbacks.
    /// Static builds pair with their bundled bridge; dynamic exports are optional.
    pub fn poll_value_notification_v1(&mut self) -> Result<Option<ValueNotificationV1>> {
        let Some((raw, text)) = self.read_value_notification_v1(0)? else {
            return Ok(None);
        };
        self.decode_value_notification_v1(raw, text).map(Some)
    }

    /// Poll the shared queue with typed Attachment actions enabled. Requires
    /// the optional action producer. Polling never invokes an action handler.
    pub fn poll_component_notification_v1(&mut self) -> Result<Option<ComponentNotificationV1>> {
        let Some((raw, text)) = self.read_value_notification_v1(attachment::ACTION_MASK_V1)? else {
            return Ok(None);
        };
        if raw.payload_kind == attachment::ACTION_PAYLOAD_V1 {
            let action = self.decode_attachment_action(raw, text)?;
            return Ok(Some(ComponentNotificationV1::AttachmentAction(action)));
        }
        self.decode_value_notification_v1(raw, text)
            .map(ComponentNotificationV1::Value)
            .map(Some)
    }

    fn read_value_notification_v1(
        &self,
        required: u32,
    ) -> Result<Option<(NotificationRawV1, String)>> {
        self.read_value_notification_categories_v1(required, 0)
    }

    fn read_value_notification_categories_v1(
        &self,
        required: u32,
        optional: u32,
    ) -> Result<Option<(NotificationRawV1, String)>> {
        let (categories, poll) = checked_value_notification_functions_v1()?;
        if required == attachment::ACTION_MASK_V1 && !attachment::action_setter_available() {
            return Err(Error::ATTACHMENT_ACTIONS_UNAVAILABLE);
        }
        let enabled = categories & (28 | required | optional);
        if enabled == 0 || enabled & required != required {
            return Err(Error(9));
        }
        self.read_value_notification_with_mask_v1(poll, enabled, true)
    }

    fn read_value_notification_with_mask_v1(
        &self,
        poll: ValueNotificationPollV1,
        enabled: u32,
        allow_large_text: bool,
    ) -> Result<Option<(NotificationRawV1, String)>> {
        let mut required_copy = 0;
        let mut raw: NotificationRawV1 = unsafe { std::mem::zeroed() };
        let mut read = |text: &mut [u8]| {
            let mut required = 0;
            let status = unsafe {
                poll(
                    self.raw,
                    std::mem::size_of::<NotificationRawV1>() as u32,
                    enabled,
                    &mut raw,
                    text.as_mut_ptr().cast(),
                    text.len() as u32,
                    &mut required,
                )
            };
            required_copy = required;
            (status, required)
        };
        let text = if allow_large_text {
            let Some(text) = read_notification_text_v1(read)? else {
                return Ok(None);
            };
            text
        } else {
            let mut text = vec![0; 4097];
            let (status, _) = read(&mut text);
            if status == 1 {
                return Ok(None);
            }
            check(status)?;
            text
        };
        let text = decode_value_notification_text_v1(&raw, text, required_copy, enabled)?;
        Ok(Some((raw, text)))
    }
    fn value_metadata_v1(&self, raw: NotificationRawV1, text: String) -> MetadataV1 {
        let old = raw.legacy;
        MetadataV1 {
            handle: raw.node.into(),
            node: self.value_notification_node_v1(raw.node),
            node_kind: raw.node_kind,
            frame: raw.frame,
            has_frame: raw.flags & 1 != 0,
            legacy: LegacySnapshotV1 {
                kind: old.kind,
                handle: old.node.into(),
                frame: old.frame,
                checked_raw: old.checked,
                value: old.value,
                text,
                selected_handle: old.selected.into(),
            },
        }
    }
    fn decode_value_notification_v1(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<ValueNotificationV1> {
        let meta = self.value_metadata_v1(raw, text);
        match raw.payload_kind {
            0 if raw.kind == 1 => Ok(ValueNotificationV1::Activation(meta)),
            1 if raw.kind == 2 => {
                let value = unsafe { raw.payload.boolean };
                if value > 1 {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                Ok(ValueNotificationV1::BooleanChange(meta, value != 0))
            }
            scalar_callbacks::PAYLOAD_V1 => Ok(ValueNotificationV1::ScalarChange(
                meta,
                scalar_callbacks::notification_value(&raw)?,
            )),
            text_callbacks::PAYLOAD_V1 if raw.kind == 2 => {
                let value = meta.legacy.text.clone();
                Ok(ValueNotificationV1::TextChange(meta, value))
            }
            selection_callbacks::PAYLOAD_V1 => {
                let selected = selection_callbacks::selected_handle(&raw)?;
                let value = SelectionChangeV1 {
                    handle: selected.into(),
                    node: self.value_notification_node_v1(selected),
                };
                Ok(ValueNotificationV1::SelectionChange(meta, value))
            }
            5 if raw.kind == 2 => {
                let t = unsafe { raw.payload.table };
                if t.reason != 1 && t.reason != 2 {
                    return Err(NOTIFICATION_PROTOCOL_ERROR);
                }
                Ok(ValueNotificationV1::TableChange(
                    meta,
                    TableChangeV1 {
                        reason: t.reason,
                        row: t.row,
                        column: t.column,
                        sort_column: t.sort_column,
                        sort_direction: t.sort_direction,
                    },
                ))
            }
            6 if raw.kind == 3 => {
                let result = match unsafe { raw.payload.surface } {
                    1 => SurfaceResultV1::Accepted,
                    2 => SurfaceResultV1::Cancelled,
                    3 => SurfaceResultV1::Closed,
                    _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
                };
                Ok(ValueNotificationV1::SurfaceClose(meta, result))
            }
            7 => Ok(ValueNotificationV1::Legacy(meta)),
            _ => Err(NOTIFICATION_PROTOCOL_ERROR),
        }
    }
    // The existing text getter validates full identity without consuming input or allocating.
    // Every allowlisted origin/selection has a text-bearing bridge kind.
    fn value_notification_node_v1(&self, raw: RawNode) -> Option<Node> {
        if raw.slot == 0 || raw.generation == 0 {
            return None;
        }
        let mut required = 0;
        let status =
            unsafe { cui_bridge_get_text(self.raw, raw, std::ptr::null_mut(), 0, &mut required) };
        (status == 0 || status == 5).then_some(Node {
            raw,
            app_id: self.id,
        })
    }
    fn read_legacy_event(&self) -> Result<Option<(EventEx, String)>> {
        let mut event = EventEx::default();
        let mut required = 0;
        let mut text = vec![0u8; 4097];
        let status = unsafe {
            cui_bridge_poll_event_ex(
                self.raw,
                &mut event,
                text.as_mut_ptr().cast(),
                text.len() as u32,
                &mut required,
            )
        };
        if status == 1 {
            return Ok(None);
        }
        check(status)?;
        text.truncate(event.text_length as usize);
        Ok(Some((
            event,
            String::from_utf8(text).map_err(|_| Error(7))?,
        )))
    }
    pub fn dispatch(&mut self) -> Result<usize> {
        if self.slider_dispatching() || self.time_dispatching() {
            return Err(Error(8));
        }
        let dialog_mask = self.dialog_callbacks.mask();
        let combobox_poll = self.combobox_callbacks.dispatch_poll();
        let scalar_poll = self.scalar_callbacks.dispatch_poll();
        let text_poll = self.text_callbacks.dispatch_poll();
        let selection_poll = self.selection_callbacks.dispatch_poll();
        let disclosure_poll = self.disclosure_callbacks.dispatch_poll();
        let table_column_poll = self.data_table_column_handlers.poll;
        let table_row_header_poll = self.data_table_row_header_handlers.poll;
        let data_table_poll = self.data_table_interaction_handlers.poll;
        let applied_values = scalar_poll
            .or(text_poll)
            .or(selection_poll)
            .or(disclosure_poll)
            .or(data_table_poll)
            .or(table_column_poll)
            .or(table_row_header_poll)
            .map(|poll| {
                let mask = scalar_poll.map_or(0, |_| scalar_callbacks::CATEGORY_V1)
                    | text_poll.map_or(0, |_| text_callbacks::CATEGORY_V1)
                    | selection_poll.map_or(0, |_| selection_callbacks::CATEGORY_V1)
                    | disclosure_poll.map_or(0, |_| disclosure::CATEGORY_V1)
                    | data_table_poll.map_or(0, |_| data_table_interactions::CATEGORY_V1)
                    | table_column_poll.map_or(0, |_| data_table_columns::CATEGORY_V1)
                    | table_row_header_poll.map_or(0, |_| data_table_row_headers::CATEGORY_V1);
                (poll, mask)
            });
        let picker_poll = self.picker_callbacks.dispatch_poll();
        let menu_poll = self.menu_callbacks.dispatch_poll();
        let attachment_poll = self.attachment_callbacks.dispatch_poll();
        let command_poll = self.command_callbacks.dispatch_poll();
        let tree_poll = self.tree_callbacks.dispatch_poll();
        let mut count = 0;
        loop {
            let event = self.next_retained_event(
                dialog_mask,
                combobox_poll,
                applied_values,
                picker_poll,
                menu_poll,
                attachment_poll,
                command_poll,
                tree_poll,
            )?;
            let (e, text) = match event {
                Some(button_group::DispatchEvent::Legacy(event, text)) => (event, text),
                Some(button_group::DispatchEvent::Submit(node, submit)) => {
                    if let Some(handler) = self.input_submit.callbacks.get_mut(&node) {
                        handler(&submit);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::DialogAction(node, action)) => {
                    if let Some(handler) = self.dialog_callbacks.actions.get_mut(&node) {
                        handler(&action);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::DialogClose(node, close)) => {
                    if let Some(handler) = self.dialog_callbacks.closes.get_mut(&node) {
                        handler(&close);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::ComboBoxChange(node, change)) => {
                    if let Some(handler) = self.combobox_callbacks.callbacks.get_mut(&node) {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::BooleanChange(node, change)) => {
                    if let Some(handler) = self.boolean_callbacks.callbacks.get_mut(&node) {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::ScalarChange(node, change)) => {
                    if let Some(handler) = self.scalar_callbacks.callbacks.get_mut(&node) {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::TextChange(node, change)) => {
                    if let Some(handler) = self.text_callbacks.callbacks.get_mut(&node) {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::SelectionChange(node, change)) => {
                    if let Some(handler) = self.selection_callbacks.callbacks.get_mut(&node) {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::PickerChange(node, change)) => {
                    count += usize::from(self.picker_callbacks.dispatch(node, change));
                    continue;
                }
                Some(button_group::DispatchEvent::MenuCommand(node, command)) => {
                    if let Some(handler) = self.menu_callbacks.callbacks.get_mut(&node) {
                        handler(&command);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::AttachmentAction(node, action)) => {
                    if let Some(handler) = self.attachment_callbacks.callbacks.get_mut(&node) {
                        handler(&action);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::Command(owner, command)) => {
                    count += usize::from(self.command_callbacks.dispatch(owner, &command));
                    continue;
                }
                Some(button_group::DispatchEvent::TreeChange(owner, change)) => {
                    if let Some(handler) = self.tree_callbacks.changes.get_mut(&owner) {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::TreeActivation(owner, activation)) => {
                    if let Some(handler) = self.tree_callbacks.activations.get_mut(&owner) {
                        handler(&activation);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::DisclosureChange(owner, change)) => {
                    if let Some(handler) = self.disclosure_callbacks.callbacks.get_mut(&owner) {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::DataTableRowHeader(table, header)) => {
                    if let Some(handler) =
                        self.data_table_row_header_handlers.callbacks.get_mut(&table)
                    {
                        handler(&header);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::DataTableColumn(table, column)) => {
                    if let Some(handler) = self.data_table_column_handlers.callbacks.get_mut(&table) {
                        handler(&column);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::DataTableInteraction(table, interaction)) => {
                    if let Some(handler) = self
                        .data_table_interaction_handlers
                        .callbacks
                        .get_mut(&table)
                    {
                        handler(&interaction);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::DataTableSelectionSet(table, change)) => {
                    if let Some(handler) = self
                        .data_table_selection_handlers
                        .callbacks
                        .get_mut(&table)
                    {
                        handler(&change);
                        count += 1;
                    }
                    continue;
                }
                Some(button_group::DispatchEvent::Group(node, change)) => {
                    self.dispatch_button_group_change(node, &change);
                    count += 1;
                    continue;
                }
                None => break,
            };
            let payload = ChangeEvent {
                node: Node {
                    raw: e.node,
                    app_id: self.id,
                },
                frame: e.frame,
                checked: e.checked != 0,
                checked_raw: e.checked,
                value: e.value,
                text,
                selected: (e.selected.slot != 0).then_some(Node {
                    raw: e.selected,
                    app_id: self.id,
                }),
            };
            if let Some(cb) = self.callbacks.get(&(e.node, e.kind)).cloned() {
                (cb.borrow_mut())(&payload);
                count += 1;
            }
        }
        Ok(count + self.dispatch_slider_requests()? + self.dispatch_time_field_changes()?)
    }
    /// Own the native event loop, including live resize. Panics from callbacks
    /// resume only after the native runner has returned and released its host.
    pub fn run(&mut self) -> Result<()> {
        self.run_with(|_| Ok(()))
    }
    /// Optional after-frame hook for app updates or requesting close.
    pub fn run_with(&mut self, mut after_frame: impl FnMut(&mut App) -> Result<()>) -> Result<()> {
        if self.running || self.slider_dispatching() || self.time_dispatching() {
            return Err(Error(8));
        }
        let runner = native_runner().ok_or(Error(9))?;
        let mut context = RunContext {
            after_frame: &mut after_frame,
            app: self as *mut App,
            error: None,
            panic: None,
        };
        self.running = true;
        let status = unsafe {
            runner(
                self.raw,
                run_after_frame,
                (&mut context as *mut RunContext).cast(),
            )
        };
        self.running = false;
        if let Some(payload) = context.panic {
            std::panic::resume_unwind(payload);
        }
        if let Some(error) = context.error {
            return Err(error);
        }
        if status == 2 {
            Ok(())
        } else {
            check(status)
        }
    }
    pub fn frame(&mut self, dt: f32) -> Result<usize> {
        self.step(dt)?;
        self.dispatch()
    }
    pub fn bounds(&self, n: Node) -> Result<Rect> {
        let n = self.valid(n)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_node_bounds(self.raw, n, &mut r) })?;
        Ok(r)
    }
    pub fn dropdown_part_bounds(&self, n: Node, menu_part: bool) -> Result<Rect> {
        let n = self.valid(n)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_dropdown_part_bounds(self.raw, n, menu_part as u32, &mut r) })?;
        Ok(r)
    }
    pub fn resizable_handle_bounds(&self, group: Node, preceding_item: Node) -> Result<Rect> {
        let group = self.valid(group)?;
        let item = self.valid(preceding_item)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_resizable_handle_bounds(self.raw, group, item, &mut r) })?;
        Ok(r)
    }
    pub fn command_item_bounds(&self, command: Node, item: Node) -> Result<Rect> {
        let command = self.valid(command)?;
        let item = self.valid(item)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_command_item_bounds(self.raw, command, item, &mut r) })?;
        Ok(r)
    }
    pub fn virtual_list_item_bounds(&self, list: Node, item: Node) -> Result<Rect> {
        let list = self.valid(list)?;
        let item = self.valid(item)?;
        let mut r = Rect::default();
        check(unsafe { cui_bridge_virtual_list_item_bounds(self.raw, list, item, &mut r) })?;
        Ok(r)
    }
    pub fn font_fallbacks(&mut self, paths: &[&str]) -> Result<&mut Self> {
        let count = u32::try_from(paths.len()).map_err(|_| Error(3))?;
        let owned: Vec<CString> = paths
            .iter()
            .map(|path| string(path))
            .collect::<Result<_>>()?;
        let pointers: Vec<*const c_char> = owned.iter().map(|path| path.as_ptr()).collect();
        check(unsafe { cui_bridge_set_font_fallbacks(self.raw, pointers.as_ptr(), count) })?;
        Ok(self)
    }
    pub fn close(&mut self) -> Result<()> {
        check(unsafe { cui_bridge_request_close(self.raw) })?;
        self.slider_close_requested();
        self.dialog_callbacks.actions.clear();
        self.dialog_callbacks.closes.clear();
        self.combobox_callbacks.callbacks.clear();
        self.boolean_callbacks.callbacks.clear();
        self.scalar_callbacks.callbacks.clear();
        self.text_callbacks.callbacks.clear();
        self.selection_callbacks.callbacks.clear();
        self.picker_callbacks.clear();
        self.menu_callbacks.callbacks.clear();
        self.attachment_callbacks.callbacks.clear();
        self.command_callbacks.clear();
        self.tree_callbacks.clear();
        self.disclosure_callbacks.callbacks.clear();
        self.data_table_column_handlers.callbacks.clear();
        self.data_table_row_header_handlers.callbacks.clear();
        self.data_table_interaction_handlers.callbacks.clear();
        self.data_table_selection_handlers.callbacks.clear();
        if let Some(state) = &mut self.time_localized {
            state.closing = true;
        }
        Ok(())
    }
}
/// A fluent, app-borrowed node builder. `finish` releases the mutable app borrow.
pub struct Builder<'a> {
    app: &'a mut App,
    node: Node,
}
impl App {
    pub fn build_root(&mut self, kind: Kind, key: &str) -> Result<Builder<'_>> {
        let node = self.root(kind, key)?;
        Ok(Builder { app: self, node })
    }
    pub fn build_child(&mut self, parent: Node, kind: Kind, key: &str) -> Result<Builder<'_>> {
        let node = self.child(parent, kind, key)?;
        Ok(Builder { app: self, node })
    }
}
impl<'a> Builder<'a> {
    pub fn text(self, text: &str) -> Result<Self> {
        self.app.text(self.node, text)?;
        Ok(self)
    }
    pub fn gap_px(self, gap: f32) -> Result<Self> {
        self.app.gap_px(self.node, gap)?;
        Ok(self)
    }
    pub fn gap_units(self, gap: f32) -> Result<Self> {
        self.app.gap_units(self.node, gap)?;
        Ok(self)
    }
    pub fn variant(self, v: Variant) -> Result<Self> {
        self.app.variant(self.node, v)?;
        Ok(self)
    }
    pub fn size(self, v: Size) -> Result<Self> {
        self.app.size(self.node, v)?;
        Ok(self)
    }
    pub fn stepper_visual(
        self,
        enabled: bool,
        vertical: bool,
        density: StepperDensity,
    ) -> Result<Self> {
        self.app
            .stepper_visual(self.node, enabled, vertical, density)?;
        Ok(self)
    }
    pub fn design_size(self, v: DesignSize) -> Result<Self> {
        self.app.design_size(self.node, v)?;
        Ok(self)
    }
    pub fn identity_colors(self, enabled: bool, hue: Option<u8>) -> Result<Self> {
        self.app.identity_colors(self.node, enabled, hue)?;
        Ok(self)
    }
    pub fn anonymous_icon(self, enabled: bool, name: &str) -> Result<Self> {
        self.app.anonymous_icon(self.node, enabled, name)?;
        Ok(self)
    }
    pub fn rounding(self, v: Rounding) -> Result<Self> {
        self.app.rounding(self.node, v)?;
        Ok(self)
    }
    pub fn disabled(self, v: bool) -> Result<Self> {
        self.app.component_disabled(self.node, v)?;
        Ok(self)
    }
    pub fn checked(self, v: bool) -> Result<Self> {
        self.app.checked(self.node, v)?;
        Ok(self)
    }
    pub fn value(self, v: f64) -> Result<Self> {
        self.app.value(self.node, v)?;
        Ok(self)
    }
    pub fn range(self, min: f64, max: f64, step: f64) -> Result<Self> {
        self.app.range(self.node, min, max, step)?;
        Ok(self)
    }
    pub fn hover_rgba(self, color: [u8; 4]) -> Result<Self> {
        self.app.hover_rgba(self.node, color)?;
        Ok(self)
    }
    pub fn on_click(self, f: impl FnMut() + 'static) -> Result<Self> {
        self.app.on_click(self.node, f)?;
        Ok(self)
    }
    pub fn on_change_event(self, f: impl FnMut(&ChangeEvent) + 'static) -> Result<Self> {
        self.app.on_change_event(self.node, f)?;
        Ok(self)
    }
    pub fn date(self, value: Date) -> Result<Self> {
        self.app.date(self.node, value)?;
        Ok(self)
    }
    pub fn color_rgba(self, color: u32) -> Result<Self> {
        self.app.color_rgba(self.node, color)?;
        Ok(self)
    }
    pub fn time(self, value: Time) -> Result<Self> {
        self.app.time(self.node, value)?;
        Ok(self)
    }
    pub fn image_rgba(self, pixels: &[u8], width: u32, height: u32, stride: u32) -> Result<Self> {
        self.app
            .image_rgba(self.node, pixels, width, height, stride)?;
        Ok(self)
    }
    pub fn attachment_status(self, status: AttachmentStatus) -> Result<Self> {
        self.app.attachment_status(self.node, status)?;
        Ok(self)
    }
    pub fn scroll_extent(self, width: f32, height: f32) -> Result<Self> {
        self.app.scroll_extent(self.node, width, height)?;
        Ok(self)
    }
    pub fn total(self, total: u32) -> Result<Self> {
        self.app.total(self.node, total)?;
        Ok(self)
    }
    pub fn step_status(self, status: u32) -> Result<Self> {
        self.app.step_status(self.node, status)?;
        Ok(self)
    }
    pub fn visual_size(self, width: f32, height: f32) -> Result<Self> {
        self.app.visual_size(self.node, width, height)?;
        Ok(self)
    }
    pub fn detail_text(self, text: &str) -> Result<Self> {
        self.app.detail_text(self.node, text)?;
        Ok(self)
    }
    pub fn text_view_format(self, format: TextViewFormat) -> Result<Self> {
        self.app.text_view_format(self.node, format)?;
        Ok(self)
    }
    pub fn chart_data(self, data: &[(&str, f64)]) -> Result<Self> {
        self.app.chart_data(self.node, data)?;
        Ok(self)
    }
    pub fn chart_kind(self, kind: ChartKind) -> Result<Self> {
        self.app.chart_kind(self.node, kind)?;
        Ok(self)
    }
    pub fn data_table(self, headers: &[&str], rows: &[&[&str]]) -> Result<Self> {
        self.app.data_table(self.node, headers, rows)?;
        Ok(self)
    }
    /// Set copied table data with stable row keys. Check provider support with
    /// [App::supports_keyed_data_table] before building a keyed table.
    pub fn data_table_keyed(
        self,
        headers: &[&str],
        rows: &[&[&str]],
        row_keys: &[u32],
    ) -> Result<Self> {
        self.app
            .data_table_keyed(self.node, headers, rows, row_keys)?;
        Ok(self)
    }
    /// Set the keyed snapshot and its explicit row capacity. Check
    /// [App::data_table_max_row_capacity] before opting in.
    pub fn data_table_keyed_capacity(
        self,
        headers: &[&str],
        rows: &[&[&str]],
        row_keys: &[u32],
        row_capacity: u32,
    ) -> Result<Self> {
        self.app
            .data_table_keyed_capacity(self.node, headers, rows, row_keys, row_capacity)?;
        Ok(self)
    }
    pub fn data_table_selection_mode(self, mode: DataTableSelectionMode) -> Result<Self> {
        self.app.data_table_selection_mode(self.node, mode)?;
        Ok(self)
    }
    /// Opt into paging after setting the column headers with a data setter.
    pub fn data_table_load_more(self, threshold: u32) -> Result<Self> {
        self.app
            .configure_data_table_load_more(self.node, true, threshold)?;
        Ok(self)
    }
    pub fn root_padding(self, padding: f32) -> Result<Self> {
        self.app.root_padding(self.node, padding)?;
        Ok(self)
    }
    pub fn questionnaire_question(self, required: bool, multiple: bool) -> Result<Self> {
        self.app
            .questionnaire_question(self.node, required, multiple)?;
        Ok(self)
    }
    pub fn settings_query(self, query: &str) -> Result<Self> {
        self.app.settings_query(self.node, query)?;
        Ok(self)
    }
    pub fn plot_points(self, points: &[PlotPoint]) -> Result<Self> {
        self.app.plot_points(self.node, points)?;
        Ok(self)
    }
    pub fn open(self, open: bool) -> Result<Self> {
        self.app.open(self.node, open)?;
        Ok(self)
    }
    pub fn select(self, item: Node) -> Result<Self> {
        self.app.select(self.node, item)?;
        Ok(self)
    }
    pub fn anchor(self, anchor: Node) -> Result<Self> {
        self.app.anchor(self.node, anchor)?;
        Ok(self)
    }
    pub fn on_close_event(self, f: impl FnMut(&ChangeEvent) + 'static) -> Result<Self> {
        self.app.on_close_event(self.node, f)?;
        Ok(self)
    }
    pub fn finish(self) -> Node {
        self.node
    }
}

mod part_shadows;
pub use part_shadows::{ShadowPart, ShadowTargetInfo};
