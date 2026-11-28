use std::collections::HashMap;

use crate::interaction_notifications::{COLOR_PAYLOAD, DATE_PAYLOAD, TIME_PAYLOAD};
use crate::{
    checked_value_notification_functions_v1, App, Builder, Date, Error, InteractionNotificationV1,
    Kind, MetadataV1, Node, RawNode, Result, Time, ValueNotificationPollV1,
};

const DATE: u32 = 1 << DATE_PAYLOAD;
const TIME: u32 = 1 << TIME_PAYLOAD;
const COLOR: u32 = 1 << COLOR_PAYLOAD;

/// A copied applied picker value with metadata from the shared retained queue.
/// Clone it to keep the metadata after a handler returns. The node can become
/// stale after removal or shutdown.
#[derive(Clone, Debug)]
pub struct PickerChangeNotificationV1<T> {
    pub metadata: MetadataV1,
    pub value: T,
}

/// The single selected Gregorian date from a Calendar or DatePicker.
pub type DateChangeNotificationV1 = PickerChangeNotificationV1<Date>;
/// A 24-hour time from a default TimeField.
pub type TimeChangeNotificationV1 = PickerChangeNotificationV1<Time>;
/// An unsigned packed color in RRGGBBAA order.
pub type ColorChangeNotificationV1 = PickerChangeNotificationV1<u32>;

enum Handler {
    Date(Box<dyn FnMut(&DateChangeNotificationV1)>),
    Time(Box<dyn FnMut(&TimeChangeNotificationV1)>),
    Color(Box<dyn FnMut(&ColorChangeNotificationV1)>),
}

impl Handler {
    fn category(&self) -> u32 {
        match self {
            Self::Date(_) => DATE,
            Self::Time(_) => TIME,
            Self::Color(_) => COLOR,
        }
    }
}

#[derive(Default)]
pub(super) struct Handlers {
    owners: HashMap<RawNode, u32>,
    callbacks: HashMap<RawNode, Handler>,
    poll: Option<ValueNotificationPollV1>,
}

impl Handlers {
    pub(super) fn created(&mut self, node: RawNode, kind: Kind) {
        let category = match kind {
            Kind::Calendar | Kind::DatePicker => DATE,
            Kind::TimeField => TIME,
            Kind::ColorPicker => COLOR,
            _ => return,
        };
        self.owners.insert(node, category);
    }

    pub(super) fn removed(&mut self, still_live: impl Fn(&RawNode) -> bool) {
        self.owners.retain(|node, _| still_live(node));
        self.callbacks.retain(|node, _| still_live(node));
    }

    pub(super) fn clear(&mut self) {
        self.callbacks.clear();
    }

    pub(super) fn localized(&mut self, raw: RawNode) {
        self.owners.remove(&raw);
    }

    pub(super) fn handles(&self, raw: RawNode, category: u32) -> bool {
        self.callbacks
            .get(&raw)
            .is_some_and(|handler| handler.category() == category)
    }

    pub(super) fn has_default_time_handler(&self, raw: RawNode) -> bool {
        self.handles(raw, TIME)
    }

    pub(super) fn dispatch_poll(&self) -> Option<(ValueNotificationPollV1, u32)> {
        let mask = self
            .callbacks
            .values()
            .fold(0, |mask, handler| mask | handler.category());
        self.poll.filter(|_| mask != 0).map(|poll| (poll, mask))
    }

    pub(super) fn dispatch(&mut self, raw: RawNode, notice: InteractionNotificationV1) -> bool {
        match (self.callbacks.get_mut(&raw), notice) {
            (
                Some(Handler::Date(callback)),
                InteractionNotificationV1::DateChange(metadata, value),
            ) => {
                callback(&PickerChangeNotificationV1 { metadata, value });
            }
            (
                Some(Handler::Time(callback)),
                InteractionNotificationV1::TimeChange(metadata, value),
            ) => {
                callback(&PickerChangeNotificationV1 { metadata, value });
            }
            (
                Some(Handler::Color(callback)),
                InteractionNotificationV1::ColorChange(metadata, value),
            ) => {
                callback(&PickerChangeNotificationV1 { metadata, value });
            }
            _ => return false,
        }
        true
    }
}

impl Error {
    /// The provider lacks the exact V1 picker category requested by a handler.
    pub const PICKER_CALLBACKS_UNAVAILABLE: Self = Self(9);
}

impl App {
    fn check_picker_owner(&self, node: Node, category: u32) -> Result<RawNode> {
        let raw = self.check_callback_node(node)?;
        if self.picker_callbacks.owners.get(&raw) != Some(&category) {
            return Err(Error(8));
        }
        Ok(raw)
    }

    fn set_picker_callback(&mut self, node: Node, handler: Handler) -> Result<&mut Self> {
        let category = handler.category();
        let raw = self.check_picker_owner(node, category)?;
        let (enabled, poll) = checked_value_notification_functions_v1()?;
        if enabled & category == 0 {
            return Err(Error::PICKER_CALLBACKS_UNAVAILABLE);
        }
        self.picker_callbacks.poll = Some(poll);
        self.picker_callbacks.callbacks.insert(raw, handler);
        Ok(self)
    }

    fn clear_picker_callback(&mut self, node: Node, category: u32) -> Result<&mut Self> {
        let raw = self.check_picker_owner(node, category)?;
        self.picker_callbacks.callbacks.remove(&raw);
        Ok(self)
    }

    /// Observe an applied Calendar or DatePicker date after step.
    /// The snapshot is borrowed for the call and replaces ordinary Change.
    pub fn on_date_change(
        &mut self,
        node: Node,
        callback: impl FnMut(&DateChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_picker_callback(node, Handler::Date(Box::new(callback)))
    }

    /// Restore ordinary Calendar or DatePicker Change.
    pub fn clear_date_change_handler(&mut self, node: Node) -> Result<&mut Self> {
        self.clear_picker_callback(node, DATE)
    }

    /// Observe an applied default TimeField time after step.
    /// Configured localized TimeFields use `on_time_field_change`.
    pub fn on_time_value_change(
        &mut self,
        node: Node,
        callback: impl FnMut(&TimeChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_picker_callback(node, Handler::Time(Box::new(callback)))
    }

    /// Restore ordinary Change and allow the default TimeField to be localized.
    pub fn clear_time_value_change_handler(&mut self, node: Node) -> Result<&mut Self> {
        self.clear_picker_callback(node, TIME)
    }

    /// Observe an applied ColorPicker RGBA value after step.
    pub fn on_color_change(
        &mut self,
        node: Node,
        callback: impl FnMut(&ColorChangeNotificationV1) + 'static,
    ) -> Result<&mut Self> {
        self.set_picker_callback(node, Handler::Color(Box::new(callback)))
    }

    /// Restore ordinary ColorPicker Change.
    pub fn clear_color_change_handler(&mut self, node: Node) -> Result<&mut Self> {
        self.clear_picker_callback(node, COLOR)
    }
}

impl Builder<'_> {
    pub fn on_date_change(
        self,
        callback: impl FnMut(&DateChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_date_change(self.node, callback)?;
        Ok(self)
    }

    pub fn on_time_value_change(
        self,
        callback: impl FnMut(&TimeChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_time_value_change(self.node, callback)?;
        Ok(self)
    }

    pub fn on_color_change(
        self,
        callback: impl FnMut(&ColorChangeNotificationV1) + 'static,
    ) -> Result<Self> {
        self.app.on_color_change(self.node, callback)?;
        Ok(self)
    }
}
