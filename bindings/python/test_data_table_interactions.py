"""Retained DataTable V1 decoding, dispatch, and shared queue compatibility."""
from dataclasses import FrozenInstanceError
import unittest
from unittest.mock import patch

import cui_bridge as cui

CTRL = 2


def queue_at(app, box, button="primary"):
    x, y, w, h = box
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + w / 2, y + h / 2, button=button)


def matrix():
    return (cui.data_table("Messages")
            .table_data(["Subject", "Status"], [["Notes", "Draft"], ["Guide", "Ready"]],
                        row_keys=[11, 0xffffffff])
            .selection_mode("cell"))


def resize_column(app, table, delta, next_delta=None):
    x, y, width, height = table.table_header_bounds(0)
    x, y = x + width - 6, y + height / 2
    app.queue_pointer("down", x, y)
    app.queue_pointer("move", x + delta, y)
    if next_delta is not None:
        delta = next_delta
        app.queue_pointer("move", x + delta, y)
    app.queue_pointer("up", x + delta, y)


def editable_columns():
    return [
        cui.DataTableColumnLayout(104, 80, 150, resizable=True, movable=True),
        cui.DataTableColumnLayout(112, movable=True),
    ]

class RowHeaders(unittest.TestCase):
    def test_row_headers_copy_events_and_preserve_cell_selection(self):
        seen = []
        table = matrix().configure_table_row_headers(width=48)
        with cui.App(width=540, height=370) as app:
            self.assertTrue(app.supports_data_table_row_headers())
            self.assertTrue(app.supports_data_table_row_header_events())
            self.assertIn("data-table-row-header", app.interaction_notification_categories_v1())
            app.mount(cui.column().children(table))
            app.step()
            queue_at(app, table.table_cell_bounds(0, 0))
            app.step()
            self.assertEqual([e.kind for e in app.poll_interaction_notifications_v1()], ["table-change"])
            table.on_data_table_row_header_event(seen.append)
            rect = table.table_row_header_bounds(0xffffffff)
            self.assertEqual(rect[2], 48)
            queue_at(app, rect, "secondary")
            queue_at(app, rect)
            queue_at(app, rect)
            app.step()
            self.assertEqual(seen, [])
            self.assertEqual(app.dispatch(), 3)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual([(e.reason, e.phase, e.row_key, e.source, e.event_index) for e in seen],
                             [("context", "request", 0xffffffff, "pointer", 0),
                              ("activate", "activate", 0xffffffff, "pointer", 3),
                              ("activate", "activate", 0xffffffff, "pointer", 5)])
            self.assertIsInstance(seen[0], cui.DataTableRowHeaderContextRequestV1)
            self.assertIsInstance(seen[1], cui.DataTableRowHeaderActivationV1)
            self.assertTrue(all(e.node is table and e.frame_sequence == seen[0].frame_sequence
                                for e in seen))
            self.assertEqual((table.table_state()["row"], table.table_state()["column"]), (11, 1))

            table.on_data_table_row_header_event(None)
            table.table_data(["Subject", "Status"], [["Guide", "Ready"], ["Notes", "Draft"]],
                             row_keys=[0xffffffff, 11])
            app.step()
            refreshed = table.table_row_header_bounds(0xffffffff)
            self.assertEqual(refreshed[2], 48)
            self.assertLess(refreshed[1], rect[1])
            queue_at(app, refreshed)
            app.step()
            event, = app.poll_interaction_notifications_v1()
            self.assertEqual((event.kind, event.row_key), ("data-table-row-header", 0xffffffff))
            table.configure_table_row_headers(False)
            app.step()
            with self.assertRaises(cui.BridgeError):
                table.table_row_header_bounds(0xffffffff)
        self.assertEqual(seen[0].row_key, 0xffffffff)
        with self.assertRaises(FrozenInstanceError):
            seen[0].row_key = 1

    def test_optional_layout_and_capture_preflight(self):
        table = matrix().configure_table_row_headers().capture_data_table_row_header_events()
        with cui.App() as app:
            root = cui.column().children(table)
            with patch.object(app._api, "configure_table_row_headers", None):
                self.assertFalse(app.supports_data_table_row_headers())
                with self.assertRaisesRegex(cui.BridgeError, "row header layout unavailable"):
                    app.mount(root)
            with patch.object(app._api, "set_table_row_header_events", None):
                self.assertFalse(app.supports_data_table_row_header_events())
                with self.assertRaisesRegex(cui.BridgeError, "row header notifications unavailable"):
                    app.mount(root)
                table.capture_data_table_row_header_events(False)
                app.mount(root)
                with self.assertRaisesRegex(cui.BridgeError, "row header notifications unavailable"):
                    table.on_data_table_row_header_event(lambda event: None)
            with self.assertRaises(ValueError):
                table.configure_table_row_headers(width=float("inf"))
            with self.assertRaises(ValueError):
                table.table_row_header_bounds(0)
            app.step()
            rect = table.table_row_header_bounds(11)
            self.assertEqual(rect[2], 40)

            table.capture_data_table_row_header_events()
            queue_at(app, rect, "secondary")
            app.step()
            poll, categories = app._value_notification_api_v1()

            def malformed(*args):
                status = poll(*args)
                if status == 0:
                    args[3]._obj.payload.data_table_row_header.source = 3
                return status

            with (patch.object(app, "_value_notification_api_v1", return_value=(malformed, categories)),
                  patch.object(app._api, "poll_collection", None),
                  patch.object(app, "supports_button_group_selection", return_value=False)):
                with self.assertRaisesRegex(cui.BridgeError, "invalid DataTable row header"):
                    next(app.poll_interaction_notifications_v1())


