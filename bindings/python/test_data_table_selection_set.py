"""Exercise the optional retained DataTable set API through the real bridge."""
from dataclasses import FrozenInstanceError
import os
import unittest
from unittest.mock import patch

import cui_bridge as cui
from test_data_table_interactions import queue_at

Pair = cui.DataTableSelectionPair
SetChange = cui.DataTableSelectionSetNotificationV1
KEYS = (31, 11, 0xffffffff)
HEADERS = ("Subject", "Status")
ROWS = (("First", "Ready"), ("Second", "Draft"), ("Third", "Ready"))
SHIFT, CTRL = 1, 2


def matrix():
    return (cui.data_table("messages").visual_size(340, 150)
            .table_data(HEADERS, ROWS, row_keys=KEYS))


class SelectionSets(unittest.TestCase):
    def test_dispatch_after_step_with_copied_sets_and_legacy_controls(self):
        seen, calls = [], []
        table = matrix().configure_table_multi_selection(8)
        button = cui.button("view").label("Grid").on_click(lambda _: calls.append("button"))
        group = cui.button_group("views").children(button).selection("single")
        group.on_change(lambda change: calls.append(change.selected_buttons))
        table.on_change(lambda _: calls.append("summary"))

        def observe(event):
            seen.append(event)
            calls.append(event.kind)
            if len(seen) == 1:
                # Filter a row after all inputs were reduced. Later records keep their old keys.
                table.table_data(HEADERS, (ROWS[2], ROWS[1]), row_keys=(KEYS[2], KEYS[1]))

        table.on_data_table_selection_set(observe)
        with cui.App(width=530, height=390) as app:
            self.assertTrue(app.supports_data_table_multi_selection())
            self.assertTrue(app.supports_data_table_selection_set_events())
            self.assertIn("data-table-selection-set", app.interaction_notification_categories_v1())
            app.mount(cui.column().children(table, group))
            app.step()
            queue_at(app, table.table_cell_bounds(0, 0))
            app.queue_key("down", "down", SHIFT)
            app.queue_key("down", "down", SHIFT)
            app.queue_key("down", "enter", CTRL)
            queue_at(app, app.bounds(button))
            app.step()
            self.assertEqual(calls, [])
            self.assertEqual(set(table.table_selection_set()), {Pair(31), Pair(11)})
            self.assertEqual(app.dispatch(), 7)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(calls, ["data-table-selection-set"] * 4 + [
                "summary", "button", (button,)])
            self.assertEqual(table.table_selection_set(), (Pair(11),))

        self.assertTrue(all(isinstance(event, SetChange) and event.node is table and
                            event.has_frame and event.mode == "row" for event in seen))
        self.assertEqual([(e.source, e.event_index) for e in seen],
                         [("pointer", 1), ("keyboard", 2), ("keyboard", 3), ("keyboard", 4)])
        self.assertEqual([e.previous for e in seen], [
            (), (Pair(31),), (Pair(11), Pair(31)), (Pair(11), Pair(31), Pair(KEYS[2])),
        ])
        self.assertEqual(seen[-1].primary, Pair(KEYS[2]))
        self.assertEqual(seen[-1].value, (Pair(11), Pair(31)))
        with self.assertRaises(FrozenInstanceError):
            seen[0].value[0].row_key = 0
        with self.assertRaisesRegex(RuntimeError, "disposed"):
            table.table_selection_set()

    def test_programmatic_initialization_validation_and_reset_are_silent(self):
        table = matrix().selection_mode("cell").configure_table_multi_selection(3)
        source = [Pair(31, 1), Pair(11, 2)]
        table.replace_table_selection_set(source).capture_data_table_selection_sets()
        source.clear()
        self.assertEqual(table.table_selection_set(), (Pair(31, 1), Pair(11, 2)))
        for invalid in (True, -1, 4097):
            with self.assertRaises(ValueError):
                table.configure_table_multi_selection(invalid)
        with self.assertRaises(cui.BridgeError):
            table.configure_table_multi_selection(1)
        with self.assertRaises(ValueError):
            table.replace_table_selection_set([Pair(11, 1)] * 2)
        with self.assertRaises(ValueError):
            table.replace_table_selection_set([Pair(42, 1)])
        with self.assertRaises(TypeError):
            table.replace_table_selection_set([(31, 1)])
        table.table_data(HEADERS, ROWS[1:], row_keys=KEYS[1:])

        with cui.App() as app:
            app.mount(cui.column().children(table))
            self.assertEqual(table.table_selection_set(), (Pair(11, 2),))
            state = table.table_state()
            self.assertEqual((state["row"], state["column"]), (11, 2))
            table.replace_table_selection_set([Pair(KEYS[2], 2), Pair(11, 1)])
            self.assertEqual(set(table.table_selection_set()), {Pair(KEYS[2], 2), Pair(11, 1)})
            with self.assertRaises(cui.BridgeError):
                table.configure_table_multi_selection(1)
            state = table.table_state()
            self.assertEqual((state["row"], state["column"]), (11, 1))
            table.table_data(HEADERS, ROWS)  # Positional replacement clears the set.
            self.assertEqual(table.table_selection_set(), ())
            table.selection_mode("column").replace_table_selection_set([Pair(column=2)])
            self.assertEqual(table.table_selection_set(), (Pair(column=2),))
            table.replace_table_selection_set([])
            self.assertEqual(table.table_selection_set(), ())
            table.configure_table_multi_selection(0)
            with self.assertRaisesRegex(ValueError, "nonzero capacity"):
                table.table_selection_set()
            app.step()
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])

    def test_collection_and_original_poll_share_the_queue(self):
        table = matrix().configure_table_multi_selection(3).capture_data_table_selection_sets()
        with cui.App() as app:
            app.mount(cui.column().children(table))
            app.step()
            queue_at(app, table.table_cell_bounds(0, 0))
            app.step()
            table.capture_data_table_selection_sets(False)
            exact, summary = list(app.poll_interaction_notifications_v1())
            self.assertIsInstance(exact, SetChange)
            self.assertEqual((exact.previous, exact.value, summary.kind),
                             ((), (Pair(31),), "table-change"))
            self.assertEqual(app.dispatch(), 0)
            table.capture_data_table_selection_sets()
            queue_at(app, table.table_cell_bounds(1, 0))
            app.step()
            ordinary, = app.poll_events()
            self.assertEqual(ordinary.value, 11)
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])

    def test_missing_collection_allows_state_and_preserves_original_poller(self):
        table = matrix().configure_table_multi_selection(3)
        button = cui.button("view").label("Grid")
        group = cui.button_group("views").children(button).selection("single")
        with cui.App() as app, patch.object(app._api, "poll_collection", None):
            self.assertTrue(app.supports_data_table_multi_selection())
            self.assertFalse(app.supports_data_table_selection_set_events())
            self.assertNotIn("data-table-selection-set", app.interaction_notification_categories_v1())
            table.capture_data_table_selection_sets()
            with self.assertRaisesRegex(cui.BridgeError, "selection-set notifications unavailable"):
                app.mount(cui.column().children(table))
            table.capture_data_table_selection_sets(False)
            with patch.object(app._api, "configure_table_multi_selection", None):
                self.assertFalse(app.supports_data_table_multi_selection())
                with self.assertRaisesRegex(cui.BridgeError, "multi-selection unavailable"):
                    app.mount(cui.column().children(table))
            app.mount(cui.column().children(table, group))
            with self.assertRaisesRegex(cui.BridgeError, "selection-set notifications unavailable"):
                table.capture_data_table_selection_sets()
            app.step()
            queue_at(app, table.table_cell_bounds(0, 0))
            queue_at(app, app.bounds(button))
            app.step()
            summary, activation, change = app.poll_interaction_notifications_v1()
            self.assertEqual(summary.kind, "table-change")
            self.assertIs(activation.node, button)
            self.assertIsInstance(change, cui.ButtonGroupNotificationV1)
            self.assertEqual(table.table_selection_set(), (Pair(31),))

    def test_malformed_snapshot_is_rejected_after_capacity_retry(self):
        table = matrix().configure_table_multi_selection(3).capture_data_table_selection_sets()
        with cui.App() as app:
            app.mount(cui.column().children(table))
            app.step()
            queue_at(app, table.table_cell_bounds(0, 0))
            app.step()
            native_poll = app._api.poll_collection
            statuses = []

            def malformed(*args):
                status = native_poll(*args)
                statuses.append(status)
                if status == 0:
                    args[-1]._obj.value[0].column = 1  # A row set has column zero.
                return status

            with patch.object(app._api, "poll_collection", malformed):
                with self.assertRaisesRegex(cui.BridgeError, "invalid DataTable selection snapshot"):
                    next(app.poll_interaction_notifications_v1())
            self.assertEqual(statuses, [5, 0])
            self.assertEqual(table.table_selection_set(), (Pair(31),))

    def test_earlier_provider_keeps_single_selection(self):
        library = os.environ.get("CUI_SELECTION_SET_LEGACY_LIBRARY")
        if not library:
            self.skipTest("set CUI_SELECTION_SET_LEGACY_LIBRARY to an earlier V1 library")
        table = matrix()
        with cui.App(library=library) as app:
            self.assertTrue(app.supports_button_group_selection())
            self.assertFalse(app.supports_data_table_multi_selection())
            self.assertFalse(app.supports_data_table_selection_set_events())
            self.assertNotIn("data-table-selection-set", app.interaction_notification_categories_v1())
            group = cui.button_group("views").children(cui.button("view")).selection("single")
            app.mount(cui.column().children(table, group))
            with self.assertRaisesRegex(cui.BridgeError, "multi-selection unavailable"):
                table.configure_table_multi_selection(8)
            app.step()
            queue_at(app, table.table_cell_bounds(0, 0))
            app.step()
            summary, = app.poll_interaction_notifications_v1()
            self.assertEqual((summary.kind, summary.row), ("table-change", 31))


if __name__ == "__main__":
    unittest.main()
