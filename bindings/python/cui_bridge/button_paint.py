"""Copied paint phases for retained Buttons."""
from __future__ import annotations

import ctypes as C
from collections.abc import Sequence
from dataclasses import dataclass
from enum import IntEnum

from .shadows import BoxShadow, CornerRadii, CSSBoxShadow, ShadowStyle, _Layer, _number


class ButtonPaintPhase(IntEnum):
    INSTANCE = 0
    HOVER = 1
    ACTIVE = 2
    SELECTED = 3
    DISABLED = 4
    FOCUS = 5


_COLORS = ("background_rgba", "border_rgba", "foreground_rgba")
_RADII = ("top_left", "top_right", "bottom_left", "bottom_right")
_FIELDS = _COLORS + ("radius", "corners", "opacity", "shadows")


@dataclass(frozen=True, kw_only=True)
class ButtonPaint:
    """Fields set to None inherit. An empty shadow list clears inherited shadows."""

    background_rgba: int | None = None
    border_rgba: int | None = None
    foreground_rgba: int | None = None
    radius: float | None = None
    corners: CornerRadii | None = None
    opacity: float | None = None
    shadows: Sequence[BoxShadow | CSSBoxShadow] | None = None

    def __post_init__(self):
        for name in _COLORS:
            color = getattr(self, name)
            if color is not None and (type(color) is not int or not 0 <= color <= 0xffffffff):
                raise ValueError(f"{name} must be uint32 RGBA")
        for name, maximum in (("radius", 16384), ("opacity", 1)):
            value = getattr(self, name)
            if value is not None:
                object.__setattr__(self, name, _number(value, maximum))
        if self.corners is not None and not isinstance(self.corners, CornerRadii):
            raise TypeError("corners must be CornerRadii")
        if self.shadows is not None:
            if not isinstance(self.shadows, Sequence) or len(self.shadows) > 8:
                raise ValueError("shadows must be a sequence of up to eight BoxShadow values")
            object.__setattr__(self, "shadows", ShadowStyle(tuple(self.shadows)).layers)

    def _wire(self, api):
        wire = _ButtonPaintV1(struct_size=C.sizeof(_ButtonPaintV1), schema_version=1)
        for bit, name in enumerate(_FIELDS):
            value = getattr(self, name)
            if value is None:
                continue
            wire.fields |= 1 << bit
            if name == "corners":
                for corner in _RADII:
                    setattr(wire, corner, getattr(value, corner))
            elif name == "shadows":
                shadows = ShadowStyle(tuple(value))._wire(api)
                wire.shadow_count, wire.shadows = shadows.count, shadows.layers
            else:
                setattr(wire, name, value)
        return wire

    def _empty(self) -> bool:
        return all(getattr(self, name) is None for name in _FIELDS)


class _ButtonPaintV1(C.Structure):
    _fields_ = (
        [(name, C.c_uint32) for name in ("struct_size", "schema_version", "fields", "reserved")
         + _COLORS + ("shadow_count",)]
        + [(name, C.c_float) for name in ("radius",) + _RADII + ("opacity",)]
        + [("shadows", _Layer * 8)]
    )


def bind_button_paint(api, bind, handle_type):
    api.button_set_paint = None
    if hasattr(api.lib, "cui_bridge_button_set_paint_v1"):
        if (C.sizeof(_ButtonPaintV1), _ButtonPaintV1.shadows.offset) != (248, 56):
            raise RuntimeError("bridge Button paint V1 layout mismatch")
        api.button_set_paint = bind("button_set_paint_v1", C.c_int, C.c_void_p, handle_type,
                                   C.c_uint32, C.POINTER(_ButtonPaintV1))