class Content(unittest.TestCase):
    def test_slot_placement_and_provider_preflight(self):
        for address in ((True, 0), (0, -1), (2**32, 0), (0, 16)):
            with self.assertRaises(ValueError):
                cui.data_table_content("bad", *address)
        with self.assertRaisesRegex(ValueError, "direct child"):
            cui.column().children(cui.data_table_content("orphan", 0, 0))
        with self.assertRaisesRegex(ValueError, "distinct"):
            matrix().children(cui.data_table_content("one", 0, 0),
                              cui.data_table_content("two", 0, 0))
        subject = cui.label("Guide")
        stage = cui.label("Stage")
        table = matrix().configure_table_columns(editable_columns()).children(
            cui.data_table_content("guide", 0xffffffff, 0).children(cui.badge("new", "New"), subject),
            cui.data_table_content("stage", 0, 1).children(stage))
        root = cui.column().children(table)
        with cui.App(width=560, height=380) as app:
            with patch.object(app._api, "create_table_content", None):
                self.assertFalse(app.supports_data_table_content())
                with self.assertRaisesRegex(RuntimeError, "content unavailable"):
                    app.mount(root)
            invalid = matrix().children(cui.data_table_content("missing", 99, 0))
            with self.assertRaisesRegex(ValueError, "outside"):
                app.mount(cui.column().children(invalid))
            active = matrix().children(cui.data_table_content("active", 0, 0).children(
                cui.column().children(cui.button("open"))))
            with self.assertRaisesRegex(ValueError, "passive"):
                app.mount(cui.column().children(active))
            self.assertTrue(app.supports_data_table_content())
            app.mount(root)
            app.step()
            before = app.bounds(subject)
            queue_at(app, table.table_header_bounds(0))
            app.queue_key("down", "right", CTRL)
            app.step()
            table.table_data(["Subject", "Status"], [["Guide", "Ready"], ["Notes", "Draft"]],
                             row_keys=[0xffffffff, 11])
            app.step()
            after = app.bounds(subject)
            cell = table.table_cell_bounds(0, 0)
            header = table.table_header_bounds(1)
            heading = app.bounds(stage)
            self.assertGreater(after[0], before[0])
            self.assertLess(after[1], before[1])
            self.assertGreaterEqual(after[0], cell[0])
            self.assertGreaterEqual(after[1], cell[1])
            self.assertGreaterEqual(heading[0], header[0])
            self.assertLessEqual(heading[0] + heading[2], header[0] + header[2])


