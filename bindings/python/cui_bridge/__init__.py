"""Small retained Python authoring layer over CUI's portable bridge ABI v1.

The widget tree lives in Python. ``step`` submits it through real CUI components;
``dispatch`` invokes Python callbacks only after the C frame has returned.
"""
from __future__ import annotations

import ctypes as C
import datetime
from dataclasses import dataclass
from itertools import islice
import math
import os
from pathlib import Path
from threading import current_thread
from typing import TYPE_CHECKING, Callable, ClassVar, Iterable, Iterator, Literal

from .kbd_style import KbdStyleWire, style_wire

from .radio_paint import RadioPaint, RadioPaintLayer, bind_radio_paint, radio_paint_wire
from .button_paint import ButtonPaint, ButtonPaintPhase, bind_button_paint
from .data_table_columns import (ColumnGeometryWire, ColumnLayoutWire, DataTableColumnLayout,
                                 DataTableColumnState, column_layout_wire)
from .data_table_selection import (
    MAX_COLUMNS as _DATA_TABLE_MAX_COLUMNS, MAX_SELECTION as _DATA_TABLE_MAX_SELECTION,
    SELECTION_MODES as _DATA_TABLE_SELECTION_MODES, DataTableSelectionMode,
    DataTableSelectionPair, SelectionPairWire, SelectionSetNoticeWire, bind_selection_api,
    copy_pairs as _copy_table_selection_pairs, valid_pair as _valid_table_selection_pair,
)

if TYPE_CHECKING:
    from .button_group import ButtonGroupNotificationV1
    from .dialog_composition import DialogAction, DialogOptions

ButtonFocus = Literal["legacy", "variant", "outer-ring"]
_BUTTON_FOCUS = {"legacy": 0, "variant": 1, "outer-ring": 2}

_DATA_TABLE_LEGACY_ROWS = 32
_DATA_TABLE_MAX_ROWS = 10_000


def _utf8(value: str, limit: int = 4096) -> bytes:
    if not isinstance(value, str):
        raise TypeError("expected a string")
    if "\x00" in value:
        raise ValueError("NUL is not allowed in bridge strings")
    encoded = value.encode("utf-8")
    if len(encoded) > limit:
        raise ValueError(f"bridge strings are limited to {limit} UTF-8 bytes")
    return encoded


class BridgeError(RuntimeError):
    """A rejected bridge operation with its C status code."""

    def __init__(self, code: int, message: str):
        super().__init__(f"CUI bridge {code}: {message}")
        self.code = code


class _Handle(C.Structure):
    _fields_ = [("slot", C.c_uint32), ("generation", C.c_uint32)]


_INPUT_ALIGN = {"start": 0, "center": 1, "end": 2}
_INPUT_OPTIONS_UNAVAILABLE = "Input options require cui_bridge_input_configure_layout_v1 and cui_bridge_input_set_placeholder_v1"
_EDIT_SHORTCUTS_UNAVAILABLE = "Editing shortcuts require cui_bridge_set_suppressed_edit_keys_v1"
_KEY_CODES = {key: code for code, key in enumerate(
    ("tab", "enter", "space", "escape", "left", "right", "up", "down", "home", "end",
     "backspace", "delete", "a", "z", "y", "c", "x", "v", "page_up", "page_down"), start=1)}
_EDIT_SHORTCUT_KINDS = {"input", "textarea", "editor", "input_group", "number_input"}
EditShortcutKey = Literal["left", "right", "up", "down", "home", "end", "backspace", "delete",
                          "a", "z", "y", "c", "x", "v", "page_up", "page_down"]


class _KeyChordV1(C.Structure):
    _fields_ = [("key", C.c_uint32), ("modifiers", C.c_uint32)]


class _InputLayoutV1(C.Structure):
    _fields_ = [("struct_size", C.c_uint32), ("schema_version", C.c_uint32),
                ("width", C.c_float), ("height", C.c_float), ("design_size", C.c_uint32),
                ("flags", C.c_uint32), ("text_align", C.c_uint32), ("reserved", C.c_uint32)]


class _TextareaLayoutV1(C.Structure):
    _fields_ = [("struct_size", C.c_uint32), ("schema_version", C.c_uint32),
                ("width", C.c_float), ("height", C.c_float), ("rows", C.c_uint32),
                ("min_rows", C.c_uint32), ("max_rows", C.c_uint32), ("flags", C.c_uint32)]


class _VirtualListRow(C.Structure):
    _fields_ = [("item", _Handle), ("extent", C.c_float)]


class _Rect(C.Structure):
    _fields_ = [("x", C.c_float), ("y", C.c_float),
                ("width", C.c_float), ("height", C.c_float)]


class _Event(C.Structure):
    _fields_ = [("type", C.c_int), ("node", _Handle),
                ("frame_sequence", C.c_uint64)]


class _EventEx(C.Structure):
    _fields_ = _Event._fields_ + [("checked", C.c_uint32), ("value", C.c_double),
                                 ("text_length", C.c_uint32), ("selected", _Handle)]


class _TableNotificationV1(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in
                ("reason", "row", "column", "sort_column", "sort_direction")]


class _DataTableLoadMoreV1(C.Structure):
    _fields_ = [("frame", C.c_uint64)] + [(name, C.c_uint32) for name in
                ("row_count", "visible_begin", "visible_end", "last_row_key", "capacity",
                 "reserved")]


class _AttachmentActionV1(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in ("action", "part", "source", "flags", "event_index")]


class _DialogActionNoticeV1(C.Structure):
    _fields_ = [("dialog", _Handle), ("role", C.c_uint32),
                ("source", C.c_uint16), ("flags", C.c_uint16), ("event_index", C.c_uint32)]


class _DialogCloseNoticeV1(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in ("result", "cause", "source", "flags", "event_index")]


class _ComboBoxNoticeV1(C.Structure):
    _fields_ = [("reason", C.c_uint32), ("selected", _Handle)]


class _MenuCommandNoticeV1(C.Structure):
    _fields_ = [("command", _Handle), ("source", C.c_uint32), ("flags", C.c_uint32),
                ("event_index", C.c_uint32)]


class _CommandNoticeV1(C.Structure):
    _fields_ = [("related", _Handle), ("reason", C.c_uint32),
                ("source", C.c_uint16), ("flags", C.c_uint16), ("event_index", C.c_uint32)]


class _TreeNoticeV1(C.Structure):
    _fields_ = [("related", _Handle), ("reason", C.c_uint32),
                ("source", C.c_uint16), ("flags", C.c_uint16), ("event_index", C.c_uint32)]


class _TreeActivationNoticeV1(C.Structure):
    _fields_ = [("tree", _Handle), ("source", C.c_uint32),
                ("flags", C.c_uint32), ("event_index", C.c_uint32)]


class _InputSubmitNoticeV1(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in
                ("source", "flags", "event_index", "modifiers")]


class _DisclosureNoticeV1(C.Structure):
    _fields_ = [("owner", _Handle), ("event_index", C.c_uint32),
                ("source", C.c_uint16), ("flags", C.c_uint16),
                ("previous", C.c_uint16), ("expanded", C.c_uint16)]


class _DataTableSelectionV1(C.Structure):
    _fields_ = [("previous_row", C.c_uint32), ("row", C.c_uint32),
                ("previous_column", C.c_uint8), ("column", C.c_uint8),
                ("mode", C.c_uint8), ("reserved", C.c_uint8)]


class _DataTableSortV1(C.Structure):
    _fields_ = [(name, C.c_uint8) for name in
                ("previous_column", "column", "previous_direction", "direction")]


class _DataTableTargetV1(C.Structure):
    _fields_ = [("row", C.c_uint32), ("column", C.c_uint8), ("area", C.c_uint8),
                ("reserved", C.c_uint16)]


class _DataTableInteractionValueV1(C.Union):
    _fields_ = [("selection", _DataTableSelectionV1), ("sort", _DataTableSortV1),
                ("target", _DataTableTargetV1)]


class _DataTableInteractionV1(C.Structure):
    _fields_ = [("event_index", C.c_uint32), ("reason", C.c_uint8),
                ("source", C.c_uint8), ("flags", C.c_uint8), ("reserved", C.c_uint8),
                ("value", _DataTableInteractionValueV1)]


class _Time(C.Structure):
    _fields_ = [("hour", C.c_uint32), ("minute", C.c_uint32), ("second", C.c_uint32)]


class _Date(C.Structure):
    _fields_ = [("year", C.c_int32), ("month", C.c_int32), ("day", C.c_int32)]


class _DataTableRowHeaderWire(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in ("event_index", "row")] + [
        (name, C.c_uint8) for name in ("reason", "source", "flags", "reserved")
    ]


class _NotificationValueV1(C.Union):
    _fields_ = [("boolean_value", C.c_uint32), ("scalar_value", C.c_double),
                ("selected", _Handle), ("table", _TableNotificationV1),
                ("surface_result", C.c_uint32), ("attachment_action", _AttachmentActionV1),
                ("dialog_action", _DialogActionNoticeV1), ("dialog_close", _DialogCloseNoticeV1),
                ("combobox", _ComboBoxNoticeV1), ("menu_command", _MenuCommandNoticeV1),
                ("date", _Date), ("time", _Time), ("color_rgba", C.c_uint32),
                ("command", _CommandNoticeV1), ("tree", _TreeNoticeV1),
                ("tree_activation", _TreeActivationNoticeV1),
                ("input_submit", _InputSubmitNoticeV1), ("disclosure", _DisclosureNoticeV1),
                ("data_table_interaction", _DataTableInteractionV1),
                ("data_table_geometry", ColumnGeometryWire),
                ("data_table_set", SelectionSetNoticeWire),
                ("data_table_row_header", _DataTableRowHeaderWire)]


class _NotificationV1(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in
                ("struct_size", "schema_version", "kind", "payload_kind", "flags", "node_kind")] + [
        ("node", _Handle), ("frame_sequence", C.c_uint64), ("text_length", C.c_uint32),
        ("payload", _NotificationValueV1), ("legacy", _EventEx)]


class _ChartDatum(C.Structure):
    _fields_ = [("label", C.c_char_p), ("value", C.c_double)]

class _PlotPoint(C.Structure):
    _fields_ = [("x", C.c_double), ("y", C.c_double)]

class _Options(C.Structure):
    _fields_ = [("struct_size", C.c_uint32), ("abi_version", C.c_uint32),
                ("backend", C.c_int), ("max_nodes", C.c_uint32),
                ("max_events", C.c_uint32), ("width", C.c_float),
                ("height", C.c_float), ("title_utf8", C.c_char_p),
                ("font_path_utf8", C.c_char_p)]


class _WindowOptions(C.Structure):
    _fields_ = [("struct_size", C.c_uint32), ("version", C.c_uint32),
                ("initially_hidden", C.c_uint32)]


from .shadows import BoxShadow, ShadowStyle, ShadowKind, ShadowPreset, CornerRadii, CSSBoxShadow, PresetShadowStyle, ShadowPart, ShadowTargetInfo, canonical_part, target_value, _TargetInfo

class _API:
    def __init__(self, path: str | os.PathLike[str] | None):
        if path is None:
            path = os.environ.get("CUI_BRIDGE_LIBRARY")
        if not path:
            bundled = Path(__file__).resolve().parent / "_native" / "libcui_bridge.so"
            if bundled.is_file():
                path = bundled
            else:
                raise FileNotFoundError("CUI packaged bridge is missing; install a built wheel, "
                                        "pass library=, or set CUI_BRIDGE_LIBRARY")
        self.lib = C.CDLL(os.fspath(path))
        lib = self.lib
        def bind(name: str, restype, *argtypes):
            fn = getattr(lib, f"cui_bridge_{name}")
            fn.restype = restype
            fn.argtypes = list(argtypes)
            return fn
        self.create_window = self.set_window_visible = self.get_window_visible = None
        if all(hasattr(lib, "cui_bridge_" + name) for name in
               ("create_with_window_options", "set_window_visible", "get_window_visible")):
            self.create_window = bind("create_with_window_options", C.c_void_p,
                                      C.POINTER(_Options), C.POINTER(_WindowOptions), C.POINTER(C.c_int))
            self.set_window_visible = bind("set_window_visible", C.c_int, C.c_void_p, C.c_uint32)
            self.get_window_visible = bind("get_window_visible", C.c_int, C.c_void_p, C.POINTER(C.c_uint32))

        from .shadows import bind_shadow_api, bind_part_api
        bind_shadow_api(self, bind, _Handle)
        bind_part_api(self, bind, _Handle)
        from .slider_model import bind_api
        bind_api(self, bind)
        from .time_field_localized import bind_api as bind_time_api
        bind_time_api(self, bind)
        from .skeleton_presentation import bind_api as bind_skeleton_api
        bind_skeleton_api(self, bind)
        from .spinner_presentation import bind_api as bind_spinner_api
        bind_spinner_api(self, bind)
        from .popover_options import bind_api as bind_popover_api
        bind_popover_api(self, bind)
        self.configure_input_layout = self.set_input_placeholder = None
        if all(hasattr(lib, "cui_bridge_" + name) for name in
               ("input_configure_layout_v1", "input_set_placeholder_v1")):
            self.configure_input_layout = bind("input_configure_layout_v1", C.c_int,
                                               C.c_void_p, _Handle, C.POINTER(_InputLayoutV1))
            self.set_input_placeholder = bind("input_set_placeholder_v1", C.c_int,
                                               C.c_void_p, _Handle, C.c_char_p)
        self.configure_textarea_layout = (
            bind("textarea_configure_layout_v1", C.c_int, C.c_void_p, _Handle,
                 C.POINTER(_TextareaLayoutV1))
            if hasattr(self.lib, "cui_bridge_textarea_configure_layout_v1") else None)
        self.set_suppressed_edit_keys = (
            bind("set_suppressed_edit_keys_v1", C.c_int, C.c_void_p, _Handle,
                 C.POINTER(_KeyChordV1), C.c_uint32)
            if hasattr(lib, "cui_bridge_set_suppressed_edit_keys_v1") else None)
        self.set_input_submit = (
            bind("input_set_submit_notifications_v1", C.c_int, C.c_void_p, _Handle, C.c_uint32)
            if hasattr(lib, "cui_bridge_input_set_submit_notifications_v1") else None)
        from .dialog_composition import bind_api as bind_dialog_api
        bind_dialog_api(self, bind)
        from .pagination_options import bind_api as bind_pagination_api
        bind_pagination_api(self, bind)
        from .rating_options import bind_api as bind_rating_api
        bind_rating_api(self, bind)
        from .disclosure import bind_api as bind_disclosure_api
        bind_disclosure_api(self, bind)
        from .attachment_options import bind_api as bind_attachment_api
        bind_attachment_api(self, bind)
        from .button_group import bind_api as bind_button_group_api
        bind_button_group_api(self, bind)
        bind_selection_api(self, bind, _Handle)
        self.create_table_content = None
        if hasattr(lib, "cui_bridge_data_table_content_create_v1"):
            self.create_table_content = bind("data_table_content_create_v1", C.c_int,
                                             C.c_void_p, _Handle, C.c_uint32, C.c_uint32,
                                             C.c_char_p, C.POINTER(_Handle))
        self.create_carousel_slot = None
        if hasattr(lib, "cui_bridge_carousel_slot_create_v1"):
            self.create_carousel_slot = bind("carousel_slot_create_v1", C.c_int, C.c_void_p,
                                            _Handle, C.c_uint32, C.c_char_p, C.POINTER(_Handle))
        self.set_button_focus = None
        if hasattr(lib, "cui_bridge_set_button_focus_v1"):
            self.set_button_focus = bind("set_button_focus_v1", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        from .notification_card_style import bind_api as bind_notification_card_style
        bind_notification_card_style(self, bind, _Handle)
        from .notification_close_style import bind_api as bind_notification_close_style
        bind_notification_close_style(self, bind, _Handle)
        self.notification_set_auto_hide = None
        if hasattr(lib, "cui_bridge_notification_set_auto_hide_v1"):
            self.notification_set_auto_hide = bind("notification_set_auto_hide_v1", C.c_int,
                                                    C.c_void_p, _Handle, C.c_uint32)
        self.tree_set_row_activation = None
        if hasattr(lib, "cui_bridge_tree_set_row_activation_v1"):
            self.tree_set_row_activation = bind("tree_set_row_activation_v1", C.c_int,
                                                C.c_void_p, _Handle, C.c_uint32)
        self.create_notification_action = None
        if hasattr(lib, "cui_bridge_notification_action_create_v1"):
            self.create_notification_action = bind("notification_action_create_v1", C.c_int, C.c_void_p,
                                                   _Handle, C.c_char_p, C.POINTER(_Handle))
        self.create_notification_slot = None
        if hasattr(lib, "cui_bridge_notification_slot_create_v1"):
            self.create_notification_slot = bind("notification_slot_create_v1", C.c_int, C.c_void_p,
                                                 _Handle, C.c_uint32, C.c_char_p, C.POINTER(_Handle))
        self.notification_slot_supports_kind = None
        if hasattr(lib, "cui_bridge_notification_slot_supports_kind_v1"):
            self.notification_slot_supports_kind = bind(
                "notification_slot_supports_kind_v1", C.c_uint32, C.c_uint32
            )
        self.create_attachment_slot = None
        if hasattr(lib, "cui_bridge_attachment_slot_create_v1"):
            self.create_attachment_slot = bind("attachment_slot_create_v1", C.c_int, C.c_void_p,
                                               _Handle, C.c_uint32, C.c_char_p, C.c_float,
                                               C.POINTER(_Handle))
        bind_radio_paint(self, bind, _Handle)
        bind_button_paint(self, bind, _Handle)
        self.radio_set_motion = None
        if hasattr(lib, "cui_bridge_radio_set_motion_v1"):
            self.radio_set_motion = bind("radio_set_motion_v1", C.c_int, C.c_void_p,
                                         _Handle, C.c_uint32)
        self.radio_set_tab_index = None
        if hasattr(lib, "cui_bridge_radio_set_tab_index_v1"):
            self.radio_set_tab_index = bind("radio_set_tab_index_v1", C.c_int, C.c_void_p,
                                            _Handle, C.c_uint32, C.c_int32)
        self.radio_item_set_content = None
        if hasattr(lib, "cui_bridge_radio_item_set_content_v1"):
            self.radio_item_set_content = bind("radio_item_set_content_v1", C.c_int,
                                               C.c_void_p, _Handle, C.c_uint32)
        self.set_text_defaults = None
        if hasattr(lib, "cui_bridge_set_text_defaults_v1"):
            self.set_text_defaults = bind("set_text_defaults_v1", C.c_int, C.c_void_p, _Handle,
                                          C.c_float, C.c_uint32, C.c_uint32)
        self.set_kbd_style = None
        if hasattr(lib, "cui_bridge_set_kbd_style_v1"):
            self.set_kbd_style = bind("set_kbd_style_v1", C.c_int, C.c_void_p, _Handle, C.POINTER(KbdStyleWire))
        self.set_kbd_stroke = None
        if hasattr(lib, "cui_bridge_set_kbd_stroke_v1"):
            self.set_kbd_stroke = bind("set_kbd_stroke_v1", C.c_int, C.c_void_p, _Handle,
                                       C.c_uint32, C.c_uint32, C.c_char_p, C.c_size_t, C.c_char_p, C.c_size_t)
        self.radio_set_tooltip = None
        if hasattr(lib, "cui_bridge_radio_set_tooltip_v1"):
            self.radio_set_tooltip = bind("radio_set_tooltip_v1", C.c_int, C.c_void_p,
                                          _Handle, C.c_char_p, C.c_uint32)
        self.clipboard_set = bind("clipboard_set",C.c_int,C.c_void_p,C.c_char_p)
        self.clipboard_get = bind("clipboard_get",C.c_int,C.c_void_p,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32))
        self.theme_count = bind("theme_preset_count", C.c_uint32)
        self.theme_name = bind("theme_preset_name", C.c_int, C.c_uint32, C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32))
        self.set_theme = bind("set_theme_preset", C.c_int, C.c_void_p, C.c_uint32)
        self.get_theme = bind("get_theme_preset", C.c_int, C.c_void_p, C.POINTER(C.c_uint32))
        self.set_selection_mode = bind("data_table_set_selection_mode", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.set_data_table_interactions = None
        if hasattr(lib, "cui_bridge_data_table_set_interactions_v1"):
            self.set_data_table_interactions = bind("data_table_set_interactions_v1",
                                                    C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.configure_table_columns = self.get_table_column_layout = self.set_table_column_events = None
        if hasattr(lib, "cui_bridge_data_table_configure_columns_v1"):
            self.configure_table_columns = bind("data_table_configure_columns_v1", C.c_int,
                                                C.c_void_p, _Handle, C.POINTER(ColumnLayoutWire),
                                                C.c_uint32, C.c_uint32)
        if hasattr(lib, "cui_bridge_data_table_get_column_layout_v1"):
            self.get_table_column_layout = bind("data_table_get_column_layout_v1", C.c_int,
                                                C.c_void_p, _Handle, C.c_uint32, C.c_uint32,
                                                C.POINTER(ColumnLayoutWire), C.POINTER(C.c_uint32))
        if hasattr(lib, "cui_bridge_data_table_set_column_events_v1"):
            self.set_table_column_events = bind("data_table_set_column_events_v1", C.c_int,
                                                C.c_void_p, _Handle, C.c_uint32)
        for attribute, suffix, parameters in (
            ("configure_table_row_headers", "configure_row_headers", (C.c_uint32, C.c_float)),
            ("get_table_row_header_bounds", "row_header_bounds", (C.c_uint32, C.POINTER(_Rect))),
            ("set_table_row_header_events", "set_row_header_events", (C.c_uint32,)),
            ("set_table_pinned_column_count", "set_pinned_column_count", (C.c_uint32,)),
            ("get_table_pinned_column_count", "get_pinned_column_count", (C.POINTER(C.c_uint32),)),
            ("set_table_loading", "set_loading", (C.c_uint32,)),
        ):
            name = f"data_table_{suffix}_v1"
            function = (bind(name, C.c_int, C.c_void_p, _Handle, *parameters)
                        if hasattr(lib, f"cui_bridge_{name}") else None)
            setattr(self, attribute, function)
        self.configure_table_paging = self.poll_table_paging = None
        names = ("data_table_load_more_size_v1", "data_table_configure_load_more_v1",
                 "data_table_poll_load_more_v1")
        if all(hasattr(lib, "cui_bridge_" + name) for name in names):
            size = bind(names[0], C.c_uint32)
            if size() == C.sizeof(_DataTableLoadMoreV1) == 32:
                self.configure_table_paging = bind(names[1], C.c_int, C.c_void_p, _Handle,
                                                   C.c_uint32, C.c_uint32)
                self.poll_table_paging = bind(names[2], C.c_int, C.c_void_p, _Handle,
                                              C.c_uint32, C.POINTER(_DataTableLoadMoreV1))
        self.command_bounds = bind("command_item_bounds", C.c_int, C.c_void_p, _Handle, _Handle, C.POINTER(_Rect))
        self.virtual_bounds = bind("virtual_list_item_bounds", C.c_int, C.c_void_p, _Handle, _Handle, C.POINTER(_Rect))
        self.virtual_axis = None
        if hasattr(lib, "cui_bridge_virtual_list_set_axis_v1"):
            self.virtual_axis = bind("virtual_list_set_axis_v1", C.c_int,
                                     C.c_void_p, _Handle, C.c_uint32)
        self.virtual_rows = self.virtual_anchor = None
        if all(hasattr(lib, "cui_bridge_" + name) for name in
               ("virtual_list_set_rows_v1", "virtual_list_preserve_anchor_v1")):
            self.virtual_rows = bind("virtual_list_set_rows_v1", C.c_int, C.c_void_p, _Handle,
                                     C.c_uint32, C.POINTER(_VirtualListRow), C.c_uint32)
            self.virtual_anchor = bind("virtual_list_preserve_anchor_v1", C.c_int,
                                       C.c_void_p, _Handle, C.c_uint32)

        self.set_chart = bind("chart_set_data", C.c_int, C.c_void_p, _Handle, C.POINTER(_ChartDatum), C.c_uint32)
        self.set_chart_kind = bind("chart_set_kind", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.get_chart = bind("chart_get_datum", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32), C.POINTER(C.c_double))
        self.set_plot = bind("plot_set_points", C.c_int, C.c_void_p, _Handle, C.POINTER(_PlotPoint), C.c_uint32)
        self.get_plot = bind("plot_get_point", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.POINTER(_PlotPoint))
        self.set_matrix = bind("data_table_set", C.c_int, C.c_void_p, _Handle, C.POINTER(C.c_char_p), C.c_uint32, C.POINTER(C.c_char_p), C.c_uint32)
        self.set_matrix_keyed = None
        if hasattr(lib, "cui_bridge_data_table_set_keyed"):
            self.set_matrix_keyed = bind(
                "data_table_set_keyed", C.c_int, C.c_void_p, _Handle,
                C.POINTER(C.c_char_p), C.c_uint32, C.POINTER(C.c_char_p),
                C.POINTER(C.c_uint32), C.c_uint32,
            )
        self.table_capacity_limit = None
        self.set_matrix_capacity = None
        names = ("data_table_max_row_capacity_v1", "data_table_set_keyed_capacity_v1")
        if all(hasattr(lib, "cui_bridge_" + name) for name in names):
            maximum = bind(names[0], C.c_uint32)()
            if maximum > 0:
                self.table_capacity_limit = min(maximum, _DATA_TABLE_MAX_ROWS)
                self.set_matrix_capacity = bind(
                    names[1], C.c_int, C.c_void_p, _Handle,
                    C.POINTER(C.c_char_p), C.c_uint32, C.POINTER(C.c_char_p),
                    C.POINTER(C.c_uint32), C.c_uint32, C.c_uint32,
                )
        self.get_matrix_cell = bind("data_table_get_cell", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.c_uint32, C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32))
        self.get_matrix_state = bind("data_table_get_state", C.c_int, C.c_void_p, _Handle, *([C.POINTER(C.c_uint32)]*4))
        self.matrix_cell_bounds = bind("data_table_cell_bounds", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.c_uint32, C.POINTER(_Rect))
        self.matrix_header_bounds = bind("data_table_header_bounds", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.POINTER(_Rect))
        self.set_root_padding = bind("set_root_padding",C.c_int,C.c_void_p,_Handle,C.c_float)
        self.settings_query = bind("settings_set_query",C.c_int,C.c_void_p,_Handle,C.c_char_p)
        self.settings_page = bind("settings_get_page",C.c_int,C.c_void_p,_Handle,C.POINTER(_Handle))
        self.settings_select = bind("settings_set_page",C.c_int,C.c_void_p,_Handle,_Handle)
        self.settings_reset = bind("settings_reset_page",C.c_int,C.c_void_p,_Handle,_Handle)
        self.settings_bounds = bind("settings_field_bounds",C.c_int,C.c_void_p,_Handle,_Handle,C.POINTER(_Rect))
        self.dock_activate = bind("dock_activate",C.c_int,C.c_void_p,_Handle,_Handle)
        self.dock_move = bind("dock_move_split",C.c_int,C.c_void_p,_Handle,_Handle,_Handle,C.c_uint32,C.c_double,C.c_uint32)
        self.dock_active = bind("dock_get_active",C.c_int,C.c_void_p,_Handle,C.POINTER(_Handle))
        self.dock_bounds = bind("dock_panel_bounds",C.c_int,C.c_void_p,_Handle,_Handle,C.POINTER(_Rect))
        self.dock_serialize = bind("dock_serialize",C.c_int,C.c_void_p,_Handle,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32))
        self.question_config = bind("questionnaire_set_question",C.c_int,C.c_void_p,_Handle,C.c_uint32,C.c_uint32)
        self.question_state = bind("questionnaire_get_state",C.c_int,C.c_void_p,_Handle,C.POINTER(_Handle),C.POINTER(C.c_uint32))
        self.question_choice = bind("questionnaire_choice_selected",C.c_int,C.c_void_p,_Handle,C.POINTER(C.c_uint32))
        self.question_submit = bind("questionnaire_submit",C.c_int,C.c_void_p,_Handle)
        self.question_next = bind("questionnaire_next",C.c_int,C.c_void_p,_Handle)
        self.question_previous = bind("questionnaire_previous",C.c_int,C.c_void_p,_Handle)
        self.speech_start = bind("speech_start",C.c_int,C.c_void_p,_Handle)
        self.speech_finish = bind("speech_finish",C.c_int,C.c_void_p,_Handle)
        self.speech_report = bind("speech_report",C.c_int,C.c_void_p,_Handle,C.c_char_p,C.c_uint32)
        self.speech_transcript = bind("speech_transcript",C.c_int,C.c_void_p,_Handle,C.c_void_p,C.c_uint32,C.POINTER(C.c_uint32))
        self.set_font_fallbacks = bind("set_font_fallbacks", C.c_int, C.c_void_p, C.POINTER(C.c_char_p), C.c_uint32)
        self.font_placeholders_supported = self.set_font_placeholders = None
        if all(hasattr(lib, "cui_bridge_" + name) for name in
               ("font_placeholders_supported_v1", "set_font_placeholders_v1")):
            self.font_placeholders_supported = bind("font_placeholders_supported_v1", C.c_int,
                                                    C.c_void_p, C.POINTER(C.c_uint32))
            self.set_font_placeholders = bind("set_font_placeholders_v1", C.c_int,
                                              C.c_void_p, C.c_uint32)
        self.abi_version = bind("abi_version", C.c_uint32)
        self.options_size = bind("options_size", C.c_uint32)
        self.status_message = bind("status_message", C.c_char_p, C.c_int)
        self.create = bind("create", C.c_void_p, C.POINTER(_Options), C.POINTER(C.c_int))
        self.destroy = bind("destroy", None, C.c_void_p)
        self.node_create = bind("node_create", C.c_int, C.c_void_p, _Handle,
                                C.c_int, C.c_char_p, C.POINTER(_Handle))
        self.node_remove = bind("node_remove", C.c_int, C.c_void_p, _Handle)
        self.set_text = bind("set_text", C.c_int, C.c_void_p, _Handle, C.c_char_p)
        self.set_gap = bind("set_gap", C.c_int, C.c_void_p, _Handle, C.c_float)
        self.set_variant = bind("set_button_variant", C.c_int, C.c_void_p, _Handle, C.c_int)
        self.set_responsive_notifications = None
        if hasattr(lib, "cui_bridge_set_responsive_notifications_v1"):
            self.set_responsive_notifications = bind("set_responsive_notifications_v1", C.c_int,
                                                     C.c_void_p, C.c_uint32)
        self.set_stepper_fill = None
        if hasattr(lib, "cui_bridge_set_stepper_fill"):
            self.set_stepper_fill = bind("set_stepper_fill", C.c_int, C.c_void_p, _Handle,
                                         C.c_uint32, C.c_uint32, C.c_float, C.c_float)
        self.set_stepper_wrapped_fill_v1 = None
        if hasattr(lib, "cui_bridge_set_stepper_wrapped_fill_v1"):
            self.set_stepper_wrapped_fill_v1 = bind("set_stepper_wrapped_fill_v1", C.c_int, C.c_void_p, _Handle,
                                         C.c_uint32, C.c_uint32, C.c_float, C.c_float)
        self.set_stepper_centered_fill_v1 = None
        if hasattr(lib, "cui_bridge_set_stepper_centered_fill_v1"):
            self.set_stepper_centered_fill_v1 = bind("set_stepper_centered_fill_v1", C.c_int, C.c_void_p, _Handle,
                                         C.c_uint32, C.c_uint32, C.c_float, C.c_float)
        self.set_stepper_visual = bind("set_stepper_visual", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.c_uint32, C.c_uint32)
        self.set_design_size = bind("set_design_size", C.c_int, C.c_void_p, _Handle, C.c_int)
        self.set_avatar_identity = bind("set_avatar_identity", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.c_uint32, C.c_uint32)
        self.set_avatar_placeholder = bind("set_avatar_placeholder", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.c_char_p)
        self.set_size = bind("set_button_size", C.c_int, C.c_void_p, _Handle, C.c_int)
        self.set_rounding = bind("set_button_rounding", C.c_int, C.c_void_p,
                                 _Handle, C.c_int, C.c_float)
        self.set_disabled = bind("set_disabled", C.c_int, C.c_void_p, _Handle,
                                  C.c_uint32)
        self.set_checked = bind("set_checked", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.set_value = bind("set_value", C.c_int, C.c_void_p, _Handle, C.c_double)
        self.set_range = bind("set_range", C.c_int, C.c_void_p, _Handle,
                              C.c_double, C.c_double, C.c_double)
        self.get_checked = bind("get_checked", C.c_int, C.c_void_p, _Handle, C.POINTER(C.c_uint32))
        self.get_value = bind("get_value", C.c_int, C.c_void_p, _Handle, C.POINTER(C.c_double))
        self.set_detail = bind("set_detail_text", C.c_int, C.c_void_p, _Handle, C.c_char_p)
        self.set_open = bind("set_open", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.set_selected = bind("set_selected", C.c_int, C.c_void_p, _Handle, _Handle)
        self.get_selected = bind("get_selected", C.c_int, C.c_void_p, _Handle, C.POINTER(_Handle))
        self.carousel_adjacent = self.carousel_step = None
        if all(hasattr(lib, "cui_bridge_" + name + "_v1") for name in
               ("carousel_adjacent", "carousel_step")):
            self.carousel_adjacent = bind("carousel_adjacent_v1", C.c_int, C.c_void_p,
                                           _Handle, C.c_uint32, C.POINTER(_Handle))
            self.carousel_step = bind("carousel_step_v1", C.c_int, C.c_void_p,
                                       _Handle, C.c_uint32, C.POINTER(_Handle))
        self.get_open = bind("get_open", C.c_int, C.c_void_p, _Handle, C.POINTER(C.c_uint32))
        self.set_anchor = bind("set_anchor", C.c_int, C.c_void_p, _Handle, _Handle)
        self.set_carousel_control_sizes = None
        if hasattr(lib, "cui_bridge_set_carousel_control_sizes_v1"):
            self.set_carousel_control_sizes = bind("set_carousel_control_sizes_v1", C.c_int,
                                                   C.c_void_p, _Handle, C.c_uint32, C.c_uint32)
        self.set_carousel_controls = None
        if hasattr(lib, "cui_bridge_set_carousel_controls_v1"):
            self.set_carousel_controls = bind("set_carousel_controls_v1", C.c_int,
                                              C.c_void_p, _Handle, C.c_uint32)
        self.set_carousel_looping = None
        if hasattr(lib, "cui_bridge_set_carousel_looping_v1"):
            self.set_carousel_looping = bind("set_carousel_looping_v1", C.c_int,
                                             C.c_void_p, _Handle, C.c_uint32)
        self.set_carousel_axis = None
        if hasattr(lib, "cui_bridge_set_carousel_axis_v1"):
            self.set_carousel_axis = bind("set_carousel_axis_v1", C.c_int,
                                          C.c_void_p, _Handle, C.c_uint32)
        self.set_carousel_fit = None
        if hasattr(lib, "cui_bridge_set_carousel_slide_fit_v1"):
            self.set_carousel_fit = bind("set_carousel_slide_fit_v1", C.c_int,
                                         C.c_void_p, _Handle, C.c_uint32)
        self.set_carousel_basis = None
        if hasattr(lib, "cui_bridge_set_carousel_slide_basis_v1"):
            self.set_carousel_basis = bind("set_carousel_slide_basis_v1", C.c_int,
                                           C.c_void_p, _Handle, C.c_float)
        self.set_visual = bind("set_visual_size", C.c_int, C.c_void_p, _Handle, C.c_float, C.c_float)
        self.set_total = bind("set_total", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.set_step_status = bind("set_step_status", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.set_scroll_extent = bind("set_scroll_extent", C.c_int, C.c_void_p, _Handle, C.c_float, C.c_float)
        self.queue_scroll = bind("queue_scroll", C.c_int, C.c_void_p, C.c_float, C.c_float, C.c_float, C.c_float)
        self.numeric_bounds = bind("numeric_part_bounds", C.c_int, C.c_void_p, _Handle,
                                  C.c_uint32, C.POINTER(_Rect))
        self.set_attachment = bind("set_attachment_status", C.c_int, C.c_void_p, _Handle, C.c_int)
        self.set_image = bind("set_image_rgba", C.c_int, C.c_void_p, _Handle, C.c_void_p,
                              C.c_uint32, C.c_uint32, C.c_uint32, C.c_uint32)
        self.set_time = bind("set_time", C.c_int, C.c_void_p, _Handle, _Time)
        self.get_time = bind("get_time", C.c_int, C.c_void_p, _Handle, C.POINTER(_Time))
        self.set_date = bind("set_date", C.c_int, C.c_void_p, _Handle, _Date)
        self.get_date = bind("get_date", C.c_int, C.c_void_p, _Handle, C.POINTER(_Date))
        self.set_color = bind("set_color_rgba", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.get_color = bind("get_color_rgba", C.c_int, C.c_void_p, _Handle, C.POINTER(C.c_uint32))
        self.color_bounds = bind("color_part_bounds", C.c_int, C.c_void_p, _Handle,
                                C.c_uint32, C.POINTER(_Rect))
        self.day_bounds = bind("calendar_day_bounds", C.c_int, C.c_void_p, _Handle,
                              _Date, C.POINTER(_Rect))
        self.resizable_bounds = bind("resizable_handle_bounds", C.c_int, C.c_void_p, _Handle, _Handle, C.POINTER(_Rect))
        self.set_text_format = bind("set_text_view_format", C.c_int, C.c_void_p, _Handle, C.c_uint32)
        self.select_text = bind("text_view_select", C.c_int, C.c_void_p, _Handle, C.c_uint32, C.c_uint32)
        self.copy_selection = bind("text_view_copy_selection", C.c_int, C.c_void_p, _Handle, C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32))
        self.set_hover = bind("set_button_hover_rgba", C.c_int, C.c_void_p, _Handle,
                              C.c_uint8, C.c_uint8, C.c_uint8, C.c_uint8)
        self.queue_pointer = bind("queue_pointer", C.c_int, C.c_void_p, C.c_int,
                                  C.c_float, C.c_float)
        self.queue_key = bind("queue_key", C.c_int, C.c_void_p, C.c_int, C.c_int,
                              C.c_uint32, C.c_uint32)
        self.step = bind("step", C.c_int, C.c_void_p, C.c_float)
        self.poll_event = bind("poll_event", C.c_int, C.c_void_p, C.POINTER(_Event))
        self.poll_event_ex = bind("poll_event_ex", C.c_int, C.c_void_p, C.POINTER(_EventEx),
                                   C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32))
        self.get_text = bind("get_text", C.c_int, C.c_void_p, _Handle,
                             C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32))
        self.queue_text = bind("queue_text", C.c_int, C.c_void_p, C.c_char_p)
        self.dropdown_bounds = bind("dropdown_part_bounds", C.c_int, C.c_void_p, _Handle,
                                    C.c_uint32, C.POINTER(_Rect))
        self.bounds = bind("node_bounds", C.c_int, C.c_void_p, _Handle, C.POINTER(_Rect))
        self.request_close = bind("request_close", C.c_int, C.c_void_p)
        if self.abi_version() != 1 or self.options_size() != C.sizeof(_Options):
            raise RuntimeError("Incompatible CUI bridge ABI")
        from .icons import bind_api as bind_icon_api
        bind_icon_api(self, bind)

    def check(self, status: int) -> None:
        if status != 0:
            message = self.status_message(status)
            raise BridgeError(status, message.decode("utf-8") if message else "unknown")


DesignSize = Literal["inherit", "xs", "sm", "base", "md", "lg", "xl", "2xl", "3xl", "4xl", "5xl", "6xl", "7xl", "8xl", "9xl"]
_SIZE = {name: i for i, name in enumerate(("inherit", "xs", "sm", "base", "md", "lg",
                                           "xl", "2xl", "3xl", "4xl", "5xl", "6xl",
                                           "7xl", "8xl", "9xl"))}
_KIND = {"row": 1, "column": 2, "label": 3, "button": 4, "checkbox": 5,
         "radio": 6, "switch": 7, "toggle": 8, "slider": 9, "progress": 10, "badge": 11, "input": 12, "textarea": 13, "number_input": 14, "collapsible": 15, "alert": 16, "radio_group": 17, "tabs": 18, "accordion": 19, "item": 20, "select": 21, "combobox": 22, "dropdown_button": 23, "dialog": 24, "alert_dialog": 25, "sheet": 26, "popover": 27, "tooltip": 28, "hover_card": 29, "avatar": 30, "bubble": 31, "empty_view": 32, "group_box": 33, "kbd": 34, "skeleton": 35, "spinner": 36, "tag": 37, "marker": 38, "shimmer": 39, "list_view": 40, "menu": 41, "pagination": 42, "rating": 43, "stepper": 44, "description_list": 45, "scrollable": 46, "status_bar": 47, "toolbar": 48, "title_bar": 49, "icon": 50, "message": 51, "attachment": 52, "image": 53, "tree": 54, "time_field": 55, "color_picker": 56, "calendar": 57, "date_picker": 58, "otp_input": 59, "form": 60, "input_group": 61, "notification": 62, "focus_trap": 63, "message_scroller": 64, "carousel": 65, "resizable": 66, "text_view": 67, "editor": 68, "chart": 69, "table": 70, "data_table": 71, "plot": 72, "command": 73, "virtual_list": 74, "sidebar": 75, "root_view": 76, "speech": 77, "questionnaire": 78, "dock": 79, "settings": 80}
_BOOLEAN_CHANGE_CONTROLS = {"checkbox", "switch", "toggle"}
_BOOLEAN = _BOOLEAN_CHANGE_CONTROLS | {"radio"}
_SCALAR_CHANGE_CONTROLS = {"slider", "number_input", "pagination", "rating"}
_NUMERIC = _SCALAR_CHANGE_CONTROLS | {"progress"}
_TEXT_CHANGE_CONTROLS = {"input", "textarea", "editor", "input_group"}
_SELECTION_CHANGE_CONTROLS = {"radio_group", "tabs", "select", "list_view", "stepper"}
_KIND["slider_model"] = 81
_KIND["configured_badge"] = 82
_KIND["button_group"] = 83
_RADIO_CONTENT_KINDS = {"row", "column", "label", "badge", "avatar", "kbd", "tag",
                        "icon", "image"}
_EDITABLE = {"input", "textarea", "number_input", "combobox"}
_GROUP = {"radio_group", "tabs", "accordion", "select", "combobox", "dropdown_button", "list_view", "menu", "stepper", "description_list", "status_bar", "toolbar", "title_bar"}
_SURFACE = {"dialog", "alert_dialog", "sheet", "popover"}
_HOVER = {"tooltip", "hover_card"}
_DETAIL = {"alert", "select", "combobox", "dropdown_button", "empty_view", "item", "message"} | _SURFACE
_VISUAL = {"avatar", "empty_view", "group_box", "skeleton", "spinner", "scrollable", "icon", "message"}
_DISABLED = {"button", "slider", "pagination", "rating", "collapsible", "item"} | _BOOLEAN | _EDITABLE | (_GROUP - {"description_list", "status_bar", "title_bar"}) | _HOVER
_NUMERIC |= {"attachment"}
_EDITABLE |= {"command", "otp_input", "input_group", "editor"}
_GROUP |= {"settings", "dock", "questionnaire", "sidebar", "command", "virtual_list", "table", "tree", "form", "input_group", "message_scroller", "carousel", "resizable"}
_DETAIL |= {"input", "textarea", "number_input", "attachment", "input_group", "notification", "editor"}
_VISUAL |= {"settings", "dock", "questionnaire", "sidebar", "command", "virtual_list", "chart", "table", "data_table", "plot", "attachment", "image", "tree", "color_picker", "date_picker", "form", "input_group", "message_scroller", "carousel", "resizable", "text_view", "editor"}
_DISABLED |= {"dock", "questionnaire", "speech", "sidebar", "command", "virtual_list", "chart", "data_table", "tree", "time_field", "color_picker", "calendar", "date_picker", "otp_input", "toolbar", "form", "input_group", "carousel", "resizable", "text_view", "editor"}
_SELECTED = _SELECTION_CHANGE_CONTROLS | {"sidebar", "combobox", "dropdown_button", "menu", "tree", "carousel"}
_SURFACE |= {"notification"}
_DISABLED.add("button_group")
_CHANGE = (_DISABLED - {"button", "accordion", "form"}) | {"message_scroller", "settings"}
_DISABLED.add("slider_model")  # No legacy CHANGE callback for the controlled route.
_DISABLED.add("configured_badge")
_CONSTRUCTOR_CONTAINER = {"root_view","row", "column", "collapsible", "item", "dialog", "alert_dialog", "sheet", "popover", "hover_card", "group_box", "scrollable", "focus_trap"}
_CONTAINER = _CONSTRUCTOR_CONTAINER | _GROUP | {"configured_badge", "button_group", "data_table"}
_VARIANT = {"primary": 0, "secondary": 1, "outline": 2, "ghost": 3}
_ROUND = {"theme": 0, "none": 1, "small": 2, "large": 3, "custom": 4}


@dataclass(frozen=True)
class Event:
    type: str
    node: "Widget"
    frame_sequence: int
    checked: bool = False
    value: float = 0.0
    text: str = ""
    selected_handle: tuple[int, int] = (0, 0)


@dataclass(frozen=True)
class LegacySnapshotV1:
    type: int
    checked_raw: int
    value: float
    text: str
    selected_handle: tuple[int, int]


@dataclass(frozen=True)
class NotificationV1:
    handle: tuple[int, int]
    node: "Widget | None"
    frame_sequence: int
    has_frame: bool
    node_kind: int
    legacy: LegacySnapshotV1
    kind: ClassVar[str] = "legacy"


@dataclass(frozen=True)
class ActivationNotificationV1(NotificationV1):
    kind: ClassVar[Literal["activation"]] = "activation"


@dataclass(frozen=True)
class BooleanChangeNotificationV1(NotificationV1):
    value: bool
    kind: ClassVar[Literal["boolean-change"]] = "boolean-change"


@dataclass(frozen=True)
class TableChangeNotificationV1(NotificationV1):
    reason: Literal["selection", "sort"]
    row: int
    column: int
    sort_column: int
    sort_direction: int
    kind: ClassVar[Literal["table-change"]] = "table-change"


@dataclass(frozen=True)
class _DataTableInteractionNotificationV1(NotificationV1):
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["data-table-interaction"]] = "data-table-interaction"


@dataclass(frozen=True)
class DataTableSelectionNotificationV1(_DataTableInteractionNotificationV1):
    """Previous and applied selection. Zero means no row or column."""

    previous_row_key: int
    row_key: int
    previous_column: int
    column: int
    mode: Literal["row", "column", "cell"]
    reason: ClassVar[Literal["selection"]] = "selection"
    phase: ClassVar[Literal["change"]] = "change"


DataTableSortDirection = Literal["default", "ascending", "descending"]


@dataclass(frozen=True)
class DataTableSortNotificationV1(_DataTableInteractionNotificationV1):
    """Previous and applied sort. The app still owns ordering of row data."""

    previous_column: int
    column: int
    previous_direction: DataTableSortDirection
    direction: DataTableSortDirection
    reason: ClassVar[Literal["sort"]] = "sort"
    phase: ClassVar[Literal["change"]] = "change"


@dataclass(frozen=True)
class DataTableActivationNotificationV1(_DataTableInteractionNotificationV1):
    """Invocation of a keyed body cell, even if it was already selected."""

    row_key: int
    column: int
    reason: ClassVar[Literal["activate"]] = "activate"
    phase: ClassVar[Literal["activate"]] = "activate"


@dataclass(frozen=True)
class DataTableContextRequestV1(_DataTableInteractionNotificationV1):
    """Request for a contextual action. Header requests have row key zero."""

    row_key: int
    column: int
    area: Literal["cell", "column-header"]
    reason: ClassVar[Literal["context"]] = "context"
    phase: ClassVar[Literal["request"]] = "request"


DataTableInteractionNotificationV1 = (DataTableSelectionNotificationV1 |
                                      DataTableSortNotificationV1 |
                                      DataTableActivationNotificationV1 |
                                      DataTableContextRequestV1)
_DATA_TABLE_SORT_DIRECTIONS: tuple[DataTableSortDirection, ...] = (
    "default", "ascending", "descending",
)


def _decode_data_table_interaction(raw, common, selected) -> DataTableInteractionNotificationV1:
    notice = raw.payload.data_table_interaction
    handle = common[0]
    kind_by_reason = {1: 2, 2: 2, 3: 1, 4: 5}
    if (raw.kind != kind_by_reason.get(notice.reason) or raw.node_kind != _KIND["data_table"] or
            not all(handle) or not raw.frame_sequence or raw.text_length or
            raw.legacy.checked or raw.legacy.value != 0 or selected != (0, 0) or
            notice.reserved or notice.flags & ~6 or
            notice.source not in ((2, 3, 4) if notice.flags & 4 else (0,)) or
            (not notice.flags & 2 and notice.event_index != 0)):
        raise BridgeError(8, "invalid DataTable interaction")
    evidence = ({2: "pointer", 3: "keyboard", 4: "accessibility"}.get(notice.source),
                notice.event_index if notice.flags & 2 else None)
    if notice.reason == 1:
        selection = notice.value.selection
        if (selection.reserved or selection.mode >= len(_DATA_TABLE_SELECTION_MODES) or
                selection.previous_column > _DATA_TABLE_MAX_COLUMNS or selection.column > _DATA_TABLE_MAX_COLUMNS):
            raise BridgeError(8, "invalid DataTable selection")
        return DataTableSelectionNotificationV1(
            *common, *evidence, selection.previous_row, selection.row,
            selection.previous_column, selection.column, _DATA_TABLE_SELECTION_MODES[selection.mode])
    if notice.reason == 2:
        sort = notice.value.sort
        if (sort.previous_column > _DATA_TABLE_MAX_COLUMNS or not 1 <= sort.column <= _DATA_TABLE_MAX_COLUMNS or
                sort.previous_direction >= len(_DATA_TABLE_SORT_DIRECTIONS) or
                sort.direction >= len(_DATA_TABLE_SORT_DIRECTIONS)):
            raise BridgeError(8, "invalid DataTable sort")
        return DataTableSortNotificationV1(
            *common, *evidence, sort.previous_column, sort.column,
            _DATA_TABLE_SORT_DIRECTIONS[sort.previous_direction],
            _DATA_TABLE_SORT_DIRECTIONS[sort.direction])
    target = notice.value.target
    if (target.reserved or not 1 <= target.column <= _DATA_TABLE_MAX_COLUMNS or
            target.area not in (1, 2) or bool(target.row) != (target.area == 1) or
            (notice.reason == 3 and target.area != 1)):
        raise BridgeError(8, "invalid DataTable target")
    if notice.reason == 3:
        return DataTableActivationNotificationV1(*common, *evidence, target.row, target.column)
    return DataTableContextRequestV1(
        *common, *evidence, target.row, target.column, "cell" if target.area == 1 else "column-header")


@dataclass(frozen=True)
class _DataTableGeometryNotificationV1(NotificationV1):
    column: int  # Stable one-based source key.
    source: Literal["pointer", "keyboard"] | None
    event_index: int | None
    kind: ClassVar[Literal["data-table-geometry"]] = "data-table-geometry"
    phase: ClassVar[Literal["change"]] = "change"


@dataclass(frozen=True)
class DataTableColumnWidthNotificationV1(_DataTableGeometryNotificationV1):
    previous_width: float
    width: float
    reason: ClassVar[Literal["width"]] = "width"


@dataclass(frozen=True)
class DataTableColumnMoveNotificationV1(_DataTableGeometryNotificationV1):
    previous_index: int  # Zero-based display positions at the operation.
    index: int
    reason: ClassVar[Literal["move"]] = "move"


DataTableGeometryNotificationV1 = DataTableColumnWidthNotificationV1 | DataTableColumnMoveNotificationV1


def _decode_data_table_geometry(raw, common, selected) -> DataTableGeometryNotificationV1:
    notice = raw.payload.data_table_geometry
    if (raw.kind != 2 or raw.node_kind != _KIND["data_table"] or not all(common[0]) or
            not raw.frame_sequence or raw.text_length or raw.legacy.checked or
            raw.legacy.value != 0 or selected != (0, 0) or
            not 1 <= notice.column <= _DATA_TABLE_MAX_COLUMNS or notice.flags & ~6 or
            notice.source not in ((2, 3) if notice.flags & 4 else (0,)) or
            (not notice.flags & 2 and notice.event_index != 0)):
        raise BridgeError(8, "invalid DataTable column event")
    evidence = (notice.column, {2: "pointer", 3: "keyboard"}.get(notice.source),
                notice.event_index if notice.flags & 2 else None)
    if notice.reason == 1:
        previous, width = notice.value.resize.previous_width, notice.value.resize.width
        if previous != width and 16 <= previous <= 65536 and 16 <= width <= 65536:
            return DataTableColumnWidthNotificationV1(*common, *evidence, previous, width)
    elif notice.reason == 2:
        previous, index = notice.value.move.previous_index, notice.value.move.index
        if previous != index and max(previous, index) < _DATA_TABLE_MAX_COLUMNS:
            return DataTableColumnMoveNotificationV1(*common, *evidence, previous, index)
    raise BridgeError(8, "invalid DataTable column change")


@dataclass(frozen=True)
class _DataTableRowHeaderNotificationV1(NotificationV1):
    row_key: int
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["data-table-row-header"]] = "data-table-row-header"


