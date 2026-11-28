"""Retained Button groups with committed selection snapshots."""
from __future__ import annotations

import ctypes as C
from dataclasses import dataclass
from typing import Callable, ClassVar, Literal, cast

from . import (BridgeError, ButtonFocus, Event, NotificationV1, Widget, _BUTTON_FOCUS,
               _Handle, _KIND, _NotificationV1)
from .data_table_selection import MAX_SELECTION, SelectionPairWire, SelectionSetBuffersWire

ButtonGroupMode = Literal["action", "single", "multiple"]
_Source = Literal["pointer", "keyboard", "accessibility"]
_Orientation = Literal["horizontal", "vertical"]
_MODES = ("action", "single", "multiple")
_SOURCES = {2: "pointer", 3: "keyboard", 4: "accessibility"}
_MAX_CHILDREN = 256
_HAS_INDEX = 1 << 1
_HAS_SOURCE = 1 << 2


@dataclass(frozen=True, kw_only=True)
class ButtonGroupChange(Event):
    """A committed selection in child order, copied from the queued event."""

    mode: Literal["single", "multiple"]
    selected_handles: tuple[tuple[int, int], ...]
    selected_buttons: tuple[Widget | None, ...]
    activated_handle: tuple[int, int]
    activated_button: Widget | None
    source: _Source | None
    event_index: int | None


@dataclass(frozen=True)
class ButtonGroupNotificationV1(NotificationV1):
    """A committed ButtonGroup selection copied by the shared typed poll."""

    mode: Literal["single", "multiple"]
    selected_handles: tuple[tuple[int, int], ...]
    selected_buttons: tuple[Widget | None, ...]
    activated_handle: tuple[int, int]
    activated_button: Widget | None
    source: _Source | None
    event_index: int | None
    kind: ClassVar[Literal["button-group-change"]] = "button-group-change"


class _GroupChange(C.Structure):
    _fields_ = [("activated", _Handle)] + [(name, C.c_uint32) for name in
                ("mode", "selected_count", "source", "flags", "event_index")]


class _GroupNotification(C.Structure):
    _fields_ = [("struct_size", C.c_uint32), ("schema_version", C.c_uint32),
                ("notification", _NotificationV1), ("change", _GroupChange)]


def bind_api(api, bind):
    api.configure_button_group = api.set_button_group_selection = None
    api.get_button_group_selection = api.poll_button_group = None
    api.poll_collection = None
    poll_args = (C.c_int, C.c_void_p, C.c_uint32, C.c_uint32,
                 C.POINTER(_GroupNotification), C.POINTER(C.c_char), C.c_uint32,
                 C.POINTER(C.c_uint32), C.POINTER(_Handle), C.c_uint32, C.POINTER(C.c_uint32))
    if hasattr(api.lib, "cui_bridge_poll_collection_notification_v1"):
        # Its result has the same field layouts as _GroupNotification.
        api.poll_collection = bind("poll_collection_notification_v1", *poll_args,
                                   C.POINTER(SelectionSetBuffersWire))
    names = ("button_group_versions", "button_group_configure_v1")
    if not all(hasattr(api.lib, "cui_bridge_" + name) for name in names):
        return
    versions = bind("button_group_versions", C.c_uint32)()
    if not (versions & 1):
        return
    api.configure_button_group = bind("button_group_configure_v1", C.c_int, C.c_void_p,
                                     _Handle, C.c_uint32, C.c_uint32)
    names = ("notification_v1_size", "button_group_set_selection_v1",
             "button_group_get_selection_v1", "poll_button_group_notification_v1")
    if not (versions & 2) or not all(hasattr(api.lib, "cui_bridge_" + name) for name in names):
        return
    if bind("notification_v1_size", C.c_uint32)() != C.sizeof(_NotificationV1):
        return
    api.set_button_group_selection = bind("button_group_set_selection_v1", C.c_int, C.c_void_p,
                                         _Handle, C.c_uint32, C.POINTER(_Handle), C.c_uint32)
    api.get_button_group_selection = bind("button_group_get_selection_v1", C.c_int, C.c_void_p,
                                         _Handle, C.POINTER(C.c_uint32), C.POINTER(_Handle),
                                         C.c_uint32, C.POINTER(C.c_uint32))
    api.poll_button_group = bind("poll_button_group_notification_v1", *poll_args)


def _pair(handle: _Handle) -> tuple[int, int]:
    return handle.slot, handle.generation