class Loading(unittest.TestCase):
    def test_busy_snapshot_retains_data_and_rearms_paging(self):
        table = matrix().table_loading().configure_load_more(threshold=16)
        root = cui.column().children(table)
        with cui.App(width=540, height=370) as app:
            with patch.object(app._api, "set_table_loading", None):
                self.assertFalse(app.supports_data_table_loading())
                with self.assertRaisesRegex(cui.BridgeError, "loading unavailable"):
                    app.mount(root)
            self.assertTrue(app.supports_data_table_loading())
            app.mount(root)
            app.step()
            with self.assertRaises(cui.BridgeError):
                table.table_cell_bounds(0, 0)
            self.assertIsNone(table.poll_load_more())
            table.table_data(["Subject", "Status"], [["Guide", "Ready"]], row_keys=[11])
            app.step()
            self.assertIsNone(table.poll_load_more())
            with self.assertRaises(ValueError):
                table.table_loading(1)
            table.table_loading(False)
            app.step()
            self.assertGreater(table.table_cell_bounds(0, 0)[2], 0)
            self.assertEqual(table.poll_load_more().last_row_key, 11)


class ColumnGeometry(unittest.TestCase):
    def test_pin_displayed_columns_and_keep_ordinary_layout_on_older_providers(self):
        table = matrix().visual_size(168, 160).pin_table_columns(1)
        root = cui.column().children(table)
        with cui.App(width=360, height=280) as app:
            with patch.object(app._api, "get_table_pinned_column_count", None):
                self.assertFalse(app.supports_data_table_column_pinning())
                with self.assertRaisesRegex(cui.BridgeError, "pinning unavailable"):
                    app.mount(root)
            self.assertTrue(app.supports_data_table_column_pinning())
            app.mount(root)
            app.step()
            self.assertEqual(table.table_pinned_column_count(), 1)
            fixed, moving = table.table_cell_bounds(0, 0), table.table_cell_bounds(0, 1)
            app.queue_scroll(moving[0] + 8, moving[1] + 8, -1, 0)
            app.step()
            self.assertEqual(table.table_cell_bounds(0, 0), fixed)
            self.assertLess(table.table_cell_bounds(0, 1)[0], moving[0])

            for invalid in (True, -1, 3, 1.5):
                with self.assertRaises(ValueError):
                    table.pin_table_columns(invalid)
            table.table_data(["Subject", "Status"], [["Guide", "Ready"]], row_keys=[11])
            self.assertEqual(table.table_pinned_column_count(), 1)
            table.configure_table_columns(None)
            self.assertEqual(table.table_pinned_column_count(), 1)
            table.table_data(["Subject", "Status"], [["Guide", "Ready"]])
            self.assertEqual(table.table_pinned_column_count(), 0)
            app.step()
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])

    def test_dispatch_and_read_back_live_layout(self):
        seen = []
        layouts = editable_columns()
        table = matrix().configure_table_columns(layouts).on_data_table_column_event(seen.append)
        layouts[0] = cui.DataTableColumnLayout(220)
        with cui.App(width=540, height=370) as app:
            self.assertTrue(app.supports_data_table_columns())
            self.assertTrue(app.supports_data_table_column_events())
            self.assertIn("data-table-geometry", app.interaction_notification_categories_v1())
            app.mount(cui.column().children(table))
            self.assertEqual(table.table_column_layout(0), cui.DataTableColumnState(
                editable_columns()[0], 0))
            app.step()
            resize_column(app, table, 10, 100)
            app.step()
            self.assertEqual(table.table_column_layout(0).layout.width, 150)
            self.assertEqual(seen, [])
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual([(e.previous_width, e.width, e.event_index) for e in seen],
                             [(104, 114, 1), (114, 150, 2)])
            self.assertTrue(all(isinstance(e, cui.DataTableColumnWidthNotificationV1) and
                                e.node is table and e.column == 1 and e.source == "pointer"
                                for e in seen))

            queue_at(app, table.table_header_bounds(0))
            app.queue_key("down", "right", CTRL)
            app.step()
            self.assertEqual(app.dispatch(), 2)  # Move and existing sort summary.
            move = seen[-1]
            self.assertIsInstance(move, cui.DataTableColumnMoveNotificationV1)
            self.assertEqual((move.previous_index, move.index, move.column, move.source,
                              move.event_index), (0, 1, 1, "keyboard", 2))
            table.table_data(["Subject", "State"], [["Guide", "Ready"], ["Notes", "Draft"]],
                             row_keys=[0xffffffff, 11])
            self.assertEqual(table.table_column_layout(0).display_index, 1)
            self.assertEqual(table.table_column_layout(0).layout.width, 150)
            self.assertEqual(table.current_cell(0, 0), "Guide")
            table.configure_table_columns(None)
            self.assertEqual(table.table_column_layout(0), cui.DataTableColumnState(
                cui.DataTableColumnLayout(100, 20), 0))
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])
        self.assertEqual(move.index, 1)
        with self.assertRaises(FrozenInstanceError):
            move.index = 0

    def test_capabilities_validation_and_shared_poll(self):
        table = matrix().configure_table_columns(editable_columns())
        with cui.App() as app:
            with patch.object(app._api, "configure_table_columns", None):
                self.assertFalse(app.supports_data_table_columns())
                with self.assertRaisesRegex(cui.BridgeError, "DataTable column layout"):
                    app.mount(cui.column().children(table))
            with patch.object(app._api, "set_table_column_events", None):
                self.assertFalse(app.supports_data_table_column_events())
                app.mount(cui.column().children(table))
                with self.assertRaisesRegex(cui.BridgeError, "column notifications"):
                    table.capture_data_table_column_events()
            self.assertFalse(table.table_column_layout(1).layout.resizable)
            with self.assertRaises(ValueError):
                table.configure_table_columns([cui.DataTableColumnLayout(float("nan")),
                                               cui.DataTableColumnLayout(112)])
            self.assertEqual(table.table_column_layout(0).layout.width, 104)
            table.capture_data_table_column_events()
            app.step()
            resize_column(app, table, 10)
            app.step()
            event, = app.poll_interaction_notifications_v1()
            self.assertEqual((event.reason, event.column, event.width), ("width", 1, 114))
            resize_column(app, table, 12)
            app.step()
            self.assertEqual(list(app.poll_events()), [])
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])
            table.table_data(["Subject", "Status"], [["New", "Ready"]])
            self.assertEqual(table.table_column_layout(0).layout.width, 100)

    def test_rejects_nonfinite_width_from_provider(self):
        table = matrix().configure_table_columns(editable_columns()).capture_data_table_column_events()
        with cui.App() as app:
            app.mount(cui.column().children(table))
            app.step()
            resize_column(app, table, 10)
            app.step()
            poll, categories = app._value_notification_api_v1()

            def malformed(*args):
                status = poll(*args)
                if status == 0:
                    args[3]._obj.payload.data_table_geometry.value.resize.width = float("nan")
                return status

            with (patch.object(app, "_value_notification_api_v1", return_value=(malformed, categories)),
                  patch.object(app, "supports_button_group_selection", return_value=False),
                  patch.object(app._api, "poll_collection", None)):
                with self.assertRaisesRegex(cui.BridgeError, "invalid DataTable column change"):
                    next(app.poll_interaction_notifications_v1())


