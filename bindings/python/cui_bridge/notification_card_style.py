"""Copied paint overrides for a retained Notification card."""
from __future__ import annotations

import ctypes as C
from dataclasses import dataclass

from .shadows import CornerRadii


class _Wire(C.Structure):
    _fields_ = (
        [(name, C.c_uint32) for name in (
            "struct_size", "schema_version", "fields", "reserved",
            "fill_rgba", "border_rgba", "border_width", "reserved_tail",
        )]
        + [(name, C.c_float) for name in ("top_left", "top_right", "bottom_left", "bottom_right")]
    )


def bind_api(api, bind, handle):
    api.notification_card_style_set = None
    if not all(hasattr(api.lib, "cui_bridge_" + name) for name in (
        "notification_card_style_v1_size", "notification_set_card_style_v1",
    )):
        return
    size = bind("notification_card_style_v1_size", C.c_uint32)
    if size() == C.sizeof(_Wire):
        api.notification_card_style_set = bind(
            "notification_set_card_style_v1", C.c_int, C.c_void_p, handle, C.c_uint32, C.POINTER(_Wire)
        )


@dataclass(frozen=True)
class NotificationCardStyle:
    """Omitted fields use the theme. RGBA colors use 0xRRGGBBAA."""

    fill_rgba: int | None = None
    border_rgba: int | None = None
    border_width: int | None = None
    corners: CornerRadii | None = None

    def __post_init__(self):
        for color in (self.fill_rgba, self.border_rgba):
            if color is not None and (type(color) is not int or not 0 <= color <= 0xffffffff):
                raise ValueError("Notification card colors must be uint32 RGBA")
        width = self.border_width
        if width is not None and (type(width) is not int or not 0 <= width <= 4096):
            raise ValueError("Notification card border width must be an integer from 0 to 4096")
        if self.corners is not None and not isinstance(self.corners, CornerRadii):
            raise TypeError("Notification card corners require CornerRadii")

    def _wire(self):
        fields = sum(1 << i for i, value in enumerate(
            (self.fill_rgba, self.border_rgba, self.border_width, self.corners),
        ) if value is not None)
        if not fields:
            return None
        corners = self.corners or CornerRadii()
        return _Wire(
            C.sizeof(_Wire), 1, fields, 0,
            self.fill_rgba or 0, self.border_rgba or 0, self.border_width or 0, 0,
            corners.top_left, corners.top_right, corners.bottom_left, corners.bottom_right,
        )


def apply_card_style(widget, wire):
    widget._change("notification_card_style_set", C.sizeof(wire) if wire is not None else 0,
                   C.byref(wire) if wire is not None else None)