@dataclass(frozen=True)
class DataTableRowHeaderActivationV1(_DataTableRowHeaderNotificationV1):
    reason: ClassVar[Literal["activate"]] = "activate"
    phase: ClassVar[Literal["activate"]] = "activate"


@dataclass(frozen=True)
class DataTableRowHeaderContextRequestV1(_DataTableRowHeaderNotificationV1):
    source: Literal["pointer"] | None
    reason: ClassVar[Literal["context"]] = "context"
    phase: ClassVar[Literal["request"]] = "request"


DataTableRowHeaderNotificationV1 = DataTableRowHeaderActivationV1 | DataTableRowHeaderContextRequestV1


def _decode_data_table_row_header(raw, common, selected) -> DataTableRowHeaderNotificationV1:
    event = raw.payload.data_table_row_header
    sources = ((2, 3, 4) if event.reason == 1 else (2,)) if event.flags & 4 else (0,)
    if ({1: 1, 2: 5}.get(event.reason) != raw.kind or
            raw.node_kind != _KIND["data_table"] or not all(common[0]) or
            not raw.frame_sequence or raw.text_length or raw.legacy.checked or
            raw.legacy.value != 0 or selected != (0, 0) or not event.row or event.reserved or
            event.flags & ~6 or event.source not in sources or
            (not event.flags & 2 and event.event_index != 0)):
        raise BridgeError(8, "invalid DataTable row header notification")
    record = DataTableRowHeaderActivationV1 if event.reason == 1 else DataTableRowHeaderContextRequestV1
    return record(*common, event.row, {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(event.source),
                  event.event_index if event.flags & 2 else None)


@dataclass(frozen=True)
class DataTableSelectionSetNotificationV1(NotificationV1):
    """An applied multi-selection change with independent source-key snapshots."""

    mode: DataTableSelectionMode
    previous_primary: DataTableSelectionPair
    primary: DataTableSelectionPair
    previous: tuple[DataTableSelectionPair, ...]
    value: tuple[DataTableSelectionPair, ...]
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["data-table-selection-set"]] = "data-table-selection-set"
    phase: ClassVar[Literal["change"]] = "change"


def _decode_table_selection_set(raw, common, selected, buffers) -> DataTableSelectionSetNotificationV1:
    notice = raw.payload.data_table_set
    if (raw.kind != 2 or raw.node_kind != _KIND["data_table"] or not all(common[0]) or
            not raw.frame_sequence or raw.text_length or raw.legacy.checked or
            raw.legacy.value != 0 or selected != (0, 0) or any(notice.reserved) or
            notice.mode >= len(_DATA_TABLE_SELECTION_MODES) or notice.flags & ~6 or
            notice.source not in ((2, 3, 4) if notice.flags & 4 else (0,)) or
            (not notice.flags & 2 and notice.event_index != 0)):
        raise BridgeError(8, "invalid DataTable selection-set notification")
    previous = _copy_table_selection_pairs(buffers.previous, buffers.required_previous_count)
    value = _copy_table_selection_pairs(buffers.value, buffers.required_value_count)
    for items in (previous, value):
        if (any(not _valid_table_selection_pair(pair, notice.mode) for pair in items) or
                any(left >= right for left, right in zip(items, items[1:]))):
            raise BridgeError(8, "invalid DataTable selection snapshot")
    before = DataTableSelectionPair(notice.previous_row, notice.previous_column)
    primary = DataTableSelectionPair(notice.row, notice.column)
    for pair in (before, primary):
        if (pair.row_key or pair.column) and not _valid_table_selection_pair(pair, notice.mode):
            raise BridgeError(8, "invalid DataTable primary selection")
    if before == primary and previous == value:
        raise BridgeError(8, "unchanged DataTable selection snapshot")
    return DataTableSelectionSetNotificationV1(
        *common, _DATA_TABLE_SELECTION_MODES[notice.mode], before, primary, previous, value,
        {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(notice.source),
        notice.event_index if notice.flags & 2 else None)


@dataclass(frozen=True)
class DataTableLoadMore:
    """Copied viewport demand from a successful frame, with an exclusive end index."""

    frame_sequence: int
    row_count: int
    visible_begin: int
    visible_end: int
    last_row_key: int
    capacity: int


@dataclass(frozen=True)
class SurfaceCloseNotificationV1(NotificationV1):
    result: int
    kind: ClassVar[Literal["surface-close"]] = "surface-close"


@dataclass(frozen=True)
class LegacyNotificationV1(NotificationV1):
    selected_node: "Widget | None"
    kind: ClassVar[Literal["legacy"]] = "legacy"


@dataclass(frozen=True)
class ScalarChangeNotificationV1(NotificationV1):
    value: float
    kind: ClassVar[Literal["scalar-change"]] = "scalar-change"


@dataclass(frozen=True)
class TextChangeNotificationV1(NotificationV1):
    text: str
    kind: ClassVar[Literal["text-change"]] = "text-change"


@dataclass(frozen=True)
class SelectionChangeNotificationV1(NotificationV1):
    selected_handle: tuple[int, int]
    selected_node: "Widget | None"
    kind: ClassVar[Literal["selection-change"]] = "selection-change"


ValueNotificationV1 = (NotificationV1 | ScalarChangeNotificationV1 |
                       TextChangeNotificationV1 | SelectionChangeNotificationV1)


@dataclass(frozen=True)
class AttachmentActionNotificationV1(NotificationV1):
    action: Literal["open", "remove", "retry"]
    part: Literal["unknown", "card", "remove", "media-retry", "description-retry"]
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["attachment-action"]] = "attachment-action"


ComponentNotificationV1 = ValueNotificationV1 | AttachmentActionNotificationV1


@dataclass(frozen=True)
class DialogActionNotificationV1(NotificationV1):
    """Copied activation for a direct named Footer Button."""

    dialog_handle: tuple[int, int]
    dialog: "Widget | None"
    role: Literal["confirm", "cancel", "close"]
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["dialog-action"]] = "dialog-action"


DialogCloseCause = Literal["confirm", "cancel", "close-icon", "escape", "outside-press", "request"]


@dataclass(frozen=True)
class DialogCloseNotificationV1(NotificationV1):
    """Copied completed dismissal with a known cause and optional input evidence."""

    result: int
    cause: DialogCloseCause
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["dialog-close"]] = "dialog-close"


@dataclass(frozen=True)
class ComboBoxChangeNotificationV1(NotificationV1):
    """An owned query or selection snapshot from the retained ComboBox."""

    reason: Literal["query", "selection"]
    query: str
    selected_handle: tuple[int, int]
    selected_node: "Widget | None"
    kind: ClassVar[Literal["combobox-change"]] = "combobox-change"


@dataclass(frozen=True)
class MenuCommandNotificationV1(NotificationV1):
    """Copied Item activation from a retained Menu or DropdownButton."""

    command_handle: tuple[int, int]
    command_node: "Widget | None"
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["menu-command"]] = "menu-command"


@dataclass(frozen=True)
class DisclosureChangeNotificationV1(NotificationV1):
    """Applied expansion of an Accordion Item or a Collapsible."""

    owner_handle: tuple[int, int]
    owner_node: "Widget | None"
    previous: bool
    expanded: bool
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["disclosure-change"]] = "disclosure-change"


@dataclass(frozen=True)
class DateChangeNotificationV1(NotificationV1):
    """An owned Gregorian (year, month, day) from a Calendar or DatePicker."""

    date: tuple[int, int, int]
    kind: ClassVar[Literal["date-change"]] = "date-change"


@dataclass(frozen=True)
class TimeChangeNotificationV1(NotificationV1):
    """An owned 24-hour (hour, minute, second) from a default TimeField."""

    time: tuple[int, int, int]
    kind: ClassVar[Literal["time-change"]] = "time-change"


@dataclass(frozen=True)
class ColorChangeNotificationV1(NotificationV1):
    """An owned packed RRGGBBAA value from a ColorPicker."""

    rgba: int
    kind: ClassVar[Literal["color-change"]] = "color-change"


@dataclass(frozen=True)
class CommandNotificationV1(NotificationV1):
    """Copied Command query, selection or Item activation from the shared queue."""

    reason: Literal["query", "selection", "activate"]
    related_handle: tuple[int, int]
    related_node: "Widget | None"
    query: str | None
    source: Literal["programmatic", "pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["command"]] = "command"


@dataclass(frozen=True)
class _TreeChangeNotificationV1(NotificationV1):
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["tree-change"]] = "tree-change"


@dataclass(frozen=True)
class TreeSelectionNotificationV1(_TreeChangeNotificationV1):
    """A committed Tree selection and its previous Item identity."""

    previous_handle: tuple[int, int]
    previous_node: "Widget | None"
    selected_handle: tuple[int, int]
    selected_node: "Widget | None"
    reason: ClassVar[Literal["selection"]] = "selection"


@dataclass(frozen=True)
class TreeExpansionNotificationV1(_TreeChangeNotificationV1):
    """A branch Item's committed expansion state and its owning Tree identity."""

    tree_handle: tuple[int, int]
    tree_node: "Widget | None"
    expanded: bool
    reason: ClassVar[Literal["expansion"]] = "expansion"


TreeChangeNotificationV1 = TreeSelectionNotificationV1 | TreeExpansionNotificationV1


@dataclass(frozen=True)
class TreeActivationNotificationV1(NotificationV1):
    """An invoked Item and its historical owner Tree."""

    tree_handle: tuple[int, int]
    tree_node: "Widget | None"
    source: Literal["pointer", "keyboard", "accessibility"] | None
    event_index: int | None
    kind: ClassVar[Literal["tree-activation"]] = "tree-activation"


@dataclass(frozen=True)
class InputSubmitNotificationV1(NotificationV1):
    """Copied value and optional keyboard evidence from an eligible Enter."""

    text: str | None
    source: Literal["keyboard"] | None
    event_index: int | None
    modifiers: int | None
    kind: ClassVar[Literal["input-submit"]] = "input-submit"
    type: ClassVar[Literal["submit"]] = "submit"


_DIALOG_CLOSE_CAUSES: tuple[DialogCloseCause, ...] = (
    "confirm", "cancel", "close-icon", "escape", "outside-press", "request",
)
_ATTACHMENT_ACTION_TAG = 8
_ATTACHMENT_ACTION_CATEGORY = 1 << _ATTACHMENT_ACTION_TAG
_SURFACE_CLOSE_TAG = 6
_DIALOG_ACTION_TAG = 9
_DIALOG_CLOSE_TAG = 10
_DIALOG_ACTION_CATEGORY = 1 << _DIALOG_ACTION_TAG
_DIALOG_CLOSE_CATEGORY = 1 << _DIALOG_CLOSE_TAG
_COMBOBOX_TAG = 11
_COMBOBOX_CATEGORY = 1 << _COMBOBOX_TAG
_MENU_COMMAND_TAG = 12
_MENU_COMMAND_CATEGORY = 1 << _MENU_COMMAND_TAG
_DATE_TAG = 13
_TIME_TAG = 14
_COLOR_TAG = 15
_DATE_CATEGORY = 1 << _DATE_TAG
_TIME_CATEGORY = 1 << _TIME_TAG
_COLOR_CATEGORY = 1 << _COLOR_TAG
_PICKER_CATEGORIES = _DATE_CATEGORY | _TIME_CATEGORY | _COLOR_CATEGORY
_PICKER_CHANGE_CATEGORY = {
    "calendar": _DATE_CATEGORY, "date_picker": _DATE_CATEGORY,
    "time_field": _TIME_CATEGORY, "color_picker": _COLOR_CATEGORY,
}
_COMMAND_TAG = 16
_COMMAND_CATEGORY = 1 << _COMMAND_TAG
_TREE_TAG = 17
_TREE_ACTIVATION_TAG = 18
_TREE_CATEGORY = 1 << _TREE_TAG
_TREE_ACTIVATION_CATEGORY = 1 << _TREE_ACTIVATION_TAG
_INPUT_SUBMIT_TAG = 19
_INPUT_SUBMIT_CATEGORY = 1 << _INPUT_SUBMIT_TAG
_INPUT_SUBMIT_KINDS = {"input", "input_group"}
_DISCLOSURE_TAG = 20
_DISCLOSURE_CATEGORY = 1 << _DISCLOSURE_TAG
_DATA_TABLE_INTERACTION_TAG = 21
_DATA_TABLE_INTERACTION_CATEGORY = 1 << _DATA_TABLE_INTERACTION_TAG
_DATA_TABLE_GEOMETRY_TAG = 22
_DATA_TABLE_GEOMETRY_CATEGORY = 1 << _DATA_TABLE_GEOMETRY_TAG
_DATA_TABLE_SET_TAG = 23
_DATA_TABLE_SET_CATEGORY = 1 << _DATA_TABLE_SET_TAG
_DATA_TABLE_ROW_HEADER_TAG = 24
_DATA_TABLE_ROW_HEADER_CATEGORY = 1 << _DATA_TABLE_ROW_HEADER_TAG
_SCALAR_CHANGE_TAG = 2
_SCALAR_CHANGE_CATEGORY = 1 << _SCALAR_CHANGE_TAG
_TEXT_CHANGE_TAG = 3
_TEXT_CHANGE_CATEGORY = 1 << _TEXT_CHANGE_TAG
_SELECTION_CHANGE_TAG = 4
_SELECTION_CHANGE_CATEGORY = 1 << _SELECTION_CHANGE_TAG
_VALUE_NOTIFICATION_CATEGORIES = _SCALAR_CHANGE_CATEGORY | _TEXT_CHANGE_CATEGORY | _SELECTION_CHANGE_CATEGORY
InteractionNotificationCategoryV1 = Literal[
    "scalar", "text", "selection", "attachment-action", "dialog-action", "dialog-close",
    "combobox-change", "menu-command", "date-change", "time-change", "color-change",
    "command", "tree-change", "tree-activation", "input-submit", "disclosure-change",
    "button-group-change", "data-table-interaction", "data-table-geometry", "data-table-selection-set",
    "data-table-row-header",
]
_INTERACTION_VALUE_CATEGORIES_V1: dict[int, InteractionNotificationCategoryV1] = {
    _SCALAR_CHANGE_CATEGORY: "scalar",
    _TEXT_CHANGE_CATEGORY: "text",
    _SELECTION_CHANGE_CATEGORY: "selection",
    _ATTACHMENT_ACTION_CATEGORY: "attachment-action",
    _DIALOG_ACTION_CATEGORY: "dialog-action",
    _DIALOG_CLOSE_CATEGORY: "dialog-close",
    _COMBOBOX_CATEGORY: "combobox-change",
    _MENU_COMMAND_CATEGORY: "menu-command",
    _DATE_CATEGORY: "date-change",
    _TIME_CATEGORY: "time-change",
    _COLOR_CATEGORY: "color-change",
    _COMMAND_CATEGORY: "command",
    _TREE_CATEGORY: "tree-change",
    _TREE_ACTIVATION_CATEGORY: "tree-activation",
    _INPUT_SUBMIT_CATEGORY: "input-submit",
    _DISCLOSURE_CATEGORY: "disclosure-change",
    _DATA_TABLE_INTERACTION_CATEGORY: "data-table-interaction",
    _DATA_TABLE_GEOMETRY_CATEGORY: "data-table-geometry",
    _DATA_TABLE_SET_CATEGORY: "data-table-selection-set",
    _DATA_TABLE_ROW_HEADER_CATEGORY: "data-table-row-header",
}
_INTERACTION_VALUE_MASK_V1 = sum(_INTERACTION_VALUE_CATEGORIES_V1)

AttachmentSlotRole = Literal["media", "overlay", "metadata", "actions"]
_ATTACHMENT_SLOT_ROLES = {"media": 1, "overlay": 2, "metadata": 3, "actions": 4}

NotificationSlotRole = Literal["body", "actions"]
_NOTIFICATION_SLOT_ROLES = {"body": 1, "actions": 2}
_LEGACY_NOTIFICATION_CONTENT_KINDS = {
    "row", "column", "label", "badge", "configured_badge", "avatar", "kbd", "tag", "icon",
    "image", "button", "button_group", "checkbox", "switch", "toggle", "slider", "progress",
    "input", "textarea", "number_input", "spinner", "skeleton",
}


