// SPDX-License-Identifier: MIT
//! Optional retained Attachment presentation, decoded previews, actions and slots.
use crate::{
    check, checked_value_notification_functions_v1, string, App, AttachmentStatus, Builder, Error,
    Kind, MetadataV1, Node, NotificationRawV1, RawNode, Result, ValueNotificationPollV1,
    NOTIFICATION_PROTOCOL_ERROR,
};
use std::{
    collections::{HashMap, HashSet},
    ffi::{c_char, c_void},
    mem, ptr,
    sync::OnceLock,
};

/// A retained container for application-authored widgets inside an Attachment.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum AttachmentSlot {
    /// Fallback content in the preview box. Images and lifecycle feedback can replace it.
    Media,
    /// Centered content above the preview, including when a decoded image is present.
    Overlay,
    /// A column following the card's title and description.
    Metadata,
    /// An action row. The preferred width in logical pixels must be in (0, 4096].
    Actions { preferred_width: f32 },
}

impl AttachmentSlot {
    fn wire(self) -> (u32, f32) {
        match self {
            Self::Media => (1, 0.),
            Self::Overlay => (2, 0.),
            Self::Metadata => (3, 0.),
            Self::Actions { preferred_width } => (4, preferred_width),
        }
    }
}

/// Metadata font weight.
#[repr(u32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum AttachmentTextWeight {
    #[default]
    Normal,
    Medium,
    Semibold,
    Bold,
}

/// Metadata style. Nonzero letter spacing needs host text support.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct AttachmentTypography {
    pub weight: AttachmentTextWeight,
    pub letter_spacing: f32,
    pub italic: bool,
    pub monospace: bool,
}

/// Optional refinement for one metadata slot. Zero font size inherits.
/// A color is 0xRRGGBBAA. Some(0) selects transparent.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct AttachmentTextStyle {
    pub font_size: f32,
    pub color_rgba: Option<u32>,
    pub typography: Option<AttachmentTypography>,
}

/// One-line ellipsis with full semantic labels. Width and named size are set
/// separately. Vertical media aspect is width/height, or zero for square.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct AttachmentOptions {
    pub vertical: bool,
    /// Reserve a preview slot, including while decoded pixels are unavailable.
    pub media: bool,
    /// During Uploading, show indeterminate feedback instead of a percentage.
    pub indeterminate: bool,
    pub media_aspect: f32,
    pub title_status: Option<AttachmentStatus>,
    pub description_status: Option<AttachmentStatus>,
    pub title: AttachmentTextStyle,
    pub description: AttachmentTextStyle,
}

#[repr(C)]
#[derive(Default)]
struct TextRaw {
    flags: u32,
    weight: u32,
    font_size: f32,
    letter_spacing: f32,
    color_rgba: u32,
    reserved: u32,
}

#[repr(C)]
struct OptionsRaw {
    struct_size: u32,
    schema_version: u32,
    flags: u32,
    reserved: u32,
    media_aspect: f32,
    title_status: u32,
    description_status: u32,
    reserved2: u32,
    title: TextRaw,
    description: TextRaw,
}

const _: () = {
    assert!(mem::size_of::<TextRaw>() == 24);
    assert!(mem::offset_of!(TextRaw, font_size) == 8);
    assert!(mem::size_of::<OptionsRaw>() == 80);
    assert!(mem::offset_of!(OptionsRaw, title) == 32);
    assert!(mem::offset_of!(OptionsRaw, description) == 56);
};

impl AttachmentTextStyle {
    fn wire(self) -> TextRaw {
        let typography = self.typography.unwrap_or_default();
        TextRaw {
            flags: u32::from(self.typography.is_some())
                | (u32::from(self.color_rgba.is_some()) << 1)
                | (u32::from(typography.italic) << 2)
                | (u32::from(typography.monospace) << 3),
            weight: typography.weight as u32,
            font_size: self.font_size,
            letter_spacing: typography.letter_spacing,
            color_rgba: self.color_rgba.unwrap_or_default(),
            reserved: 0,
        }
    }
}

