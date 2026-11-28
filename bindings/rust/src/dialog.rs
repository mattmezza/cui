use crate::*;
use std::sync::OnceLock;
use std::{collections::HashSet, mem};

/// Copied configuration for a composed Dialog or AlertDialog.
/// Zero width, height and margin use 420 logical units, automatic height
/// and 16 logical units. `show_close` and `outside_dismiss` apply to AlertDialog.
#[derive(Clone, Copy, Debug, Default)]
pub struct DialogOptions {
    pub width: f32,
    pub height: f32,
    pub margin: f32,
    pub centered: bool,
    pub no_escape_dismiss: bool,
    pub no_outside_dismiss: bool,
    pub hide_close: bool,
    pub show_close: bool,
    pub outside_dismiss: bool,
}

/// One of the independent child regions in a composed dialog.
#[repr(u32)]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DialogSlot {
    Header = 1,
    Title,
    Description,
    Content,
    Body,
    Footer,
}

/// Role of a direct Footer Button.
#[repr(u32)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum DialogAction {
    #[default]
    None,
    Confirm,
    Cancel,
    Close,
}

/// Origin of an accepted activation when the bridge has input evidence.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ActivationSourceV1 {
    Pointer,
    Keyboard,
    Accessibility,
}

/// Copied named Footer activation. The separate Surface Close carries the outcome.
#[derive(Clone, Debug)]
pub struct DialogActionNotificationV1 {
    /// Button identity and legacy Click snapshot.
    pub metadata: MetadataV1,
    pub dialog_handle: RawHandle,
    /// Live owner reference at poll time, when the full handle resolves.
    pub dialog: Option<Node>,
    pub role: DialogAction,
    pub source: Option<ActivationSourceV1>,
    /// Index in the triggering frame, when available.
    pub event_index: Option<u32>,
}

/// Cause of a completed built-in dismissal or accepted programmatic request.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[non_exhaustive]
pub enum DialogCloseCause {
    Confirm,
    Cancel,
    CloseIcon,
    Escape,
    OutsidePress,
    Request,
}

/// Copied close result, cause and available input evidence.
#[derive(Clone, Debug)]
pub struct DialogCloseNotificationV1 {
    /// Dialog or AlertDialog identity and legacy CLOSE snapshot.
    pub metadata: MetadataV1,
    pub result: SurfaceResultV1,
    pub cause: DialogCloseCause,
    pub source: Option<ActivationSourceV1>,
    /// Index in the triggering frame, when available.
    pub event_index: Option<u32>,
}

/// Copied completed close delivered during dispatch. A result-only close
/// has no cause, source or event index.
#[derive(Clone, Debug)]
pub struct DialogCompletedCloseNotificationV1 {
    pub metadata: MetadataV1,
    pub result: SurfaceResultV1,
    pub cause: Option<DialogCloseCause>,
    pub source: Option<ActivationSourceV1>,
    pub event_index: Option<u32>,
}

type ActionHandler = Box<dyn FnMut(&DialogActionNotificationV1)>;
type CloseHandler = Box<dyn FnMut(&DialogCompletedCloseNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashSet<RawNode>,
    named_buttons: HashSet<RawNode>,
    pub(super) actions: HashMap<RawNode, ActionHandler>,
    pub(super) closes: HashMap<RawNode, CloseHandler>,
    pub(super) poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        if matches!(kind, Kind::Dialog | Kind::AlertDialog) {
            self.owners.insert(node);
        }
    }

    pub(super) fn removed(&mut self, still_live: impl Fn(&RawNode) -> bool) {
        self.owners.retain(&still_live);
        self.named_buttons.retain(&still_live);
        self.actions.retain(|node, _| still_live(node));
        self.closes.retain(|node, _| still_live(node));
    }

    pub(super) fn mask(&self) -> u32 {
        let mut mask = 0;
        if !self.actions.is_empty() {
            mask |= ACTION_MASK_V1;
        }
        if !self.closes.is_empty() {
            mask |= CLOSE_MASK_V1;
        }
        mask
    }
}

