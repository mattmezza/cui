"""Source-key selection pairs and the retained DataTable wire records."""
from __future__ import annotations

import ctypes as C
from dataclasses import dataclass
from typing import Literal

DataTableSelectionMode = Literal["row", "column", "cell"]
SELECTION_MODES: tuple[DataTableSelectionMode, ...] = ("row", "column", "cell")
MAX_SELECTION = 4096
MAX_COLUMNS = 16


@dataclass(frozen=True, order=True)
class DataTableSelectionPair:
    """A row key, a one-based source column, or both. Zero denotes an unused axis."""

    row_key: int = 0
    column: int = 0


class SelectionPairWire(C.Structure):
    _fields_ = [("row", C.c_uint32), ("column", C.c_uint32)]


class SelectionSetNoticeWire(C.Structure):
    _fields_ = [(name, C.c_uint32) for name in ("event_index", "previous_row", "row")] + [
        (name, C.c_uint8) for name in ("previous_column", "column", "mode", "source", "flags")
    ] + [("reserved", C.c_uint8 * 3)]


class SelectionSetBuffersWire(C.Structure):
    _fields_ = [(name, C.POINTER(SelectionPairWire)) for name in ("previous", "value")] + [
        (name, C.c_uint32) for name in ("previous_capacity", "value_capacity",
                                        "required_previous_count", "required_value_count")
    ]


def valid_pair(pair: DataTableSelectionPair, mode: int) -> bool:
    return (type(pair.row_key) is int and type(pair.column) is int and
            0 <= pair.row_key <= 0xffffffff and 0 <= pair.column <= MAX_COLUMNS and
            bool(pair.row_key) == (mode != 1) and bool(pair.column) == (mode != 0))


def copy_pairs(items, count: int) -> tuple[DataTableSelectionPair, ...]:
    return tuple(DataTableSelectionPair(items[index].row, items[index].column)
                 for index in range(count))


def bind_selection_api(api, bind, handle_type) -> None:
    handle_args = (C.c_int, C.c_void_p, handle_type)
    pairs = C.POINTER(SelectionPairWire)
    for attribute, symbol, arguments in (
        ("configure_table_multi_selection", "configure_multi_selection", (C.c_uint32,)),
        ("get_table_selection_set", "get_selection_set",
         (pairs, C.c_uint32, C.POINTER(C.c_uint32))),
        ("replace_table_selection_set", "replace_selection_set", (pairs, C.c_uint32)),
        ("set_table_selection_set_events", "set_selection_set_events", (C.c_uint32,)),
    ):
        name = f"data_table_{symbol}_v1"
        function = (bind(name, *handle_args, *arguments)
                    if hasattr(api.lib, f"cui_bridge_{name}") else None)
        setattr(api, attribute, function)