def _copy_selection(selected, count, mode):
    if (mode not in range(len(_MODES)) or count > _MAX_CHILDREN or
            (mode == 0 and count) or (mode == 1 and count > 1)):
        raise BridgeError(8, "invalid ButtonGroup selection")
    handles = tuple(_pair(selected[index]) for index in range(count))
    if len(set(handles)) != count or any(not (slot and generation) for slot, generation in handles):
        raise BridgeError(8, "invalid ButtonGroup selection handles")
    return handles


class _GroupPoll:
    def __init__(self, *, include_table_sets=False):
        self.wire = _GroupNotification()
        self.selected = (_Handle * _MAX_CHILDREN)()
        self.count = C.c_uint32()
        self.table_sets = SelectionSetBuffersWire() if include_table_sets else None

    def _poll_collection(self, app, args):
        sets = self.table_sets
        status = app._api.poll_collection(*args, C.byref(sets))
        if status == 5:
            before, after = sets.required_previous_count, sets.required_value_count
            if max(before, after) > MAX_SELECTION:
                raise BridgeError(8, "invalid DataTable required selection count")
            if before > sets.previous_capacity or after > sets.value_capacity:
                if before > sets.previous_capacity:
                    sets.previous = (SelectionPairWire * before)()
                    sets.previous_capacity = before
                if after > sets.value_capacity:
                    sets.value = (SelectionPairWire * after)()
                    sets.value_capacity = after
                status = app._api.poll_collection(*args, C.byref(sets))
        if status == 0 and (sets.required_previous_count > sets.previous_capacity or
                            sets.required_value_count > sets.value_capacity):
            raise BridgeError(8, "invalid DataTable selection count")
        return status

    def poll(self, app, text, required, mask=0):
        args = (app._ptr, C.sizeof(self.wire), mask, C.byref(self.wire), text, len(text),
                C.byref(required), self.selected, len(self.selected), C.byref(self.count))
        status = (app._api.poll_button_group(*args) if self.table_sets is None
                  else self._poll_collection(app, args))
        if status == 0 and (self.wire.struct_size != C.sizeof(self.wire) or
                            self.wire.schema_version != 1 or
                            self.count.value != self.wire.change.selected_count):
            raise BridgeError(8, "invalid ButtonGroup notification")
        return status

    def decode(self, app, args) -> ButtonGroupChange:
        change = self.wire.change
        activation = _pair(change.activated)
        source = _SOURCES.get(change.source) if change.flags & _HAS_SOURCE else None
        if (args[0] != "change" or not isinstance(args[1], ButtonGroup) or not all(activation) or
                change.flags & ~(_HAS_SOURCE | _HAS_INDEX) or
                (change.flags & _HAS_SOURCE and source is None)):
            raise BridgeError(8, "invalid ButtonGroup Change")
        handles = _copy_selection(self.selected, self.count.value, change.mode)
        return ButtonGroupChange(*args, mode=_MODES[change.mode], selected_handles=handles,
                                 selected_buttons=tuple(app._by_handle.get(handle) for handle in handles),
                                 activated_handle=activation, activated_button=app._by_handle.get(activation),
                                 source=source,
                                 event_index=change.event_index if change.flags & _HAS_INDEX else None)

    def decode_notification(self, app, raw, common) -> ButtonGroupNotificationV1 | None:
        change = self.wire.change
        activated = _pair(change.activated)
        if not change.mode:
            if (self.count.value or any(activated) or change.flags or change.source or
                    change.event_index):
                raise BridgeError(8, "invalid empty ButtonGroup notification")
            return None
        handles = _copy_selection(self.selected, self.count.value, change.mode)
        selected = _pair(raw.legacy.selected)
        source = _SOURCES.get(change.source) if change.flags & _HAS_SOURCE else None
        if (raw.kind != 2 or raw.payload_kind != 7 or raw.node_kind != _KIND["button_group"] or
                not all(_pair(raw.node)) or not raw.frame_sequence or not all(activated) or
                raw.text_length or raw.legacy.checked or raw.legacy.value != len(handles) or
                len({slot for slot, _ in handles}) != len(handles) or
                (change.mode == 1 and (handles != (activated,) or selected != activated)) or
                (change.mode != 1 and selected != (0, 0)) or
                change.flags & ~(_HAS_SOURCE | _HAS_INDEX) or
                (change.flags & _HAS_SOURCE and source is None) or
                (not change.flags & _HAS_SOURCE and change.source) or
                (not change.flags & _HAS_INDEX and change.event_index)):
            raise BridgeError(8, "invalid ButtonGroup Change")
        return ButtonGroupNotificationV1(
            *common, _MODES[change.mode], handles,
            tuple(app._by_handle.get(handle) for handle in handles),
            activated, app._by_handle.get(activated), source,
            change.event_index if change.flags & _HAS_INDEX else None,
        )