class Widget:
    def __init__(self, kind: str, key: str | None = None, text: str = ""):
        if kind not in _KIND:
            raise ValueError(kind)
        self.kind = kind
        self.key = key
        self._text = text
        self._children: list[Widget] = []
        self._text_defaults = None
        self._gap = 0.0
        self._root_padding = 0.0
        self._question_flags = None
        self._variant = "primary"
        self._size = "base"
        self._design_size = None
        self._disclosure_config: DisclosureConfig | None = None
        self._disclosure_style: DisclosureTriggerStyle | None = None
        self._stepper_visual = None
        self._stepper_fill = None
        self._stepper_wrapped_fill = None
        self._stepper_centered_fill = None
        self._avatar_identity = None
        self._avatar_placeholder = None
        self._part_shadow_styles = {}
        self._shadow_style = None
        self._rounding = "theme"
        self._radius = 0.0
        self._disabled = False
        self._tree_row_activation = False
        self._checked = False
        self._radio_motion = False
        self._radio_tab_index: int | None = None
        self._radio_paints: dict[RadioPaintLayer, RadioPaint] | None = None
        self._radio_content = False
        self._kbd_stroke = None
        self._kbd_style = None
        self._radio_tooltip: tuple[bytes, int] | None = None
        self._detail = ""
        self._input_layout = None
        self._input_placeholder = b""
        self._textarea_layout = None
        self._suppressed_edit_keys = None
        self._capture_submit = False
        self._submit_callback: Callable[[InputSubmitNotificationV1], object] | None = None
        self._open = False
        self._open_set = False
        self._button_focus: ButtonFocus = "legacy"
        self._button_paints: dict[ButtonPaintPhase, ButtonPaint] | None = None
        self._notification_auto_hide = None
        self._notification_card_style = None
        self._notification_close_style = None
        self._notification_slot: int | None = None
        self._checked_set = False
        self._selected: Widget | None = None
        self._anchor: Widget | None = None
        self._extent: tuple[float, float] | None = None
        self._virtual_list_axis = "vertical"
        self._carousel_axis = "horizontal"
        self._carousel_control_sizes = (0, 0)
        self._carousel_controls = 0
        self._carousel_looping = False
        self._carousel_fit = False
        self._carousel_basis = 0.0
        self._visual: tuple[float, float] | None = None
        self._total = 5 if kind == "rating" else 6 if kind == "otp_input" else 10
        self._chart_data = ()
        self._chart_kind = 0
        self._plot_points = ()
        self._matrix = None
        self._capture_data_table_interactions = False
        self._data_table_interaction_callback: Callable[[DataTableInteractionNotificationV1], object] | None = None
        self._table_columns: tuple[DataTableColumnLayout, ...] | None = None
        self._capture_table_column_events = False
        self._table_column_callback: Callable[[DataTableGeometryNotificationV1], object] | None = None
        self._table_row_header_width: float | None = None
        self._pinned_table_column_count = 0
        self._table_loading = False
        self._table_content = None
        self._capture_table_row_header_events = False
        self._table_row_header_callback: Callable[[DataTableRowHeaderNotificationV1], object] | None = None
        self._table_selection_capacity = 0
        self._initial_table_selection: tuple[DataTableSelectionPair, ...] = ()
        self._capture_table_selection_sets = False
        self._table_selection_set_callback: Callable[[DataTableSelectionSetNotificationV1], object] | None = None
        self._load_more_threshold: int | None = None
        self._selection_mode = 0
        self._text_format = 0
        self._panel_size = None
        self._attachment = 0
        self._carousel_slot = None
        self._dialog_slot = None
        self._dialog_config = None
        self._dialog_action = 0
        self._dialog_action_callback: Callable[[DialogActionNotificationV1], object] | None = None
        self._close_notification_callback: Callable[
            [DialogCloseNotificationV1 | SurfaceCloseNotificationV1], object] | None = None
        self._boolean_change_callback: Callable[[BooleanChangeNotificationV1], object] | None = None
        self._scalar_change_callback: Callable[[ScalarChangeNotificationV1], object] | None = None
        self._text_change_callback: Callable[[TextChangeNotificationV1], object] | None = None
        self._selection_change_callback: Callable[[SelectionChangeNotificationV1], object] | None = None
        self._picker_change_callback: Callable[..., object] | None = None
        self._combobox_change_callback: Callable[[ComboBoxChangeNotificationV1], object] | None = None
        self._menu_command_callback: Callable[[MenuCommandNotificationV1], object] | None = None
        self._attachment_action_callback: Callable[[AttachmentActionNotificationV1], object] | None = None
        self._disclosure_change_callback: Callable[[DisclosureChangeNotificationV1], object] | None = None
        self._command_change_callback: Callable[[CommandNotificationV1], object] | None = None
        self._command_activate_callback: Callable[[CommandNotificationV1], object] | None = None
        self._tree_change_callback: Callable[[TreeChangeNotificationV1], object] | None = None
        self._tree_activate_callback: Callable[[TreeActivationNotificationV1], object] | None = None
        self._attachment_slot: tuple[int, float] | None = None
        self._image = None
        self._time = (0, 0, 0)
        self._date = (2026, 1, 1)
        self._color = 0x000000FF
        self._step_status: int | None = None
        self._value = 1.0 if kind == "pagination" else 0.0
        self._range = ((1.0,10.0,1.0) if kind == "pagination" else
                       (0.0,5.0,1.0) if kind == "rating" else (0.0,1.0,0.01))
        self._hover: tuple[int, int, int, int] | None = None
        self._close_callback: Callable[[Event], object] | None = None
        self._change_callback: Callable[[Event], object] | None = None
        self._callback: Callable[[Event], object] | None = None
        self._app: App | None = None
        self._handle: _Handle | None = None
        self._disposed = False

    def text_defaults(self, size: float | None = None, tint: int | None = None) -> "Widget":
        """Replace Row/Column text refinements; omitted fields inherit, no arguments reset."""
        if self._disposed:
            raise RuntimeError("widget belongs to a disposed App")
        if self.kind not in ("row", "column"):
            raise TypeError("text_defaults requires Row or Column")
        if size is not None and (type(size) not in (int, float) or not 0 <= size <= 4096):
            raise ValueError("size must be finite and in [0, 4096]")
        if tint is not None and (type(tint) is not int or not 0 <= tint <= 0xffffffff):
            raise ValueError("tint must be numeric 0xRRGGBBAA or None")
        values = (C.c_float(size or 0).value, tint or 0, int(tint is not None))
        if size and not values[0]:
            raise ValueError("size underflows a bridge float")
        if self._app is not None:
            if not self._app.supports_text_defaults():
                raise RuntimeError("text defaults unavailable in this bridge")
            self._change("set_text_defaults", *values)
        self._text_defaults = values
        return self

    def kbd_style(self, style=None) -> "Widget":
        """Replace retained Kbd styling; None restores defaults."""
        if self.kind != "kbd" or self._disposed:
            raise ValueError("kbd_style requires a live Kbd")
        wire = style_wire(style)
        if self._app is not None and (wire is not None or self._kbd_style is not None):
            if not self._app.supports_kbd_style():
                raise RuntimeError("Kbd style requires cui_bridge_set_kbd_style_v1")
            self._change("set_kbd_style", C.byref(wire) if wire is not None else None)
        self._kbd_style = wire
        return self

    def _change(self, name: str, *args) -> None:
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is None:
            return
        app = self._app
        app._ensure_open()
        assert self._handle is not None
        fn = getattr(app._api, name)
        app._api.check(fn(app._ptr, self._handle, *args))

    def action(self, button: "Widget") -> "Widget":
        if self.kind != "notification":
            raise ValueError("action requires a Notification owner")
        if self._app is not None or self._disposed:
            raise RuntimeError("Set action before mounting")
        if not isinstance(button, Widget) or button.kind != "button":
            raise TypeError("Notification action requires a Button")
        if any(child._notification_slot != _NOTIFICATION_SLOT_ROLES["body"]
               for child in self._children):
            raise ValueError("Notification accepts one action")
        if button._app is not None or button._disposed:
            raise ValueError("Notification action must be unattached")
        self._children.append(button)
        return self

    def children(self, *children: "Widget") -> "Widget":
        from .dialog_composition import validate_children
        validate_children(self, children)
        is_attachment = self.kind == "attachment"
        is_notification = self.kind == "notification"
        if not is_attachment and not is_notification and self.kind not in _CONTAINER:
            raise ValueError("component does not accept children")
        if self._app is not None:
            raise RuntimeError("Mount children before attaching the tree")
        if any(not isinstance(child, Widget) for child in children):
            raise TypeError("children must be widgets")
        is_data_table = self.kind == "data_table"
        if any((child._table_content is not None) != is_data_table for child in children):
            raise ValueError("use data_table_content() as a direct child of a DataTable")
        if is_data_table:
            addresses = [child._table_content for child in (*self._children, *children)]
            if len(addresses) > 64 or len(set(addresses)) != len(addresses):
                raise ValueError("DataTable accepts up to 64 distinct content addresses")
        if any((child._notification_slot is not None) != is_notification for child in children):
            raise ValueError("use notification_slot() as a direct child of a Notification")
        if is_notification:
            roles = [child._notification_slot or _NOTIFICATION_SLOT_ROLES["actions"]
                     for child in (*self._children, *children)]
            if len(set(roles)) != len(roles):
                raise ValueError("Notification accepts one Body and one action position")
        if self.kind in _GROUP and any(child.kind != "item" and not (self.kind == "carousel" and child._carousel_slot in (1, 2)) for child in children):
            raise ValueError("groups require item children")
        if any((child._attachment_slot is not None) != is_attachment for child in children):
            raise ValueError("use attachment_slot() as a direct child of an Attachment")
        if is_attachment:
            roles = [slot[0] for child in (*self._children, *children)
                     if (slot := child._attachment_slot) is not None]
            if len(set(roles)) != len(roles):
                raise ValueError("Attachment accepts one slot per role")
        if self.kind in ("carousel", "item"):
            roles = [child._carousel_slot for child in (*self._children, *children)
                     if child._carousel_slot is not None]
            if len(set(roles)) != len(roles):
                raise ValueError("Carousel accepts one slot per role")
        for child in children:
            if child._carousel_slot is not None and self.kind != ("item" if child._carousel_slot == 3 else "carousel"):
                raise ValueError("Carousel slot requires its direct Carousel or Item owner")
        self._children.extend(children)
        return self

    def box_shadows(self, layers, radii=CornerRadii()) -> "Widget":
        if self.kind not in {"row","column","label","button","input","badge"}:
            raise ValueError("box shadows support row/column/label/button/input/badge roots only")
        style = layers if isinstance(layers,(ShadowStyle,PresetShadowStyle)) else ShadowStyle(layers,radii)
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            self._app._ensure_open()
            wire = style._wire(self._app._api)
            self._change("set_box_shadows_v1",224,C.byref(wire))
        self._part_shadow_styles.pop(ShadowPart.ROOT,None)
        self._shadow_style = style
        return self

    def shadow_preset(self, preset, radii=CornerRadii()) -> "Widget":
        return self.box_shadows(ShadowStyle.preset(preset,radii))

    def reset_box_shadows(self) -> "Widget":
        if self.kind not in {"row","column","label","button","input","badge"}:
            raise ValueError("unsupported shadow root")
        self._change("reset_box_shadows")
        self._part_shadow_styles.pop(ShadowPart.ROOT,None)
        self._shadow_style = None
        return self

    def part_shadows(self, part, layers, radii=CornerRadii()) -> "Widget":
        role=canonical_part(self.kind,part)
        style=layers if isinstance(layers,(ShadowStyle,PresetShadowStyle)) else ShadowStyle(layers,radii)
        if self._disposed:raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            self._app._ensure_open()
            target=target_value(part);wire=style._wire(self._app._api)
            self._change("set_target_box_shadows_v1",16,C.byref(target),224,C.byref(wire))
        self._part_shadow_styles[role]=style
        if role==ShadowPart.ROOT:self._shadow_style=None
        return self

    def part_shadow_preset(self,part,preset,radii=CornerRadii()) -> "Widget":
        return self.part_shadows(part,ShadowStyle.preset(preset,radii))

    def reset_part_shadows(self,part) -> "Widget":
        role=canonical_part(self.kind,part);target=target_value(part)
        self._change("reset_target_box_shadows_v1",16,C.byref(target))
        self._part_shadow_styles.pop(role,None)
        if role==ShadowPart.ROOT:self._shadow_style=None
        return self

    def shadow_target(self,part) -> ShadowTargetInfo:
        target=target_value(part)
        if self._app is None:raise RuntimeError("Capability query requires a mounted Widget")
        out=_TargetInfo()
        self._change("shadow_target_query_v1",16,C.byref(target),16,C.byref(out))
        return ShadowTargetInfo(None if out.canonical_role==0xffffffff else ShadowPart(out.canonical_role),out.flags)

    def gap(self, px: float) -> "Widget":
        if self.kind not in ("row", "column"):
            raise ValueError("gap belongs to a row or column")
        if not math.isfinite(px) or px < 0 or px > 4096:
            raise ValueError("gap must be 0..4096 logical pixels")
        self._change("set_gap", float(px))
        self._gap = float(px)
        return self

    def gap_px(self, px: float) -> "Widget":
        return self.gap(px)

    def gap_units(self, units: float) -> "Widget":
        return self.gap(units * 4)

    def label(self, text: str) -> "Widget":
        if _KIND[self.kind] < 3:
            raise ValueError("label belongs to text or button")
        if not isinstance(text, str):
            raise TypeError("label must be a string")
        if self.kind == "attachment" and getattr(self, "_attachment_options", None) is not None:
            from .attachment_options import single_line
            single_line(text)
        self._change("set_text", _utf8(text))
        self._text = text
        return self

    def variant(self, value: str) -> "Widget":
        if self.kind != "button" or value not in _VARIANT:
            raise ValueError("unsupported button variant")
        self._change("set_variant", _VARIANT[value])
        self._variant = value
        return self

    def primary(self) -> "Widget":
        return self.variant("primary")

    def secondary(self) -> "Widget":
        return self.variant("secondary")

    def outline(self) -> "Widget":
        return self.variant("outline")

    def ghost(self) -> "Widget":
        return self.variant("ghost")

    def size(self, value: str) -> "Widget":
        if self.kind != "button" or value not in _SIZE:
            raise ValueError("unsupported design size")
        self._change("set_size", _SIZE[value])
        self._size = value
        return self

    def design_size(self, value: DesignSize) -> "Widget":
        """Shared scale for Button, Avatar, Stepper and Attachment."""
        if self.kind == "button":
            return self.size(value)
        if self.kind not in {"avatar", "stepper", "attachment"} or value not in _SIZE:
            raise ValueError("design_size requires Button, Avatar, Stepper or Attachment and a supported size")
        self._change("set_design_size", _SIZE[value])
        self._design_size = value
        return self

    def identity_colors(self, enabled: bool = True, hue: int | None = None) -> "Widget":
        if self.kind != "avatar" or type(enabled) is not bool:
            raise ValueError("identity_colors requires Avatar and a bool")
        if hue is not None and (type(hue) is not int or not 0 <= hue <= 11):
            raise ValueError("identity hue must be an integer 0..11 or None")
        self._change("set_avatar_identity", int(enabled), int(hue is not None), hue or 0)
        self._avatar_identity = (enabled, hue)
        return self

    def anonymous_icon(self, enabled: bool = True, name: str = "") -> "Widget":
        if self.kind != "avatar" or type(enabled) is not bool:
            raise ValueError("anonymous_icon requires Avatar and a bool")
        encoded = _utf8(name)
        self._change("set_avatar_placeholder", int(enabled), encoded)
        self._avatar_placeholder = (enabled, name)
        return self

    def rounded_md(self) -> "Widget":
        return self.rounding("theme")

    def rounding(self, value: str, radius: float = 0) -> "Widget":
        if self.kind != "button" or value not in _ROUND:
            raise ValueError("unsupported rounding")
        if value == "custom" and (not math.isfinite(radius) or radius < 0 or radius > 4096):
            raise ValueError("custom radius must be 0..4096 logical pixels")
        self._change("set_rounding", _ROUND[value], float(radius))
        self._rounding, self._radius = value, radius
        return self

    def dialog_options(self, value: DialogOptions | None = None, **kwargs) -> "Widget":
        """Copy layout options for a Dialog or AlertDialog. None restores legacy layout."""
        from .dialog_composition import options
        return options(self, value, kwargs)

    def dialog_action(self, value: DialogAction) -> "Widget":
        """Give a direct Footer Button a typed close result."""
        from .dialog_composition import action
        return action(self, value)

    def on_dialog_action(self, callback: Callable[[DialogActionNotificationV1], object] | None) -> "Widget":
        """Handle a named Footer activation after step. None restores ordinary Click dispatch."""
        if self.kind != "button":
            raise TypeError("on_dialog_action requires a Button")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_dialog_action requires a callable or None")
            if not self._dialog_action:
                raise ValueError("Configure the Button's dialog_action before registering a handler")
            if self._app is not None:
                self._app._require_typed_callbacks(_DIALOG_ACTION_CATEGORY)
                self._app._typed_dispatch_categories |= _DIALOG_ACTION_CATEGORY
        self._dialog_action_callback = callback
        return self

    def disabled(self, value: bool = True) -> "Widget":
        if (self.kind not in _DISABLED and self._attachment_slot is None and
                self._dialog_slot is None and self._dialog_config is None and
                self._notification_slot is None):
            raise ValueError("component does not support disabled")
        if type(value) is not bool:
            raise TypeError("disabled must be a bool")
        self._change("set_disabled", int(bool(value)))
        self._disabled = bool(value)
        return self

    def checked(self, value: bool = True) -> "Widget":
        if self.kind not in _BOOLEAN | {"item"} or type(value) is not bool:
            raise ValueError("checked requires a boolean component and bool value")
        self._change("set_checked", int(value))
        self._checked = value
        self._checked_set = True
        return self

    def animate_selection(self, enabled: bool = True) -> "Widget":
        """Use the theme spring for Radio or RadioGroup selection marks."""
        if self.kind not in {"radio", "radio_group"}:
            raise ValueError("animate_selection requires Radio or RadioGroup")
        if type(enabled) is not bool:
            raise TypeError("enabled must be a bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            if enabled:
                self._app._require_radio_motion()
            if self._app.supports_radio_motion():
                self._change("radio_set_motion", int(enabled))
        self._radio_motion = enabled
        return self

    def focus_treatment(self, mode: ButtonFocus) -> "Widget":
        """Select Button keyboard focus paint; legacy restores the provider default."""
        if self.kind != "button":
            raise ValueError("focus_treatment requires Button")
        if not isinstance(mode, str) or mode not in _BUTTON_FOCUS:
            raise ValueError("focus treatment must be legacy, variant or outer-ring")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            if self._app.supports_button_focus():
                self._change("set_button_focus", _BUTTON_FOCUS[mode])
            elif mode != "legacy":
                raise RuntimeError("Button focus requires cui_bridge_set_button_focus_v1")
        self._button_focus = mode
        return self

    def button_paint(self, phase: ButtonPaintPhase, paint: ButtonPaint | None) -> "Widget":
        """Replace a Button paint phase. None or an empty ButtonPaint clears it."""
        if self.kind != "button":
            raise ValueError("button_paint requires Button")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if not isinstance(phase, ButtonPaintPhase):
            raise TypeError("phase must be ButtonPaintPhase")
        if paint is not None:
            if not isinstance(paint, ButtonPaint):
                raise TypeError("paint must be ButtonPaint or None")
            if paint._empty():
                paint = None
        if self._app is not None:
            if self._app.supports_button_paint():
                wire = None if paint is None else paint._wire(self._app._api)
                self._change("button_set_paint", int(phase), None if wire is None else C.byref(wire))
            elif paint is not None:
                raise RuntimeError("Button paint requires cui_bridge_button_set_paint_v1")
        if paint is None:
            if self._button_paints is not None:
                self._button_paints.pop(phase, None)
                if not self._button_paints:
                    self._button_paints = None
        else:
            if self._button_paints is None:
                self._button_paints = {}
            self._button_paints[phase] = paint
        return self

    def tab_index(self, index: int | None) -> "Widget":
        """Set signed Tab order for Radio or RadioGroup. None restores default order."""
        if self.kind not in {"radio", "radio_group"}:
            raise ValueError("tab_index requires Radio or RadioGroup")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if index is not None:
            if type(index) is not int:
                raise TypeError("tab index must be an integer or None")
            if not -(1 << 31) <= index < (1 << 31):
                raise ValueError("tab index must fit a signed 32-bit integer")
        if self._app is not None:
            if index is not None:
                self._app._require_radio_tab_index()
            if self._app.supports_radio_tab_index():
                self._change("radio_set_tab_index", int(index is not None), index or 0)
        self._radio_tab_index = index
        return self

    def radio_paint(self, layer: RadioPaintLayer, paint: RadioPaint | None) -> "Widget":
        """Replace one retained Radio paint layer. None clears it."""
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        wire = radio_paint_wire(self.kind, layer, paint)
        if self._app is not None:
            if wire is not None:
                self._app._require_radio_paint()
            if self._app.supports_radio_paint():
                self._change("radio_set_paint", int(layer), None if wire is None else C.byref(wire))
        if wire is None:
            if self._radio_paints is not None:
                self._radio_paints.pop(layer, None)
        else:
            assert paint is not None
            if self._radio_paints is None:
                self._radio_paints = {}
            self._radio_paints[layer] = paint
        return self

    def decorate_content(self, enabled: bool = True) -> "Widget":
        """Show or hide a RadioGroup Item's passive children."""
        if self.kind != "item":
            raise ValueError("decorate_content requires a RadioGroup Item")
        if type(enabled) is not bool:
            raise TypeError("enabled must be a bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            if enabled:
                self._app._require_radio_item_content()
            if self._app.supports_radio_item_content():
                self._change("radio_item_set_content", int(enabled))
        self._radio_content = enabled
        return self

    def radio_tooltip(self, text: str | None, *, delay_ms: int = 350) -> "Widget":
        """Set a short hint on a Radio or direct RadioGroup Item. None or empty clears it."""
        if self.kind not in {"radio", "item"}:
            raise ValueError("radio_tooltip requires Radio or a direct RadioGroup Item")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        encoded = None if text is None else _utf8(text, limit=256)
        if encoded:
            if type(delay_ms) is not int or not 0 <= delay_ms <= 10000:
                raise ValueError("delay_ms must be an integer from 0 to 10000")
            config = (encoded, delay_ms)
        else:
            config = None
        if self._app is not None:
            if config is not None:
                self._app._require_radio_tooltip()
            if self._app.supports_radio_tooltip():
                self._change("radio_set_tooltip", *(config or (None, 0)))
        self._radio_tooltip = config
        return self

    def is_checked(self) -> bool:
        if self.kind not in _BOOLEAN | {"item"}:
            raise ValueError("component has no checked state")
        if self._app is None:
            if self._disposed:
                raise RuntimeError("Widget is disposed")
            return self._checked
        result = C.c_uint32()
        self._change("get_checked", C.byref(result))
        return bool(result.value)

    def value(self, value: float) -> "Widget":
        if self.kind not in _NUMERIC or not math.isfinite(value):
            raise ValueError("value requires a numeric component and finite number")
        minimum, maximum, _ = self._range
        if not minimum <= value <= maximum:
            raise ValueError("value is outside the range")
        self._change("set_value", float(value))
        self._value = float(value)
        return self

    def current_value(self) -> float:
        if self.kind not in _NUMERIC:
            raise ValueError("component has no numeric value")
        if self._app is None:
            if self._disposed:
                raise RuntimeError("Widget is disposed")
            return self._value
        result = C.c_double()
        self._change("get_value", C.byref(result))
        return result.value

    def range(self, minimum: float, maximum: float, step: float = 1) -> "Widget":
        if self.kind not in {"slider", "number_input"} or not all(math.isfinite(x) for x in (minimum, maximum, step)):
            raise ValueError("range requires a slider and finite numbers")
        if minimum >= maximum or step <= 0:
            raise ValueError("range requires minimum < maximum and step > 0")
        self._change("set_range", minimum, maximum, step)
        self._range = (minimum, maximum, step)
        self._value = min(maximum, max(minimum, self._value))
        return self

    def current_text(self) -> str:
        if self.kind not in _EDITABLE | {"text_view"}:
            raise ValueError("component has no editable text")
        if self._app is None:
            if self._disposed:
                raise RuntimeError("Widget is disposed")
            return self._text
        buffer = C.create_string_buffer(4097)
        required = C.c_uint32()
        self._change("get_text", buffer, 4097, C.byref(required))
        return buffer.value.decode("utf-8")

    def on_change(self, callback: Callable[[Event], object]) -> "Widget":
        if self.kind not in _CHANGE | {"scrollable", "toolbar"} or not callable(callback):
            raise ValueError("on_change requires an interactive component and callable")
        self._change_callback = callback
        return self

    def on_boolean_change(
        self, callback: Callable[[BooleanChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe an applied Checkbox, Switch or Toggle change. None restores on_change."""
        if self.kind not in _BOOLEAN_CHANGE_CONTROLS:
            raise TypeError("boolean change handler requires Checkbox, Switch or Toggle")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("boolean change handler requires a callable or None")
            if self._app is not None:
                self._app._base_notification_api_v1()
                self._app._dispatch_boolean_changes = True
        self._boolean_change_callback = callback
        return self

    def on_scalar_change(
        self, callback: Callable[[ScalarChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe an applied numeric value after step. None restores on_change."""
        if self.kind not in _SCALAR_CHANGE_CONTROLS:
            raise TypeError("scalar change handler requires Slider, NumberInput, Rating or Pagination")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App or was removed")
        if callback is None:
            self._clear_scalar_change_handler()
        else:
            if not callable(callback):
                raise TypeError("scalar change handler requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_SCALAR_CHANGE_CATEGORY)
                self._app._scalar_change_owners.add(id(self))
            self._scalar_change_callback = callback
        return self

    def _clear_scalar_change_handler(self) -> None:
        self._scalar_change_callback = None
        if self._app is not None:
            self._app._scalar_change_owners.discard(id(self))

    def on_text_change(
        self, callback: Callable[[TextChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe an applied text snapshot after step. None restores on_change."""
        if self.kind not in _TEXT_CHANGE_CONTROLS:
            raise TypeError("text change handler requires Input, Textarea, Editor or InputGroup")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App or was removed")
        if callback is None:
            self._clear_text_change_handler()
        else:
            if not callable(callback):
                raise TypeError("text change handler requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_TEXT_CHANGE_CATEGORY)
                self._app._text_change_owners.add(id(self))
            self._text_change_callback = callback
        return self

    def _clear_text_change_handler(self) -> None:
        self._text_change_callback = None
        if self._app is not None:
            self._app._text_change_owners.discard(id(self))

    def on_selection_change(
        self, callback: Callable[[SelectionChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe an applied single-selection notification after step. None restores on_change."""
        if self.kind not in _SELECTION_CHANGE_CONTROLS:
            raise TypeError("selection change handler requires RadioGroup, Tabs, Select, List or Stepper")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App or was removed")
        if callback is None:
            self._clear_selection_change_handler()
        else:
            if not callable(callback):
                raise TypeError("selection change handler requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_SELECTION_CHANGE_CATEGORY)
                self._app._selection_change_owners.add(id(self))
            self._selection_change_callback = callback
        return self

    def _clear_selection_change_handler(self) -> None:
        self._selection_change_callback = None
        if self._app is not None:
            self._app._selection_change_owners.discard(id(self))

    def _set_picker_change_callback(
        self, callback: Callable[..., object] | None, category: int, control: str,
    ) -> "Widget":
        if (_PICKER_CHANGE_CATEGORY.get(self.kind) != category or
                (category == _TIME_CATEGORY and isinstance(self, LocalizedTimeField))):
            raise TypeError(f"picker change handler requires {control}")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("picker change handler requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(category)
                self._app._typed_dispatch_categories |= category
        self._picker_change_callback = callback
        return self

    def on_date_change(
        self, callback: Callable[[DateChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe a Calendar or DatePicker's applied date. None restores on_change."""
        return self._set_picker_change_callback(callback, _DATE_CATEGORY, "Calendar or DatePicker")

    def on_time_value_change(
        self, callback: Callable[[TimeChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe a default TimeField's applied time. None restores on_change."""
        return self._set_picker_change_callback(callback, _TIME_CATEGORY, "default TimeField")

    def on_color_change(
        self, callback: Callable[[ColorChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe a ColorPicker's applied RGBA. None restores on_change."""
        return self._set_picker_change_callback(callback, _COLOR_CATEGORY, "ColorPicker")

    def on_combobox_change(
        self, callback: Callable[[ComboBoxChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe applied query and selection changes after step. None restores on_change."""
        if self.kind != "combobox":
            raise TypeError("on_combobox_change requires ComboBox")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_combobox_change requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_COMBOBOX_CATEGORY)
                self._app._typed_dispatch_categories |= _COMBOBOX_CATEGORY
        self._combobox_change_callback = callback
        return self

    def on_menu_command(self, callback: Callable[[MenuCommandNotificationV1], object] | None) -> "Widget":
        """Observe a Menu or DropdownButton's Item command after step. None restores on_change."""
        if self.kind not in {"menu", "dropdown_button"}:
            raise TypeError("on_menu_command requires Menu or DropdownButton")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_menu_command requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_MENU_COMMAND_CATEGORY)
                self._app._typed_dispatch_categories |= _MENU_COMMAND_CATEGORY
        self._menu_command_callback = callback
        return self

    def on_disclosure_change(
        self, callback: Callable[[DisclosureChangeNotificationV1], object] | None,
    ) -> "Widget":
        """Observe applied expansion after step. None restores ordinary Change routing."""
        if self.kind not in {"accordion", "collapsible"}:
            raise TypeError("on_disclosure_change requires Accordion or Collapsible")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_disclosure_change requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_DISCLOSURE_CATEGORY)
                self._app._typed_dispatch_categories |= _DISCLOSURE_CATEGORY
        self._disclosure_change_callback = callback
        return self

    def _enable_command_callback(self, callback: Callable[[CommandNotificationV1], object] | None) -> None:
        if self.kind != "command":
            raise TypeError("Command callbacks require Command")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("Command callbacks require a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_COMMAND_CATEGORY)
                self._app._typed_dispatch_categories |= _COMMAND_CATEGORY

    def on_command_change(self, callback: Callable[[CommandNotificationV1], object] | None) -> "Widget":
        """Observe applied query and selection changes after step. None restores on_change."""
        self._enable_command_callback(callback)
        self._command_change_callback = callback
        return self

    def on_command_activate(self, callback: Callable[[CommandNotificationV1], object] | None) -> "Widget":
        """Observe confirmed Items after step. None restores the Items' on_click."""
        self._enable_command_callback(callback)
        self._command_activate_callback = callback
        return self

    def _enable_tree_callback(self, callback: Callable[..., object] | None, category: int) -> None:
        if self.kind != "tree":
            raise TypeError("Tree callbacks require Tree")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is None:
            return
        if not callable(callback):
            raise TypeError("Tree callbacks require a callable or None")
        enable_capture = category == _TREE_ACTIVATION_CATEGORY and not self._tree_row_activation
        if self._app is not None:
            self._app._require_typed_callbacks(category)
            if enable_capture:
                self._change("tree_set_row_activation", 1)
            self._app._typed_dispatch_categories |= category
        if enable_capture:
            self._tree_row_activation = True

    def on_tree_change(self, callback: Callable[[TreeChangeNotificationV1], object] | None) -> "Widget":
        """Observe net selection and expansion. None restores Tree and branch on_change."""
        self._enable_tree_callback(callback, _TREE_CATEGORY)
        self._tree_change_callback = callback
        return self

    def on_tree_activate(self, callback: Callable[[TreeActivationNotificationV1], object] | None) -> "Widget":
        """Enable row capture and observe invocations. None restores Item on_click."""
        self._enable_tree_callback(callback, _TREE_ACTIVATION_CATEGORY)
        self._tree_activate_callback = callback
        return self

    def capture_submit(self, enabled: bool = True) -> "Widget":
        """Enable copied Submit events on an Input or InputGroup."""
        if self.kind not in _INPUT_SUBMIT_KINDS:
            raise TypeError("capture_submit requires Input or InputGroup")
        if type(enabled) is not bool:
            raise TypeError("enabled must be bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None and (enabled or self._capture_submit):
            self._app._require_input_submit()
            self._change("set_input_submit", int(enabled))
            if enabled:
                self._app._input_submit_events = True
        self._capture_submit = enabled
        return self

    def on_submit(self, callback: Callable[[InputSubmitNotificationV1], object]) -> "Widget":
        """Enable capture and call the handler after step when dispatch drains each Submit."""
        if not callable(callback):
            raise TypeError("on_submit requires a callable")
        self.capture_submit()
        self._submit_callback = callback
        return self

    def detail(self, text: str) -> "Widget":
        if self.kind not in _DETAIL:
            raise ValueError("detail is unavailable for this widget")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self.kind == "attachment" and getattr(self, "_attachment_options", None) is not None:
            from .attachment_options import single_line
            single_line(text)
        value = _utf8(text)
        if self.kind != "textarea" or value or self._detail:
            if self.kind == "textarea" and self._app is not None:
                self._app._require_textarea_layout()
            self._change("set_detail", value)
        self._detail = text
        return self

    def input_layout(
        self, *, width: float = 0, height: float = 0,
        design_size: str = "inherit", readonly: bool = False, text_align: str = "start",
    ) -> "Widget":
        """Replace single-line Input layout. Omit arguments to restore defaults."""
        if self.kind != "input":
            raise TypeError("input_layout requires Input")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if type(width) not in (int, float) or not (width == -1 or 0 <= width <= 4096):
            raise ValueError("width must be -1 or in [0, 4096]")
        if type(height) not in (int, float) or not 0 <= height <= 4096:
            raise ValueError("height must be in [0, 4096]")
        if not isinstance(design_size, str) or design_size not in _SIZE:
            raise ValueError("invalid Input design size")
        if not isinstance(text_align, str) or text_align not in _INPUT_ALIGN:
            raise ValueError("text_align must be start, center or end")
        if type(readonly) is not bool:
            raise TypeError("readonly must be bool")
        size, align = _SIZE[design_size], _INPUT_ALIGN[text_align]
        layout = None
        if width or height or size or readonly or align:
            layout = _InputLayoutV1(C.sizeof(_InputLayoutV1), 1, width, height,
                                     size, int(readonly), align, 0)
            if (width and not layout.width) or (height and not layout.height):
                raise ValueError("dimensions must fit a bridge float")
        if self._app is not None and (layout is not None or self._input_layout is not None):
            self._app._require_input_layout()
            self._change("configure_input_layout", C.byref(layout) if layout is not None else None)
        self._input_layout = layout
        return self

    def placeholder(self, text: str) -> "Widget":
        """Copy a single-line Input hint. An empty string clears it."""
        if self.kind != "input":
            raise TypeError("placeholder requires Input")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        value = _utf8(text)
        if self._app is not None and (value or self._input_placeholder):
            self._app._require_input_layout()
            self._change("set_input_placeholder", value)
        self._input_placeholder = value
        return self

    def suppress_edit_keys(self, chords: Iterable[tuple[EditShortcutKey, int]] = ()) -> "Widget":
        """Replace exact editing key chords to ignore. An empty iterable restores defaults."""
        if self.kind not in _EDIT_SHORTCUT_KINDS:
            raise TypeError("suppress_edit_keys requires Input, Textarea, Editor, Input Group or NumberInput")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        pairs = list(islice(chords, 33))
        if len(pairs) > 32:
            raise ValueError("at most 32 editing key chords are supported")
        codes = []
        for pair in pairs:
            if not isinstance(pair, (tuple, list)) or len(pair) != 2:
                raise TypeError("expected (key, modifiers) pairs")
            key, modifiers = pair
            code = _KEY_CODES.get(key, 0) if isinstance(key, str) else 0
            if code < _KEY_CODES["left"]:
                raise ValueError("expected an editing key")
            if type(modifiers) is not int or not 0 <= modifiers <= 15:
                raise ValueError("modifiers must contain only the four supported bits")
            if len(key) == 1 and not modifiers & (2 | 8):
                raise ValueError("editing letter chords require Ctrl or Meta")
            codes.append(_KeyChordV1(code, modifiers))
        wire = (_KeyChordV1 * len(codes))(*codes) if codes else None
        if self._app is not None and (wire is not None or self._suppressed_edit_keys is not None):
            self._app._require_edit_shortcuts()
            self._change("set_suppressed_edit_keys", wire, len(codes))
        self._suppressed_edit_keys = wire
        return self

    def textarea_layout(
        self, *, width: float = 0, height: float = 0, rows: int = 0,
        min_rows: int = 0, max_rows: int = 0, auto_grow: bool = False,
        no_wrap: bool = False, readonly: bool = False, no_indent: bool = False,
    ) -> "Widget":
        """Replace Textarea layout options. With no arguments, restore defaults."""
        if self.kind != "textarea":
            raise TypeError("textarea_layout requires Textarea")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if type(width) not in (int, float) or not (width == -1 or 0 <= width <= 4096):
            raise ValueError("width must be -1 or in [0, 4096]")
        if type(height) not in (int, float) or not 0 <= height <= 4096:
            raise ValueError("height must be in [0, 4096]")
        for name, value in (("rows", rows), ("min_rows", min_rows), ("max_rows", max_rows)):
            if type(value) is not int or not 0 <= value <= 512:
                raise ValueError(f"{name} must be an integer in [0, 512]")
        if max_rows and max_rows < min_rows:
            raise ValueError("max_rows must be at least min_rows when specified")
        flags = 0
        for bit, (name, value) in enumerate((("auto_grow", auto_grow), ("no_wrap", no_wrap),
                                             ("readonly", readonly), ("no_indent", no_indent))):
            if type(value) is not bool:
                raise TypeError(f"{name} must be bool")
            flags |= int(value) << bit
        layout = None
        if width or height or rows or min_rows or max_rows or flags:
            layout = _TextareaLayoutV1(C.sizeof(_TextareaLayoutV1), 1, width, height, rows,
                                       min_rows, max_rows, flags)
            if (width and not layout.width) or (height and not layout.height):
                raise ValueError("dimensions must fit a bridge float")
        if self._app is not None and (layout is not None or self._textarea_layout is not None):
            self._app._require_textarea_layout()
            self._change("configure_textarea_layout", C.byref(layout) if layout is not None else None)
        self._textarea_layout = layout
        return self

    def set_disclosure_title_state(
        self, state: DisclosureTitleState, style: DisclosureTitleStyle | None
    ) -> "Widget":
        """Copy interaction title styling. None restores inheritance."""
        from .disclosure import title_state
        title_state(self, state, style)
        return self

    def set_disclosure_heading(
        self, layer: DisclosureHeadingLayer, style: DisclosureHeading | None
    ) -> "Widget":
        """Copy a heading layer. Pass None to restore inheritance."""
        from .disclosure import heading
        heading(self, layer, style)
        return self

    def set_disclosure_divider(self, style: DisclosureDivider | None) -> "Widget":
        """Copy an Accordion divider. Pass None to restore the themed divider."""
        from .disclosure import divider
        divider(self, style)
        return self

    def disclosure_configure(self, config: DisclosureConfig | None) -> "Widget":
        """Copy presentation to an Accordion or Collapsible. None clears it."""
        from .disclosure import configure
        configure(self, config)
        return self

    def set_trigger_style(self, style: DisclosureTriggerStyle | None) -> "Widget":
        """Copy feedback to a Collapsible or a direct Accordion Item. None clears it."""
        from .disclosure import trigger_style
        trigger_style(self, style)
        return self

    def set_card_style(self, style: NotificationCardStyle | None) -> "Widget":
        """Copy a Notification card style. Pass None to restore theme defaults."""
        from .notification_card_style import apply_card_style
        if self.kind != "notification":
            raise ValueError("set_card_style requires Notification")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if style is not None and not isinstance(style, NotificationCardStyle):
            raise TypeError("expected NotificationCardStyle or None")
        wire = style._wire() if style is not None else None
        if self._app is not None and (wire is not None or self._notification_card_style is not None):
            if not self._app.supports_notification_card_style():
                raise RuntimeError("Notification card style unavailable in this bridge")
            apply_card_style(self, wire)
        self._notification_card_style = wire
        return self

    def set_close_style(self, style: NotificationCloseStyle | None) -> "Widget":
        """Copy a Notification Close style. Pass None to restore theme defaults."""
        from .notification_close_style import apply_close_style
        if self.kind != "notification":
            raise ValueError("set_close_style requires Notification")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if style is not None and not isinstance(style, NotificationCloseStyle):
            raise TypeError("expected NotificationCloseStyle or None")
        wire = style._wire() if style is not None else None
        if self._app is not None and (wire is not None or self._notification_close_style is not None):
            if not self._app.supports_notification_close_style():
                raise RuntimeError("Notification Close style unavailable in this bridge")
            apply_close_style(self, wire)
        self._notification_close_style = wire
        return self

    def auto_hide(self, enabled: bool = True) -> "Widget":
        """Set the next opening's five-second Notification timer; visible cards keep their timer."""
        if self.kind != "notification":
            raise ValueError("auto_hide requires Notification")
        if type(enabled) is not bool:
            raise TypeError("auto_hide requires bool")
        if self._app is not None:
            if not self._app.supports_notification_auto_hide():
                raise RuntimeError("Notification auto-hide unavailable in this bridge")
            self._change("notification_set_auto_hide", int(enabled))
        self._notification_auto_hide = enabled
        return self

    def row_activation(self, enabled: bool = True) -> "Widget":
        """Opt into Item Clicks from Tree row invocations."""
        if self.kind != "tree":
            raise ValueError("row_activation requires a Tree")
        if type(enabled) is not bool:
            raise TypeError("row_activation requires bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            if self._app.supports_tree_row_activation():
                self._change("tree_set_row_activation", int(enabled))
            elif enabled:
                raise RuntimeError("Tree row activation unavailable in this bridge")
        self._tree_row_activation = enabled
        return self

    def open(self, value: bool = True) -> "Widget":
        if self.kind not in {"collapsible", "item", "date_picker", "focus_trap", "sidebar"} | _SURFACE or type(value) is not bool:
            raise ValueError("open requires a disclosure component and bool")
        self._change("set_open", int(value))
        self._open = value
        self._open_set = True
        return self

    def select(self, item: "Widget") -> "Widget":
        if self.kind not in _SELECTED or item not in self._children:
            raise ValueError("selection must be a direct group item")
        if self._app is not None:
            self._change("set_selected", item._handle)
        self._selected = item
        return self

    def _carousel_navigation(self, operation: str, next: bool) -> "Widget | None":
        if self.kind != "carousel":
            raise ValueError("Carousel navigation requires a Carousel")
        if type(next) is not bool:
            raise TypeError("next must be a bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is None:
            raise RuntimeError("Carousel navigation requires a mounted Widget")
        if not self._app.supports_carousel_navigation():
            raise RuntimeError("Carousel navigation unavailable")
        handle = _Handle()
        self._change(operation, int(next), C.byref(handle))
        return self._app._by_handle.get((handle.slot, handle.generation))

    def carousel_adjacent(self, next: bool = True) -> "Widget | None":
        return self._carousel_navigation("carousel_adjacent", next)

    def carousel_step(self, next: bool = True) -> "Widget | None":
        return self._carousel_navigation("carousel_step", next)

    def selected(self) -> "Widget | None":
        if self.kind not in _SELECTED | {"command"}:
            raise ValueError("component has no selection")
        if self._app is None:
            if self._disposed:
                raise RuntimeError("Widget is disposed")
            return self._selected
        handle = _Handle()
        self._change("get_selected", C.byref(handle))
        return self._app._by_handle.get((handle.slot, handle.generation))

    def anchor(self, node: "Widget") -> "Widget":
        if self.kind not in {"popover"} | _HOVER or not isinstance(node, Widget):
            raise ValueError("anchor requires a popover/hover surface and widget")
        if self._app is not None:
            if node._app is not self._app:
                raise ValueError("anchor belongs to another App")
            self._change("set_anchor", node._handle)
        self._anchor = node
        return self

    def is_open(self) -> bool:
        if self.kind not in _SURFACE | _HOVER | {"collapsible", "item", "date_picker", "focus_trap", "sidebar"}:
            raise ValueError("component has no open state")
        if self._app is None:
            if self._disposed:
                raise RuntimeError("Widget is disposed")
            return self._open
        result = C.c_uint32()
        self._change("get_open", C.byref(result))
        return bool(result.value)

    def on_close(self, callback: Callable[[Event], object]) -> "Widget":
        if self.kind not in _SURFACE or not callable(callback):
            raise ValueError("on_close requires a surface and callback")
        self._close_callback = callback
        return self

    def on_close_notification(
        self, callback: Callable[[DialogCloseNotificationV1 | SurfaceCloseNotificationV1], object] | None,
    ) -> "Widget":
        """Handle a Dialog or AlertDialog's completed close after step. None restores on_close."""
        if self.kind not in {"dialog", "alert_dialog"}:
            raise TypeError("on_close_notification requires Dialog or AlertDialog")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_close_notification requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_DIALOG_CLOSE_CATEGORY)
                self._app._typed_dispatch_categories |= _DIALOG_CLOSE_CATEGORY
        self._close_notification_callback = callback
        return self

    def carousel_axis(self, axis: str) -> "Widget":
        """Choose horizontal (default) or vertical Carousel navigation."""
        if self.kind != "carousel":
            raise ValueError("carousel_axis requires a Carousel")
        if axis not in ("horizontal", "vertical"):
            raise ValueError("axis must be horizontal or vertical")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None and (axis == "vertical" or self._carousel_axis == "vertical"):
            if not self._app.supports_carousel_axis():
                raise RuntimeError("Carousel axis requires cui_bridge_set_carousel_axis_v1")
            self._change("set_carousel_axis", int(axis == "vertical"))
        self._carousel_axis = axis
        return self

    def carousel_control_sizes(self, *, arrows: DesignSize = "inherit", pagination: DesignSize = "inherit") -> "Widget":
        """Set navigation arrow and pagination marker sizes independently."""
        if self.kind != "carousel":
            raise ValueError("carousel_control_sizes requires a Carousel")
        if not isinstance(arrows, str) or arrows not in _SIZE or not isinstance(pagination, str) or pagination not in _SIZE:
            raise ValueError("invalid Carousel control size")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        sizes = (_SIZE[arrows], _SIZE[pagination])
        if self._app is not None and sizes != self._carousel_control_sizes:
            if not self._app.supports_carousel_control_sizes():
                raise RuntimeError("Carousel control sizes requires cui_bridge_set_carousel_control_sizes_v1")
            self._change("set_carousel_control_sizes", *sizes)
        self._carousel_control_sizes = sizes
        return self

    def carousel_controls(self, *, arrows: bool = True, pagination: bool = True) -> "Widget":
        """Enable retained navigation arrows and slide markers independently."""
        if self.kind != "carousel":
            raise ValueError("carousel_controls requires a Carousel")
        if not isinstance(arrows, bool) or not isinstance(pagination, bool):
            raise TypeError("arrows and pagination must be booleans")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        mask = int(arrows) | (int(pagination) << 1)
        if self._app is not None and mask != self._carousel_controls:
            if not self._app.supports_carousel_controls():
                raise RuntimeError("Carousel controls requires cui_bridge_set_carousel_controls_v1")
            self._change("set_carousel_controls", mask)
        self._carousel_controls = mask
        return self

    def carousel_looping(self, enabled: bool = True) -> "Widget":
        """Enable edge wrapping when the Carousel track is long enough."""
        if self.kind != "carousel":
            raise ValueError("carousel_looping requires a Carousel")
        if not isinstance(enabled, bool):
            raise TypeError("enabled must be a boolean")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None and enabled != self._carousel_looping:
            if not self._app.supports_carousel_looping():
                raise RuntimeError("Carousel looping requires cui_bridge_set_carousel_looping_v1")
            self._change("set_carousel_looping", int(enabled))
        self._carousel_looping = enabled
        return self

    def carousel_fit(self, enabled: bool = True) -> "Widget":
        """Fit a direct Carousel Item to its retained content."""
        if self.kind != "item":
            raise ValueError("carousel_fit requires an Item")
        if not isinstance(enabled, bool):
            raise TypeError("enabled must be a boolean")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None:
            if self._app.supports_carousel_fit():
                self._change("set_carousel_fit", int(enabled))
            elif enabled:
                raise RuntimeError("Carousel fit requires cui_bridge_set_carousel_slide_fit_v1")
        self._carousel_fit = enabled
        if enabled:
            self._carousel_basis = 0.0
        return self

    def carousel_basis(self, fraction: float) -> "Widget":
        """Size a direct Carousel Item relative to the inner viewport; zero resets."""
        if self.kind != "item":
            raise ValueError("carousel_basis requires an Item")
        if isinstance(fraction, bool) or not isinstance(fraction, (int, float)):
            raise TypeError("fraction must be a number")
        if not 0 <= fraction <= 1:
            raise ValueError("fraction must be finite and in [0, 1]")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None and (fraction or self._carousel_basis or self._carousel_fit):
            if not self._app.supports_carousel_basis():
                raise RuntimeError("Carousel basis requires cui_bridge_set_carousel_slide_basis_v1")
            self._change("set_carousel_basis", fraction)
        self._carousel_fit = False
        self._carousel_basis = float(fraction)
        return self

    def visual_size(self, width: float, height: float) -> "Widget":
        if self.kind not in _VISUAL or not all(math.isfinite(x) and 0 <= x <= 4096 for x in (width,height)):
            raise ValueError("invalid visual size")
        self._change("set_visual", width,height)
        self._visual = (width,height)
        return self

    def total(self, total: int) -> "Widget":
        if self.kind not in {"pagination", "rating", "otp_input"} or type(total) is not int or not 1 <= total <= (10 if self.kind == "rating" else 256 if self.kind == "otp_input" else 1000000):
            raise ValueError("invalid total")
        self._change("set_total", total)
        self._total = total
        if self.kind == "otp_input":
            return self
        self._range = (1.0 if self.kind == "pagination" else 0.0,float(total),1.0)
        self._value = min(total,self._value)
        return self

    def step_status(self, status: int) -> "Widget":
        if self.kind != "item" or type(status) is not int or not 0 <= status <= 63:
            raise ValueError("step status/depth requires an item and 0..63 (parent enforces its limit)")
        self._change("set_step_status", status)
        self._step_status = status
        return self

    def scroll_extent(self, width: float, height: float) -> "Widget":
        if self.kind != "scrollable" or not all(math.isfinite(x) and 0 <= x <= 32768 for x in (width,height)):
            raise ValueError("invalid scroll extent")
        self._change("set_scroll_extent",width,height)
        self._extent = (width,height)
        return self

    def scroll_offset(self) -> float:
        if self.kind not in {"scrollable", "message_scroller", "virtual_list"}:
            raise ValueError("component has no scroll offset")
        if self._app is None:
            if self._disposed:
                raise RuntimeError("Widget is disposed")
            return 0.0
        result = C.c_double()
        self._change("get_value",C.byref(result))
        return result.value

    def attachment_actions(self, *, open: bool = False, remove: bool = False, retry: bool = False) -> "Widget":
        from .attachment_actions import configure
        return configure(self, open, remove, retry)

    def on_attachment_action(
        self, callback: Callable[[AttachmentActionNotificationV1], object] | None,
    ) -> "Widget":
        """Observe enabled actions after step. None restores ordinary event handling."""
        if self.kind != "attachment":
            raise TypeError("on_attachment_action requires Attachment")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_attachment_action requires a callable or None")
            if self._app is not None:
                self._app._require_typed_callbacks(_ATTACHMENT_ACTION_CATEGORY)
                self._app._typed_dispatch_categories |= _ATTACHMENT_ACTION_CATEGORY
        self._attachment_action_callback = callback
        return self

    def attachment_options(self, options: AttachmentOptions | None) -> "Widget":
        from .attachment_options import configure
        return configure(self, options)

    def attachment_preview_rgba(self, pixels, width: int, height: int, stride: int | None = None) -> "Widget":
        from .attachment_options import preview
        return preview(self, pixels, width, height, stride)

    def clear_attachment_preview(self) -> "Widget":
        from .attachment_options import clear
        return clear(self)

    def attachment_status(self, status: AttachmentStatus) -> "Widget":
        from .attachment_options import STATUSES
        if self.kind != "attachment" or not isinstance(status, str) or status not in STATUSES:
            raise ValueError("invalid attachment status")
        self._change("set_attachment", STATUSES[status])
        self._attachment = STATUSES[status]
        return self

    def stepper_visual(self, enabled: bool = True, vertical: bool = False, density: str = "md") -> "Widget":
        densities = {"md": 0, "xs": 1, "sm": 2, "lg": 3}
        if self.kind != "stepper" or type(enabled) is not bool or type(vertical) is not bool or density not in densities:
            raise ValueError("stepper_visual requires Stepper, bools and md/xs/sm/lg density")
        value = (int(enabled), int(vertical), densities[density])
        self._change("set_stepper_visual", *value)
        self._stepper_visual = value
        self._stepper_fill = None
        self._stepper_wrapped_fill = None
        self._stepper_centered_fill = None
        return self

    def stepper_fill(self, vertical: bool = False, density: str = "md",
                     width: float = 0, height: float = 0) -> "Widget":
        """Use Fill steps; zero width grows and zero height uses intrinsic height."""
        densities = {"md": 0, "xs": 1, "sm": 2, "lg": 3}
        if (self.kind != "stepper" or type(vertical) is not bool or
                not isinstance(density, str) or density not in densities or
                any(type(x) not in (int, float) or not 0 <= x <= 4096
                    for x in (width, height))):
            raise ValueError("stepper_fill requires Stepper, bool, md/xs/sm/lg and finite dimensions in [0,4096]")
        if self._app is not None:
            self._app._require_stepper_fill()
        value = (int(vertical), densities[density], width, height)
        self._change("set_stepper_fill", *value)
        self._stepper_wrapped_fill = None
        self._stepper_centered_fill = None
        self._stepper_fill = value
        self._stepper_visual = None
        return self

    def stepper_wrapped_fill(self, vertical: bool = False, density: str = "md",
                     width: float = 0, height: float = 0) -> "Widget":
        """Wrap Title/description in equal horizontal lanes or beside vertical indicators.

        Zero width grows and zero height uses intrinsic height.
        """
        densities = {"md": 0, "xs": 1, "sm": 2, "lg": 3}
        if (self.kind != "stepper" or type(vertical) is not bool or
                not isinstance(density, str) or density not in densities or
                any(type(x) not in (int, float) or not 0 <= x <= 4096
                    for x in (width, height))):
            raise ValueError("stepper_wrapped_fill requires Stepper, bool, md/xs/sm/lg and finite dimensions in [0,4096]")
        if self._app is not None:
            self._app._require_stepper_wrapped_fill()
        value = (int(vertical), densities[density], width, height)
        self._change("set_stepper_wrapped_fill_v1", *value)
        self._stepper_centered_fill = None
        self._stepper_wrapped_fill = value
        self._stepper_fill = None
        self._stepper_visual = None
        return self

    def stepper_centered_fill(self, vertical: bool = False, density: str = "md",
                              width: float = 0, height: float = 0) -> "Widget":
        """Center horizontal labels and vertically center markers beside vertical labels.

        Zero width grows and zero height uses intrinsic height.
        """
        densities = {"md": 0, "xs": 1, "sm": 2, "lg": 3}
        if (self.kind != "stepper" or type(vertical) is not bool or
                not isinstance(density, str) or density not in densities or
                any(type(x) not in (int, float) or not 0 <= x <= 4096
                    for x in (width, height))):
            raise ValueError("stepper_centered_fill requires Stepper, bool, md/xs/sm/lg and finite dimensions in [0,4096]")
        if self._app is not None:
            self._app._require_stepper_centered_fill()
        value = (int(vertical), densities[density], width, height)
        self._change("set_stepper_centered_fill_v1", *value)
        self._stepper_wrapped_fill = None
        self._stepper_centered_fill = value
        self._stepper_fill = None
        self._stepper_visual = None
        return self

    def image_rgba(self, pixels: bytes | bytearray | memoryview, width: int,
                   height: int, stride: int | None = None) -> "Widget":
        if self.kind not in {"image", "item"} or any(type(x) is not int or not 1 <= x <= 2048 for x in (width,height)):
            raise ValueError("invalid image dimensions")
        stride = width * 4 if stride is None else stride
        if type(stride) is not int or stride < width * 4 or stride * height > 16777216:
            raise ValueError("invalid image stride")
        if not isinstance(pixels, (bytes, bytearray, memoryview)):
            raise TypeError("pixels must be a byte buffer")
        if memoryview(pixels).nbytes != stride * height:
            raise ValueError("pixel byte count must equal stride * height")
        data = bytes(pixels)
        self._change("set_image", data,width,height,stride,len(data))
        self._image = (data,width,height,stride,len(data))
        return self

    def time_value(self, hour: int, minute: int, second: int = 0) -> "Widget":
        if self.kind != "time_field" or any(type(x) is not int for x in (hour,minute,second)):
            raise ValueError("time requires integer fields and time_field")
        datetime.time(hour,minute,second)
        self._change("set_time", _Time(hour,minute,second))
        self._time = (hour,minute,second)
        return self

    def current_time(self) -> tuple[int,int,int]:
        if self.kind != "time_field":
            raise ValueError("component has no time")
        if self._app is None:
            if self._disposed: raise RuntimeError("Widget is disposed")
            return self._time
        result = _Time()
        self._change("get_time", C.byref(result))
        return result.hour,result.minute,result.second

    def date_value(self, year: int, month: int, day: int) -> "Widget":
        if self.kind not in {"calendar", "date_picker"} or any(type(x) is not int for x in (year,month,day)):
            raise ValueError("date requires integer fields and calendar/date_picker")
        datetime.date(year,month,day)
        self._change("set_date", _Date(year,month,day))
        self._date = (year,month,day)
        return self

    def current_date(self) -> tuple[int,int,int]:
        if self.kind not in {"calendar", "date_picker"}:
            raise ValueError("component has no date")
        if self._app is None:
            if self._disposed: raise RuntimeError("Widget is disposed")
            return self._date
        result = _Date()
        self._change("get_date", C.byref(result))
        return result.year,result.month,result.day

    def color_rgba(self, value: int) -> "Widget":
        if self.kind != "color_picker" or type(value) is not int or not 0 <= value <= 0xffffffff:
            raise ValueError("packed RGBA must be an unsigned 32-bit integer")
        self._change("set_color", value)
        self._color = value
        return self

    def current_color(self) -> int:
        if self.kind != "color_picker": raise ValueError("component has no color")
        if self._app is None:
            if self._disposed: raise RuntimeError("Widget is disposed")
            return self._color
        result = C.c_uint32()
        self._change("get_color",C.byref(result))
        return result.value

    def _settings_child(self, child: "Widget") -> None:
        if self.kind != "settings" or self._app is None or not isinstance(child, Widget) or child._app is not self._app:
            raise ValueError("mounted same-app Settings child required")

    def settings_query(self, query: str) -> "Widget":
        if self.kind != "settings" or self._app is None: raise ValueError("mounted Settings required")
        encoded = _utf8(query)
        if len(encoded) > 256: raise ValueError("query exceeds 256 UTF-8 bytes")
        self._change("settings_query", encoded); return self

    def settings_page(self) -> "Widget | None":
        if self.kind != "settings" or self._app is None: raise ValueError("mounted Settings required")
        page = _Handle(); self._change("settings_page", C.byref(page))
        return self._app._by_handle.get((page.slot, page.generation))

    def settings_select(self, page: "Widget") -> "Widget":
        self._settings_child(page); self._change("settings_select", page._handle); return self

    def settings_reset(self, page: "Widget") -> "Widget":
        self._settings_child(page); self._change("settings_reset", page._handle); return self

    def settings_field_bounds(self, field: "Widget") -> tuple:
        self._settings_child(field); rect = _Rect()
        self._change("settings_bounds", field._handle, C.byref(rect))
        return rect.x, rect.y, rect.width, rect.height

    def _dock_panel(self, panel: "Widget") -> None:
        if self.kind != "dock" or self._app is None or not isinstance(panel,Widget) or panel._app is not self._app or panel not in self._children: raise ValueError("mounted same-app Dock panel required")

    def dock_activate(self, panel: "Widget") -> "Widget":
        self._dock_panel(panel);self._change("dock_activate",panel._handle);return self

    def dock_move_split(self, panel: "Widget", reference: "Widget", axis: str = "horizontal", ratio: float = .5, before: bool = False) -> "Widget":
        self._dock_panel(panel);self._dock_panel(reference);axes={"horizontal":0,"vertical":1}
        if axis not in axes or isinstance(ratio,bool) or not isinstance(ratio,(int,float)) or not math.isfinite(ratio) or not 0<ratio<1 or type(before) is not bool: raise ValueError("invalid dock split")
        self._change("dock_move",panel._handle,reference._handle,axes[axis],ratio,int(before));return self

    def dock_active(self) -> "Widget | None":
        if self.kind != "dock" or self._app is None: raise ValueError("mounted Dock required")
        active=_Handle();self._change("dock_active",C.byref(active));return self._app._by_handle.get((active.slot,active.generation))

    def dock_panel_bounds(self, panel: "Widget") -> tuple:
        self._dock_panel(panel);rect=_Rect();self._change("dock_bounds",panel._handle,C.byref(rect));return rect.x,rect.y,rect.width,rect.height

    def dock_serialize(self) -> str:
        if self.kind != "dock" or self._app is None: raise ValueError("mounted Dock required")
        needed=C.c_uint32()
        try:self._change("dock_serialize",None,0,C.byref(needed))
        except BridgeError as error:
            if error.code!=5: raise
        if not 1<=needed.value<=1048576: raise ValueError("invalid dock serialization size")
        text=C.create_string_buffer(needed.value);self._change("dock_serialize",text,len(text),C.byref(needed));return text.value.decode()

    def question(self, required: bool = False, multiple: bool = False) -> "Widget":
        if self.kind != "item" or type(required) is not bool or type(multiple) is not bool: raise ValueError("question requires Item and bool flags")
        self._change("question_config",int(required),int(multiple));self._question_flags=(required,multiple);return self

    def questionnaire_state(self) -> dict:
        if self.kind != "questionnaire" or self._app is None: raise ValueError("mounted Questionnaire required")
        current=_Handle();complete=C.c_uint32();self._change("question_state",C.byref(current),C.byref(complete));return {"current":self._app._by_handle.get((current.slot,current.generation)),"complete":bool(complete.value)}

    def choice_selected(self) -> bool:
        if self.kind != "item" or self._app is None: raise ValueError("mounted Questionnaire choice Item required")
        selected=C.c_uint32();self._change("question_choice",C.byref(selected));return bool(selected.value)

    def questionnaire_next(self) -> "Widget":
        if self.kind != "questionnaire" or self._app is None: raise ValueError("mounted Questionnaire required")
        self._change("question_next");return self

    def questionnaire_submit(self) -> "Widget":
        if self.kind != "questionnaire" or self._app is None: raise ValueError("mounted Questionnaire required")
        self._change("question_submit");return self

    def questionnaire_previous(self) -> "Widget":
        if self.kind != "questionnaire" or self._app is None: raise ValueError("mounted Questionnaire required")
        self._change("question_previous");return self

    def speech_start(self) -> "Widget":
        if self.kind != "speech" or self._app is None: raise ValueError("mounted Speech required")
        self._change("speech_start");return self

    def speech_finish(self) -> "Widget":
        if self.kind != "speech" or self._app is None: raise ValueError("mounted Speech required")
        self._change("speech_finish");return self

    def speech_report(self, text: str, final: bool = False) -> "Widget":
        if self.kind != "speech" or self._app is None or type(final) is not bool: raise ValueError("mounted Speech and bool final required")
        self._change("speech_report",_utf8(text),int(final));return self

    def speech_transcript(self) -> str:
        if self.kind != "speech" or self._app is None: raise ValueError("mounted Speech required")
        text=C.create_string_buffer(4097);length=C.c_uint32();self._change("speech_transcript",text,len(text),C.byref(length));return text.value.decode()

    def speech_active(self) -> bool:
        if self.kind != "speech" or self._app is None: raise ValueError("mounted Speech required")
        active=C.c_uint32();self._change("get_checked",C.byref(active));return bool(active.value)

    def padding(self, value: float) -> "Widget":
        if self.kind != "root_view" or isinstance(value,bool) or not isinstance(value,(int,float)) or not math.isfinite(value) or not 0<=value<=256: raise ValueError("root padding requires 0..256 pixels")
        self._change("set_root_padding",value);self._root_padding=value;return self

    def chart_data(self, data) -> "Widget":
        if self.kind != "chart": raise ValueError("chart_data requires Chart")
        copied = tuple(tuple(pair) for pair in data)
        if len(copied)>64: raise ValueError("Chart accepts at most 64 data")
        for pair in copied:
            if len(pair)!=2 or len(_utf8(pair[0]))>128 or isinstance(pair[1],bool) or not isinstance(pair[1],(int,float)) or not math.isfinite(pair[1]) or abs(pair[1])>1e9 or (self._chart_kind==3 and pair[1]<0): raise ValueError("invalid chart datum")
        native=(_ChartDatum*len(copied))(*[_ChartDatum(_utf8(label),value) for label,value in copied])
        self._change("set_chart",native,len(copied));self._chart_data=copied;return self

    def chart_kind(self, value: str) -> "Widget":
        names={"line":0,"area":1,"bar":2,"pie":3}
        if self.kind != "chart" or value not in names: raise ValueError("invalid chart kind")
        if value=="pie" and any(v<0 for _,v in self._chart_data): raise ValueError("pie values must be nonnegative")
        self._change("set_chart_kind",names[value]);self._chart_kind=names[value];return self

    def current_datum(self, index: int) -> tuple[str,float]:
        if self.kind != "chart" or isinstance(index,bool) or not isinstance(index,int) or not 0<=index<64: raise ValueError("invalid datum index")
        if self._app is None:
            if self._disposed: raise RuntimeError("disposed widget")
            return self._chart_data[index]
        text=C.create_string_buffer(4097);needed=C.c_uint32();value=C.c_double()
        self._change("get_chart",index,text,len(text),C.byref(needed),C.byref(value));return text.value.decode(),value.value

    def plot_points(self, points) -> "Widget":
        if self.kind != "plot": raise ValueError("plot_points requires Plot")
        copied=tuple(tuple(pair) for pair in points)
        if len(copied)>256 or any(len(p)!=2 or any(isinstance(v,bool) or not isinstance(v,(int,float)) or not math.isfinite(v) or abs(v)>16384 for v in p) for p in copied): raise ValueError("invalid plot points")
        native=(_PlotPoint*len(copied))(*[_PlotPoint(*p) for p in copied]);self._change("set_plot",native,len(copied));self._plot_points=copied;return self

    def current_point(self, index: int) -> tuple[float,float]:
        if self.kind != "plot" or isinstance(index,bool) or not isinstance(index,int) or not 0<=index<256: raise ValueError("invalid point index")
        if self._app is None:
            if self._disposed: raise RuntimeError("disposed widget")
            return self._plot_points[index]
        point=_PlotPoint();self._change("get_plot",index,C.byref(point));return point.x,point.y

    def table_data(self, headers: Iterable[str], rows: Iterable[Iterable[str]], *,
                   row_keys: Iterable[int] | None = None,
                   row_capacity: int | None = None) -> "Widget":
        """Copy a DataTable matrix and optionally preserve the viewport by row key.

        Supply unique nonzero uint32 keys to retain position, selection and
        keyboard navigation through updates. State and change events report
        the selected key. Cell access still takes zero-based matrix indices.
        Omitting keys resets retained table state as before.

        An explicit row_capacity opts into the provider's larger matrix API
        and requires row_keys, even for an empty matrix. Omitting capacity
        uses the ordinary 32-row setters.
        """
        if self.kind != "data_table":
            raise ValueError("table_data requires DataTable")
        if row_capacity is None:
            headers = tuple(headers)
            rows = tuple(tuple(row) for row in rows)
            limit = _DATA_TABLE_LEGACY_ROWS
        else:
            if type(row_capacity) is not int or not 1 <= row_capacity <= _DATA_TABLE_MAX_ROWS:
                raise ValueError(f"row_capacity must be an integer in 1..{_DATA_TABLE_MAX_ROWS}")
            if row_keys is None:
                raise ValueError("row_capacity requires row_keys")
            if self._app is not None:
                self._app._require_table_capacity(row_capacity)
            limit = row_capacity
            headers = tuple(islice(headers, 17))
            if not 1 <= len(headers) <= 16:
                raise ValueError("invalid matrix dimensions")
            rows = tuple(tuple(islice(row, len(headers) + 1)) for row in islice(rows, limit + 1))
        if not 1 <= len(headers) <= 16 or len(rows) > limit or any(
            len(row) != len(headers) for row in rows
        ):
            raise ValueError("invalid matrix dimensions")
        if row_keys is None:
            keys = None
        elif row_capacity is None:
            keys = tuple(row_keys)
        else:
            keys = tuple(islice(row_keys, len(rows) + 1))
        if keys is not None:
            if len(keys) != len(rows) or any(
                isinstance(key, bool) or not isinstance(key, int) or not 0 < key <= 0xffffffff
                for key in keys
            ) or len(set(keys)) != len(keys):
                raise ValueError("row_keys must contain one distinct nonzero uint32 per row")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        self._apply_table_data(headers, rows, keys, row_capacity)
        if keys is None or self._matrix is None or len(headers) != len(self._matrix[0]):
            self._table_columns = None
            self._pinned_table_column_count = 0
            self._initial_table_selection = ()
        elif self._initial_table_selection:
            surviving = set(keys)
            self._initial_table_selection = tuple(
                pair for pair in self._initial_table_selection
                if not pair.row_key or pair.row_key in surviving)
        self._matrix = headers, rows, keys, row_capacity
        return self

    def _apply_table_data(self, headers, rows, keys, row_capacity) -> None:
        if (keys is not None and row_capacity is None and self._app is not None and
                not self._app.supports_keyed_data_table()):
            raise RuntimeError("keyed DataTable replacement is unavailable in this bridge")
        encoded_headers = [_utf8(header, 128) for header in headers]
        encoded_cells = [_utf8(cell, 128) for row in rows for cell in row]
        if self._app is not None:
            native_headers = (C.c_char_p * len(headers))(*encoded_headers)
            native_cells = (C.c_char_p * len(encoded_cells))(*encoded_cells)
            args = native_headers, len(headers), native_cells if rows else None
            if keys is None:
                self._change("set_matrix", *args, len(rows))
            else:
                native_keys = (C.c_uint32 * len(keys))(*keys) if rows else None
                if row_capacity is None:
                    self._change("set_matrix_keyed", *args, native_keys, len(rows))
                else:
                    self._change("set_matrix_capacity", *args, native_keys, len(rows), row_capacity)

    def configure_table_columns(self, columns: Iterable[DataTableColumnLayout] | None) -> "Widget":
        """Copy one layout per source column. None restores defaults and source order."""
        if self.kind != "data_table" or self._matrix is None:
            raise ValueError("column layout requires a DataTable matrix")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        copied = None if columns is None else tuple(islice(columns, _DATA_TABLE_MAX_COLUMNS + 1))
        if copied is not None and len(copied) != len(self._matrix[0]):
            raise ValueError("provide one layout per source column")
        wires = [] if copied is None else [column_layout_wire(layout) for layout in copied]
        if self._app is not None:
            self._app._require_data_table_columns()
            array = (ColumnLayoutWire * len(wires))(*wires) if wires else None
            self._change("configure_table_columns", array, len(wires), C.sizeof(ColumnLayoutWire))
        self._table_columns = copied
        return self

    def table_column_layout(self, source_column: int) -> DataTableColumnState:
        """Read applied width and position for a zero-based source column."""
        if self.kind != "data_table" or self._app is None or self._matrix is None:
            raise RuntimeError("table_column_layout requires a mounted DataTable matrix")
        columns = len(self._matrix[0])
        if type(source_column) is not int or not 0 <= source_column < columns:
            raise ValueError("invalid source column index")
        app = self._app
        app._require_data_table_columns()
        out, display = ColumnLayoutWire(), C.c_uint32()
        app._api.check(app._api.get_table_column_layout(
            app._ptr, self._handle, source_column, C.sizeof(out), C.byref(out), C.byref(display)))
        if (display.value >= columns or out.flags & ~3 or
                not 0 <= out.minimum <= 65536 or not 0 <= out.maximum <= 65536 or
                not max(16, out.minimum) <= out.width <= (out.maximum or 65536)):
            raise BridgeError(8, "invalid DataTable column layout")
        return DataTableColumnState(
            DataTableColumnLayout(out.width, out.minimum, out.maximum,
                                  bool(out.flags & 1), bool(out.flags & 2)), display.value)

    def capture_data_table_column_events(self, enabled: bool = True) -> "Widget":
        """Enable exact column changes in the shared typed queue."""
        if self.kind != "data_table" or type(enabled) is not bool:
            raise TypeError("capture_data_table_column_events requires DataTable and a bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        app = self._app
        if app is not None and enabled != self._capture_table_column_events:
            app._require_typed_callbacks(_DATA_TABLE_GEOMETRY_CATEGORY)
            self._change("set_table_column_events", int(enabled))
            if enabled and self._table_column_callback is not None:
                app._typed_dispatch_categories |= _DATA_TABLE_GEOMETRY_CATEGORY
        self._capture_table_column_events = enabled
        return self

    def on_data_table_column_event(
        self, callback: Callable[[DataTableGeometryNotificationV1], object] | None,
    ) -> "Widget":
        """Register an after-step handler. None removes it and leaves capture enabled."""
        if self.kind != "data_table":
            raise TypeError("on_data_table_column_event requires DataTable")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_data_table_column_event requires a callable or None")
            self.capture_data_table_column_events()
            if self._app is not None:
                self._app._typed_dispatch_categories |= _DATA_TABLE_GEOMETRY_CATEGORY
        self._table_column_callback = callback
        return self

    def configure_table_multi_selection(self, capacity: int) -> "Widget":
        """Allow up to capacity selected pairs. Zero returns to single selection."""
        self._require_table_selection_matrix()
        if type(capacity) is not int or not 0 <= capacity <= _DATA_TABLE_MAX_SELECTION:
            raise ValueError(f"DataTable selection capacity must be in 0..{_DATA_TABLE_MAX_SELECTION}")
        if capacity == self._table_selection_capacity:
            return self
        if self._app is not None:
            self._app._require_data_table_multi_selection()
            self._change("configure_table_multi_selection", capacity)
        elif 0 < capacity < len(self._initial_table_selection):
            raise BridgeError(5, "DataTable selection does not fit the requested capacity")
        self._table_selection_capacity = capacity
        if not capacity:
            self._initial_table_selection = ()
            self._capture_table_selection_sets = False
        return self

    def _require_table_selection_matrix(self) -> None:
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self.kind != "data_table" or self._matrix is None:
            raise ValueError("DataTable multi-selection requires a matrix with column headers")

    def _require_table_selection_capacity(self) -> None:
        self._require_table_selection_matrix()
        if not self._table_selection_capacity:
            raise ValueError("DataTable multi-selection requires a nonzero capacity")

    def table_selection_set(self) -> tuple[DataTableSelectionPair, ...]:
        """Read an independent selection copy. Treat the order as unspecified."""
        self._require_table_selection_capacity()
        if self._app is None:
            return self._initial_table_selection
        self._app._require_data_table_multi_selection()
        items = (SelectionPairWire * self._table_selection_capacity)()
        count = C.c_uint32()
        self._change("get_table_selection_set", items, len(items), C.byref(count))
        if count.value > len(items):
            raise BridgeError(8, "invalid DataTable live selection count")
        selected = _copy_table_selection_pairs(items, count.value)
        if (len(set(selected)) != len(selected) or
                any(not _valid_table_selection_pair(pair, self._selection_mode)
                    for pair in selected)):
            raise BridgeError(8, "invalid DataTable live selection")
        return selected

    def replace_table_selection_set(self, pairs: Iterable[DataTableSelectionPair]) -> "Widget":
        """Copy the set without queuing a change. The last pair becomes the range anchor."""
        self._require_table_selection_capacity()
        selected = tuple(islice(pairs, self._table_selection_capacity + 1))
        if len(selected) > self._table_selection_capacity:
            raise BridgeError(5, "DataTable selection does not fit the configured capacity")
        headers, rows, keys, _ = self._matrix
        rows_by_key = range(1, len(rows) + 1) if keys is None else set(keys)
        for pair in selected:
            if not isinstance(pair, DataTableSelectionPair):
                raise TypeError("expected DataTableSelectionPair")
            if (not _valid_table_selection_pair(pair, self._selection_mode) or
                    pair.column > len(headers) or (pair.row_key and pair.row_key not in rows_by_key)):
                raise ValueError("selection pair must match the DataTable mode and bound keys")
        if len(set(selected)) != len(selected):
            raise ValueError("DataTable selection pairs must be distinct")
        if self._app is None:
            self._initial_table_selection = selected
        else:
            self._app._require_data_table_multi_selection()
            self._apply_table_selection_set(selected)
        return self

    def _apply_table_selection_set(self, selected: tuple[DataTableSelectionPair, ...]) -> None:
        items = (SelectionPairWire * len(selected))(
            *(SelectionPairWire(pair.row_key, pair.column) for pair in selected)) if selected else None
        self._change("replace_table_selection_set", items, len(selected))

    def capture_data_table_selection_sets(self, enabled: bool = True) -> "Widget":
        """Enable exact selection snapshots for the shared typed poll."""
        if type(enabled) is not bool:
            raise TypeError("enabled must be bool")
        self._require_table_selection_matrix()
        if enabled:
            self._require_table_selection_capacity()
        app = self._app
        if app is not None and enabled != self._capture_table_selection_sets:
            app._require_typed_callbacks(_DATA_TABLE_SET_CATEGORY)
            self._change("set_table_selection_set_events", int(enabled))
            if enabled and self._table_selection_set_callback is not None:
                app._typed_dispatch_categories |= _DATA_TABLE_SET_CATEGORY
        self._capture_table_selection_sets = enabled
        return self

    def on_data_table_selection_set(
        self, callback: Callable[[DataTableSelectionSetNotificationV1], object] | None,
    ) -> "Widget":
        """Observe exact changes after step. None removes the handler and keeps capture."""
        self._require_table_selection_matrix()
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_data_table_selection_set requires a callable or None")
            self.capture_data_table_selection_sets()
            if self._app is not None:
                self._app._typed_dispatch_categories |= _DATA_TABLE_SET_CATEGORY
        self._table_selection_set_callback = callback
        return self

    def capture_data_table_interactions(self, enabled: bool = True) -> "Widget":
        """Enable ordered DataTable records for the shared typed poll or callback."""
        if self.kind != "data_table":
            raise TypeError("capture_data_table_interactions requires DataTable")
        if type(enabled) is not bool:
            raise TypeError("enabled must be bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self._app is not None and enabled != self._capture_data_table_interactions:
            self._app._require_typed_callbacks(_DATA_TABLE_INTERACTION_CATEGORY)
            self._change("set_data_table_interactions", int(enabled))
            if enabled and self._data_table_interaction_callback is not None:
                self._app._typed_dispatch_categories |= _DATA_TABLE_INTERACTION_CATEGORY
        self._capture_data_table_interactions = enabled
        return self

    def on_data_table_interaction(
        self, callback: Callable[[DataTableInteractionNotificationV1], object] | None,
    ) -> "Widget":
        """Register an after-step handler. None removes it and leaves capture enabled."""
        if self.kind != "data_table":
            raise TypeError("on_data_table_interaction requires DataTable")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            if not callable(callback):
                raise TypeError("on_data_table_interaction requires a callable or None")
            self.capture_data_table_interactions()
            if self._app is not None:
                self._app._typed_dispatch_categories |= _DATA_TABLE_INTERACTION_CATEGORY
        self._data_table_interaction_callback = callback
        return self

    def table_loading(self, loading: bool = True) -> "Widget":
        """Replace body rows with the busy status until loading is cleared."""
        if self.kind != "data_table" or self._matrix is None or not isinstance(loading, bool):
            raise ValueError("table_loading requires a DataTable matrix and a boolean")
        app = self._app
        if app is not None:
            if app.supports_data_table_loading():
                self._change("set_table_loading", int(loading))
            elif loading:
                raise BridgeError(9, "DataTable loading unavailable")
        self._table_loading = loading
        return self

    def configure_load_more(self, *, enabled: bool = True, threshold: int = 0) -> "Widget":
        """Set DataTable near-end demand. The app owns any in-flight work."""
        if self.kind != "data_table":
            raise ValueError("configure_load_more requires DataTable")
        if type(enabled) is not bool:
            raise TypeError("enabled must be bool")
        if type(threshold) is not int or not 0 <= threshold <= 32:
            raise ValueError("threshold must be an integer in 0..32")
        if self._app is not None:
            self._app._require_table_paging()
        self._change("configure_table_paging", int(enabled), threshold)
        self._load_more_threshold = threshold if enabled else None
        return self

    def poll_load_more(self) -> DataTableLoadMore | None:
        """Consume one copied DataTable paging observation after a frame, if available."""
        if self.kind != "data_table":
            raise ValueError("poll_load_more requires DataTable")
        if self._app is None:
            raise RuntimeError("poll_load_more requires a mounted DataTable")
        app = self._app
        app._require_table_paging()
        wire = _DataTableLoadMoreV1()
        status = app._api.poll_table_paging(app._ptr, self._handle, C.sizeof(wire), C.byref(wire))
        if status == 1:  # CUI_BRIDGE_EMPTY
            return None
        app._api.check(status)
        capacity = ((self._matrix[3] if self._matrix is not None else None) or
                    _DATA_TABLE_LEGACY_ROWS)
        if (wire.reserved or not wire.frame or
                wire.capacity != capacity or
                not wire.visible_begin <= wire.visible_end <= wire.row_count < wire.capacity or
                bool(wire.row_count) != bool(wire.last_row_key)):
            raise BridgeError(8, "malformed DataTable load-more record")
        return DataTableLoadMore(wire.frame, wire.row_count, wire.visible_begin,
                                 wire.visible_end, wire.last_row_key, wire.capacity)

    def current_cell(self, row: int, column: int) -> str:
        if self.kind != "data_table" or any(isinstance(v,bool) or not isinstance(v,int) or not 0<=v<=0xffffffff for v in (row,column)): raise ValueError("invalid cell indices")
        if self._app is None:
            if self._disposed: raise RuntimeError("disposed widget")
            if self._matrix is None: raise RuntimeError("no matrix")
            return self._matrix[1][row][column]
        text=C.create_string_buffer(4097);needed=C.c_uint32();self._change("get_matrix_cell",row,column,text,len(text),C.byref(needed));return text.value.decode()

    def selection_mode(self, value: DataTableSelectionMode) -> "Widget":
        if self.kind != "data_table" or value not in _DATA_TABLE_SELECTION_MODES:
            raise ValueError("invalid table selection mode")
        mode = _DATA_TABLE_SELECTION_MODES.index(value)
        self._change("set_selection_mode", mode)
        self._selection_mode = mode
        self._initial_table_selection = ()
        return self

    def table_state(self) -> dict:
        if self.kind != "data_table" or self._app is None: raise ValueError("table_state requires mounted DataTable")
        values=[C.c_uint32() for _ in range(4)];self._change("get_matrix_state",*[C.byref(v) for v in values]);return dict(zip(("row","column","sortColumn","sortDirection"),(v.value for v in values)))

    def table_cell_bounds(self, row: int, column: int) -> tuple:
        if self.kind != "data_table" or self._app is None or any(isinstance(v,bool) or not isinstance(v,int) or not 0<=v<=0xffffffff for v in (row,column)): raise ValueError("invalid mounted table cell")
        rect=_Rect();self._change("matrix_cell_bounds",row,column,C.byref(rect));return rect.x,rect.y,rect.width,rect.height

    def table_header_bounds(self, column: int) -> tuple:
        if self.kind != "data_table" or self._app is None or isinstance(column,bool) or not isinstance(column,int) or not 0<=column<=0xffffffff: raise ValueError("invalid mounted table header")
        rect=_Rect();self._change("matrix_header_bounds",column,C.byref(rect));return rect.x,rect.y,rect.width,rect.height

    def pin_table_columns(self, count: int) -> "Widget":
        """Freeze the first count columns in display order. Zero unpins them."""
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if self.kind != "data_table" or self._matrix is None:
            raise ValueError("pin_table_columns requires a DataTable matrix")
        if type(count) is not int or not 0 <= count <= len(self._matrix[0]):
            raise ValueError("pinned count must be between zero and the column count")
        app = self._app
        if app is not None:
            if app.supports_data_table_column_pinning():
                self._change("set_table_pinned_column_count", count)
            elif count:
                raise BridgeError(9, "DataTable column pinning unavailable")
        self._pinned_table_column_count = count
        return self

    def table_pinned_column_count(self) -> int:
        """Read the applied pinned prefix length from a mounted DataTable."""
        app = self._app
        if self.kind != "data_table" or app is None or self._matrix is None:
            raise ValueError("table_pinned_column_count requires a mounted DataTable matrix")
        if not app.supports_data_table_column_pinning():
            raise BridgeError(9, "DataTable column pinning unavailable")
        value = C.c_uint32()
        self._change("get_table_pinned_column_count", C.byref(value))
        if value.value > len(self._matrix[0]):
            raise BridgeError(8, "invalid DataTable pinned column count")
        return value.value

    def configure_table_row_headers(self, enabled: bool = True, *, width: float = 0) -> "Widget":
        """Enable the sticky numbered band. Zero width uses the provider default."""
        if self.kind != "data_table" or type(enabled) is not bool:
            raise TypeError("configure_table_row_headers requires DataTable and a bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if type(width) not in (int, float) or (width != 0 and (not enabled or not 16 <= width <= 256)):
            raise ValueError("DataTable row header width must be zero or between 16 and 256")
        next_width = float(width) if enabled else None
        app = self._app
        if app is not None and next_width != self._table_row_header_width:
            app._require_data_table_row_headers()
            self._change("configure_table_row_headers", int(enabled), width)
        self._table_row_header_width = next_width
        return self

    def table_row_header_bounds(self, row_key: int) -> tuple[float, float, float, float]:
        """Read completed mounted bounds using a nonzero stable row key."""
        if self.kind != "data_table" or self._app is None:
            raise RuntimeError("table_row_header_bounds requires a mounted DataTable")
        if type(row_key) is not int or not 1 <= row_key <= 0xffffffff:
            raise ValueError("invalid DataTable row key")
        self._app._require_data_table_row_headers()
        rect = _Rect()
        self._change("get_table_row_header_bounds", row_key, C.byref(rect))
        if (not all(math.isfinite(value) for value in (rect.x, rect.y, rect.width, rect.height)) or
                rect.width <= 0 or rect.height <= 0):
            raise BridgeError(8, "invalid DataTable row header geometry")
        return rect.x, rect.y, rect.width, rect.height

    def capture_data_table_row_header_events(self, enabled: bool = True) -> "Widget":
        """Enable exact activation and context records in the shared queue."""
        if self.kind != "data_table" or type(enabled) is not bool:
            raise TypeError("capture_data_table_row_header_events requires DataTable and a bool")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        app = self._app
        if app is not None and enabled != self._capture_table_row_header_events:
            app._require_typed_callbacks(_DATA_TABLE_ROW_HEADER_CATEGORY)
            self._change("set_table_row_header_events", int(enabled))
            if enabled and self._table_row_header_callback is not None:
                app._typed_dispatch_categories |= _DATA_TABLE_ROW_HEADER_CATEGORY
        self._capture_table_row_header_events = enabled
        return self

    def on_data_table_row_header_event(
        self, callback: Callable[[DataTableRowHeaderNotificationV1], object] | None,
    ) -> "Widget":
        """Install an after-step handler. None removes it and keeps capture enabled."""
        if self.kind != "data_table" or (callback is not None and not callable(callback)):
            raise TypeError("on_data_table_row_header_event requires DataTable and a callable or None")
        if self._disposed:
            raise RuntimeError("Widget belongs to a disposed App")
        if callback is not None:
            self.capture_data_table_row_header_events()
            if self._app is not None:
                self._app._typed_dispatch_categories |= _DATA_TABLE_ROW_HEADER_CATEGORY
        self._table_row_header_callback = callback
        return self

    def virtual_list_axis(self, axis: str) -> "Widget":
        """Choose the VirtualList's main axis. Horizontal item extents are widths."""
        if self.kind != "virtual_list" or self._disposed:
            raise ValueError("live VirtualList required")
        if axis not in ("vertical", "horizontal"):
            raise ValueError("axis must be vertical or horizontal")
        if self._app is not None and axis != self._virtual_list_axis:
            if not self._app.supports_virtual_list_axis():
                raise RuntimeError("VirtualList axis requires cui_bridge_virtual_list_set_axis_v1")
            self._change("virtual_axis", int(axis == "horizontal"))
        self._virtual_list_axis = axis
        return self

    def _live_virtual_list(self) -> App:
        if self.kind != "virtual_list" or self._app is None or self._disposed:
            raise ValueError("mounted VirtualList required")
        self._app._ensure_open()
        if not self._app.supports_virtual_list_rows():
            raise RuntimeError("VirtualList live rows require both V1 bridge symbols")
        return self._app

    def preserve_virtual_list_anchor(self, enabled: bool = True) -> "Widget":
        app = self._live_virtual_list()
        if type(enabled) is not bool:
            raise TypeError("enabled must be bool")
        app._api.check(app._api.virtual_anchor(app._ptr, self._handle, int(enabled)))
        return self

    def set_virtual_list_rows(self, rows: Iterable[tuple[Widget, float]]) -> "Widget":
        """Replace the complete order/extent projection; zero extent uses 32px."""
        app = self._live_virtual_list()
        rows = list(islice(rows, 65))
        if len(rows) > 64 or len(rows) != len(self._children):
            raise ValueError("projection must contain all children, at most 64")
        seen = set()
        wire = (_VirtualListRow * len(rows))()
        ordered = []
        for index, row in enumerate(rows):
            if not isinstance(row, (tuple, list)) or len(row) != 2:
                raise ValueError("rows require (Item, extent) pairs")
            item, extent = row
            if (not isinstance(item, Widget) or item.kind != "item" or
                    item._app is not app or item._disposed or item not in self._children or
                    id(item) in seen):
                raise ValueError("rows require unique live direct Items")
            if (isinstance(extent, bool) or not isinstance(extent, (int, float)) or
                    not (extent == 0 or 1 <= extent <= 4096)):
                raise ValueError("extent must be zero or finite in 1..4096")
            seen.add(id(item))
            ordered.append(item)
            wire[index] = _VirtualListRow(item._handle, extent)
        app._api.check(app._api.virtual_rows(app._ptr, self._handle, C.sizeof(_VirtualListRow),
                                            wire, len(rows)))
        self._children[:] = ordered
        return self

    def append_virtual_list_item(self, item: "Widget") -> "Widget":
        """Mount one unattached leaf Item; submit a complete projection afterward."""
        app = self._live_virtual_list()
        if (not isinstance(item, Widget) or item.kind != "item" or item._app is not None or
                item._disposed or item._children or len(self._children) >= 64):
            raise ValueError("unattached leaf Item required; capacity is 64")
        if item._carousel_fit:
            raise ValueError("carousel_fit requires a direct Carousel Item")
        if item._carousel_basis:
            raise ValueError("carousel_basis requires a direct Carousel Item")
        if (item._radio_content or item._radio_tooltip or item._radio_motion or
                item._radio_tab_index is not None or item._radio_paints):
            raise ValueError("RadioGroup Item options are unavailable here")
        key = item.key
        if key is None or any(node.key == key for node in app._by_handle.values()):
            raise ValueError("live Items require a unique explicit key")
        handle = _Handle()
        app._api.check(app._api.node_create(app._ptr, self._handle, _KIND["item"], _utf8(key), C.byref(handle)))
        item._app, item._handle = app, handle
        try:
            item._change("set_text", _utf8(item._text))
            if item._detail: item._change("set_detail", _utf8(item._detail))
            if item._disabled: item._change("set_disabled", 1)
            if item._checked_set: item._change("set_checked", int(item._checked))
            if item._open_set: item._change("set_open", int(item._open))
            if item._visual is not None: item._change("set_visual", *item._visual)
            if item._image is not None: item._change("set_image", *item._image)
            if item._step_status is not None: item._change("set_step_status", item._step_status)
            if item._panel_size is not None: item._change("set_value", item._panel_size)
            if item._question_flags is not None: item._change("question_config", *map(int, item._question_flags))
            for part, style in item._part_shadow_styles.items():
                target = target_value(part)
                wire = style._wire(app._api)
                item._change("set_target_box_shadows_v1", 16, C.byref(target), 224, C.byref(wire))
        except Exception:
            app._api.node_remove(app._ptr, handle)
            item._app = item._handle = None
            raise
        app._by_handle[(handle.slot, handle.generation)] = item
        self._children.append(item)
        return self

    def remove_virtual_list_item(self, item: "Widget") -> "Widget":
        app = self._live_virtual_list()
        if (not isinstance(item, Widget) or item not in self._children or
                item._app is not app or item._disposed):
            raise ValueError("live direct Item required")
        app._api.check(app._api.node_remove(app._ptr, item._handle))

        def retire(node):
            app._by_handle.pop((node._handle.slot, node._handle.generation), None)
            node._disposed = True
            node._clear_scalar_change_handler()
            node._clear_text_change_handler()
            node._clear_selection_change_handler()
            node._boolean_change_callback = None
            node._picker_change_callback = None
            node._combobox_change_callback = None
            node._menu_command_callback = None
            node._attachment_action_callback = None
            node._disclosure_change_callback = None
            node._command_change_callback = node._command_activate_callback = None
            node._data_table_interaction_callback = None
            node._table_column_callback = None
            node._table_row_header_callback = None
            node._table_selection_set_callback = None
            node._tree_change_callback = node._tree_activate_callback = None
            for child in node._children:
                retire(child)

        retire(item)
        self._children.remove(item)
        return self

    def item_bounds(self, item: "Widget") -> tuple:
        if self.kind not in {"command","virtual_list"} or self._app is None or not isinstance(item,Widget) or item._app is not self._app or item not in self._children: raise ValueError("item_bounds requires mounted same-app child")
        rect=_Rect();self._change("command_bounds" if self.kind=="command" else "virtual_bounds",item._handle,C.byref(rect));return rect.x,rect.y,rect.width,rect.height

    def scroll_to(self, offset: float) -> "Widget":
        if self.kind not in {"message_scroller", "virtual_list"} or isinstance(offset,bool) or not math.isfinite(offset) or not 0 <= offset <= 1000000:
            raise ValueError("invalid message scroll offset")
        if self._app is None: raise RuntimeError("scroll_to requires a mounted component and its first frame")
        self._change("set_value", offset)
        return self

    def panel_size(self, size: float) -> "Widget":
        if self.kind != "item" or not math.isfinite(size) or not 100 <= size <= 4096:
            raise ValueError("panel_size requires a Resizable Item and 100..4096 pixels")
        self._change("set_value",size)
        self._panel_size = size
        return self

    def current_panel_size(self) -> float:
        if self.kind != "item": raise ValueError("panel_size belongs to a Resizable Item")
        if self._app is None:
            if self._disposed: raise RuntimeError("Widget is disposed")
            return self._panel_size or 0.0
        result = C.c_double()
        self._change("get_value",C.byref(result))
        return result.value

    def text_format(self, value: str) -> "Widget":
        names = {"markdown": 0, "html": 1, "plain": 2}
        if self.kind != "text_view" or value not in names: raise ValueError("invalid text format")
        self._change("set_text_format",names[value])
        self._text_format = names[value]
        return self

    def select_text(self, anchor: int, cursor: int) -> "Widget":
        if self.kind != "text_view" or any(type(x) is not int or not 0 <= x <= 0xffffffff for x in (anchor,cursor)):
            raise ValueError("selection requires rendered UTF-8 byte offsets")
        if self._app is None: raise RuntimeError("selection requires a mounted TextView")
        self._change("select_text",anchor,cursor)
        return self

    def selection_text(self) -> str:
        if self.kind != "text_view" or self._app is None: raise RuntimeError("selection requires a mounted TextView")
        buffer = C.create_string_buffer(4097)
        required = C.c_uint32()
        self._change("copy_selection",buffer,4097,C.byref(required))
        return buffer.value.decode("utf-8")

    def hover_color(self, color: str | tuple[int, int, int, int]) -> "Widget":
        if self.kind != "button" or self._variant == "ghost":
            raise ValueError("hover color is supported on primary, secondary and outline buttons")
        if isinstance(color, str):
            if len(color) not in (7, 9) or not color.startswith("#"):
                raise ValueError("expected #RRGGBB or #RRGGBBAA")
            try:
                pieces = [int(color[i:i + 2], 16) for i in range(1, len(color), 2)]
            except ValueError as exc:
                raise ValueError("invalid hex color") from exc
            if len(pieces) == 3:
                pieces.append(255)
            rgba = tuple(pieces)
        else:
            rgba = tuple(color)
        if len(rgba) != 4 or any(not isinstance(x, int) or x < 0 or x > 255 for x in rgba):
            raise ValueError("expected four RGBA bytes")
        self._change("set_hover", *rgba)
        self._hover = rgba
        return self

    def on_click(self, callback: Callable[[Event], object]) -> "Widget":
        if self.kind not in {"button", "dropdown_button", "item", "notification"} or not callable(callback):
            raise ValueError("button callback must be callable")
        self._callback = callback
        return self


def row(key: str | None = None) -> Widget:
    return Widget("row", key)


def column(key: str | None = None) -> Widget:
    return Widget("column", key)


def label(text: str, key: str | None = None) -> Widget:
    return Widget("label", key, text)


def button(key: str) -> Widget:
    return Widget("button", key, key)


def checkbox(key: str, text: str = "") -> Widget:
    return Widget("checkbox", key, text)


def radio(key: str, text: str = "") -> Widget:
    return Widget("radio", key, text)


def switch(key: str, text: str = "") -> Widget:
    return Widget("switch", key, text)


def toggle(key: str, text: str = "") -> Widget:
    return Widget("toggle", key, text)


def slider(key: str, text: str = "") -> Widget:
    return Widget("slider", key, text)


def progress(key: str, text: str = "") -> Widget:
    return Widget("progress", key, text)


def badge(key: str, text: str = "") -> Widget:
    return Widget("badge", key, text)


def input(key: str, text: str = "") -> Widget:
    return Widget("input", key, text)


def textarea(key: str, text: str = "") -> Widget:
    return Widget("textarea", key, text)


def number_input(key: str, text: str = "") -> Widget:
    return Widget("number_input", key, text)


def collapsible(key: str, text: str = "") -> Widget:
    return Widget("collapsible", key, text)


def alert(key: str, text: str = "") -> Widget:
    return Widget("alert", key, text)


def radio_group(key: str, text: str = "") -> Widget:
    return Widget("radio_group", key, text)


def tabs(key: str, text: str = "") -> Widget:
    return Widget("tabs", key, text)


def accordion(key: str, text: str = "") -> Widget:
    return Widget("accordion", key, text)


def item(key: str, text: str = "") -> Widget:
    return Widget("item", key, text)


def select(key: str, text: str = "") -> Widget:
    return Widget("select", key, text)


def combobox(key: str, text: str = "") -> Widget:
    return Widget("combobox", key, text)


def dropdown_button(key: str, text: str = "") -> Widget:
    return Widget("dropdown_button", key, text)


def dialog(key: str, text: str = "") -> Widget:
    return Widget("dialog", key, text)


def alert_dialog(key: str, text: str = "") -> Widget:
    return Widget("alert_dialog", key, text)


def sheet(key: str, text: str = "") -> Widget:
    return Widget("sheet", key, text)


def popover(key: str, text: str = "") -> Widget:
    return Widget("popover", key, text)


def tooltip(key: str, text: str = "") -> Widget:
    return Widget("tooltip", key, text)


def hover_card(key: str, text: str = "") -> Widget:
    return Widget("hover_card", key, text)


def avatar(key: str, text: str = "") -> Widget:
    return Widget("avatar", key, text)


def bubble(key: str, text: str = "") -> Widget:
    return Widget("bubble", key, text)


def empty_view(key: str, text: str = "") -> Widget:
    return Widget("empty_view", key, text)


def group_box(key: str, text: str = "") -> Widget:
    return Widget("group_box", key, text)


def kbd(key: str, text: str = "") -> Widget:
    return Widget("kbd", key, text)


def kbd_stroke(key: str, stroke_key: str, *, modifiers: int = 0,
               plain: bool = False, outline: bool = False, mac_symbols: bool = False,
               accessible_name: str = "") -> Widget:
    """A retained typed keyboard stroke; requires the optional Kbd V1 bridge."""
    if type(modifiers) is not int or not 0 <= modifiers <= 15:
        raise ValueError("modifiers must contain only the four supported bits")
    if any(type(value) is not bool for value in (plain, outline, mac_symbols)):
        raise TypeError("Kbd presentation options must be bool")
    def encode(value, limit, required=False):
        if not isinstance(value, str):
            raise TypeError("Kbd text must be str")
        if len(value) > limit:
            raise ValueError("Kbd text exceeds its UTF-8 byte limit")
        encoded = value.encode("utf-8", "strict")
        if ((required and not encoded) or len(encoded) > limit or
                any(ord(c) < 32 or c in "\x7f\x85\u2028\u2029" for c in value)):
            raise ValueError("Kbd text must be one line within its UTF-8 byte limit")
        return encoded
    stroke = encode(stroke_key, 128, True)
    name = encode(accessible_name, 1024)
    node = Widget("kbd", key)
    node._kbd_stroke = (modifiers, int(plain) | int(outline) << 1 | int(mac_symbols) << 2,
                        stroke, len(stroke), name, len(name))
    return node


def skeleton(key: str, text: str = "") -> Widget:
    return Widget("skeleton", key, text)


def spinner(key: str, text: str = "") -> Widget:
    return Widget("spinner", key, text)


def tag(key: str, text: str = "") -> Widget:
    return Widget("tag", key, text)


def marker(key: str, text: str = "") -> Widget:
    return Widget("marker", key, text)


def shimmer(key: str, text: str = "") -> Widget:
    return Widget("shimmer", key, text)


def list_view(key: str, text: str = "") -> Widget:
    return Widget("list_view", key, text)


def menu(key: str, text: str = "") -> Widget:
    return Widget("menu", key, text)


def pagination(key: str, text: str = "") -> Pagination:
    return Pagination(key, text)


def rating(key: str, text: str = "") -> Rating:
    return Rating(key, text)


def stepper(key: str, text: str = "") -> Widget:
    return Widget("stepper", key, text)


def description_list(key: str, text: str = "") -> Widget:
    return Widget("description_list", key, text)


def scrollable(key: str, text: str = "") -> Widget:
    return Widget("scrollable", key, text)


def status_bar(key: str, text: str = "") -> Widget:
    return Widget("status_bar", key, text)


def toolbar(key: str, text: str = "") -> Widget:
    return Widget("toolbar", key, text)


def title_bar(key: str, text: str = "") -> Widget:
    return Widget("title_bar", key, text)


def icon(key: str, text: str = "") -> Widget:
    return Widget("icon", key, text)


def message(key: str, text: str = "") -> Widget:
    return Widget("message", key, text)


def attachment(key: str, text: str = "") -> Widget:
    return Widget("attachment", key, text)


CarouselSlotRole = Literal["previous", "next", "marker"]

def carousel_slot(key: str, role: CarouselSlotRole, label: str | None = None) -> Widget:
    """Retained passive control content; marker slots belong to direct Carousel Items."""
    if not isinstance(key, str) or not _utf8(key):
        raise ValueError("Carousel slot key must be nonempty")
    if role not in ("previous", "next", "marker"):
        raise ValueError("invalid Carousel slot role")
    if label is not None:
        _utf8(label)
    result = Widget("row", key, label or "")
    result._carousel_slot = {"previous": 1, "next": 2, "marker": 3}[role]
    return result


def attachment_slot(key: str, role: AttachmentSlotRole, preferred_width: float = 0) -> Widget:
    """Create a preview fallback, overlay, metadata column or action row."""
    if not _utf8(key):
        raise ValueError("Attachment slot key must be nonempty")
    if not isinstance(role, str) or role not in _ATTACHMENT_SLOT_ROLES:
        raise ValueError("Attachment slot role must be media, overlay, metadata or actions")
    if type(preferred_width) not in (int, float):
        raise TypeError("Attachment slot width must be a number")
    if role == "actions":
        if not (0 < preferred_width <= 4096) or C.c_float(preferred_width).value == 0:
            raise ValueError("Attachment actions width must be in (0, 4096] logical pixels")
    elif preferred_width != 0:
        raise ValueError("only an Attachment actions slot takes a preferred width")
    result = Widget("row" if role == "actions" else "column", key)
    result._attachment_slot = (_ATTACHMENT_SLOT_ROLES[role], preferred_width)
    return result


def image(key: str, text: str = "") -> Widget:
    return Widget("image", key, text)


def tree(key: str, text: str = "") -> Widget:
    return Widget("tree", key, text)


def time_field(key: str, text: str = "") -> Widget:
    return Widget("time_field", key, text)


def color_picker(key: str, text: str = "") -> Widget:
    return Widget("color_picker", key, text)


def calendar(key: str, text: str = "") -> Widget:
    return Widget("calendar", key, text)


def date_picker(key: str, text: str = "") -> Widget:
    return Widget("date_picker", key, text)


def otp_input(key: str, text: str = "") -> Widget:
    return Widget("otp_input", key, text)


def form(key: str, text: str = "") -> Widget:
    return Widget("form", key, text)


def input_group(key: str, text: str = "") -> Widget:
    return Widget("input_group", key, text)


def notification(key: str, text: str = "") -> Widget:
    return Widget("notification", key, text)


def notification_slot(key: str, role: NotificationSlotRole) -> Widget:
    """Create a Body or Actions column for a retained Notification."""
    if not _utf8(key):
        raise ValueError("Notification slot key must be nonempty")
    if not isinstance(role, str) or role not in _NOTIFICATION_SLOT_ROLES:
        raise ValueError("Notification slot role must be body or actions")
    slot = Widget("column", key)
    slot._notification_slot = _NOTIFICATION_SLOT_ROLES[role]
    return slot


def focus_trap(key: str, text: str = "") -> Widget:
    return Widget("focus_trap", key, text)

def message_scroller(key: str, text: str = "") -> Widget:
    return Widget("message_scroller", key, text)


def carousel(key: str, text: str = "") -> Widget:
    return Widget("carousel", key, text)


def resizable(key: str, text: str = "") -> Widget:
    return Widget("resizable", key, text)


def text_view(key: str, text: str = "") -> Widget:
    return Widget("text_view", key, text)


def editor(key: str, text: str = "") -> Widget:
    return Widget("editor", key, text)


def chart(key: str, text: str = "") -> Widget:
    return Widget("chart", key, text)

def table(key: str, text: str = "") -> Widget:
    return Widget("table", key, text)

def data_table(key: str, text: str = "") -> Widget:
    return Widget("data_table", key, text)


def data_table_content(key: str, row_key: int, source_column: int) -> Widget:
    """Create a passive DataTable slot for a stable row key or heading (zero)."""
    if not _utf8(key):
        raise ValueError("DataTable content key must be nonempty")
    if (type(row_key) is not int or not 0 <= row_key <= 0xffffffff or
            type(source_column) is not int or not 0 <= source_column < 16):
        raise ValueError("invalid DataTable content address")
    slot = Widget("row", key)
    slot._table_content = (row_key, source_column)
    return slot

def plot(key: str, text: str = "") -> Widget:
    return Widget("plot", key, text)

def command(key: str, text: str = "") -> Widget:
    return Widget("command", key, text)

def virtual_list(key: str, text: str = "") -> Widget:
    return Widget("virtual_list", key, text)

def sidebar(key: str, text: str = "") -> Widget:
    return Widget("sidebar", key, text)

def root_view(key: str = "root") -> Widget:
    return Widget("root_view", key)

def speech(key: str) -> Widget:
    return Widget("speech", key)

def questionnaire(key: str, text: str = "") -> Widget:
    return Widget("questionnaire", key, text)

def dock(key: str, text: str = "") -> Widget:
    return Widget("dock", key, text)

class App:
    def __init__(self, *, backend: str = "none", width: float = 480, height: float = 240,
                 title: str = "CUI Bridge", font_path: str | None = None,
                 library: str | os.PathLike[str] | None = None,
                 max_nodes: int = 256, max_events: int = 256, initially_hidden: bool = False):
        if backend not in ("none", "sdl"):
            raise ValueError("backend must be 'none' or 'sdl'")
        if backend == "sdl" and not font_path:
            raise ValueError("SDL requires an explicit font_path")
        if type(max_nodes) is not int or not 1 <= max_nodes <= 1024:
            raise ValueError("max_nodes must be an integer in 1..1024")
        if type(max_events) is not int or not 1 <= max_events <= 4096:
            raise ValueError("max_events must be an integer in 1..4096")
        if type(initially_hidden) is not bool:
            raise TypeError("initially_hidden must be bool")
        self._api = _API(library)
        self._creation_thread = current_thread()
        self._icons_active = False
        options = _Options(C.sizeof(_Options), 1, 0 if backend == "none" else 1,
                           max_nodes, max_events, width, height,
                           _utf8(title), _utf8(font_path) if font_path else None)
        status = C.c_int()
        if initially_hidden:
            if self._api.create_window is None:
                raise RuntimeError("bridge hidden-window API unavailable")
            window = _WindowOptions(C.sizeof(_WindowOptions), 1, 1)
            self._ptr = self._api.create_window(C.byref(options), C.byref(window), C.byref(status))
        else:
            self._ptr = self._api.create(C.byref(options), C.byref(status))
        if not self._ptr:
            self._api.check(status.value)
            raise RuntimeError("bridge create failed")
        self._root: Widget | None = None
        self._by_handle: dict[tuple[int, int], Widget] = {}
        self._close_requested = False
        self._slider_enabled = False
        self._slider_dispatching = False
        self._time_field_enabled = False
        self._time_field_dispatching = False
        self._button_group_events = False
        # Keep draining queued Submit records after a field disables capture.
        self._input_submit_events = False
        self._typed_dispatch_categories = 0
        self._scalar_change_owners: set[int] = set()
        self._text_change_owners: set[int] = set()
        self._selection_change_owners: set[int] = set()
        self._dispatch_boolean_changes = False

    def _ensure_open(self) -> None:
        if not self._ptr:
            raise RuntimeError("App is disposed")
        if self._icons_active:
            self._ensure_icon_thread()

    def _ensure_icon_thread(self) -> None:
        if current_thread() is not self._creation_thread:
            raise RuntimeError("Icon and Badge App calls require the app's owner thread")

    def supports_text_defaults(self) -> bool:
        self._ensure_open()
        return self._api.set_text_defaults is not None

    def supports_button_groups(self) -> bool:
        """Whether the bridge supports retained joined action groups."""
        self._ensure_open()
        return self._api.configure_button_group is not None

    def supports_button_group_selection(self) -> bool:
        """Whether retained groups support selection and copied Change events."""
        return self.supports_button_groups() and self._api.poll_button_group is not None

    def supports_keyed_data_table(self) -> bool:
        """Report whether the loaded bridge exports keyed DataTable replacement."""
        self._ensure_open()
        return self._api.set_matrix_keyed is not None

    def supports_carousel_axis(self) -> bool:
        self._ensure_open()
        return self._api.set_carousel_axis is not None

    def supports_carousel_control_sizes(self) -> bool:
        self._ensure_open()
        return self._api.set_carousel_control_sizes is not None

    def supports_carousel_controls(self) -> bool:
        """Whether the bridge supports retained Carousel navigation controls."""
        return self._api.set_carousel_controls is not None

    def supports_carousel_looping(self) -> bool:
        self._ensure_open()
        return self._api.set_carousel_looping is not None

    def supports_carousel_navigation(self) -> bool:
        self._ensure_open()
        return self._api.carousel_adjacent is not None and self._api.carousel_step is not None

    def supports_carousel_fit(self) -> bool:
        self._ensure_open()
        return self._api.set_carousel_fit is not None

    def supports_carousel_basis(self) -> bool:
        self._ensure_open()
        return self._api.set_carousel_basis is not None

    def supports_radio_motion(self) -> bool:
        """Report whether the loaded bridge can animate Radio and RadioGroup."""
        self._ensure_open()
        return self._api.radio_set_motion is not None

    def _require_radio_motion(self) -> None:
        if not self.supports_radio_motion():
            raise RuntimeError("Radio motion requires cui_bridge_radio_set_motion_v1")

    def supports_responsive_notifications(self) -> bool:
        """Report optional responsive in-app notification stack support."""
        self._ensure_open()
        return self._api.set_responsive_notifications is not None

    def set_responsive_notifications(self, enabled: bool) -> "App":
        """Enable wrapping and independent Close controls; default is legacy/off."""
        self._ensure_open()
        if type(enabled) is not bool:
            raise TypeError("enabled must be bool")
        if not self.supports_responsive_notifications():
            raise RuntimeError("responsive notifications unavailable in this bridge")
        self._api.check(self._api.set_responsive_notifications(self._ptr, int(enabled)))
        return self

    def supports_stepper_fill(self) -> bool:
        """Report whether the provider offers retained Stepper Fill."""
        self._ensure_open()
        return self._api.set_stepper_fill is not None

    def _require_stepper_fill(self) -> None:
        if not self.supports_stepper_fill():
            raise RuntimeError("Stepper Fill requires cui_bridge_set_stepper_fill")

    def supports_stepper_wrapped_fill(self) -> bool:
        """Report whether the provider offers retained Stepper wrapped Fill."""
        self._ensure_open()
        return self._api.set_stepper_wrapped_fill_v1 is not None

    def _require_stepper_wrapped_fill(self) -> None:
        if not self.supports_stepper_wrapped_fill():
            raise RuntimeError("Stepper wrapped Fill requires cui_bridge_set_stepper_wrapped_fill_v1")

    def supports_stepper_centered_fill(self) -> bool:
        """Report whether the provider offers retained Stepper centered Fill."""
        self._ensure_open()
        return self._api.set_stepper_centered_fill_v1 is not None

    def _require_stepper_centered_fill(self) -> None:
        if not self.supports_stepper_centered_fill():
            raise RuntimeError("Stepper centered Fill requires cui_bridge_set_stepper_centered_fill_v1")

    def supports_button_focus(self) -> bool:
        """Whether this App's provider supports explicit Button focus treatment."""
        self._ensure_open()
        return self._api.set_button_focus is not None

    def supports_button_paint(self) -> bool:
        """Whether this App's provider accepts copied Button paint phases."""
        self._ensure_open()
        return self._api.button_set_paint is not None

    def supports_radio_tab_index(self) -> bool:
        """Report whether the loaded bridge offers signed Radio and RadioGroup Tab order."""
        self._ensure_open()
        return self._api.radio_set_tab_index is not None

    def _require_radio_tab_index(self) -> None:
        if not self.supports_radio_tab_index():
            raise RuntimeError("Radio Tab order requires cui_bridge_radio_set_tab_index_v1")

    def supports_radio_paint(self) -> bool:
        """Report whether the loaded bridge accepts retained Radio paint layers."""
        self._ensure_open()
        return self._api.radio_set_paint is not None

    def _require_radio_paint(self) -> None:
        if not self.supports_radio_paint():
            raise RuntimeError("Radio paint requires cui_bridge_radio_set_paint_v1")

    def supports_radio_item_content(self) -> bool:
        """Report whether direct RadioGroup Items can paint passive children."""
        self._ensure_open()
        return self._api.radio_item_set_content is not None

    def _require_radio_item_content(self) -> None:
        if not self.supports_radio_item_content():
            raise RuntimeError("Radio decoration requires cui_bridge_radio_item_set_content_v1")

    def supports_kbd_style(self) -> bool:
        self._ensure_open()
        return self._api.set_kbd_style is not None

    def supports_kbd_stroke(self) -> bool:
        """Report whether the loaded bridge can format typed shortcut hints."""
        self._ensure_open()
        return self._api.set_kbd_stroke is not None

    def supports_radio_tooltip(self) -> bool:
        """Report whether the loaded bridge can attach a hint to a radio option."""
        self._ensure_open()
        return self._api.radio_set_tooltip is not None

    def _require_radio_tooltip(self) -> None:
        if not self.supports_radio_tooltip():
            raise RuntimeError("Radio tooltips require cui_bridge_radio_set_tooltip_v1")

    def data_table_max_row_capacity(self) -> int | None:
        """Return the opt-in row limit usable by Python, or None on older providers."""
        self._ensure_open()
        return self._api.table_capacity_limit

    def _require_table_capacity(self, capacity: int) -> None:
        if current_thread() is not self._creation_thread:
            raise RuntimeError("DataTable capacity requires the app's owner thread")
        maximum = self.data_table_max_row_capacity()
        if maximum is None:
            raise RuntimeError("DataTable capacity requires a compatible bridge symbol group")
        if capacity > maximum:
            raise ValueError(f"row_capacity exceeds the provider's {maximum}-row limit")

    def supports_data_table_paging(self) -> bool:
        """Report whether the bridge offers the complete DataTable paging V1 API."""
        self._ensure_open()
        return self._api.poll_table_paging is not None

    def _require_table_paging(self) -> None:
        if current_thread() is not self._creation_thread:
            raise RuntimeError("DataTable paging requires the app's owner thread")
        if not self.supports_data_table_paging():
            raise RuntimeError("DataTable paging requires a complete, compatible bridge symbol group")

    def font_fallbacks(self, paths: list[str] | tuple[str, ...]) -> "App":
        """Replace the SDL font's owned ordered fallback chain (at most 32)."""
        self._ensure_open()
        if not isinstance(paths, (list, tuple)) or len(paths) > 32:
            raise ValueError("fallbacks must be a list/tuple of at most 32 paths")
        encoded = [_utf8(path) for path in paths]
        if any(not path for path in encoded): raise ValueError("font paths cannot be empty")
        array = (C.c_char_p * len(encoded))(*encoded)
        self._api.check(self._api.set_font_fallbacks(self._ptr,array,len(encoded)))
        return self

    def supports_font_placeholders(self) -> bool:
        """Whether this app can display missing-glyph placeholders."""
        self._ensure_open()
        query = self._api.font_placeholders_supported
        if query is None:
            return False
        supported = C.c_uint32()
        self._api.check(query(self._ptr, C.byref(supported)))
        return bool(supported.value)

    def font_placeholders(self, enabled: bool) -> "App":
        """Enable missing-glyph placeholders on native SDL with bidi text."""
        self._ensure_open()
        if not isinstance(enabled, bool):
            raise TypeError("enabled must be bool")
        setter = self._api.set_font_placeholders
        if setter is None:
            self._api.check(9)  # CUI_BRIDGE_BACKEND_UNAVAILABLE
        else:
            self._api.check(setter(self._ptr, int(enabled)))
        return self

    def mount(self, tree: Widget) -> "App":
        from .disclosure import preflight as disclosure_preflight, mount as disclosure_mount
        from .popover_options import preflight as popover_preflight, mount as popover_mount
        self._ensure_open()
        if self._root is not None:
            raise RuntimeError("App already has a root; dispose it before remounting")
        if not isinstance(tree, Widget) or tree.kind not in ("row", "column", "root_view"):
            raise TypeError("root must be row(), column() or root_view()")
        seen: set[int] = set()
        keys: set[str] = set()
        order: list[tuple[Widget, Widget | None, str]] = []
        def validate(node: Widget, parent: Widget | None, path: str, depth: int,
                     lineage=(), radio_content: bool = False) -> None:
            if depth >= 128:
                raise ValueError("widget tree exceeds 128 levels")
            if id(node) in seen:
                raise ValueError("widget tree contains a cycle or shared node")
            if node._app is not None and node._app is not self:
                raise ValueError("widget belongs to a different App")
            if node._disposed:
                raise ValueError("widget belongs to a disposed App")
            if node._text_defaults is not None and not self.supports_text_defaults():
                raise RuntimeError("text defaults unavailable in this bridge")
            if (node._tree_row_activation and node._tree_activate_callback is None and
                    not self.supports_tree_row_activation()):
                raise RuntimeError("Tree row activation unavailable in this bridge")
            seen.add(id(node))
            popover_preflight(node, self)
            if node._suppressed_edit_keys is not None:
                if any(ancestor.kind == "settings" for ancestor in lineage):
                    raise ValueError("Editing shortcuts are unavailable for built-in Settings fields")
                self._require_edit_shortcuts()
            if node._capture_submit:
                if any(ancestor.kind == "settings" for ancestor in lineage):
                    raise ValueError("Submit capture is unavailable for built-in Settings fields")
                self._require_input_submit()
            if node._input_layout is not None or node._input_placeholder:
                if any(ancestor.kind == "settings" for ancestor in lineage):
                    raise ValueError("Input options are unavailable for built-in Settings fields")
                self._require_input_layout()
            if node.kind == "textarea" and (node._textarea_layout is not None or node._detail):
                self._require_textarea_layout()
            from .dialog_composition import preflight as dialog_preflight
            dialog_preflight(node, parent, self)
            disclosure_preflight(node, parent, self)
            from .attachment_options import preflight as attachment_preflight
            attachment_preflight(node, self)
            from .attachment_actions import preflight as actions_preflight
            actions_preflight(node, self)
            if node.kind == "button_group":
                if not isinstance(node, ButtonGroup):
                    raise TypeError("use button_group() for retained Button groups")
                node._preflight(self)
            if isinstance(parent, ButtonGroup) and node._button_focus != "legacy":
                raise ValueError("set a grouped Button's focus treatment on its ButtonGroup")
            if node._table_content is not None:
                if parent is None or parent.kind != "data_table" or parent._matrix is None:
                    raise ValueError("DataTable content requires a direct DataTable with a bound matrix")
                headers, _, row_keys, _ = parent._matrix
                row_key, source_column = node._table_content
                if source_column >= len(headers) or (row_key != 0 and
                        (row_keys is None or row_key not in row_keys)):
                    raise ValueError("DataTable content address is outside the bound matrix")
                if not self.supports_data_table_content():
                    raise RuntimeError("DataTable content unavailable in this bridge")
            if (any(ancestor._table_content is not None for ancestor in lineage) and
                    node.kind not in _RADIO_CONTENT_KINDS and node.kind != "configured_badge"):
                raise ValueError("DataTable content requires passive children")
            if node._carousel_slot is not None:
                expected = "item" if node._carousel_slot == 3 else "carousel"
                if parent is None or parent.kind != expected or (expected == "item" and
                        (not lineage or len(lineage) < 2 or lineage[-2].kind != "carousel")):
                    raise ValueError("Carousel slot requires its direct Carousel or Carousel Item owner")
                if not self.supports_carousel_slots():
                    raise RuntimeError("Carousel slots unavailable in this bridge")
            if any(ancestor._carousel_slot for ancestor in lineage) and node.kind not in _RADIO_CONTENT_KINDS:
                raise ValueError("Carousel slots require passive children")
            if node._button_focus != "legacy" and not self.supports_button_focus():
                raise RuntimeError("Button focus requires cui_bridge_set_button_focus_v1")
            if node._button_paints and not self.supports_button_paint():
                raise RuntimeError("Button paint requires cui_bridge_button_set_paint_v1")
            if node._notification_card_style is not None and not self.supports_notification_card_style():
                raise RuntimeError("Notification card style unavailable in this bridge")
            if node._notification_close_style is not None and not self.supports_notification_close_style():
                raise RuntimeError("Notification Close style unavailable in this bridge")
            if node._notification_auto_hide is not None and not self.supports_notification_auto_hide():
                raise RuntimeError("Notification auto-hide unavailable in this bridge")
            if node._notification_slot is not None:
                if parent is None or parent.kind != "notification":
                    raise ValueError("Notification slot requires a direct Notification parent")
                if not self.supports_notification_slots():
                    raise RuntimeError("Notification slots unavailable in this bridge")
            elif parent is not None and parent.kind == "notification":
                if node.kind != "button":
                    raise ValueError("Notification accepts one Button action")
                if not self.supports_notification_action():
                    raise RuntimeError("Notification action unavailable in this bridge")
            if (any(ancestor._notification_slot is not None for ancestor in lineage) and
                    not self.supports_notification_slot_kind(node.kind)):
                raise ValueError(f"{node.kind} cannot be placed inside a Notification slot")
            if node._attachment_slot is not None:
                if parent is None or parent.kind != "attachment":
                    raise ValueError("Attachment slots require a direct Attachment parent")
                if not self.supports_attachment_slots():
                    raise RuntimeError("Attachment slots unavailable in this bridge")
            if node.kind == "notification" and any(slot._attachment_slot for slot in lineage):
                raise ValueError("Notifications use the app-wide stack, outside Attachment slots")
            if node.kind == "slider_model":
                if not isinstance(node, SliderModel):
                    raise TypeError("use slider_model() for the controlled route")
                if any(ancestor.kind not in ("row", "column") for ancestor in lineage):
                    raise ValueError("controlled Slider requires Row/Column ancestry")
            if isinstance(node, Rating):
                node._preflight_rating(self)
            if isinstance(node, Pagination):
                node._preflight_pagination(self)
            if node._kbd_style is not None and not self.supports_kbd_style():
                raise RuntimeError("Kbd style requires cui_bridge_set_kbd_style_v1")
            if node._kbd_stroke is not None and not self.supports_kbd_stroke():
                raise RuntimeError("Typed Kbd requires cui_bridge_set_kbd_stroke_v1")
            if node._stepper_wrapped_fill is not None:
                self._require_stepper_wrapped_fill()
            if node._stepper_centered_fill is not None:
                self._require_stepper_centered_fill()
            if node._stepper_fill is not None:
                self._require_stepper_fill()
            if node._virtual_list_axis == "horizontal" and not self.supports_virtual_list_axis():
                raise RuntimeError("VirtualList axis requires cui_bridge_virtual_list_set_axis_v1")
            if node._carousel_axis == "vertical" and not self.supports_carousel_axis():
                raise RuntimeError("Carousel axis requires cui_bridge_set_carousel_axis_v1")
            if any(node._carousel_control_sizes) and not self.supports_carousel_control_sizes():
                raise RuntimeError("Carousel control sizes requires cui_bridge_set_carousel_control_sizes_v1")
            if node._carousel_controls and not self.supports_carousel_controls():
                raise RuntimeError("Carousel controls requires cui_bridge_set_carousel_controls_v1")
            if node._carousel_looping and not self.supports_carousel_looping():
                raise RuntimeError("Carousel looping requires cui_bridge_set_carousel_looping_v1")
            if node._carousel_fit:
                if parent is None or parent.kind != "carousel":
                    raise ValueError("carousel_fit requires a direct Carousel Item")
                if not self.supports_carousel_fit():
                    raise RuntimeError("Carousel fit requires cui_bridge_set_carousel_slide_fit_v1")
            if node._carousel_basis:
                if parent is None or parent.kind != "carousel":
                    raise ValueError("carousel_basis requires a direct Carousel Item")
                if not self.supports_carousel_basis():
                    raise RuntimeError("Carousel basis requires cui_bridge_set_carousel_slide_basis_v1")
            if node._radio_motion:
                self._require_radio_motion()
            if node._radio_tab_index is not None:
                self._require_radio_tab_index()
            if node._radio_paints:
                if node.kind == "item" and (parent is None or parent.kind != "radio_group"):
                    raise ValueError("radio_paint requires a direct RadioGroup Item")
                self._require_radio_paint()
            if radio_content and node.kind not in _RADIO_CONTENT_KINDS:
                raise ValueError(f"{node.kind} cannot decorate a RadioGroup Item")
            if node._radio_content:
                if parent is None or parent.kind != "radio_group":
                    raise ValueError("decorate_content requires a direct RadioGroup Item")
                self._require_radio_item_content()
            if node._radio_tooltip is not None:
                if node.kind == "item" and (parent is None or parent.kind != "radio_group"):
                    raise ValueError("radio_tooltip requires a direct RadioGroup Item")
                self._require_radio_tooltip()
            if isinstance(node, ConfiguredIcon):
                node._preflight_icon(self)
            if node.kind == "configured_badge":
                if not isinstance(node, ConfiguredBadge):
                    raise TypeError("use configured_badge() for the Badge container")
                node._preflight_badge(self)
            if node._capture_data_table_interactions:
                if node._matrix is None:
                    raise ValueError("DataTable interactions require a matrix with column headers")
                self._require_typed_callbacks(_DATA_TABLE_INTERACTION_CATEGORY)
            if node._table_columns is not None:
                self._require_data_table_columns()
            if node._pinned_table_column_count and not self.supports_data_table_column_pinning():
                raise BridgeError(9, "DataTable column pinning unavailable")
            if node._table_loading and not self.supports_data_table_loading():
                raise BridgeError(9, "DataTable loading unavailable")
            if node._table_row_header_width is not None or node._capture_table_row_header_events:
                if node._matrix is None:
                    raise ValueError("DataTable row headers require a matrix with column headers")
                if node._table_row_header_width is not None:
                    self._require_data_table_row_headers()
                if node._capture_table_row_header_events:
                    self._require_typed_callbacks(_DATA_TABLE_ROW_HEADER_CATEGORY)
            if node._capture_table_column_events:
                if node._matrix is None:
                    raise ValueError("DataTable column events require a matrix with column headers")
                self._require_typed_callbacks(_DATA_TABLE_GEOMETRY_CATEGORY)
            if node._table_selection_capacity:
                self._require_data_table_multi_selection()
            if node._capture_table_selection_sets:
                self._require_typed_callbacks(_DATA_TABLE_SET_CATEGORY)
            if node._load_more_threshold is not None:
                self._require_table_paging()
                if node._matrix is None:
                    raise ValueError("DataTable paging requires a matrix with column headers")
            if node._matrix is not None and node._matrix[3] is not None:
                self._require_table_capacity(node._matrix[3])
            key = node.key if node.key is not None else f"{node.kind}@{path}"
            _utf8(key)
            if _KIND[node.kind] >= 3:
                _utf8(node._text)
            if key in keys:
                raise ValueError(f"duplicate key: {key}")
            keys.add(key)
            order.append((node, parent, key))
            for index, child in enumerate(node._children):
                validate(child, node, f"{path}/{index}", depth + 1, lineage + (node,),
                         radio_content or node._radio_content)
        validate(tree, None, "root", 0)
        typed_categories = 0
        for node, _, _ in order:
            if node._dialog_action_callback is not None:
                typed_categories |= _DIALOG_ACTION_CATEGORY
            if node._close_notification_callback is not None:
                typed_categories |= _DIALOG_CLOSE_CATEGORY
            if node._picker_change_callback is not None:
                typed_categories |= _PICKER_CHANGE_CATEGORY[node.kind]
            if node._combobox_change_callback is not None:
                typed_categories |= _COMBOBOX_CATEGORY
            if node._menu_command_callback is not None:
                typed_categories |= _MENU_COMMAND_CATEGORY
            if node._attachment_action_callback is not None:
                typed_categories |= _ATTACHMENT_ACTION_CATEGORY
            if node._disclosure_change_callback is not None:
                typed_categories |= _DISCLOSURE_CATEGORY
            if node._capture_data_table_interactions and node._data_table_interaction_callback is not None:
                typed_categories |= _DATA_TABLE_INTERACTION_CATEGORY
            if node._capture_table_column_events and node._table_column_callback is not None:
                typed_categories |= _DATA_TABLE_GEOMETRY_CATEGORY
            if node._capture_table_row_header_events and node._table_row_header_callback is not None:
                typed_categories |= _DATA_TABLE_ROW_HEADER_CATEGORY
            if node._capture_table_selection_sets and node._table_selection_set_callback is not None:
                typed_categories |= _DATA_TABLE_SET_CATEGORY
            if node._command_change_callback is not None or node._command_activate_callback is not None:
                typed_categories |= _COMMAND_CATEGORY
            if node._tree_change_callback is not None:
                typed_categories |= _TREE_CATEGORY
            if node._tree_activate_callback is not None:
                typed_categories |= _TREE_ACTIVATION_CATEGORY
        scalar_owners = {id(node) for node, _, _ in order if node._scalar_change_callback is not None}
        text_owners = {id(node) for node, _, _ in order if node._text_change_callback is not None}
        selection_owners = {id(node) for node, _, _ in order if node._selection_change_callback is not None}
        required_categories = typed_categories
        if scalar_owners:
            required_categories |= _SCALAR_CHANGE_CATEGORY
        if text_owners:
            required_categories |= _TEXT_CHANGE_CATEGORY
        if selection_owners:
            required_categories |= _SELECTION_CHANGE_CATEGORY
        if required_categories:
            self._require_typed_callbacks(required_categories)
        boolean_dispatch = any(node._boolean_change_callback is not None for node, _, _ in order)
        if boolean_dispatch:
            self._base_notification_api_v1()
        if any(isinstance(node, RotatingSpinner) for node, _, _ in order):
            from .spinner_presentation import require_api
            require_api(self)
        if any(isinstance(node, ResponsiveSkeleton) for node, _, _ in order):
            from .skeleton_presentation import require_api
            require_api(self)
        if any(node.kind == "slider_model" for node, _, _ in order) and not self._slider_enabled:
            self.enable_slider_requests()
        if any(isinstance(node, LocalizedTimeField) for node, _, _ in order) and not self._time_field_enabled:
            self.enable_time_changes()
        created: list[Widget] = []
        try:
            for node, parent, key in order:
                handle = _Handle()
                parent_handle = parent._handle if parent else _Handle()
                if node.kind == "slider_model":
                    from .slider_model import mount_node
                    mount_node(self, node, parent_handle, key, handle)
                elif isinstance(node, ConfiguredBadge):
                    node._create_badge(self, parent_handle, key, handle)
                elif node._table_content is not None:
                    self._api.check(self._api.create_table_content(
                        self._ptr, parent_handle, *node._table_content, _utf8(key), C.byref(handle)))
                elif node._carousel_slot is not None:
                    self._api.check(self._api.create_carousel_slot(self._ptr, parent_handle,
                        node._carousel_slot, _utf8(key), C.byref(handle)))
                elif node._notification_slot is not None:
                    self._api.check(self._api.create_notification_slot(
                        self._ptr, parent_handle, node._notification_slot, _utf8(key), C.byref(handle)))
                elif parent is not None and parent.kind == "notification":
                    self._api.check(self._api.create_notification_action(self._ptr, parent_handle,
                                                                         _utf8(key), C.byref(handle)))
                elif node._dialog_slot is not None:
                    self._api.check(self._api.dialog_slot(self._ptr, parent_handle, node._dialog_slot, _utf8(key), C.byref(handle)))
                elif node._attachment_slot is not None:
                    role, width = node._attachment_slot
                    self._api.check(self._api.create_attachment_slot(self._ptr, parent_handle, role,
                                                                     _utf8(key), width,
                                                                     C.byref(handle)))
                else:
                    self._api.check(self._api.node_create(self._ptr, parent_handle, _KIND[node.kind],
                                                           _utf8(key), C.byref(handle)))
                node._app, node._handle = self, handle
                created.append(node)
                self._by_handle[(handle.slot, handle.generation)] = node
                from .dialog_composition import mount as dialog_mount
                dialog_mount(node)
                if node.kind == "root_view": node._change("set_root_padding",node._root_padding)
                if node.kind == "otp_input": node._change("set_total",node._total)
                if node._carousel_slot is not None and node._text:
                    node._change("set_text", _utf8(node._text))
                if _KIND[node.kind] >= 3 and node.kind != "configured_badge":
                    node._change("set_text", _utf8(node._text))
                if isinstance(node, ConfiguredIcon):
                    node._set_icon(self, handle, node._icon_config)
                if node.kind in ("row", "column"):
                    node._change("set_gap", node._gap)
                if node.kind in _BOOLEAN or (node.kind == "item" and node._checked_set):
                    node._change("set_checked", int(node._checked))
                if node._virtual_list_axis == "horizontal":
                    node._change("virtual_axis", 1)
                if node._carousel_axis == "vertical":
                    node._change("set_carousel_axis", 1)
                if any(node._carousel_control_sizes):
                    node._change("set_carousel_control_sizes", *node._carousel_control_sizes)
                if node._carousel_controls:
                    node._change("set_carousel_controls", node._carousel_controls)
                if node._carousel_looping:
                    node._change("set_carousel_looping", 1)
                if node._carousel_fit:
                    node._change("set_carousel_fit", 1)
                if node._carousel_basis:
                    node._change("set_carousel_basis", node._carousel_basis)
                if node._radio_motion:
                    node._change("radio_set_motion", 1)
                if node._radio_tab_index is not None:
                    node._change("radio_set_tab_index", 1, node._radio_tab_index)
                if node._radio_paints:
                    for layer, paint in node._radio_paints.items():
                        wire = radio_paint_wire(node.kind, layer, paint)
                        assert wire is not None
                        node._change("radio_set_paint", int(layer), C.byref(wire))
                if node._radio_content:
                    node._change("radio_item_set_content", 1)
                if node._kbd_stroke is not None:
                    node._change("set_kbd_stroke", *node._kbd_stroke)
                if node._kbd_style is not None:
                    node._change("set_kbd_style", C.byref(node._kbd_style))
                if node._radio_tooltip is not None:
                    node._change("radio_set_tooltip", *node._radio_tooltip)
                if node.kind in {"slider", "number_input"}:
                    node._change("set_range", *node._range)
                if node.kind in {"pagination", "rating"}:
                    node._change("set_total", node._total)
                if isinstance(node, Pagination):
                    node._mount_pagination()
                if isinstance(node, Rating):
                    node._mount_rating()
                if node._text_defaults is not None:
                    node._change("set_text_defaults", *node._text_defaults)
                disclosure_mount(node)
                if node.kind in _NUMERIC:
                    node._change("set_value", node._value)
                if node.kind == "attachment": node._change("set_attachment",node._attachment)
                if node._image is not None: node._change("set_image",*node._image)
                if node.kind == "time_field": node._change("set_time",_Time(*node._time))
                if isinstance(node, LocalizedTimeField):
                    from .time_field_localized import mount_node as mount_time_node
                    mount_time_node(self, node)
                if isinstance(node, RotatingSpinner):
                    from .spinner_presentation import mount_node as mount_spinner_node
                    mount_spinner_node(node)
                if isinstance(node, ResponsiveSkeleton):
                    from .skeleton_presentation import mount_node as mount_skeleton_node
                    mount_skeleton_node(node)
                if node.kind in {"calendar", "date_picker"}: node._change("set_date",_Date(*node._date))
                if node.kind == "color_picker": node._change("set_color",node._color)
                if node.kind == "chart": node.chart_kind(("line","area","bar","pie")[node._chart_kind]);node.chart_data(node._chart_data)
                if node.kind == "plot": node.plot_points(node._plot_points)
                if node.kind == "data_table": node._change("set_selection_mode",node._selection_mode)
                if node.kind == "sidebar" and node._open_set: node._change("set_open",int(node._open))
                if node.kind == "data_table" and node._matrix is not None:
                    headers, rows, keys, capacity = node._matrix
                    node._apply_table_data(headers, rows, keys, capacity)
                    if node._table_columns is not None:
                        node.configure_table_columns(node._table_columns)
                    if node._pinned_table_column_count:
                        node._change("set_table_pinned_column_count", node._pinned_table_column_count)
                    if node._table_loading:
                        node._change("set_table_loading", 1)
                    if node._load_more_threshold is not None:
                        node.configure_load_more(threshold=node._load_more_threshold)
                    if node._capture_data_table_interactions:
                        node._change("set_data_table_interactions", 1)
                    if node._capture_table_column_events:
                        node._change("set_table_column_events", 1)
                    if node._table_row_header_width is not None:
                        node._change("configure_table_row_headers", 1, node._table_row_header_width)
                    if node._capture_table_row_header_events:
                        node._change("set_table_row_header_events", 1)
                    if node._table_selection_capacity:
                        node._change("configure_table_multi_selection", node._table_selection_capacity)
                        if node._initial_table_selection:
                            node._apply_table_selection_set(node._initial_table_selection)
                    if node._capture_table_selection_sets:
                        node._change("set_table_selection_set_events", 1)
                if node.kind == "text_view": node._change("set_text_format",node._text_format)
                if node._question_flags is not None: node._change("question_config",*[int(v) for v in node._question_flags])
                if node._panel_size is not None: node._change("set_value",node._panel_size)
                if node._visual is not None:
                    node._change("set_visual", *node._visual)
                if node._extent is not None:
                    node._change("set_scroll_extent", *node._extent)
                if node._step_status is not None:
                    node._change("set_step_status", node._step_status)
                if ((node.kind in _DISABLED and (node.kind != "item" or node._disabled)) or
                    node._attachment_slot is not None or node._dialog_slot is not None or
                    node._dialog_config is not None or node._notification_slot is not None):
                    node._change("set_disabled", int(node._disabled))
                if node.kind == "collapsible" or (node.kind == "item" and node._open_set):
                    node._change("set_open", int(node._open))
                if node.kind in _DETAIL and (node.kind != "textarea" or node._detail):
                    node._change("set_detail", _utf8(node._detail))
                if node._input_layout is not None:
                    node._change("configure_input_layout", C.byref(node._input_layout))
                if node._input_placeholder:
                    node._change("set_input_placeholder", node._input_placeholder)
                if node._textarea_layout is not None:
                    node._change("configure_textarea_layout", C.byref(node._textarea_layout))
                if node._suppressed_edit_keys is not None:
                    node._change("set_suppressed_edit_keys", node._suppressed_edit_keys,
                                 len(node._suppressed_edit_keys))
                if node._capture_submit:
                    node._change("set_input_submit", 1)
                if node._stepper_wrapped_fill is not None:
                    node._change("set_stepper_wrapped_fill_v1", *node._stepper_wrapped_fill)
                if node._stepper_centered_fill is not None:
                    node._change("set_stepper_centered_fill_v1", *node._stepper_centered_fill)
                if node._stepper_fill is not None:
                    node._change("set_stepper_fill", *node._stepper_fill)
                if node._stepper_visual is not None:
                    node._change("set_stepper_visual", *node._stepper_visual)
                if node._design_size is not None:
                    node._change("set_design_size", _SIZE[node._design_size])
                popover_mount(node)
                from .attachment_options import mount as attachment_mount
                attachment_mount(node)
                from .attachment_actions import mount as actions_mount
                actions_mount(node)
                if node._shadow_style is not None:
                    wire = node._shadow_style._wire(self._api)
                    node._change("set_box_shadows_v1",224,C.byref(wire))
                for part,style in node._part_shadow_styles.items():
                    target=target_value(part);wire=style._wire(self._api)
                    node._change("set_target_box_shadows_v1",16,C.byref(target),224,C.byref(wire))
                if node._avatar_identity is not None:
                    enabled, hue = node._avatar_identity
                    node._change("set_avatar_identity", int(enabled), int(hue is not None), hue or 0)
                if node._avatar_placeholder is not None:
                    enabled, name = node._avatar_placeholder
                    node._change("set_avatar_placeholder", int(enabled), _utf8(name))
                if node.kind == "button":
                    if node._button_focus != "legacy":
                        node._change("set_button_focus", _BUTTON_FOCUS[node._button_focus])
                    if node._button_paints:
                        for phase, paint in node._button_paints.items():
                            wire = paint._wire(self._api)
                            node._change("button_set_paint", int(phase), C.byref(wire))
                    node._change("set_variant", _VARIANT[node._variant])
                    node._change("set_size", _SIZE[node._size])
                    node._change("set_rounding", _ROUND[node._rounding], node._radius)
                    node._change("set_disabled", int(node._disabled))
                    if node._hover:
                        node._change("set_hover", *node._hover)
            for node, _, _ in order:
                if node._anchor is not None:
                    if node._anchor._app is not self:
                        raise ValueError("anchor belongs to another App or unmounted tree")
                    node._change("set_anchor", node._anchor._handle)
            for node, _, _ in order:
                if node._notification_card_style is not None:
                    from .notification_card_style import apply_card_style
                    apply_card_style(node, node._notification_card_style)
                if node._notification_close_style is not None:
                    from .notification_close_style import apply_close_style
                    apply_close_style(node, node._notification_close_style)
                if node._notification_auto_hide is not None:
                    node._change("notification_set_auto_hide", int(node._notification_auto_hide))
                if node._tree_row_activation:
                    node._change("tree_set_row_activation", 1)
                if node.kind in _SURFACE | {"date_picker", "focus_trap", "sidebar"} and node._open:
                    node._change("set_open", 1)
                if node._selected is not None:
                    node._change("set_selected", node._selected._handle)
                if isinstance(node, ButtonGroup):
                    node._mount_group()
        except Exception:
            if created:
                self._api.node_remove(self._ptr, created[0]._handle)
            for node in created:
                node._app = node._handle = None
            self._by_handle.clear()
            raise
        self._root = tree
        self._button_group_events = any(isinstance(node, ButtonGroup) and
                                        node._mode != "action" for node, _, _ in order)
        self._input_submit_events |= any(node._capture_submit for node, _, _ in order)
        self._typed_dispatch_categories |= typed_categories
        self._scalar_change_owners = scalar_owners
        self._text_change_owners = text_owners
        self._selection_change_owners = selection_owners
        self._dispatch_boolean_changes |= boolean_dispatch
        from .attachment_options import finish_mount as attachment_finish_mount
        for node, _, _ in order:
            attachment_finish_mount(node)
        return self

    def step(self, dt: float = 1 / 60) -> None:
        if self._time_field_dispatching:
            raise RuntimeError("step is unavailable during localized TimeField dispatch")
        if self._slider_dispatching:
            raise RuntimeError("step is unavailable during controlled Slider dispatch")
        if getattr(self, "_running", False):
            raise RuntimeError("step is unavailable during run")
        self._ensure_open()
        self._api.check(self._api.step(self._ptr, dt))

    def queue_pointer(self, phase: str, x: float, y: float, *, button: str = "primary") -> None:
        self._ensure_open()
        phases = {"move": 0, "down": 1, "up": 2}
        buttons = {"primary": 0, "secondary": 1, "middle": 2}
        if phase not in phases:
            raise ValueError("phase must be move/down/up")
        if button not in buttons or (phase == "move" and button != "primary"):
            raise ValueError("use a primary, secondary or middle button for down/up")
        if button == "primary":
            self._api.check(self._api.queue_pointer(self._ptr, phases[phase], x, y))
        else:
            queue = self._api.queue_pointer_button
            if queue is None:
                raise RuntimeError("Non-primary pointer input requires a compatible bridge")
            self._api.check(queue(self._ptr, phases[phase], buttons[button], x, y))

    def queue_key(self, phase: str, key: str, modifiers: int = 0, repeat: bool = False) -> None:
        self._ensure_open()
        phases = {"down": 0, "up": 1}
        code = _KEY_CODES.get(key)
        if phase not in phases or code is None:
            raise ValueError("unsupported key or phase")
        if type(modifiers) is not int or not 0 <= modifiers <= 15:
            raise ValueError("modifiers must contain only the four supported bits")
        if code > _KEY_CODES["down"]:
            self._require_edit_shortcuts()
        self._api.check(self._api.queue_key(self._ptr, phases[phase], code,
                                            modifiers, int(repeat)))

    def queue_text(self, text: str) -> None:
        self._ensure_open()
        self._api.check(self._api.queue_text(self._ptr, _utf8(text)))

    def bounds(self, node: Widget) -> tuple[float, float, float, float]:
        self._ensure_open()
        if node._app is not self or node._handle is None:
            raise ValueError("widget does not belong to this App")
        rect = _Rect()
        self._api.check(self._api.bounds(self._ptr, node._handle, C.byref(rect)))
        return rect.x, rect.y, rect.width, rect.height

    def dropdown_bounds(self, node: Widget, part: str) -> tuple[float, float, float, float]:
        self._ensure_open()
        if node._app is not self or part not in {"action", "menu"}:
            raise ValueError("invalid dropdown node or part")
        rect = _Rect()
        self._api.check(self._api.dropdown_bounds(self._ptr,node._handle,
                                                 0 if part == "action" else 1,C.byref(rect)))
        return rect.x,rect.y,rect.width,rect.height

    def queue_scroll(self, x: float, y: float, dx: float, dy: float) -> None:
        self._ensure_open()
        self._api.check(self._api.queue_scroll(self._ptr,x,y,dx,dy))

    def numeric_part_bounds(self, node: Widget, part: int) -> tuple[float,float,float,float]:
        self._ensure_open()
        if node._app is not self or type(part) is not int or not 0 <= part <= 0xffffffff:
            raise ValueError("invalid numeric node or part")
        rect = _Rect()
        self._api.check(self._api.numeric_bounds(self._ptr,node._handle,part,C.byref(rect)))
        return rect.x,rect.y,rect.width,rect.height

    def color_part_bounds(self, node: Widget, part: int) -> tuple[float,float,float,float]:
        self._ensure_open()
        if node._app is not self or type(part) is not int or part not in (1,2,3):
            raise ValueError("invalid color picker node or part")
        rect = _Rect()
        self._api.check(self._api.color_bounds(self._ptr,node._handle,part,C.byref(rect)))
        return rect.x,rect.y,rect.width,rect.height

    def calendar_day_bounds(self, node: Widget, year: int, month: int, day: int) -> tuple[float,float,float,float]:
        self._ensure_open()
        if node._app is not self or any(type(x) is not int for x in (year,month,day)):
            raise ValueError("invalid calendar node or date")
        datetime.date(year,month,day)
        rect = _Rect()
        self._api.check(self._api.day_bounds(self._ptr,node._handle,_Date(year,month,day),C.byref(rect)))
        return rect.x,rect.y,rect.width,rect.height

    def set_window_visible(self, visible: bool) -> "App":
        self._ensure_open()
        if type(visible) is not bool: raise TypeError("visible must be bool")
        if self._api.set_window_visible is None: raise RuntimeError("bridge visibility API unavailable")
        self._api.check(self._api.set_window_visible(self._ptr, int(visible)))
        return self

    def window_visible(self) -> bool:
        self._ensure_open()
        if self._api.get_window_visible is None: raise RuntimeError("bridge visibility API unavailable")
        visible = C.c_uint32()
        self._api.check(self._api.get_window_visible(self._ptr, C.byref(visible)))
        return bool(visible.value)

    def clipboard_set(self, text: str) -> "App":
        self._ensure_open();encoded=_utf8(text,65536);self._api.check(self._api.clipboard_set(self._ptr,encoded));return self

    def clipboard_get(self) -> str:
        self._ensure_open();text=C.create_string_buffer(65537);length=C.c_uint32();self._api.check(self._api.clipboard_get(self._ptr,text,len(text),C.byref(length)));return text.value.decode()

    def theme_presets(self) -> tuple[str,...]:
        self._ensure_open();names=[]
        for index in range(self._api.theme_count()):
            text=C.create_string_buffer(128);length=C.c_uint32();self._api.check(self._api.theme_name(index,text,len(text),C.byref(length)));names.append(text.value.decode())
        return tuple(names)

    def theme_preset(self, index: int) -> "App":
        self._ensure_open()
        if type(index) is not int or not 0<=index<=0xffffffff: raise ValueError("invalid theme index")
        self._api.check(self._api.set_theme(self._ptr,index));return self

    def current_theme_preset(self) -> int | None:
        self._ensure_open();index=C.c_uint32();code=self._api.get_theme(self._ptr,C.byref(index))
        if code==1: return None
        self._api.check(code);return index.value

    def resizable_handle_bounds(self, group: Widget, preceding: Widget) -> tuple[float,float,float,float]:
        self._ensure_open()
        if group._app is not self or preceding._app is not self:
            raise ValueError("resizable nodes must belong to this App")
        rect = _Rect()
        self._api.check(self._api.resizable_bounds(self._ptr,group._handle,preceding._handle,C.byref(rect)))
        return rect.x,rect.y,rect.width,rect.height

    def _decode_event(self, raw, text: str, group_poll=None):
        node = self._by_handle.get((raw.node.slot, raw.node.generation))
        if node is None:
            return None
        args = ({1: "click", 2: "change", 3: "close"}[raw.type], node, raw.frame_sequence,
                bool(raw.checked), raw.value, text, (raw.selected.slot, raw.selected.generation))
        if group_poll is not None and group_poll.wire.change.mode:
            return group_poll.decode(self, args)
        return Event(*args)

    def poll_events(self) -> Iterator[Event | InputSubmitNotificationV1]:
        """Drain ordinary events, ButtonGroupChanges and opted-in Submit snapshots once."""
        yield from self._poll_events()

    def _poll_events(self, typed_categories: int = 0, *, boolean_dispatch: bool = False):
        from .button_group import _GroupPoll

        self._ensure_open()
        mask = typed_categories | (_INPUT_SUBMIT_CATEGORY if self._input_submit_events else 0)
        if mask:
            poll, categories = self._value_notification_api_v1()
            if self._input_submit_events and not categories & _INPUT_SUBMIT_CATEGORY:
                raise BridgeError(9, "Input submit notifications unavailable")
            if typed_categories:
                self._require_typed_callbacks(typed_categories, categories)
            with_table_sets = bool(mask & _DATA_TABLE_SET_CATEGORY)
            group_poll = (_GroupPoll(include_table_sets=with_table_sets)
                          if self._button_group_events or with_table_sets else None)
            yield from self._read_value_notifications_v1(
                poll, mask, group_poll=group_poll, legacy_events=True,
                typed_dispatch=typed_categories, boolean_dispatch=boolean_dispatch,
                allow_large_text=bool(mask & ~(_SCALAR_CHANGE_CATEGORY | _TEXT_CHANGE_CATEGORY |
                                               _SELECTION_CHANGE_CATEGORY |
                                               _COMBOBOX_CATEGORY | _MENU_COMMAND_CATEGORY | _ATTACHMENT_ACTION_CATEGORY |
                                               _COMMAND_CATEGORY | _TREE_CATEGORY | _TREE_ACTIVATION_CATEGORY |
                                               _PICKER_CATEGORIES | _DISCLOSURE_CATEGORY)))
            return
        if boolean_dispatch:
            poll = self._base_notification_api_v1()
            group_poll = _GroupPoll() if self._button_group_events else None
            yield from self._read_value_notifications_v1(
                poll, None, group_poll=group_poll, legacy_events=True,
                boolean_dispatch=True, allow_large_text=False)
            return
        buffer = C.create_string_buffer(4097)
        required = C.c_uint32()
        raw = _EventEx()
        group_poll = None
        while True:
            if not self._ptr:
                return
            if self._button_group_events:
                if group_poll is None:
                    group_poll = _GroupPoll()
                status = group_poll.poll(self, buffer, required)
                raw = group_poll.wire.notification.legacy
            else:
                status = self._api.poll_event_ex(self._ptr, C.byref(raw), buffer, len(buffer),
                                                 C.byref(required))
            if status in (1, 2):
                return
            self._api.check(status)
            event = self._decode_event(raw, buffer.value.decode("utf-8"), group_poll)
            if event is not None:
                yield event

    def _base_notification_api_v1(self):
        self._ensure_open()
        try:
            size = self._api.lib.cui_bridge_notification_v1_size
            versions = self._api.lib.cui_bridge_notification_versions
            poll = self._api.lib.cui_bridge_poll_notification_v1
        except AttributeError as error:
            raise BridgeError(9, "V1 notification symbols unavailable") from error
        size.argtypes = versions.argtypes = []
        size.restype = versions.restype = C.c_uint32
        if not (versions() & 1) or size() != C.sizeof(_NotificationV1):
            raise BridgeError(8, "V1 notification capability/layout mismatch")
        poll.restype = C.c_int
        poll.argtypes = [C.c_void_p, C.c_uint32, C.POINTER(_NotificationV1),
                         C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32)]
        return poll

    def supports_boolean_change_callbacks(self) -> bool:
        """Check the initial V1 notification capability and exact ABI layout."""
        try:
            self._base_notification_api_v1()
        except BridgeError:
            return False
        return True

    def poll_notifications_v1(self) -> Iterator[NotificationV1]:
        """Consume owning V1 snapshots without callbacks; shares the legacy queue.

        Requires optional V1 symbols, exact native layout and a <=1MiB payload
        including NUL. Capacity failures retain the event for a capable consumer.
        Existing step/dispatch behavior is unchanged.
        """
        poll = self._base_notification_api_v1()
        while self._ptr:
            raw = _NotificationV1()
            capacity = 4097
            for attempt in range(2):
                buffer = C.create_string_buffer(capacity)
                required = C.c_uint32()
                status = poll(self._ptr, C.sizeof(raw), C.byref(raw), buffer, capacity,
                              C.byref(required))
                if status != 5:
                    break
                if attempt or required.value <= capacity or required.value > 1024 * 1024:
                    raise BridgeError(5, "V1 notification payload exceeds limit or invalid capacity retry")
                capacity = required.value
            if status in (1, 2):
                return
            self._api.check(status)
            if raw.schema_version != 1 or raw.struct_size != C.sizeof(raw) or raw.text_length >= capacity:
                raise BridgeError(8, "invalid V1 notification output")
            text = bytes(buffer.raw[:raw.text_length]).decode("utf-8")
            handle = (raw.node.slot, raw.node.generation)
            selected = (raw.legacy.selected.slot, raw.legacy.selected.generation)
            legacy = LegacySnapshotV1(raw.legacy.type, raw.legacy.checked, raw.legacy.value,
                                      text, selected)
            common = (handle, self._by_handle.get(handle), raw.frame_sequence,
                      bool(raw.flags & 1), raw.node_kind, legacy)
            if raw.payload_kind == 0:
                yield ActivationNotificationV1(*common)
            elif raw.payload_kind == 1:
                yield BooleanChangeNotificationV1(*common, bool(raw.payload.boolean_value))
            elif raw.payload_kind == 5:
                table = raw.payload.table
                yield TableChangeNotificationV1(*common,
                    "selection" if table.reason == 1 else "sort", table.row, table.column,
                    table.sort_column, table.sort_direction)
            elif raw.payload_kind == 6:
                yield SurfaceCloseNotificationV1(*common, raw.payload.surface_result)
            else:
                yield LegacyNotificationV1(*common, self._by_handle.get(selected))

    def supports_attachment_actions(self) -> bool:
        from .attachment_actions import supported
        return supported(self)

    def supports_tree_change_notifications(self) -> bool:
        """Check for the Tree selection and expansion category and its exact V1 layout."""
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _TREE_CATEGORY)

    def supports_tree_row_activation(self) -> bool:
        """Check for both Tree activation configuration and typed delivery."""
        self._ensure_open()
        if self._api.tree_set_row_activation is None:
            return False
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _TREE_ACTIVATION_CATEGORY)

    def poll_component_notifications_v1(self) -> Iterator[ComponentNotificationV1]:
        """Consume owned component snapshots from the shared FIFO, without callbacks."""
        if not self.supports_attachment_actions():
            raise BridgeError(9, "Attachment actions unavailable")
        yield from self._poll_value_notifications_v1(_ATTACHMENT_ACTION_CATEGORY)

    def poll_value_notifications_v1(self) -> Iterator[ValueNotificationV1]:
        """Drain the shared queue using the original V1 value notification types."""
        yield from self._poll_value_notifications_v1(0)

    def supports_dialog_action_notifications(self) -> bool:
        """Check for the named Footer activation category and its exact V1 layout."""
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _DIALOG_ACTION_CATEGORY)

    def poll_dialog_action_notifications_v1(
        self,
    ) -> Iterator[ValueNotificationV1 | DialogActionNotificationV1]:
        """Consume the shared queue with named Footer action snapshots enabled."""
        yield from self._poll_value_notifications_v1(_DIALOG_ACTION_CATEGORY)

    def supports_dialog_close_notifications(self) -> bool:
        """Check for the typed close category and its exact V1 layout."""
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _DIALOG_CLOSE_CATEGORY)

    def supports_scalar_change_callbacks(self) -> bool:
        """Check for the optional SCALAR category and matching V1 ABI."""
        try:
            self._require_typed_callbacks(_SCALAR_CHANGE_CATEGORY)
        except BridgeError:
            return False
        return True

    def supports_text_change_callbacks(self) -> bool:
        """Check for the optional TEXT category and matching V1 ABI."""
        try:
            self._require_typed_callbacks(_TEXT_CHANGE_CATEGORY)
        except BridgeError:
            return False
        return True

    def supports_selection_change_callbacks(self) -> bool:
        """Check for the optional SELECTION category and matching V1 ABI."""
        try:
            self._require_typed_callbacks(_SELECTION_CHANGE_CATEGORY)
        except BridgeError:
            return False
        return True

    def supports_data_table_interactions(self) -> bool:
        """Check both the capture setter and the compatible V1 notification category."""
        try:
            self._require_typed_callbacks(_DATA_TABLE_INTERACTION_CATEGORY)
        except BridgeError:
            return False
        return True

    def supports_data_table_columns(self) -> bool:
        """Check the optional column configuration and query exports."""
        self._ensure_open()
        return (self._api.configure_table_columns is not None and
                self._api.get_table_column_layout is not None)

    def _require_data_table_columns(self) -> None:
        if not self.supports_data_table_columns():
            raise BridgeError(9, "DataTable column layout unavailable")

    def supports_data_table_column_events(self) -> bool:
        """Check the independent column capture and V1 notification category."""
        try:
            self._require_typed_callbacks(_DATA_TABLE_GEOMETRY_CATEGORY)
        except BridgeError:
            return False
        return True

    def supports_data_table_content(self) -> bool:
        """Check whether the provider supports passive DataTable content."""
        self._ensure_open()
        return self._api.create_table_content is not None

    def supports_data_table_loading(self) -> bool:
        """Check whether the provider supports the busy DataTable state."""
        self._ensure_open()
        return self._api.set_table_loading is not None

    def supports_data_table_column_pinning(self) -> bool:
        """Check for both optional pinned-prefix layout exports."""
        self._ensure_open()
        return (self._api.set_table_pinned_column_count is not None and
                self._api.get_table_pinned_column_count is not None)

    def supports_data_table_row_headers(self) -> bool:
        self._ensure_open()
        return (self._api.configure_table_row_headers is not None and
                self._api.get_table_row_header_bounds is not None)

    def _require_data_table_row_headers(self) -> None:
        if not self.supports_data_table_row_headers():
            raise BridgeError(9, "DataTable row header layout unavailable")

    def supports_data_table_row_header_events(self) -> bool:
        try:
            self._require_typed_callbacks(_DATA_TABLE_ROW_HEADER_CATEGORY)
        except BridgeError:
            return False
        return True

    def supports_data_table_multi_selection(self) -> bool:
        """Check for the three exports that manage retained selection sets."""
        self._ensure_open()
        return all(function is not None for function in (
            self._api.configure_table_multi_selection, self._api.get_table_selection_set,
            self._api.replace_table_selection_set,
        ))

    def _require_data_table_multi_selection(self) -> None:
        if not self.supports_data_table_multi_selection():
            raise BridgeError(9, "DataTable multi-selection unavailable")

    def supports_data_table_selection_set_events(self) -> bool:
        """Check for exact selection-set capture and compatible notification delivery."""
        self._ensure_open()
        try:
            self._require_typed_callbacks(_DATA_TABLE_SET_CATEGORY)
        except BridgeError:
            return False
        return True

    def _collection_categories(self) -> int:
        if (self._api.poll_collection is not None and
                self._api.set_table_selection_set_events is not None):
            return _DATA_TABLE_SET_CATEGORY
        return 0

    def _require_typed_callbacks(self, mask: int, available: int | None = None) -> None:
        if available is None:
            _, available = self._value_notification_api_v1()
        if mask & _SCALAR_CHANGE_CATEGORY and not available & _SCALAR_CHANGE_CATEGORY:
            raise BridgeError(9, "Scalar change notifications unavailable")
        if mask & _TEXT_CHANGE_CATEGORY and not available & _TEXT_CHANGE_CATEGORY:
            raise BridgeError(9, "Text change notifications unavailable")
        if mask & _SELECTION_CHANGE_CATEGORY and not available & _SELECTION_CHANGE_CATEGORY:
            raise BridgeError(9, "Selection change notifications unavailable")
        if mask & _DIALOG_ACTION_CATEGORY and not available & _DIALOG_ACTION_CATEGORY:
            raise BridgeError(9, "Dialog action notifications unavailable")
        if mask & _DIALOG_CLOSE_CATEGORY and not available & _DIALOG_CLOSE_CATEGORY:
            raise BridgeError(9, "Dialog close notifications unavailable")
        if mask & _DATE_CATEGORY and not available & _DATE_CATEGORY:
            raise BridgeError(9, "Date change notifications unavailable")
        if mask & _TIME_CATEGORY and not available & _TIME_CATEGORY:
            raise BridgeError(9, "Time change notifications unavailable")
        if mask & _COLOR_CATEGORY and not available & _COLOR_CATEGORY:
            raise BridgeError(9, "Color change notifications unavailable")
        if mask & _COMBOBOX_CATEGORY and not available & _COMBOBOX_CATEGORY:
            raise BridgeError(9, "ComboBox notifications unavailable")
        if mask & _MENU_COMMAND_CATEGORY and not available & _MENU_COMMAND_CATEGORY:
            raise BridgeError(9, "Menu command notifications unavailable")
        if mask & _DISCLOSURE_CATEGORY and not available & _DISCLOSURE_CATEGORY:
            raise BridgeError(9, "Disclosure change notifications unavailable")
        if mask & _DATA_TABLE_INTERACTION_CATEGORY and (
            not available & _DATA_TABLE_INTERACTION_CATEGORY or self._api.set_data_table_interactions is None
        ):
            raise BridgeError(9, "DataTable interaction notifications unavailable")
        if mask & _DATA_TABLE_GEOMETRY_CATEGORY and (
            not available & _DATA_TABLE_GEOMETRY_CATEGORY or self._api.set_table_column_events is None
        ):
            raise BridgeError(9, "DataTable column notifications unavailable")
        if mask & _DATA_TABLE_ROW_HEADER_CATEGORY and (
            not available & _DATA_TABLE_ROW_HEADER_CATEGORY or self._api.set_table_row_header_events is None
        ):
            raise BridgeError(9, "DataTable row header notifications unavailable")
        if mask & _DATA_TABLE_SET_CATEGORY and not self._collection_categories():
            raise BridgeError(9, "DataTable selection-set notifications unavailable")
        if mask & _ATTACHMENT_ACTION_CATEGORY and (
            not available & _ATTACHMENT_ACTION_CATEGORY or
            not hasattr(self._api.lib, "cui_bridge_attachment_set_actions_v1")
        ):
            raise BridgeError(9, "Attachment actions unavailable")
        if mask & _COMMAND_CATEGORY and not available & _COMMAND_CATEGORY:
            raise BridgeError(9, "Command notifications unavailable")
        if mask & _TREE_CATEGORY and not available & _TREE_CATEGORY:
            raise BridgeError(9, "Tree change notifications unavailable")
        if mask & _TREE_ACTIVATION_CATEGORY and (
            not available & _TREE_ACTIVATION_CATEGORY or self._api.tree_set_row_activation is None
        ):
            raise BridgeError(9, "Tree row activation unavailable")

    def poll_dialog_notifications_v1(
        self,
    ) -> Iterator[ValueNotificationV1 | DialogActionNotificationV1 | DialogCloseNotificationV1]:
        """Drain the shared queue with close causes and supported named Footer actions."""
        yield from self._poll_value_notifications_v1(
            _DIALOG_CLOSE_CATEGORY, optional_categories=_DIALOG_ACTION_CATEGORY,
        )

    def supports_combobox_notifications(self) -> bool:
        """Check the optional ComboBox change category and exact V1 layout."""
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _COMBOBOX_CATEGORY)

    def poll_combobox_notifications_v1(
        self,
    ) -> Iterator[ValueNotificationV1 | ComboBoxChangeNotificationV1]:
        """Drain the shared FIFO with ComboBox reasons after step, without callbacks."""
        yield from self._poll_value_notifications_v1(_COMBOBOX_CATEGORY)

    def supports_menu_command_notifications(self) -> bool:
        """Check the optional Menu command category and exact V1 layout."""
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _MENU_COMMAND_CATEGORY)

    def supports_disclosure_change_notifications(self) -> bool:
        """Check for typed expansion notifications and a matching V1 ABI."""
        try:
            self._require_typed_callbacks(_DISCLOSURE_CATEGORY)
        except BridgeError:
            return False
        return True

    def supports_command_notifications(self) -> bool:
        """Check for the typed Command category and its exact V1 layout."""
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _COMMAND_CATEGORY)

    def poll_menu_command_notifications_v1(
        self,
    ) -> Iterator[ValueNotificationV1 | MenuCommandNotificationV1]:
        """Drain the shared FIFO with Menu command activations enabled, without callbacks."""
        yield from self._poll_value_notifications_v1(_MENU_COMMAND_CATEGORY)

    def interaction_notification_categories_v1(self) -> tuple[InteractionNotificationCategoryV1, ...] | None:
        """Return the optional typed categories offered by the shared poll."""
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return None
        available = (categories & ~_DATA_TABLE_SET_CATEGORY) | self._collection_categories()
        matched = tuple(name for bit, name in _INTERACTION_VALUE_CATEGORIES_V1.items()
                        if available & bit)
        return matched + ("button-group-change",) if self.supports_button_group_selection() else matched

    def poll_interaction_notifications_v1(self) -> Iterator[InteractionNotificationV1]:
        """Drain the shared FIFO after step with all supported typed categories."""
        from .button_group import _GroupPoll

        poll, available = self._value_notification_api_v1()
        table_sets = self._collection_categories()
        group_poll = (_GroupPoll(include_table_sets=bool(table_sets))
                      if table_sets or self.supports_button_group_selection() else None)
        yield from self._read_value_notifications_v1(
            poll, (available & (_INTERACTION_VALUE_MASK_V1 & ~_DATA_TABLE_SET_CATEGORY)) |
            table_sets, group_poll=group_poll)

    def _value_notification_api_v1(self):
        self._ensure_open()
        try:
            size = self._api.lib.cui_bridge_notification_v1_size
            versions = self._api.lib.cui_bridge_notification_versions
            categories = self._api.lib.cui_bridge_notification_value_payloads_v1
            poll = self._api.lib.cui_bridge_poll_value_notification_v1
        except AttributeError as error:
            raise BridgeError(9, "V1 value notification symbols unavailable") from error
        for query in (size, versions, categories):
            query.argtypes = []
            query.restype = C.c_uint32
        if not (versions() & 1) or size() != C.sizeof(_NotificationV1):
            raise BridgeError(8, "V1 value notification capability/layout mismatch")
        poll.restype = C.c_int
        poll.argtypes = [C.c_void_p, C.c_uint32, C.c_uint32, C.POINTER(_NotificationV1),
                         C.c_void_p, C.c_uint32, C.POINTER(C.c_uint32)]
        return poll, categories()

    def _poll_value_notifications_v1(self, component_category: int, *, optional_categories: int = 0):
        poll, categories = self._value_notification_api_v1()
        mask = categories & (_VALUE_NOTIFICATION_CATEGORIES | component_category | optional_categories)
        if component_category == _DIALOG_ACTION_CATEGORY and not mask & _DIALOG_ACTION_CATEGORY:
            raise BridgeError(9, "Dialog action notifications unavailable")
        if component_category == _DIALOG_CLOSE_CATEGORY and not mask & _DIALOG_CLOSE_CATEGORY:
            raise BridgeError(9, "Dialog close notifications unavailable")
        if component_category == _COMBOBOX_CATEGORY and not mask & _COMBOBOX_CATEGORY:
            raise BridgeError(9, "ComboBox notifications unavailable")
        if component_category == _MENU_COMMAND_CATEGORY and not mask & _MENU_COMMAND_CATEGORY:
            raise BridgeError(9, "Menu command notifications unavailable")
        if not mask or mask & component_category != component_category:
            raise BridgeError(9, "V1 value notification categories unavailable")
        yield from self._read_value_notifications_v1(poll, mask)

    def _read_value_notifications_v1(self, poll, mask: int | None, *, group_poll=None,
                                     legacy_events=False, typed_dispatch: int = 0,
                                     boolean_dispatch: bool = False, allow_large_text: bool = True):
        while self._ptr:
            raw = _NotificationV1() if group_poll is None else group_poll.wire.notification
            capacity = 4097
            for attempt in range(2):
                buffer = C.create_string_buffer(capacity)
                required = C.c_uint32()
                if group_poll is not None:
                    status = group_poll.poll(self, buffer, required, mask or 0)
                    if status == 5 and group_poll.count.value > len(group_poll.selected):
                        raise BridgeError(8, "invalid ButtonGroup required selection count")
                elif mask is None:
                    status = poll(self._ptr, C.sizeof(raw), C.byref(raw), buffer,
                                  capacity, C.byref(required))
                else:
                    status = poll(self._ptr, C.sizeof(raw), mask, C.byref(raw), buffer,
                                  capacity, C.byref(required))
                if status != 5 or not allow_large_text:
                    break
                if attempt or required.value <= capacity or required.value > 1024 * 1024:
                    raise BridgeError(5, "V1 value payload exceeds limit or invalid capacity retry")
                capacity = required.value
            if status in (1, 2):
                return
            self._api.check(status)
            tag = raw.payload_kind
            table_request = (tag in (_DATA_TABLE_INTERACTION_TAG, _DATA_TABLE_ROW_HEADER_TAG)
                             and raw.kind == 5)
            legacy_type = 2 if tag == _MENU_COMMAND_TAG or table_request else raw.kind
            if (raw.schema_version != 1 or raw.struct_size != C.sizeof(raw) or
                    raw.text_length >= capacity or buffer.raw[raw.text_length] != 0 or
                    raw.flags & ~1 or bool(raw.flags & 1) != bool(raw.frame_sequence) or
                    required.value != raw.text_length + 1 or
                    raw.legacy.text_length != raw.text_length or
                    raw.legacy.frame_sequence != raw.frame_sequence or
                    (raw.node.slot, raw.node.generation) !=
                    (raw.legacy.node.slot, raw.legacy.node.generation) or
                    raw.kind not in (1, 2, 3, 4, 5) or raw.legacy.type != legacy_type or
                    (raw.kind == 5 and not table_request) or
                    (raw.kind == 4) != (tag == _INPUT_SUBMIT_TAG)):
                raise BridgeError(8, "invalid V1 value notification output")
            try:
                text = bytes(buffer.raw[:raw.text_length]).decode("utf-8")
            except UnicodeDecodeError as error:
                raise BridgeError(8, "invalid V1 value notification UTF-8") from error
            handle = (raw.node.slot, raw.node.generation)
            selected = (raw.legacy.selected.slot, raw.legacy.selected.generation)
            legacy = LegacySnapshotV1(raw.legacy.type, raw.legacy.checked, raw.legacy.value,
                                      text, selected)
            node = self._by_handle.get(handle)
            common = (handle, node, raw.frame_sequence, bool(raw.flags & 1), raw.node_kind, legacy)
            if (tag > _DATA_TABLE_ROW_HEADER_TAG or
                    (tag in (0, _ATTACHMENT_ACTION_TAG, _DIALOG_ACTION_TAG, _MENU_COMMAND_TAG,
                             _TREE_ACTIVATION_TAG) and raw.kind != 1) or
                    (tag in (1, _SCALAR_CHANGE_TAG, _TEXT_CHANGE_TAG, _SELECTION_CHANGE_TAG, 5, _COMBOBOX_TAG,
                             _DATE_TAG, _TIME_TAG, _COLOR_TAG, _TREE_TAG, _DISCLOSURE_TAG) and raw.kind != 2) or
                    (tag in (_SURFACE_CLOSE_TAG, _DIALOG_CLOSE_TAG) and raw.kind != 3) or
                    ((1 << tag) in _INTERACTION_VALUE_CATEGORIES_V1 and not (mask or 0) & (1 << tag))):
                raise BridgeError(8, "invalid V1 value notification kind/tag")
            sets = group_poll.table_sets if group_poll is not None else None
            if tag == _DATA_TABLE_SET_TAG:
                if sets is None:
                    raise BridgeError(8, "invalid DataTable selection-set envelope")
                group_poll.decode_notification(self, raw, common)  # Validate the empty group fields.
                event = _decode_table_selection_set(raw, common, selected, sets)
                if not legacy_events or (node is not None and
                                         node._table_selection_set_callback is not None):
                    yield event
                continue
            if sets is not None and (sets.required_previous_count or sets.required_value_count):
                raise BridgeError(8, "unexpected DataTable selection counts")
            if tag == _DATA_TABLE_INTERACTION_TAG:
                event = _decode_data_table_interaction(raw, common, selected)
                if not legacy_events or (node is not None and
                                         node._data_table_interaction_callback is not None):
                    yield event
                continue
            if tag == _DATA_TABLE_ROW_HEADER_TAG:
                event = _decode_data_table_row_header(raw, common, selected)
                if not legacy_events or (node is not None and node._table_row_header_callback is not None):
                    yield event
                continue
            if tag == _DATA_TABLE_GEOMETRY_TAG:
                event = _decode_data_table_geometry(raw, common, selected)
                if not legacy_events or (node is not None and node._table_column_callback is not None):
                    yield event
                continue
            if tag == _DISCLOSURE_TAG:
                notice = raw.payload.disclosure
                owner_handle = (notice.owner.slot, notice.owner.generation)
                owner_kind = "collapsible" if owner_handle == handle else "accordion"
                origin_kind = "collapsible" if owner_handle == handle else "item"
                disclosure_owner = self._by_handle.get(owner_handle)
                if (raw.node_kind != _KIND[origin_kind] or not all(handle) or
                        not all(owner_handle) or not raw.frame_sequence or raw.text_length or
                        selected != (0, 0) or notice.previous not in (0, 1) or
                        notice.expanded not in (0, 1) or raw.legacy.checked != notice.expanded or
                        (origin_kind == "item" and notice.previous == notice.expanded) or
                        (disclosure_owner is not None and disclosure_owner.kind != owner_kind) or
                        notice.flags & ~6 or
                        notice.source not in ((2, 3, 4) if notice.flags & 4 else (0,)) or
                        (not notice.flags & 2 and notice.event_index != 0)):
                    raise BridgeError(8, "invalid disclosure change notification")
                if (not legacy_events or
                        (typed_dispatch & _DISCLOSURE_CATEGORY and disclosure_owner is not None and
                         disclosure_owner._disclosure_change_callback is not None)):
                    yield DisclosureChangeNotificationV1(
                        *common, owner_handle, disclosure_owner, bool(notice.previous),
                        bool(notice.expanded),
                        {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(notice.source),
                        notice.event_index if notice.flags & 2 else None)
                    continue
            command_callback = None
            if legacy_events and typed_dispatch & _COMMAND_CATEGORY and tag == _COMMAND_TAG and node is not None:
                if raw.kind == 1:
                    related = raw.payload.command.related
                    owner = self._by_handle.get((related.slot, related.generation))
                    if owner is not None:
                        command_callback = owner._command_activate_callback
                else:
                    command_callback = node._command_change_callback
            tree_callback = None
            if legacy_events and node is not None:
                if tag == _TREE_TAG and typed_dispatch & _TREE_CATEGORY:
                    notice = raw.payload.tree
                    owner = (node if notice.reason == 1 else
                             self._by_handle.get((notice.related.slot, notice.related.generation)))
                    if owner is not None:
                        tree_callback = owner._tree_change_callback
                elif tag == _TREE_ACTIVATION_TAG and typed_dispatch & _TREE_ACTIVATION_CATEGORY:
                    tree = raw.payload.tree_activation.tree
                    owner = self._by_handle.get((tree.slot, tree.generation))
                    if owner is not None:
                        tree_callback = owner._tree_activate_callback
            typed_boolean = (boolean_dispatch and tag == 1 and node is not None and
                             node._boolean_change_callback is not None)
            typed_scalar = (tag == _SCALAR_CHANGE_TAG and typed_dispatch & _SCALAR_CHANGE_CATEGORY and
                            node is not None and node._scalar_change_callback is not None)
            typed_text = (tag == _TEXT_CHANGE_TAG and typed_dispatch & _TEXT_CHANGE_CATEGORY and
                          node is not None and node._text_change_callback is not None)
            typed_selection = (tag == _SELECTION_CHANGE_TAG and typed_dispatch & _SELECTION_CHANGE_CATEGORY and
                               node is not None and node._selection_change_callback is not None)
            if legacy_events and tag != _INPUT_SUBMIT_TAG and not (
                typed_boolean or typed_scalar or typed_text or typed_selection or
                (typed_dispatch and node is not None and (
                    (tag == _DIALOG_ACTION_TAG and node._dialog_action_callback is not None) or
                    (tag == _COMBOBOX_TAG and typed_dispatch & _COMBOBOX_CATEGORY and
                     node._combobox_change_callback is not None) or
                    (typed_dispatch & _PICKER_CATEGORIES & (1 << tag) and
                     node._picker_change_callback is not None) or
                    (tag == _MENU_COMMAND_TAG and node._menu_command_callback is not None) or
                    (tag == _ATTACHMENT_ACTION_TAG and node._attachment_action_callback is not None) or
                    command_callback is not None or
                    tree_callback is not None or
                    (tag in (_SURFACE_CLOSE_TAG, _DIALOG_CLOSE_TAG) and
                     typed_dispatch & _DIALOG_CLOSE_CATEGORY and
                     node._close_notification_callback is not None)
                ))
            ):
                ordinary = self._decode_event(raw.legacy, text, group_poll)
                if ordinary is not None:
                    yield ordinary
                continue
            if group_poll is not None:
                change = group_poll.decode_notification(self, raw, common)
                if change is not None:
                    yield change
                    continue
            if tag == _ATTACHMENT_ACTION_TAG:
                a = raw.payload.attachment_action
                if (raw.node_kind != 52 or not raw.node.slot or not raw.node.generation or
                        raw.text_length or raw.legacy.checked or selected != (0, 0) or
                        not raw.flags & 1 or a.action not in (1, 2, 4) or
                        raw.legacy.value != a.action or a.part not in range(5) or a.flags & ~6 or
                        (a.part and a.part not in {1: (1,), 2: (2,), 4: (3, 4)}[a.action]) or
                        (bool(a.flags & 4) != (a.source in (2, 3, 4))) or
                        (not a.flags & 4 and a.source != 0) or
                        (not a.flags & 2 and a.event_index != 0)):
                    raise BridgeError(8, "invalid Attachment action evidence")
                yield AttachmentActionNotificationV1(*common, {1: "open", 2: "remove", 4: "retry"}[a.action],
                    ("unknown", "card", "remove", "media-retry", "description-retry")[a.part],
                    {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(a.source),
                    a.event_index if a.flags & 2 else None)
            elif tag == _DIALOG_ACTION_TAG:
                action = raw.payload.dialog_action
                dialog_handle = (action.dialog.slot, action.dialog.generation)
                if (raw.node_kind != _KIND["button"] or not all(handle) or
                        not all(dialog_handle) or dialog_handle == handle or not raw.flags & 1 or
                        raw.text_length or raw.legacy.checked or raw.legacy.value != 0 or
                        selected != (0, 0) or action.role not in (1, 2, 3) or action.flags & ~6 or
                        (bool(action.flags & 4) != (action.source in (2, 3, 4))) or
                        (not action.flags & 4 and action.source != 0) or
                        (not action.flags & 2 and action.event_index != 0)):
                    raise BridgeError(8, "invalid Dialog action evidence")
                yield DialogActionNotificationV1(
                    *common, dialog_handle, self._by_handle.get(dialog_handle),
                    ("confirm", "cancel", "close")[action.role - 1],
                    {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(action.source),
                    action.event_index if action.flags & 2 else None,
                )
            elif tag == _DIALOG_CLOSE_TAG:
                close = raw.payload.dialog_close
                if (raw.node_kind not in (_KIND["dialog"], _KIND["alert_dialog"]) or
                        not all(handle) or not raw.flags & 1 or raw.text_length or
                        raw.legacy.checked or selected != (0, 0) or
                        close.result not in (1, 2, 3) or raw.legacy.value != close.result or
                        not 1 <= close.cause <= len(_DIALOG_CLOSE_CAUSES) or close.flags & ~6 or
                        (close.cause == 6 and close.flags) or
                        (bool(close.flags & 4) != (close.source in (2, 3, 4))) or
                        (not close.flags & 4 and close.source != 0) or
                        (not close.flags & 2 and close.event_index != 0)):
                    raise BridgeError(8, "invalid Dialog close evidence")
                yield DialogCloseNotificationV1(
                    *common, close.result, _DIALOG_CLOSE_CAUSES[close.cause - 1],
                    {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(close.source),
                    close.event_index if close.flags & 2 else None,
                )
            elif tag == _COMBOBOX_TAG:
                change = raw.payload.combobox
                if (raw.node_kind != _KIND["combobox"] or not all(handle) or
                        not raw.flags & 1 or raw.text_length > 4096 or raw.legacy.checked or
                        raw.legacy.value != selected[0] or
                        (change.selected.slot, change.selected.generation) != selected or
                        bool(selected[0]) != bool(selected[1]) or change.reason not in (1, 2) or
                        (change.reason == 2 and selected[0] == 0)):
                    raise BridgeError(8, "invalid ComboBox change notification")
                yield ComboBoxChangeNotificationV1(
                    *common, "query" if change.reason == 1 else "selection",
                    text, selected, self._by_handle.get(selected),
                )
            elif tag == _MENU_COMMAND_TAG:
                notice = raw.payload.menu_command
                command = (notice.command.slot, notice.command.generation)
                if (raw.node_kind not in (_KIND["menu"], _KIND["dropdown_button"]) or
                        not all(handle) or not all(command) or not raw.flags & 1 or
                        raw.text_length or raw.legacy.checked or raw.legacy.value != command[0] or
                        command != selected or notice.flags & ~6 or
                        (bool(notice.flags & 4) != (notice.source in (2, 3, 4))) or
                        (not notice.flags & 4 and notice.source != 0) or
                        (not notice.flags & 2 and notice.event_index != 0)):
                    raise BridgeError(8, "invalid Menu command notification")
                yield MenuCommandNotificationV1(
                    *common, command, self._by_handle.get(command),
                    {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(notice.source),
                    notice.event_index if notice.flags & 2 else None,
                )
            elif tag in (_DATE_TAG, _TIME_TAG, _COLOR_TAG):
                if not all(handle) or not raw.flags & 1 or raw.legacy.checked or selected != (0, 0):
                    raise BridgeError(8, "invalid picker notification identity")
                if tag == _DATE_TAG:
                    day = raw.payload.date
                    date = (day.year, day.month, day.day)
                    try:
                        datetime.date(*date)
                    except ValueError as error:
                        raise BridgeError(8, "invalid Date change notification") from error
                    if (raw.node_kind not in (_KIND["calendar"], _KIND["date_picker"]) or
                            raw.legacy.value != day.year * 10000 + day.month * 100 + day.day):
                        raise BridgeError(8, "invalid Date change notification")
                    yield DateChangeNotificationV1(*common, date)
                elif tag == _TIME_TAG:
                    clock = raw.payload.time
                    if (raw.node_kind != _KIND["time_field"] or
                            clock.hour > 23 or clock.minute > 59 or clock.second > 59):
                        raise BridgeError(8, "invalid Time change notification")
                    yield TimeChangeNotificationV1(*common, (clock.hour, clock.minute, clock.second))
                else:
                    rgba = raw.payload.color_rgba
                    if raw.node_kind != _KIND["color_picker"] or raw.legacy.value != rgba:
                        raise BridgeError(8, "invalid Color change notification")
                    yield ColorChangeNotificationV1(*common, rgba)
            elif tag == _COMMAND_TAG:
                notice = raw.payload.command
                related = (notice.related.slot, notice.related.generation)
                activate = notice.reason == 3
                if (notice.reason not in (1, 2, 3) or not all(handle) or not raw.flags & 1 or
                        raw.legacy.checked or bool(related[0]) != bool(related[1]) or
                        bool(selected[0]) != bool(selected[1]) or related == handle or
                        notice.flags & ~6 or
                        bool(notice.flags & 4) != (notice.source in (1, 2, 3, 4)) or
                        (not notice.flags & 4 and notice.source != 0) or
                        (not notice.flags & 2 and notice.event_index != 0) or
                        (notice.source == 1 and (activate or notice.flags & 2))):
                    raise BridgeError(8, "invalid Command notification")
                if activate:
                    if (raw.kind != 1 or raw.node_kind != _KIND["item"] or not all(related) or
                            raw.text_length or selected != (0, 0) or raw.legacy.value != 0):
                        raise BridgeError(8, "invalid Command activation notification")
                elif (raw.kind != 2 or raw.node_kind != _KIND["command"] or
                      raw.text_length > 4096 or
                      (notice.reason == 2 and
                       (not all(related) or related != selected or raw.legacy.value != related[0]))):
                    raise BridgeError(8, "invalid Command change notification")
                yield CommandNotificationV1(
                    *common, ("query", "selection", "activate")[notice.reason - 1], related,
                    self._by_handle.get(related), None if activate else text,
                    {1: "programmatic", 2: "pointer", 3: "keyboard", 4: "accessibility"}.get(notice.source),
                    notice.event_index if notice.flags & 2 else None,
                )
            elif tag == _TREE_TAG:
                notice = raw.payload.tree
                related = (notice.related.slot, notice.related.generation)
                if (notice.reason not in (1, 2) or not all(handle) or not raw.frame_sequence or
                        raw.text_length or bool(related[0]) != bool(related[1]) or
                        related == handle or notice.flags & ~6 or
                        (notice.source not in ((2, 3, 4) if notice.flags & 4 else (0,))) or
                        (not notice.flags & 2 and notice.event_index != 0)):
                    raise BridgeError(8, "invalid Tree notification")
                evidence = ({2: "pointer", 3: "keyboard", 4: "accessibility"}.get(notice.source),
                            notice.event_index if notice.flags & 2 else None)
                if notice.reason == 1:
                    if (raw.node_kind != _KIND["tree"] or not all(selected) or
                            selected in (related, handle) or raw.legacy.checked or
                            raw.legacy.value != selected[0]):
                        raise BridgeError(8, "invalid Tree selection notification")
                    yield TreeSelectionNotificationV1(
                        *common, *evidence, related, self._by_handle.get(related),
                        selected, self._by_handle.get(selected))
                else:
                    if (raw.node_kind != _KIND["item"] or not all(related) or
                            selected != (0, 0) or raw.legacy.value != 0 or raw.legacy.checked > 1):
                        raise BridgeError(8, "invalid Tree expansion notification")
                    yield TreeExpansionNotificationV1(
                        *common, *evidence, related, self._by_handle.get(related),
                        bool(raw.legacy.checked))
            elif tag == _TREE_ACTIVATION_TAG:
                notice = raw.payload.tree_activation
                tree = (notice.tree.slot, notice.tree.generation)
                if (raw.node_kind != _KIND["item"] or not all(handle) or not all(tree) or
                        tree == handle or not raw.frame_sequence or raw.text_length or
                        raw.legacy.checked or raw.legacy.value != 0 or selected != (0, 0) or
                        notice.flags & ~6 or
                        notice.source not in ((2, 3, 4) if notice.flags & 4 else (0,)) or
                        (not notice.flags & 2 and notice.event_index != 0)):
                    raise BridgeError(8, "invalid Tree activation notification")
                yield TreeActivationNotificationV1(
                    *common, tree, self._by_handle.get(tree),
                    {2: "pointer", 3: "keyboard", 4: "accessibility"}.get(notice.source),
                    notice.event_index if notice.flags & 2 else None)
            elif tag == _INPUT_SUBMIT_TAG:
                notice = raw.payload.input_submit
                if (raw.node_kind not in (_KIND["input"], _KIND["input_group"]) or
                        not all(handle) or not raw.frame_sequence or raw.legacy.checked or
                        raw.legacy.value != 0 or selected != (0, 0) or raw.text_length > 4096 or
                        notice.flags & ~14 or notice.source != (3 if notice.flags & 4 else 0) or
                        (not notice.flags & 2 and (notice.event_index or notice.modifiers)) or
                        notice.modifiers & ~15 or (not notice.flags & 8 and raw.text_length)):
                    raise BridgeError(8, "invalid Input submit notification")
                yield InputSubmitNotificationV1(
                    *common, text if notice.flags & 8 else None,
                    "keyboard" if notice.flags & 4 else None,
                    notice.event_index if notice.flags & 2 else None,
                    notice.modifiers if notice.flags & 2 else None)
            elif tag == 0:
                yield ActivationNotificationV1(*common)
            elif tag == 1:
                value = raw.payload.boolean_value
                if (value > 1 or (typed_boolean and (
                        not all(handle) or raw.node_kind != _KIND[node.kind] or
                        raw.text_length or raw.legacy.checked != value or selected != (0, 0)))):
                    raise BridgeError(8, "invalid V1 boolean payload")
                yield BooleanChangeNotificationV1(*common, bool(value))
            elif tag == _SCALAR_CHANGE_TAG:
                value = raw.payload.scalar_value
                if (not math.isfinite(value) or value != raw.legacy.value or
                        (typed_scalar and (
                            not all(handle) or raw.node_kind != _KIND[node.kind] or
                            raw.text_length or selected != (0, 0)))):
                    raise BridgeError(8, "invalid V1 scalar payload")
                yield ScalarChangeNotificationV1(*common, value)
            elif tag == _TEXT_CHANGE_TAG:
                if typed_text and (not all(handle) or raw.node_kind != _KIND[node.kind] or
                                   selected != (0, 0) or raw.text_length > 4096):
                    raise BridgeError(8, "invalid V1 text payload")
                yield TextChangeNotificationV1(*common, text)
            elif tag == _SELECTION_CHANGE_TAG:
                value = (raw.payload.selected.slot, raw.payload.selected.generation)
                if (value != selected or bool(value[0]) != bool(value[1]) or
                        (typed_selection and
                         (not all(handle) or raw.node_kind != _KIND[node.kind] or
                          raw.text_length or raw.legacy.value != value[0]))):
                    raise BridgeError(8, "invalid V1 selection payload")
                yield SelectionChangeNotificationV1(*common, value, self._by_handle.get(value))
            elif tag == 5:
                table = raw.payload.table
                if table.reason not in (1, 2):
                    raise BridgeError(8, "invalid V1 table payload")
                yield TableChangeNotificationV1(*common,
                    "selection" if table.reason == 1 else "sort", table.row, table.column,
                    table.sort_column, table.sort_direction)
            elif tag == _SURFACE_CLOSE_TAG:
                if raw.payload.surface_result not in (1, 2, 3):
                    raise BridgeError(8, "invalid V1 surface payload")
                yield SurfaceCloseNotificationV1(*common, raw.payload.surface_result)
            else:
                yield LegacyNotificationV1(*common, self._by_handle.get(selected))

    def dispatch(self) -> int:
        """Invoke callbacks after step; Python exceptions propagate outside C frames."""
        if self._time_field_dispatching:
            raise RuntimeError("nested localized TimeField dispatch is unavailable")
        if self._slider_dispatching:
            raise RuntimeError("nested controlled Slider dispatch is unavailable")
        count = 0
        mask = self._typed_dispatch_categories
        if self._scalar_change_owners:
            mask |= _SCALAR_CHANGE_CATEGORY
        if self._text_change_owners:
            mask |= _TEXT_CHANGE_CATEGORY
        if self._selection_change_owners:
            mask |= _SELECTION_CHANGE_CATEGORY
        events = (self._poll_events(mask, boolean_dispatch=self._dispatch_boolean_changes)
                  if mask or self._dispatch_boolean_changes else self.poll_events())
        for event in events:
            typed_notification = True
            if isinstance(event, (DateChangeNotificationV1, TimeChangeNotificationV1, ColorChangeNotificationV1)):
                callback = event.node._picker_change_callback
            elif isinstance(event, BooleanChangeNotificationV1):
                callback = event.node._boolean_change_callback
            elif isinstance(event, ScalarChangeNotificationV1):
                callback = event.node._scalar_change_callback
            elif isinstance(event, TextChangeNotificationV1):
                callback = event.node._text_change_callback
            elif isinstance(event, SelectionChangeNotificationV1):
                callback = event.node._selection_change_callback
            elif isinstance(event, ComboBoxChangeNotificationV1):
                callback = event.node._combobox_change_callback
            elif isinstance(event, MenuCommandNotificationV1):
                callback = event.node._menu_command_callback
            elif isinstance(event, AttachmentActionNotificationV1):
                callback = event.node._attachment_action_callback
            elif isinstance(event, _DataTableInteractionNotificationV1):
                callback = event.node._data_table_interaction_callback
            elif isinstance(event, _DataTableGeometryNotificationV1):
                callback = event.node._table_column_callback
            elif isinstance(event, _DataTableRowHeaderNotificationV1):
                callback = event.node._table_row_header_callback
            elif isinstance(event, DataTableSelectionSetNotificationV1):
                callback = event.node._table_selection_set_callback
            elif isinstance(event, DisclosureChangeNotificationV1):
                callback = event.owner_node._disclosure_change_callback
            elif isinstance(event, CommandNotificationV1):
                callback = (event.related_node._command_activate_callback if event.reason == "activate"
                            else event.node._command_change_callback)
            elif isinstance(event, TreeSelectionNotificationV1):
                callback = event.node._tree_change_callback
            elif isinstance(event, TreeExpansionNotificationV1):
                callback = event.tree_node._tree_change_callback
            elif isinstance(event, TreeActivationNotificationV1):
                callback = event.tree_node._tree_activate_callback
            elif isinstance(event, DialogActionNotificationV1):
                callback = event.node._dialog_action_callback
            elif isinstance(event, (DialogCloseNotificationV1, SurfaceCloseNotificationV1)):
                callback = event.node._close_notification_callback
            elif isinstance(event, InputSubmitNotificationV1):
                typed_notification = False
                callback = event.node._submit_callback if event.node is not None else None
            else:
                typed_notification = False
                callback = (event.node._callback if event.type == "click" else
                            event.node._close_callback if event.type == "close" else event.node._change_callback)
            if callback is not None and (typed_notification or callback):
                callback(event)
            count += 1
        if self._slider_enabled and self._ptr:
            count += self.dispatch_slider_requests()
        if self._time_field_enabled and self._ptr:
            count += self.dispatch_time_changes()
        return count

    def supports_virtual_list_axis(self) -> bool:
        self._ensure_open()
        return self._api.virtual_axis is not None

    def supports_virtual_list_rows(self) -> bool:
        self._ensure_open()
        return self._api.virtual_rows is not None and self._api.virtual_anchor is not None

    def supports_slider_model(self) -> bool:
        from .slider_model import supported
        return supported(self)

    def enable_slider_requests(self, capacity: int = 4096) -> "App":
        from .slider_model import enable
        return enable(self, capacity)

    def poll_slider_requests(self) -> Iterator["SliderRequest"]:
        from .slider_model import poll
        return poll(self)

    def accept_slider_request(self, receipt: "SliderReceipt", value: "SliderSingle | SliderRange") -> None:
        from .slider_model import accept
        accept(self, receipt, value)

    def dispatch_slider_requests(self) -> int:
        if self._time_field_dispatching:
            raise RuntimeError("nested typed dispatch is unavailable")
        from .slider_model import dispatch
        return dispatch(self)

    def supports_pagination_custom_size(self) -> bool:
        from .pagination_options import custom_supported
        return custom_supported(self)

    def supports_disclosure_title_state(self) -> bool:
        """Probe the optional title state setter independently."""
        from .disclosure import supports_optional
        return supports_optional(self, "disclosure_title_state")

    def supports_disclosure_heading(self) -> bool:
        """Return whether the optional retained heading setter is available."""
        from .disclosure import supports_optional
        return supports_optional(self, "disclosure_heading")

    def supports_disclosure_divider(self) -> bool:
        """Return whether the optional retained divider setter is available."""
        from .disclosure import supports_optional
        return supports_optional(self, "disclosure_divider")

    def supports_disclosure_presentation(self) -> bool:
        """Return whether both optional retained disclosure setters are available."""
        from .disclosure import supported
        return supported(self)

    def supports_dialog_composition(self) -> bool:
        """Return whether the loaded C bridge exposes all three composition operations."""
        from .dialog_composition import supported
        return supported(self)

    def supports_attachment_options(self) -> bool:
        from .attachment_options import supported
        return supported(self)

    def supports_attachment_preview(self) -> bool:
        from .attachment_options import supported
        return supported(self, True)

    def supports_carousel_slots(self) -> bool:
        self._ensure_open()
        return self._api.create_carousel_slot is not None

    def supports_notification_card_style(self) -> bool:
        """Report support for copied Notification card paint."""
        self._ensure_open()
        return self._api.notification_card_style_set is not None

    def supports_notification_close_style(self) -> bool:
        """Report support for copied Notification Close button style."""
        self._ensure_open()
        return self._api.notification_close_style_set is not None

    def supports_notification_auto_hide(self) -> bool:
        self._ensure_open()
        return self._api.notification_set_auto_hide is not None

    def supports_notification_action(self) -> bool:
        self._ensure_open()
        return self._api.create_notification_action is not None

    def supports_notification_slots(self) -> bool:
        """Report support for retained Notification Body and Actions columns."""
        self._ensure_open()
        return self._api.create_notification_slot is not None

    def supports_notification_slot_kind(self, kind: str) -> bool:
        """Check a Widget.kind for either Notification slot, subject to normal parent rules."""
        if not self.supports_notification_slots() or kind not in _KIND:
            return False
        query = self._api.notification_slot_supports_kind
        if query is None:
            return kind in _LEGACY_NOTIFICATION_CONTENT_KINDS
        return bool(query(_KIND[kind]))

    def supports_attachment_slots(self) -> bool:
        self._ensure_open()
        return self._api.create_attachment_slot is not None

    def supports_rating_options(self) -> bool:
        from .rating_options import supported
        return supported(self)

    def supports_popover_options(self) -> bool:
        from .popover_options import supported
        return supported(self)

    def supports_input_layout(self) -> bool:
        """Report retained single-line Input layout and placeholder support."""
        self._ensure_open()
        return (self._api.configure_input_layout is not None and
                self._api.set_input_placeholder is not None)

    def _require_input_layout(self) -> None:
        if not self.supports_input_layout():
            raise RuntimeError(_INPUT_OPTIONS_UNAVAILABLE)

    def supports_input_submit(self) -> bool:
        """Report native Submit capture and typed polling support."""
        self._ensure_open()
        if self._api.set_input_submit is None:
            return False
        try:
            _, categories = self._value_notification_api_v1()
        except BridgeError:
            return False
        return bool(categories & _INPUT_SUBMIT_CATEGORY)

    def _require_input_submit(self) -> None:
        if not self.supports_input_submit():
            raise RuntimeError("Input submit notifications unavailable in this bridge")

    def supports_edit_shortcuts(self) -> bool:
        """Report per-field shortcut configuration and the extended headless key set."""
        self._ensure_open()
        return self._api.set_suppressed_edit_keys is not None

    def _require_edit_shortcuts(self) -> None:
        if not self.supports_edit_shortcuts():
            raise RuntimeError(_EDIT_SHORTCUTS_UNAVAILABLE)

    def supports_textarea_layout(self) -> bool:
        """Report retained Textarea layout and placeholder support."""
        self._ensure_open()
        return self._api.configure_textarea_layout is not None

    def _require_textarea_layout(self) -> None:
        if not self.supports_textarea_layout():
            raise RuntimeError("Textarea options require cui_bridge_textarea_configure_layout_v1")

    def supports_popover_secondary_trigger(self) -> bool:
        from .popover_options import supports_secondary_trigger
        return supports_secondary_trigger(self)

    def supports_pagination_options(self) -> bool:
        from .pagination_options import supported
        return supported(self)

    def supports_spinner_icon_resource(self) -> bool:
        from .spinner_presentation import resource_supported
        return resource_supported(self)

    def supports_spinner_presentation(self) -> bool:
        from .spinner_presentation import supported
        return supported(self)

    def supports_skeleton_presentation(self) -> bool:
        from .skeleton_presentation import supported
        return supported(self)

    def supports_icon_resources(self) -> bool:
        from .icons import supported
        return supported(self, "icon_resources")

    def supports_icon_presentation(self) -> bool:
        from .icons import supported
        return supported(self, "icon_presentation")

    def supports_configured_badge(self) -> bool:
        from .icons import supported
        return supported(self, "configured_badge")

    def icon_resource(self, source: IconSource | None = None, *,
                      limits: IconLimits | None = None) -> IconResource:
        """Create an explicitly owned resource. A default source is empty."""
        return IconResource(self, IconSource() if source is None else source,
                            limits=IconLimits() if limits is None else limits)

    def default_icon_limits(self) -> IconLimits:
        from .icons import default_limits
        return default_limits(self)

    def icon_catalog_count(self) -> int:
        from .icons import catalog_entry_count
        return catalog_entry_count(self)

    def icon_catalog_entry(self, index: int) -> IconCatalogEntry:
        from .icons import catalog_entry
        return catalog_entry(self, index)

    def query_icon(self, name: str) -> IconAvailability:
        from .icons import query_icon
        return query_icon(self, name)

    def copy_icon_asset(self, name: str) -> str | None:
        from .icons import copy_asset
        return copy_asset(self, name)

    def supports_time_field(self) -> bool:
        from .time_field_localized import supported
        return supported(self)

    def enable_time_changes(self, capacity: int = 4096) -> "App":
        from .time_field_localized import enable
        return enable(self, capacity)

    def poll_time_changes(self) -> Iterator["TimeFieldChange"]:
        from .time_field_localized import poll
        return poll(self)

    def dispatch_time_changes(self) -> int:
        from .time_field_localized import dispatch
        return dispatch(self)

    def run(self, dt: float = 1 / 60, *,
            after_frame: Callable[["App"], object] | None = None) -> None:
        """Run the native event loop; dispatch after paint, including live resize.

        after_frame, if provided, runs after regular callbacks on the owner thread.
        dt is retained for source compatibility and validated; native scheduling
        supplies actual frame timing. Older bridges fail clearly without fallback.
        """
        if self._time_field_dispatching:
            raise RuntimeError("run is unavailable during localized TimeField dispatch")
        if self._slider_dispatching:
            raise RuntimeError("run is unavailable during controlled Slider dispatch")
        self._ensure_open()
        if not math.isfinite(dt) or dt <= 0:
            raise ValueError("run requires positive finite dt")
        if after_frame is not None and not callable(after_frame):
            raise TypeError("after_frame must be callable")
        if getattr(self, "_running", False):
            raise RuntimeError("app is already running")
        try:
            runner = self._api.lib.cui_bridge_run
        except AttributeError as exc:
            raise RuntimeError("native callback runner unavailable in this bridge") from exc
        callback_type = C.CFUNCTYPE(C.c_int, C.c_void_p)
        runner.restype = C.c_int
        runner.argtypes = [C.c_void_p, callback_type, C.c_void_p]
        failure = []
        @callback_type
        def dispatch_frame(_user):
            try:
                self.dispatch()
                if after_frame is not None and self._ptr and not self._close_requested:
                    after_frame(self)
                return 0
            except BaseException as exc:
                failure.append((exc, exc.__traceback__))
                return 3  # Stop C first; foreign exceptions must never cross C.
        self._running = True
        try:
            status = runner(self._ptr, dispatch_frame, None)
        finally:
            self._running = False
        if failure:
            exc, traceback = failure[0]
            raise exc.with_traceback(traceback)
        if status != 2:  # CLOSED is normal runner termination.
            self._api.check(status)

    def request_close(self) -> None:
        self._ensure_open()
        self._api.check(self._api.request_close(self._ptr))
        self._close_requested = True

    def close(self) -> None:
        if self._ptr:
            if self._icons_active:
                self._ensure_icon_thread()
            if self._time_field_enabled:
                import threading
                if threading.get_ident() != self._time_field_owner_thread:
                    raise RuntimeError("localized TimeField App must close on its owner thread")
            if self._slider_enabled:
                import threading
                if threading.get_ident() != self._slider_owner_thread:
                    raise RuntimeError("controlled Slider App must close on its owner thread")
            self._api.destroy(self._ptr)
            self._ptr = None
            for node in self._by_handle.values():
                node._clear_scalar_change_handler()
                node._clear_text_change_handler()
                node._clear_selection_change_handler()
                node._app = node._handle = None
                node._disposed = True
                node._dialog_action_callback = None
                node._close_notification_callback = None
                node._boolean_change_callback = None
                node._picker_change_callback = None
                node._combobox_change_callback = None
                node._menu_command_callback = None
                node._attachment_action_callback = None
                node._disclosure_change_callback = None
                node._command_change_callback = node._command_activate_callback = None
                node._data_table_interaction_callback = None
                node._table_column_callback = None
                node._table_row_header_callback = None
                node._table_selection_set_callback = None
                node._tree_change_callback = node._tree_activate_callback = None
                if isinstance(node, SliderModel):
                    node._request_callback = None
                if isinstance(node, LocalizedTimeField):
                    node._time_callback = None
                if isinstance(node, (ConfiguredIcon, ConfiguredBadge)):
                    node._release_icon_config()
                if isinstance(node, Rating):
                    node._rating_config = None
            self._by_handle.clear()

    def __enter__(self) -> "App":
        return self

    def __exit__(self, *_exc) -> None:
        self.close()

    def __del__(self):
        if getattr(self, "_ptr", None):
            self.close()


__all__ = ["App", "Widget", "Event", "BridgeError", "row", "column", "label", "button", "checkbox", "radio", "switch", "toggle", "slider", "progress", "badge", "input", "textarea", "number_input", "collapsible", "alert", "radio_group", "tabs", "accordion", "item", "select", "combobox", "dropdown_button"]

__all__ += ['dialog', 'alert_dialog', 'sheet', 'popover', 'tooltip', 'hover_card', 'avatar', 'bubble', 'empty_view', 'group_box', 'kbd', 'skeleton', 'spinner', 'tag', 'marker', 'shimmer', 'list_view', 'menu', 'pagination', 'rating', 'stepper']

__all__ += ["description_list", "scrollable"]

__all__ += ["status_bar", "toolbar", "title_bar", "icon", "message"]

__all__ += ["attachment", "image", "tree", "time_field", "color_picker", "calendar", "date_picker", "otp_input"]

__all__ += ["form", "input_group", "notification", "notification_slot", "NotificationSlotRole"]

__all__ += ["focus_trap"]

__all__ += ["message_scroller", "carousel", "resizable", "text_view", "editor"]

__all__ += ["chart", "table", "data_table", "data_table_content", "DataTableLoadMore", "plot"]

__all__ += ["command", "virtual_list"]

__all__ += ["sidebar"]

__all__ += ["root_view"]

__all__ += ["speech"]

__all__ += ["questionnaire"]

__all__ += ["dock"]


def settings(key: str, text: str = "") -> Widget:
    return Widget("settings", key, text)

__all__ += ["settings"]

__all__ += ["ValueNotificationV1", "ScalarChangeNotificationV1", "TextChangeNotificationV1",
            "SelectionChangeNotificationV1"]

__all__ += ["ButtonFocus", "ButtonPaint", "ButtonPaintPhase", "DesignSize", "RadioPaint", "RadioPaintLayer"]
__all__ += ["EditShortcutKey"]

__all__ += ["BoxShadow", "CSSBoxShadow", "ShadowStyle", "PresetShadowStyle", "ShadowKind", "ShadowPreset", "CornerRadii"]

__all__ += ["ShadowPart", "ShadowTargetInfo"]

from .notification_card_style import NotificationCardStyle
from .notification_close_style import NotificationCloseStyle
__all__ += ["NotificationCardStyle", "NotificationCloseStyle"]

from .slider_model import (SliderSingle, SliderRange, SliderDomain, SliderConfig, SliderScale,
    SliderOrientation, SliderLayout, SliderPhase, SliderReason, SliderPart, SliderReceipt,
    SliderInput, SliderRequest, SliderPresentation, SliderModel, slider_model)
from .slider_model import __all__ as _slider_exports
__all__ += _slider_exports

from .time_field_localized import (TimeValue, TimeCycle, TimePrecision, TimeTextStatus, TimeLocale,
    TimeFieldConfig, TimeFieldChange, TimeFieldResult, LocalizedTimeField, localized_time_field)
from .time_field_localized import __all__ as _time_field_exports
__all__ += _time_field_exports

from .skeleton_presentation import (SkeletonWidth, SkeletonConfig, SkeletonPresentation,
                                    ResponsiveSkeleton, responsive_skeleton)
from .skeleton_presentation import __all__ as _skeleton_exports
__all__ += _skeleton_exports

from .pagination_options import Pagination, PaginationConfig
from .rating_options import Rating, RatingConfig
__all__ += ["Pagination", "PaginationConfig", "Rating", "RatingConfig"]

from .icons import (BadgeConfig, BadgeResult, BadgeSize, BadgeVariant, ConfiguredBadge,
    ConfiguredIcon, IconAlign, IconAvailability, IconBitmap, IconCatalogEntry, IconConfig,
    IconConstraints, IconError, IconInfo, IconLimits, IconOptions, IconResource, IconResult,
    IconSize, IconSource, IconSourceKind, IconStyle, configured_badge, configured_icon,
    icon_rotation)
from .icons import __all__ as _icon_exports
__all__ += _icon_exports

from .disclosure import DisclosureConfig, DisclosureTriggerStyle
__all__ += ["DisclosureConfig", "DisclosureTriggerStyle"]

from .disclosure import DisclosureHeadingLayer, DisclosureHeading, DisclosureHeadingBox, DisclosureTypography, DisclosureDivider

__all__ += ["DisclosureHeadingLayer", "DisclosureHeading", "DisclosureHeadingBox", "DisclosureTypography", "DisclosureDivider"]

from .disclosure import DisclosureTitleState, DisclosureTitleStyle
__all__ += ["DisclosureTitleState", "DisclosureTitleStyle"]

from .attachment_options import AttachmentOptions, AttachmentTextStyle, AttachmentStatus
__all__ += ["AttachmentOptions", "AttachmentTextStyle", "AttachmentStatus",
            "AttachmentSlotRole", "attachment_slot"]

__all__ += ["AttachmentActionNotificationV1", "ComponentNotificationV1"]

__all__ += ["CarouselSlotRole", "carousel_slot"]

__all__ += ["kbd_stroke"]

from .spinner_presentation import (SpinnerSize, SpinnerEasing, SpinnerConfig, SpinnerPresentation,
                                   RotatingSpinner, rotating_spinner)
from .spinner_presentation import __all__ as _spinner_exports
__all__ += _spinner_exports

from . import popover_options as _popover_options

from .dialog_composition import dialog_slot, DialogOptions, DialogSlotRole, DialogAction
__all__ += ["dialog_slot", "DialogOptions", "DialogSlotRole", "DialogAction",
            "DialogActionNotificationV1", "DialogCloseNotificationV1", "DialogCloseCause"]
__all__ += ["ComboBoxChangeNotificationV1", "MenuCommandNotificationV1",
            "DateChangeNotificationV1", "TimeChangeNotificationV1", "ColorChangeNotificationV1",
            "CommandNotificationV1", "TreeChangeNotificationV1", "TreeSelectionNotificationV1",
            "TreeExpansionNotificationV1", "TreeActivationNotificationV1"]

from .button_group import (ButtonGroup, ButtonGroupChange, ButtonGroupMode,
                           ButtonGroupNotificationV1, button_group)
InteractionNotificationV1 = (ComponentNotificationV1 | DialogActionNotificationV1 |
                             DialogCloseNotificationV1 | ComboBoxChangeNotificationV1 |
                             MenuCommandNotificationV1 | DateChangeNotificationV1 |
                             TimeChangeNotificationV1 | ColorChangeNotificationV1 |
                             CommandNotificationV1 | TreeChangeNotificationV1 |
                             TreeActivationNotificationV1 | InputSubmitNotificationV1 |
                             ButtonGroupNotificationV1 | DisclosureChangeNotificationV1 |
                             DataTableInteractionNotificationV1 | DataTableGeometryNotificationV1 |
                             DataTableSelectionSetNotificationV1 | DataTableRowHeaderNotificationV1)
__all__ += ["ButtonGroup", "ButtonGroupChange", "ButtonGroupMode", "ButtonGroupNotificationV1",
            "InteractionNotificationCategoryV1", "InteractionNotificationV1", "button_group",
            "InputSubmitNotificationV1", "DisclosureChangeNotificationV1"]
__all__ += ["DataTableInteractionNotificationV1", "DataTableSelectionNotificationV1",
            "DataTableSortNotificationV1", "DataTableActivationNotificationV1",
            "DataTableContextRequestV1", "DataTableSortDirection"]
__all__ += ["DataTableColumnLayout", "DataTableColumnState", "DataTableGeometryNotificationV1",
            "DataTableColumnWidthNotificationV1", "DataTableColumnMoveNotificationV1"]
__all__ += ["DataTableSelectionMode", "DataTableSelectionPair", "DataTableSelectionSetNotificationV1"]

__all__ += ["DataTableRowHeaderActivationV1", "DataTableRowHeaderContextRequestV1",
            "DataTableRowHeaderNotificationV1"]