/// Owning view of one shared-queue record. The named-action-only poll returns
/// `Action` or `Value`. The combined poll can also return `Close`.
#[derive(Clone, Debug)]
#[non_exhaustive]
pub enum DialogNotificationV1 {
    Value(ValueNotificationV1),
    Action(DialogActionNotificationV1),
    Close(DialogCloseNotificationV1),
}

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct ActionRawV1 {
    dialog: RawNode,
    role: u32,
    source: u16,
    flags: u16,
    event_index: u32,
}

const _: () = assert!(mem::size_of::<ActionRawV1>() == 20);
pub(crate) const ACTION_PAYLOAD_V1: u32 = 9;
const ACTION_MASK_V1: u32 = 1 << ACTION_PAYLOAD_V1;

#[repr(C)]
#[derive(Clone, Copy)]
pub(crate) struct CloseRawV1 {
    result: u32,
    cause: u32,
    source: u32,
    flags: u32,
    event_index: u32,
}

const _: () = assert!(mem::size_of::<CloseRawV1>() == 20);
pub(crate) const CLOSE_PAYLOAD_V1: u32 = 10;
const CLOSE_MASK_V1: u32 = 1 << CLOSE_PAYLOAD_V1;
pub(super) const SURFACE_PAYLOAD_V1: u32 = 6;

#[repr(C)]
struct RawOptions {
    flags: u32,
    reserved: u32,
    width: f32,
    height: f32,
    margin: f32,
}

impl DialogOptions {
    fn raw(self) -> Result<RawOptions> {
        for value in [self.width, self.height, self.margin] {
            if !(0.0..=4096.0).contains(&value) {
                return Err(Error(3));
            }
        }
        let mut flags = 0;
        for (bit, enabled) in [
            self.centered,
            self.no_escape_dismiss,
            self.no_outside_dismiss,
            self.hide_close,
            self.show_close,
            self.outside_dismiss,
        ]
        .into_iter()
        .enumerate()
        {
            if enabled {
                flags |= 1 << bit;
            }
        }
        Ok(RawOptions {
            flags,
            reserved: 0,
            width: self.width,
            height: self.height,
            margin: self.margin,
        })
    }
}

type Configure = unsafe extern "C" fn(*mut c_void, RawNode, u32, *const RawOptions) -> u32;
type CreateSlot =
    unsafe extern "C" fn(*mut c_void, RawNode, u32, *const c_char, *mut RawNode) -> u32;
type SetAction = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;

#[derive(Clone, Copy)]
struct DialogApi {
    configure: Configure,
    create_slot: CreateSlot,
    set_action: SetAction,
}

fn api() -> Option<DialogApi> {
    static API: OnceLock<Option<DialogApi>> = OnceLock::new();
    *API.get_or_init(resolve)
}