class ButtonGroup(Widget):
    """Join direct Button children, with optional single or multiple selection."""

    def __init__(self, key: str):
        super().__init__("button_group", key)
        self._orientation: _Orientation = "horizontal"
        self._mode: ButtonGroupMode = "action"
        self._initial_selection: tuple[Widget, ...] = ()

    def children(self, *children: Widget) -> ButtonGroup:
        if any(not isinstance(child, Widget) or child.kind != "button" for child in children):
            raise TypeError("ButtonGroup requires direct Button children")
        if len(self._children) + len(children) > _MAX_CHILDREN:
            raise ValueError("ButtonGroup supports at most 256 children")
        super().children(*children)
        return self

    def orientation(self, value: _Orientation) -> ButtonGroup:
        if value not in ("horizontal", "vertical"):
            raise ValueError("ButtonGroup orientation must be horizontal or vertical")
        self._configure(value, self._button_focus)
        self._orientation = value
        return self

    def focus_treatment(self, mode: ButtonFocus) -> ButtonGroup:
        """Set the keyboard focus paint shared by the group's children."""
        if not isinstance(mode, str) or mode not in _BUTTON_FOCUS:
            raise ValueError("focus treatment must be legacy, variant or outer-ring")
        self._configure(self._orientation, mode)
        self._button_focus = mode
        return self

    def on_change(self, callback: Callable[[ButtonGroupChange], object]) -> ButtonGroup:
        """Observe each committed selection after the native frame returns."""
        super().on_change(cast(Callable[[Event], object], callback))
        return self

    def _configure(self, orientation, mode):
        self._change("configure_button_group", int(orientation == "vertical"), _BUTTON_FOCUS[mode])

    def selection(self, mode: ButtonGroupMode, *buttons: Widget) -> ButtonGroup:
        """Set the mode and entire selection without generating a Change event."""
        if mode not in _MODES:
            raise ValueError("ButtonGroup mode must be action, single or multiple")
        if (mode == "action" and buttons) or (mode == "single" and len(buttons) > 1):
            raise ValueError("ButtonGroup selection count does not fit its mode")
        if len(buttons) > _MAX_CHILDREN or any(child not in self._children for child in buttons):
            raise ValueError("ButtonGroup selection requires direct children")
        if len(set(buttons)) != len(buttons):
            raise ValueError("ButtonGroup selection requires distinct children")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            self._apply_selection(mode, buttons)
            if mode != "action":
                self._app._button_group_events = True
        else:
            self._initial_selection = buttons
        self._mode = mode
        return self

    def current_selection(self) -> tuple[ButtonGroupMode, tuple[Widget, ...]]:
        """Return the live mode and selected Buttons in child order."""
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is None:
            return self._mode, tuple(child for child in self._children if child in self._initial_selection)
        if not self._app.supports_button_group_selection():
            return "action", ()
        mode, count = C.c_uint32(), C.c_uint32()
        selected = (_Handle * _MAX_CHILDREN)()
        self._change("get_button_group_selection", C.byref(mode), selected, len(selected), C.byref(count))
        handles = _copy_selection(selected, count.value, mode.value)
        buttons = tuple(self._app._by_handle.get(handle) for handle in handles)
        if any(child is None or child not in self._children for child in buttons):
            raise BridgeError(8, "invalid live ButtonGroup child")
        return _MODES[mode.value], buttons

    def _apply_selection(self, mode, buttons):
        if not self._app.supports_button_group_selection():
            if mode != "action":
                raise RuntimeError("ButtonGroup selection requires a compatible bridge")
            return
        selected = (_Handle * len(buttons))(*(child._handle for child in buttons)) if buttons else None
        self._change("set_button_group_selection", _MODES.index(mode), selected, len(buttons))

    def _preflight(self, app):
        if not app.supports_button_groups():
            raise RuntimeError("ButtonGroup requires a compatible bridge")
        if self._mode != "action" and not app.supports_button_group_selection():
            raise RuntimeError("ButtonGroup selection requires a compatible bridge")

    def _mount_group(self):
        self._configure(self._orientation, self._button_focus)
        if self._mode != "action":
            self._apply_selection(self._mode, self._initial_selection)


def button_group(key: str) -> ButtonGroup:
    return ButtonGroup(key)
