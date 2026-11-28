"""Copied column layout configuration for retained DataTable."""
from __future__ import annotations

import ctypes as C
from dataclasses import dataclass


@dataclass(frozen=True)
class DataTableColumnLayout:
    width: float
    minimum: float = 0
    maximum: float = 0
    resizable: bool = False
    movable: bool = False


@dataclass(frozen=True)
class DataTableColumnState:
    layout: DataTableColumnLayout
    display_index: int


class ColumnLayoutWire(C.Structure):
    _fields_ = [("width", C.c_float), ("minimum", C.c_float),
                ("maximum", C.c_float), ("flags", C.c_uint32)]


def column_layout_wire(layout: DataTableColumnLayout) -> ColumnLayoutWire:
    if not isinstance(layout, DataTableColumnLayout):
        raise TypeError("expected DataTableColumnLayout")
    width, minimum, maximum = layout.width, layout.minimum, layout.maximum
    if any(type(value) not in (int, float) for value in (width, minimum, maximum)):
        raise TypeError("DataTable column widths must be numbers")
    if (not 0 <= minimum <= 65536 or not 0 <= maximum <= 65536 or
            not max(16, minimum) <= width <= (maximum or 65536)):
        raise ValueError("DataTable column width is outside its finite bounds")
    if type(layout.resizable) is not bool or type(layout.movable) is not bool:
        raise TypeError("DataTable column flags must be bool")
    return ColumnLayoutWire(width, minimum, maximum,
                            int(layout.resizable) | (int(layout.movable) << 1))


class _ColumnWidthWire(C.Structure):
    _fields_ = [("previous_width", C.c_float), ("width", C.c_float)]


class _ColumnMoveWire(C.Structure):
    _fields_ = [("previous_index", C.c_uint32), ("index", C.c_uint32)]


class _ColumnChangeWire(C.Union):
    _fields_ = [("resize", _ColumnWidthWire), ("move", _ColumnMoveWire)]


class ColumnGeometryWire(C.Structure):
    _fields_ = [("event_index", C.c_uint32), ("reason", C.c_uint8), ("source", C.c_uint8),
                ("flags", C.c_uint8), ("column", C.c_uint8), ("value", _ColumnChangeWire)]
