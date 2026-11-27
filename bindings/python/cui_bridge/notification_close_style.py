"""Copied paint and icon overrides for a retained Notification Close button."""
from __future__ import annotations

import ctypes as C
from dataclasses import dataclass

from . import ButtonFocus, _BUTTON_FOCUS, _utf8
from .disclosure import CURSORS
from .shadows import CornerRadii


_COLORS = ("fill_rgba", "hover_rgba", "pressed_rgba", "icon_rgba", "focus_rgba")


class _Wire(C.Structure):
    _fields_ = (
        [(name, C.c_uint32) for name in (
            "struct_size", "schema_version", "fields", "reserved",
            *_COLORS, "cursor", "focus_mode", "reserved_tail",
        )]
        + [(name, C.c_float) for name in ("top_left", "top_right", "bottom_left", "bottom_right")]
        + [("icon_key", C.c_char * 64)]
    )


def bind_api(api, bind, handle):
    api.notification_close_style_set = None
    if not all(hasattr(api.lib, "cui_bridge_" + name) for name in (
        "notification_close_style_v1_size", "notification_set_close_style_v1",
    )):
        return
    size = bind("notification_close_style_v1_size", C.c_uint32)
    if size() == C.sizeof(_Wire):
        api.notification_close_style_set = bind(
            "notification_set_close_style_v1", C.c_int, C.c_void_p, handle, C.c_uint32, C.POINTER(_Wire)
        )


@dataclass(frozen=True)
class NotificationCloseStyle:
    """Omit fields to use defaults. RGBA colors use 0xRRGGBBAA."""

    fill_rgba: int | None = None
    hover_rgba: int | None = None
    pressed_rgba: int | None = None
    icon_rgba: int | None = None
    focus_rgba: int | None = None
    cursor: str | None = None
    focus_mode: ButtonFocus | None = None
    corners: CornerRadii | None = None
    icon: str | None = None

    def __post_init__(self):
        for name in _COLORS:
            color = getattr(self, name)
            if color is not None and (type(color) is not int or not 0 <= color <= 0xffffffff):
                raise ValueError("Notification Close colors must be uint32 RGBA")
        if self.cursor is not None and self.cursor not in CURSORS:
            raise ValueError("invalid Notification Close cursor")
        if self.focus_mode is not None and (
            not isinstance(self.focus_mode, str) or self.focus_mode not in _BUTTON_FOCUS
        ):
            raise ValueError("invalid Notification Close focus mode")
        if self.corners is not None and not isinstance(self.corners, CornerRadii):
            raise TypeError("Notification Close corners require CornerRadii")
        if self.icon is not None and not _utf8(self.icon, 63):
            raise ValueError("Notification Close icon requires an embedded catalog name or path")

    def _wire(self):
        fields = sum(1 << i for i, name in enumerate(
            (*_COLORS, "cursor", "focus_mode", "corners", "icon"),
        ) if getattr(self, name) is not None)
        if not fields:
            return None
        corners = self.corners or CornerRadii()
        return _Wire(
            C.sizeof(_Wire), 1, fields, 0,
            *(getattr(self, name) or 0 for name in _COLORS),
            CURSORS.index(self.cursor) if self.cursor is not None else 0,
            _BUTTON_FOCUS.get(self.focus_mode, 0), 0,
            corners.top_left, corners.top_right, corners.bottom_left, corners.bottom_right,
            _utf8(self.icon, 63) if self.icon is not None else b"",
        )


def apply_close_style(widget, wire):
    widget._change("notification_close_style_set", C.sizeof(wire) if wire is not None else 0,
                   C.byref(wire) if wire is not None else None)