impl AttachmentOptions {
    fn wire(self) -> OptionsRaw {
        OptionsRaw {
            struct_size: mem::size_of::<OptionsRaw>() as u32,
            schema_version: 1,
            flags: u32::from(self.vertical)
                | (u32::from(self.media) << 1)
                | (u32::from(self.indeterminate) << 2)
                | (u32::from(self.title_status.is_some()) << 3)
                | (u32::from(self.description_status.is_some()) << 4),
            reserved: 0,
            media_aspect: self.media_aspect,
            title_status: self.title_status.map_or(0, |v| v as u32),
            description_status: self.description_status.map_or(0, |v| v as u32),
            reserved2: 0,
            title: self.title.wire(),
            description: self.description.wire(),
        }
    }
}

/// Independently enabled actions. Default disables all three.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct AttachmentActions {
    pub open: bool,
    pub remove: bool,
    pub retry: bool,
}

impl AttachmentActions {
    pub const ALL: Self = Self {
        open: true,
        remove: true,
        retry: true,
    };

    fn wire(self) -> u32 {
        u32::from(self.open) | (u32::from(self.remove) << 1) | (u32::from(self.retry) << 2)
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AttachmentAction {
    Open,
    Remove,
    Retry,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AttachmentActionPart {
    Card,
    Remove,
    MediaRetry,
    DescriptionRetry,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AttachmentActionSource {
    Pointer,
    Keyboard,
    Accessibility,
}

/// Copied action and input evidence. An unknown or ambiguous origin has no evidence.
#[derive(Clone, Debug)]
pub struct AttachmentActionNotificationV1 {
    pub metadata: MetadataV1,
    pub action: AttachmentAction,
    pub part: Option<AttachmentActionPart>,
    pub source: Option<AttachmentActionSource>,
    /// Index in the triggering C frame, meaningful with `metadata.frame`.
    pub event_index: Option<u32>,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct ActionRawV1 {
    action: u32,
    part: u32,
    source: u32,
    flags: u32,
    event_index: u32,
}

const _: () = assert!(mem::size_of::<ActionRawV1>() == 20);
pub(crate) const ACTION_PAYLOAD_V1: u32 = 8;
pub(crate) const ACTION_MASK_V1: u32 = 1 << ACTION_PAYLOAD_V1;

type ActionHandler = Box<dyn FnMut(&AttachmentActionNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashSet<RawNode>,
    pub(super) callbacks: HashMap<RawNode, ActionHandler>,
    poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if kind == Kind::Attachment {
            self.owners.insert(node);
        }
    }

    pub(super) fn removed(&mut self, still_live: impl Fn(&RawNode) -> bool) {
        self.owners.retain(&still_live);
        self.callbacks.retain(|node, _| still_live(node));
    }

    pub(super) fn dispatch_poll(&self) -> Option<ValueNotificationPollV1> {
        self.poll.filter(|_| !self.callbacks.is_empty())
    }
}

pub(crate) fn decode_action(
    raw: NotificationRawV1,
    metadata: MetadataV1,
) -> Result<AttachmentActionNotificationV1> {
    let action_wire = unsafe { raw.payload.attachment };
    let old = raw.legacy;
    if raw.kind != 1
        || raw.node_kind != Kind::Attachment as u32
        || raw.frame == 0
        || raw.node.slot == 0
        || raw.node.generation == 0
        || raw.text_length != 0
        || old.checked != 0
        || old.selected.slot != 0
        || old.selected.generation != 0
        || old.value != f64::from(action_wire.action)
        || action_wire.flags & !6 != 0
    {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    let action = match action_wire.action {
        1 => AttachmentAction::Open,
        2 => AttachmentAction::Remove,
        4 => AttachmentAction::Retry,
        _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
    };
    let part = match (action, action_wire.part) {
        (_, 0) => None,
        (AttachmentAction::Open, 1) => Some(AttachmentActionPart::Card),
        (AttachmentAction::Remove, 2) => Some(AttachmentActionPart::Remove),
        (AttachmentAction::Retry, 3) => Some(AttachmentActionPart::MediaRetry),
        (AttachmentAction::Retry, 4) => Some(AttachmentActionPart::DescriptionRetry),
        _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
    };
    let source = match (action_wire.flags & 4 != 0, action_wire.source) {
        (false, 0) => None,
        (true, 2) => Some(AttachmentActionSource::Pointer),
        (true, 3) => Some(AttachmentActionSource::Keyboard),
        (true, 4) => Some(AttachmentActionSource::Accessibility),
        _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
    };
    let has_index = action_wire.flags & 2 != 0;
    if !has_index && action_wire.event_index != 0 {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    Ok(AttachmentActionNotificationV1 {
        metadata,
        action,
        part,
        source,
        event_index: has_index.then_some(action_wire.event_index),
    })
}

type SetActions = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;
type Configure = unsafe extern "C" fn(*mut c_void, RawNode, *const OptionsRaw) -> u32;
type Preview = unsafe extern "C" fn(*mut c_void, RawNode, *const u8, u32, u32, u32, u32) -> u32;
type CreateSlot =
    unsafe extern "C" fn(*mut c_void, RawNode, u32, *const c_char, f32, *mut RawNode) -> u32;

#[derive(Default)]
struct AttachmentApi {
    configure: Option<Configure>,
    preview: Option<Preview>,
    set_actions: Option<SetActions>,
    create_slot: Option<CreateSlot>,
}

fn api() -> &'static AttachmentApi {
    static API: OnceLock<AttachmentApi> = OnceLock::new();
    API.get_or_init(resolve)
}

#[cfg(cui_bridge_static)]
fn resolve() -> AttachmentApi {
    extern "C" {
        fn cui_bridge_attachment_set_actions_v1(app: *mut c_void, node: RawNode, mask: u32) -> u32;
        fn cui_bridge_attachment_slot_create_v1(
            app: *mut c_void,
            attachment: RawNode,
            role: u32,
            key: *const c_char,
            preferred_width: f32,
            out: *mut RawNode,
        ) -> u32;
        fn cui_bridge_attachment_configure_v1(
            app: *mut c_void,
            node: RawNode,
            options: *const OptionsRaw,
        ) -> u32;
        fn cui_bridge_attachment_set_preview_rgba_v1(
            app: *mut c_void,
            node: RawNode,
            pixels: *const u8,
            width: u32,
            height: u32,
            stride: u32,
            byte_count: u32,
        ) -> u32;
    }
    AttachmentApi {
        configure: Some(cui_bridge_attachment_configure_v1),
        preview: Some(cui_bridge_attachment_set_preview_rgba_v1),
        set_actions: Some(cui_bridge_attachment_set_actions_v1),
        create_slot: Some(cui_bridge_attachment_slot_create_v1),
    }
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn resolve() -> AttachmentApi {
    unsafe {
        let configure =
            crate::notification_symbol_v1(c"cui_bridge_attachment_configure_v1".as_ptr());
        let preview =
            crate::notification_symbol_v1(c"cui_bridge_attachment_set_preview_rgba_v1".as_ptr());
        let set_actions =
            crate::notification_symbol_v1(c"cui_bridge_attachment_set_actions_v1".as_ptr());
        let create_slot =
            crate::notification_symbol_v1(c"cui_bridge_attachment_slot_create_v1".as_ptr());
        AttachmentApi {
            create_slot: (!create_slot.is_null())
                .then(|| mem::transmute::<*mut c_void, CreateSlot>(create_slot)),
            set_actions: (!set_actions.is_null())
                .then(|| mem::transmute::<*mut c_void, SetActions>(set_actions)),
            configure: (!configure.is_null())
                .then(|| mem::transmute::<*mut c_void, Configure>(configure)),
            preview: (!preview.is_null()).then(|| mem::transmute::<*mut c_void, Preview>(preview)),
        }
    }
}

#[cfg(not(any(cui_bridge_static, unix, windows)))]
fn resolve() -> AttachmentApi {
    AttachmentApi::default()
}

pub(crate) fn action_setter_available() -> bool {
    api().set_actions.is_some()
}

fn action_poll() -> Result<ValueNotificationPollV1> {
    if !action_setter_available() {
        return Err(Error::ATTACHMENT_ACTIONS_UNAVAILABLE);
    }
    let (categories, poll) = checked_value_notification_functions_v1()?;
    if categories & ACTION_MASK_V1 == 0 {
        return Err(Error::ATTACHMENT_ACTIONS_UNAVAILABLE);
    }
    Ok(poll)
}

impl Error {
    /// The bridge lacks the requested Attachment V1 operation.
    pub const ATTACHMENT_OPTIONS_UNAVAILABLE: Self = Self(9);
    /// The bridge lacks the Attachment action producer or its V1 queue view.
    pub const ATTACHMENT_ACTIONS_UNAVAILABLE: Self = Self(9);
    /// The bridge lacks the retained Attachment slot factory.
    pub const ATTACHMENT_SLOTS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Whether the loaded bridge can create retained slot containers.
    pub fn supports_attachment_slots(&self) -> bool {
        api().create_slot.is_some()
    }

    /// Create one container of the given role under a retained Attachment.
    /// Add children with `child` or `build_child`. They keep their ordinary
    /// callbacks and handles. Removing the slot or its card removes its subtree.
    pub fn create_attachment_slot(
        &mut self,
        attachment: Node,
        slot: AttachmentSlot,
        key: &str,
    ) -> Result<Node> {
        let attachment = self.valid(attachment)?;
        let create = api()
            .create_slot
            .ok_or(Error::ATTACHMENT_SLOTS_UNAVAILABLE)?;
        let key = string(key)?;
        let (role, width) = slot.wire();
        let mut raw = RawNode::default();
        check(unsafe { create(self.raw, attachment, role, key.as_ptr(), width, &mut raw) })?;
        Ok(Node {
            raw,
            app_id: self.id,
        })
    }

    /// Create the slot and borrow the app for fluent container properties.
    pub fn build_attachment_slot(
        &mut self,
        attachment: Node,
        slot: AttachmentSlot,
        key: &str,
    ) -> Result<Builder<'_>> {
        let node = self.create_attachment_slot(attachment, slot, key)?;
        Ok(Builder { app: self, node })
    }

    /// Whether the loaded bridge supports configuring and receiving typed Attachment actions.
    pub fn supports_attachment_actions(&self) -> bool {
        action_poll().is_ok()
    }

    /// Observe accepted Open, Remove and Retry actions during dispatch after step.
    /// Enable actions separately. Manual polling invokes no handlers. The
    /// snapshot is borrowed for the call and can be cloned for later use.
    pub fn on_attachment_action(
        &mut self,
        owner: Node,
        handler: impl FnMut(&AttachmentActionNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let owner = self.check_attachment_callback_node(owner)?;
        let poll = action_poll()?;
        self.attachment_callbacks.poll = Some(poll);
        self.attachment_callbacks
            .callbacks
            .insert(owner, Box::new(handler));
        Ok(self)
    }

    /// Release the owner handler. Future dispatch uses the ordinary Click route,
    /// including for unread actions. The action mask stays in effect.
    pub fn clear_attachment_action_handler(&mut self, owner: Node) -> Result<&mut Self> {
        let owner = self.check_attachment_callback_node(owner)?;
        self.attachment_callbacks.callbacks.remove(&owner);
        Ok(self)
    }

    fn check_attachment_callback_node(&self, owner: Node) -> Result<RawNode> {
        let owner = self.check_callback_node(owner)?;
        if !self.attachment_callbacks.owners.contains(&owner) {
            return Err(Error(8));
        }
        Ok(owner)
    }

    pub(super) fn decode_attachment_action(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<AttachmentActionNotificationV1> {
        decode_action(raw, self.value_metadata_v1(raw, text))
    }

    /// Enable independent actions. The application owns file operations and lifecycle.
    pub fn set_attachment_actions(
        &mut self,
        node: Node,
        actions: AttachmentActions,
    ) -> Result<&mut Self> {
        let node = self.valid(node)?;
        if !self.supports_attachment_actions() {
            return Err(Error::ATTACHMENT_ACTIONS_UNAVAILABLE);
        }
        let set_actions = api()
            .set_actions
            .ok_or(Error::ATTACHMENT_ACTIONS_UNAVAILABLE)?;
        check(unsafe { set_actions(self.raw, node, actions.wire()) })?;
        Ok(self)
    }

    pub fn supports_attachment_options(&self) -> bool {
        api().configure.is_some()
    }

    pub fn supports_attachment_preview(&self) -> bool {
        api().preview.is_some()
    }

    /// Copy options, or restore the legacy presentation with None. Preview pixels
    /// and named size are independent. Configured labels must be single lines.
    pub fn configure_attachment(
        &mut self,
        node: Node,
        options: Option<&AttachmentOptions>,
    ) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let configure = api()
            .configure
            .ok_or(Error::ATTACHMENT_OPTIONS_UNAVAILABLE)?;
        let raw = options.copied().map(AttachmentOptions::wire);
        check(unsafe {
            configure(
                self.raw,
                node,
                raw.as_ref().map_or(ptr::null(), ptr::from_ref),
            )
        })?;
        Ok(self)
    }

    /// Copy straight RGBA8 pixels. At most 16 MiB including row padding.
    pub fn set_attachment_preview_rgba(
        &mut self,
        node: Node,
        pixels: &[u8],
        width: u32,
        height: u32,
        stride: u32,
    ) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let preview = api().preview.ok_or(Error::ATTACHMENT_OPTIONS_UNAVAILABLE)?;
        let count = u32::try_from(pixels.len()).map_err(|_| Error(3))?;
        check(unsafe {
            preview(
                self.raw,
                node,
                pixels.as_ptr(),
                width,
                height,
                stride,
                count,
            )
        })?;
        Ok(self)
    }

    /// Release the preview without changing presentation or transfer status.
    pub fn clear_attachment_preview(&mut self, node: Node) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let preview = api().preview.ok_or(Error::ATTACHMENT_OPTIONS_UNAVAILABLE)?;
        check(unsafe { preview(self.raw, node, ptr::null(), 0, 0, 0, 0) })?;
        Ok(self)
    }
}

impl Builder<'_> {
    /// Observe this Attachment's accepted actions during post-step dispatch.
    pub fn on_attachment_action(
        self,
        handler: impl FnMut(&AttachmentActionNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_attachment_action(self.node, handler)?;
        Ok(self)
    }

    pub fn attachment_actions(self, actions: AttachmentActions) -> Result<Self> {
        self.app.set_attachment_actions(self.node, actions)?;
        Ok(self)
    }

    pub fn attachment_options(self, options: &AttachmentOptions) -> Result<Self> {
        self.app.configure_attachment(self.node, Some(options))?;
        Ok(self)
    }

    pub fn attachment_preview_rgba(
        self,
        pixels: &[u8],
        width: u32,
        height: u32,
        stride: u32,
    ) -> Result<Self> {
        self.app
            .set_attachment_preview_rgba(self.node, pixels, width, height, stride)?;
        Ok(self)
    }
}
