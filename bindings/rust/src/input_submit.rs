use crate::{
    check, checked_value_notification_functions_v1, dialog::decode_activation_evidence_v1,
    ActivationSourceV1, App, Builder, Error, Kind, MetadataV1, Node, NotificationRawV1, RawNode,
    Result, ValueNotificationPollV1, NOTIFICATION_PROTOCOL_ERROR,
};
use std::{collections::HashMap, ffi::c_void};

pub(super) const PAYLOAD_V1: u32 = 19;
pub(super) const CATEGORY_V1: u32 = 1 << PAYLOAD_V1;
pub(super) const SUBMIT_KIND: u32 = 4;
const HAS_INDEX: u32 = 1 << 1;
const HAS_TEXT: u32 = 1 << 3;

#[repr(C)]
#[derive(Clone, Copy)]
pub(super) struct SubmitRawV1 {
    source: u32,
    flags: u32,
    event_index: u32,
    modifiers: u32,
}

/// An owned Input or InputGroup snapshot captured at one eligible Enter.
#[derive(Clone, Debug)]
pub struct InputSubmitNotificationV1 {
    pub metadata: MetadataV1,
    pub source: Option<ActivationSourceV1>,
    /// The index within the completed frame, when available.
    pub event_index: Option<u32>,
    /// The indexed key's bits (Shift 1, Ctrl 2, Alt 4 and Meta 8).
    pub modifiers: Option<u32>,
    has_text: bool,
}

impl InputSubmitNotificationV1 {
    /// An available empty value is Some(""). An unavailable value is None.
    pub fn text(&self) -> Option<&str> {
        self.has_text.then_some(self.metadata.legacy.text.as_str())
    }
}

type Callback = Box<dyn FnMut(&InputSubmitNotificationV1)>;

#[derive(Default)]
pub(super) struct Handlers {
    pub(super) poll: Option<ValueNotificationPollV1>,
    pub(super) callbacks: HashMap<RawNode, Callback>,
}

type Setter = unsafe extern "C" fn(*mut c_void, RawNode, u32) -> u32;

#[cfg(cui_bridge_static)]
fn setter() -> Option<Setter> {
    extern "C" {
        fn cui_bridge_input_set_submit_notifications_v1(
            app: *mut c_void,
            field: RawNode,
            enabled: u32,
        ) -> u32;
    }
    Some(cui_bridge_input_set_submit_notifications_v1)
}

#[cfg(all(not(cui_bridge_static), any(unix, windows)))]
fn setter() -> Option<Setter> {
    unsafe {
        let address =
            super::notification_symbol_v1(c"cui_bridge_input_set_submit_notifications_v1".as_ptr());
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
    /// The provider lacks compatible retained Submit capture or typed polling.
    pub const INPUT_SUBMIT_UNAVAILABLE: Self = Self(9);
}

impl App {
    /// Report whether the bridge supports capture and typed Submit delivery.
    pub fn supports_input_submit(&self) -> bool {
        functions().is_some()
    }

    /// Enable or disable capture on an Input or InputGroup between steps.
    /// Capture starts off. Disabling leaves earlier records queued.
    pub fn set_capture_submit(&mut self, field: Node, enabled: bool) -> Result<&mut Self> {
        let field = self.valid(field)?;
        let (set, poll) = functions().ok_or(Error::INPUT_SUBMIT_UNAVAILABLE)?;
        check(unsafe { set(self.raw, field, u32::from(enabled)) })?;
        // A disabled producer can still have snapshots waiting in the FIFO.
        if enabled {
            self.input_submit.poll = Some(poll);
        }
        Ok(self)
    }

    /// Enable capture and register an app-thread handler invoked after step by
    /// dispatch. The handler borrows an owning snapshot for the call.
    pub fn on_input_submit(
        &mut self,
        field: Node,
        handler: impl FnMut(&InputSubmitNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_capture_submit(field, true)?;
        self.input_submit
            .callbacks
            .insert(field.raw, Box::new(handler));
        Ok(self)
    }

    pub(super) fn decode_input_submit(
        &self,
        raw: NotificationRawV1,
        text: String,
    ) -> Result<InputSubmitNotificationV1> {
        let wire = unsafe { raw.payload.input_submit };
        if raw.kind != SUBMIT_KIND
            || (raw.node_kind != Kind::Input as u32 && raw.node_kind != Kind::InputGroup as u32)
            || raw.node.slot == 0
            || raw.node.generation == 0
            || raw.frame == 0
            || raw.legacy.checked != 0
            || raw.legacy.value != 0.0
            || raw.legacy.selected != RawNode::default()
            || raw.text_length > 4096
            || wire.modifiers & !15 != 0
            || (wire.flags & HAS_INDEX == 0 && wire.modifiers != 0)
            || (wire.flags & HAS_TEXT == 0 && raw.text_length != 0)
        {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        let (source, event_index) =
            decode_activation_evidence_v1(wire.source, wire.flags & !HAS_TEXT, wire.event_index)?;
        if !matches!(source, None | Some(ActivationSourceV1::Keyboard)) {
            return Err(NOTIFICATION_PROTOCOL_ERROR);
        }
        Ok(InputSubmitNotificationV1 {
            metadata: self.value_metadata_v1(raw, text),
            source,
            event_index,
            modifiers: event_index.map(|_| wire.modifiers),
            has_text: wire.flags & HAS_TEXT != 0,
        })
    }
}

impl Builder<'_> {
    /// Enable or disable future Input or InputGroup Submit capture.
    pub fn capture_submit(self, enabled: bool) -> Result<Self> {
        self.app.set_capture_submit(self.node, enabled)?;
        Ok(self)
    }

    /// Enable capture and register a handler invoked after step by dispatch.
    pub fn on_submit(
        self,
        handler: impl FnMut(&InputSubmitNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_input_submit(self.node, handler)?;
        Ok(self)
    }
}