class Interactions(unittest.TestCase):
    def test_dispatch_preserves_exact_order_and_legacy_summaries(self):
        seen, summaries = [], []
        table = matrix().on_change(lambda e: summaries.append(e.text))
        with cui.App(width=540, height=370) as app:
            self.assertTrue(app.supports_data_table_interactions())
            buttons = cui.button_group("actions").children(cui.button("refresh")).selection("single")
            app.mount(cui.column().children(table, buttons))
            app.step()
            queue_at(app, table.table_cell_bounds(0, 0))
            app.step()
            self.assertEqual([event.kind for event in app.poll_interaction_notifications_v1()],
                             ["table-change"])

            table.on_data_table_interaction(seen.append)
            table.table_data(["Subject", "Status"], [["Notes", "Draft"], ["Guide", "Ready"]],
                             row_keys=[11, 0xffffffff])
            app.step()
            header = table.table_header_bounds(1)
            queue_at(app, table.table_cell_bounds(1, 1))
            app.queue_key("down", "enter")
            queue_at(app, header)
            queue_at(app, header)
            queue_at(app, header, "secondary")
            app.step()
            self.assertEqual(seen, [])
            self.assertEqual(app.dispatch(), 8)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual([type(event) for event in seen], [
                cui.DataTableSelectionNotificationV1,
                cui.DataTableActivationNotificationV1, cui.DataTableActivationNotificationV1,
                cui.DataTableSortNotificationV1, cui.DataTableSortNotificationV1,
                cui.DataTableContextRequestV1,
            ])
            self.assertEqual([event.phase for event in seen],
                             ["change", "activate", "activate", "change", "change", "request"])
            self.assertEqual([event.source for event in seen],
                             ["pointer", "pointer", "keyboard", "pointer", "pointer", "pointer"])
            self.assertEqual([event.event_index for event in seen], [1, 1, 2, 4, 6, 7])
            self.assertEqual(len({event.frame_sequence for event in seen}), 1)
            self.assertTrue(all(event.has_frame and event.node is table for event in seen))
            selected = seen[0]
            self.assertEqual((selected.previous_row_key, selected.row_key, selected.previous_column,
                              selected.column, selected.mode), (11, 0xffffffff, 1, 2, "cell"))
            self.assertEqual([(event.row_key, event.column) for event in seen[1:3]],
                             [(0xffffffff, 2)] * 2)
            self.assertEqual([(event.previous_column, event.column, event.previous_direction,
                               event.direction) for event in seen[3:5]],
                             [(0, 2, "default", "ascending"), (2, 2, "ascending", "descending")])
            self.assertEqual((seen[-1].row_key, seen[-1].column, seen[-1].area),
                             (0, 2, "column-header"))
            self.assertEqual(len(summaries), 2)
            self.assertIn('"reason":"selection"', summaries[0])
            self.assertIn('"reason":"sort"', summaries[1])

            table.on_data_table_interaction(None)
            queue_at(app, table.table_cell_bounds(1, 1), "secondary")
            app.step()
            event, = app.poll_interaction_notifications_v1()
            self.assertEqual((event.phase, event.area, event.row_key, event.column),
                             ("request", "cell", 0xffffffff, 2))
            table.capture_data_table_interactions(False)
            queue_at(app, table.table_cell_bounds(1, 1), "secondary")
            app.step()
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])
        self.assertEqual(selected.row_key, 0xffffffff)
        with self.assertRaises(FrozenInstanceError):
            selected.row_key = 1

    def test_manual_poll_and_ordinary_poll_consume_the_same_queue(self):
        table = matrix().capture_data_table_interactions()
        with cui.App(width=540, height=370) as app:
            self.assertIn("data-table-interaction", app.interaction_notification_categories_v1())
            app.mount(cui.column().children(table))
            app.step()
            header = table.table_header_bounds(0)
            queue_at(app, header, "secondary")
            app.step()
            self.assertEqual(list(app.poll_events()), [])
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])
            queue_at(app, header)
            app.step()
            operation, summary = list(app.poll_interaction_notifications_v1())
            self.assertIsInstance(operation, cui.DataTableSortNotificationV1)
            self.assertEqual((operation.column, operation.direction, summary.kind),
                             (1, "ascending", "table-change"))
            self.assertEqual(list(app.poll_events()), [])

    def test_missing_optional_support_and_unbound_table(self):
        table = matrix().capture_data_table_interactions()
        with cui.App() as app:
            with patch.object(app._api, "set_data_table_interactions", None):
                self.assertFalse(app.supports_data_table_interactions())
                with self.assertRaisesRegex(cui.BridgeError, "DataTable interaction"):
                    app.mount(cui.column().children(table))
            poll, categories = app._value_notification_api_v1()
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, categories & ~(1 << 21))):
                self.assertFalse(app.supports_data_table_interactions())
            with self.assertRaisesRegex(ValueError, "require a matrix"):
                app.mount(cui.column().children(cui.data_table("missing").capture_data_table_interactions()))
            app.mount(cui.column().children(table))
            app.step()

    def test_rejects_malformed_context(self):
        table = matrix().capture_data_table_interactions()
        with cui.App(width=540, height=370) as app:
            app.mount(cui.column().children(table))
            app.step()
            queue_at(app, table.table_header_bounds(0), "secondary")
            app.step()
            poll, categories = app._value_notification_api_v1()

            def malformed(*args):
                status = poll(*args)
                if status == 0:
                    args[3]._obj.payload.data_table_interaction.value.target.row = 11
                return status

            with (patch.object(app, "_value_notification_api_v1", return_value=(malformed, categories)),
                  patch.object(app, "supports_button_group_selection", return_value=False),
                  patch.object(app._api, "poll_collection", None)):
                with self.assertRaisesRegex(cui.BridgeError, "invalid DataTable target"):
                    next(app.poll_interaction_notifications_v1())


if __name__ == "__main__":
    unittest.main()