#[cfg(cui_bridge_static)]
fn resolve() -> Option<DialogApi> {
    extern "C" {
        fn cui_bridge_dialog_configure_v1(
            app: *mut c_void,
            node: RawNode,
            size: u32,
            options: *const RawOptions,
        ) -> u32;
        fn cui_bridge_dialog_slot_create_v1(
            app: *mut c_void,
            node: RawNode,
            role: u32,
            key: *const c_char,
            out: *mut RawNode,
        ) -> u32;
        fn cui_bridge_dialog_set_action_v1(app: *mut c_void, button: RawNode, action: u32) -> u32;
    }
    Some(DialogApi {
        configure: cui_bridge_dialog_configure_v1,
        create_slot: cui_bridge_dialog_slot_create_v1,
        set_action: cui_bridge_dialog_set_action_v1,
    })
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn resolve() -> Option<DialogApi> {
    unsafe {
        let configure = notification_symbol_v1(c"cui_bridge_dialog_configure_v1".as_ptr());
        let create_slot = notification_symbol_v1(c"cui_bridge_dialog_slot_create_v1".as_ptr());
        let set_action = notification_symbol_v1(c"cui_bridge_dialog_set_action_v1".as_ptr());
        if configure.is_null() || create_slot.is_null() || set_action.is_null() {
            return None;
        }
        Some(DialogApi {
            configure: mem::transmute::<*mut c_void, Configure>(configure),
            create_slot: mem::transmute::<*mut c_void, CreateSlot>(create_slot),
            set_action: mem::transmute::<*mut c_void, SetAction>(set_action),
        })
    }
}

#[cfg(not(any(cui_bridge_static, unix, windows)))]
fn resolve() -> Option<DialogApi> {
    None
}

impl Error {
    /// The loaded provider lacks retained dialog composition.
    pub const DIALOG_COMPOSITION_UNAVAILABLE: Self = Self(9);
    /// The loaded provider lacks the optional typed Footer action category.
    pub const DIALOG_ACTION_NOTIFICATIONS_UNAVAILABLE: Self = Self(9);
    /// The loaded provider lacks the optional typed built-in close category.
    pub const DIALOG_CLOSE_NOTIFICATIONS_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Whether the provider supports configuration, named slots and typed actions.
    pub fn supports_dialog_composition(&self) -> bool {
        api().is_some()
    }

    /// Check the optional named Footer action category and exact V1 layout.
    pub fn supports_dialog_action_notifications(&self) -> bool {
        checked_value_notification_functions_v1()
            .is_ok_and(|(categories, _)| categories & ACTION_MASK_V1 != 0)
    }

    /// Consume one shared-queue record with named Footer actions enabled.
    /// Call `step` first. This poll invokes no callbacks.
    pub fn poll_dialog_action_notification_v1(&mut self) -> Result<Option<DialogNotificationV1>> {
        let Some((raw, text)) = self.read_value_notification_v1(ACTION_MASK_V1)? else {
            return Ok(None);
        };
        self.decode_dialog_notification(raw, text).map(Some)
    }

    /// Check the optional built-in close category and exact V1 layout.
    pub fn supports_dialog_close_notifications(&self) -> bool {
        checked_value_notification_functions_v1()
            .is_ok_and(|(categories, _)| categories & CLOSE_MASK_V1 != 0)
    }

    /// Consume one shared-queue record with known close causes and supported
    /// named Footer actions enabled. Call `step` first. This invokes no callbacks.
    /// A missing close category leaves pending records available to other polls.
    pub fn poll_dialog_notification_v1(&mut self) -> Result<Option<DialogNotificationV1>> {
        let Some((raw, text)) =
            self.read_value_notification_categories_v1(CLOSE_MASK_V1, ACTION_MASK_V1)?
        else {
            return Ok(None);
        };
        self.decode_dialog_notification(raw, text).map(Some)
    }

    fn decode_dialog_notification(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<DialogNotificationV1> {
        match raw.payload_kind {
            ACTION_PAYLOAD_V1 => self
                .decode_dialog_action(raw, text)
                .map(DialogNotificationV1::Action),
            CLOSE_PAYLOAD_V1 => self
                .decode_dialog_close(raw, text)
                .map(DialogNotificationV1::Close),
            _ => self
                .decode_value_notification_v1(raw, text)
                .map(DialogNotificationV1::Value),
        }
    }

    pub(super) fn decode_dialog_action(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<DialogActionNotificationV1> {
        let wire = unsafe { raw.payload.dialog_action };
        if raw.kind != 1
            || raw.node_kind != Kind::Button as u32
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.value != 0.
            || raw.legacy.selected != RawNode::default()
            || wire.dialog.slot == 0
            || wire.dialog.generation == 0
            || wire.dialog == raw.node
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let role = match wire.role {
            1 => DialogAction::Confirm,
            2 => DialogAction::Cancel,
            3 => DialogAction::Close,
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source.into(), wire.flags.into(), wire.event_index)?;
        Ok(DialogActionNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            dialog_handle: wire.dialog.into(),
            dialog: self.value_notification_node_v1(wire.dialog),
            role,
            source,
            event_index,
        })
    }

    pub(super) fn decode_dialog_close(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<DialogCloseNotificationV1> {
        let wire = unsafe { raw.payload.dialog_close };
        if raw.kind != 3
            || (raw.node_kind != Kind::Dialog as u32 && raw.node_kind != Kind::AlertDialog as u32)
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.text_length != 0
            || raw.legacy.checked != 0
            || raw.legacy.selected != RawNode::default()
            || raw.legacy.value != f64::from(wire.result)
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let result = match wire.result {
            1 => SurfaceResultV1::Accepted,
            2 => SurfaceResultV1::Cancelled,
            3 => SurfaceResultV1::Closed,
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        let cause = match wire.cause {
            1 => DialogCloseCause::Confirm,
            2 => DialogCloseCause::Cancel,
            3 => DialogCloseCause::CloseIcon,
            4 => DialogCloseCause::Escape,
            5 => DialogCloseCause::OutsidePress,
            6 if wire.flags == 0 => DialogCloseCause::Request,
            _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
        };
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source, wire.flags, wire.event_index)?;
        Ok(DialogCloseNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            result,
            cause,
            source,
            event_index,
        })
    }

    pub(super) fn decode_completed_dialog_close(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<DialogCompletedCloseNotificationV1> {
        if raw.payload_kind == CLOSE_PAYLOAD_V1 {
            let event = self.decode_dialog_close(raw, text)?;
            return Ok(DialogCompletedCloseNotificationV1 {
                metadata: event.metadata,
                result: event.result,
                cause: Some(event.cause),
                source: event.source,
                event_index: event.event_index,
            });
        }
        match self.decode_value_notification_v1(raw, text)? {
            ValueNotificationV1::SurfaceClose(metadata, result) => {
                Ok(DialogCompletedCloseNotificationV1 {
                    metadata,
                    result,
                    cause: None,
                    source: None,
                    event_index: None,
                })
            }
            _ => Err(NOTIFICATION_PROTOCOL_ERROR),
        }
    }

    fn check_dialog_callback_node(&self, node: Node) -> Result<RawNode> {
        let node = self.valid(node)?;
        let mut required = 0;
        let status =
            unsafe { cui_bridge_get_text(self.raw, node, std::ptr::null_mut(), 0, &mut required) };
        if status != 5 {
            check(status)?;
        }
        Ok(node)
    }

    /// Register a handler on a Button with a named Footer role. It borrows
    /// the captured action during dispatch after step and replaces the ordinary
    /// Click for that record. Manual polling invokes no handlers.
    pub fn on_dialog_action(
        &mut self,
        button: Node,
        handler: impl FnMut(&DialogActionNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let button = self.check_dialog_callback_node(button)?;
        if !self.dialog_callbacks.named_buttons.contains(&button) {
            return Err(Error(8));
        }
        let (categories, poll) = checked_value_notification_functions_v1()?;
        if categories & ACTION_MASK_V1 == 0 {
            return Err(Error::DIALOG_ACTION_NOTIFICATIONS_UNAVAILABLE);
        }
        self.dialog_callbacks.poll = Some(poll);
        self.dialog_callbacks
            .actions
            .insert(button, Box::new(handler));
        Ok(self)
    }

    /// Restore ordinary Click delivery for this Button.
    pub fn clear_dialog_action_handler(&mut self, button: Node) -> Result<&mut Self> {
        let button = self.check_dialog_callback_node(button)?;
        self.dialog_callbacks.actions.remove(&button);
        Ok(self)
    }

    /// Register a completed-close handler on a Dialog or AlertDialog. It
    /// borrows the captured result during dispatch. The close has already occurred.
    pub fn on_close_notification(
        &mut self,
        dialog: Node,
        handler: impl FnMut(&DialogCompletedCloseNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        let dialog = self.check_dialog_callback_node(dialog)?;
        if !self.dialog_callbacks.owners.contains(&dialog) {
            return Err(Error(8));
        }
        let (categories, poll) = checked_value_notification_functions_v1()?;
        if categories & CLOSE_MASK_V1 == 0 {
            return Err(Error::DIALOG_CLOSE_NOTIFICATIONS_UNAVAILABLE);
        }
        self.dialog_callbacks.poll = Some(poll);
        self.dialog_callbacks
            .closes
            .insert(dialog, Box::new(handler));
        Ok(self)
    }

    /// Restore ordinary Close delivery for this Dialog or AlertDialog.
    pub fn clear_close_notification_handler(&mut self, dialog: Node) -> Result<&mut Self> {
        let dialog = self.check_dialog_callback_node(dialog)?;
        self.dialog_callbacks.closes.remove(&dialog);
        Ok(self)
    }

    /// Configure a Dialog or AlertDialog. `None` restores legacy presentation
    /// after the dialog is closed and all named slots have been removed.
    pub fn dialog_options(
        &mut self,
        node: Node,
        options: Option<DialogOptions>,
    ) -> Result<&mut Self> {
        let node = self.valid(node)?;
        let raw = options.map(DialogOptions::raw).transpose()?;
        let api = api().ok_or(Error::DIALOG_COMPOSITION_UNAVAILABLE)?;
        let size = raw
            .as_ref()
            .map_or(0, |_| mem::size_of::<RawOptions>() as u32);
        let options = raw.as_ref().map_or(std::ptr::null(), |r| r);
        check(unsafe { (api.configure)(self.raw, node, size, options) })?;
        Ok(self)
    }

    /// Add one named slot to a configured Dialog or AlertDialog.
    pub fn create_dialog_slot(&mut self, node: Node, role: DialogSlot, key: &str) -> Result<Node> {
        let node = self.valid(node)?;
        let api = api().ok_or(Error::DIALOG_COMPOSITION_UNAVAILABLE)?;
        let key = string(key)?;
        let mut raw = RawNode::default();
        check(unsafe { (api.create_slot)(self.raw, node, role as u32, key.as_ptr(), &mut raw) })?;
        Ok(Node {
            raw,
            app_id: self.id,
        })
    }

    /// Add a named slot and borrow the app for fluent container properties.
    pub fn build_dialog_slot(
        &mut self,
        node: Node,
        role: DialogSlot,
        key: &str,
    ) -> Result<Builder<'_>> {
        let node = self.create_dialog_slot(node, role, key)?;
        Ok(Builder { app: self, node })
    }

    /// Link a direct Footer Button to a typed close result on the owning dialog.
    pub fn dialog_action(&mut self, button: Node, action: DialogAction) -> Result<&mut Self> {
        let button = self.valid(button)?;
        let api = api().ok_or(Error::DIALOG_COMPOSITION_UNAVAILABLE)?;
        check(unsafe { (api.set_action)(self.raw, button, action as u32) })?;
        if action == DialogAction::None {
            self.dialog_callbacks.named_buttons.remove(&button);
        } else {
            self.dialog_callbacks.named_buttons.insert(button);
        }
        Ok(self)
    }
}

pub(crate) fn decode_activation_evidence_v1(
    source: u32,
    flags: u32,
    index: u32,
) -> Result<(Option<ActivationSourceV1>, Option<u32>)> {
    let has_index = flags & 2 != 0;
    if flags & !6 != 0 || (!has_index && index != 0) {
        return Err(NOTIFICATION_PROTOCOL_ERROR);
    }
    let source = match (flags & 4 != 0, source) {
        (false, 0) => None,
        (true, 2) => Some(ActivationSourceV1::Pointer),
        (true, 3) => Some(ActivationSourceV1::Keyboard),
        (true, 4) => Some(ActivationSourceV1::Accessibility),
        _ => return Err(NOTIFICATION_PROTOCOL_ERROR),
    };
    Ok((source, has_index.then_some(index)))
}

impl<'a> Builder<'a> {
    /// Apply copied Dialog or AlertDialog layout options.
    pub fn dialog_options(self, options: Option<DialogOptions>) -> Result<Self> {
        self.app.dialog_options(self.node, options)?;
        Ok(self)
    }

    /// Give a direct Footer Button a typed close result.
    pub fn dialog_action(self, action: DialogAction) -> Result<Self> {
        self.app.dialog_action(self.node, action)?;
        Ok(self)
    }

    /// Observe named Footer activations after step. Set a role first.
    pub fn on_dialog_action(
        self,
        handler: impl FnMut(&DialogActionNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_dialog_action(self.node, handler)?;
        Ok(self)
    }

    /// Observe completed Dialog or AlertDialog closes after step.
    pub fn on_close_notification(
        self,
        handler: impl FnMut(&DialogCompletedCloseNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_close_notification(self.node, handler)?;
        Ok(self)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn wire_layout_and_validation() {
        assert_eq!(mem::size_of::<RawOptions>(), 20);
        assert_eq!(mem::offset_of!(RawOptions, margin), 16);
        let options = DialogOptions {
            centered: true,
            outside_dismiss: true,
            ..Default::default()
        };
        assert_eq!(options.raw().unwrap().flags, 33);
        assert!(DialogOptions {
            width: f32::NAN,
            ..options
        }
        .raw()
        .is_err());
        assert!(DialogOptions {
            height: -1.,
            ..options
        }
        .raw()
        .is_err());
    }
}
