"""Exercise ComboBox callback routing through the shared retained queue."""
from dataclasses import FrozenInstanceError
import os
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, click_bounds


def deployment_region():
    eu = cui.item("eu", "Europe")
    us = cui.item("us", "Americas")
    return cui.combobox("region").detail("Choose a region").children(eu, us).select(eu), eu, us


def choose_americas(app, region):
    click(app, region)
    app.queue_text("A")
    app.queue_text("m")
    app.queue_key("down", "enter")
    app.step()


class ComboBoxCallbacks(unittest.TestCase):
    def test_aggregate_changes_dispatch_once_with_owned_query_and_handle(self):
        typed, legacy = [], []
        region, eu, us = deployment_region()
        region.on_change(legacy.append).on_combobox_change(typed.append)
        with cui.App(width=640, height=480) as app:
            self.assertTrue(app.supports_combobox_notifications())
            app.mount(cui.column().children(region))
            app.step()
            choose_americas(app, region)
            self.assertEqual((typed, legacy), ([], []))
            region.select(eu).label("new value")
            app.step()
            self.assertEqual(app.dispatch(), 2)
            query, selection = typed
            self.assertTrue(all(isinstance(event, cui.ComboBoxChangeNotificationV1) for event in typed))
            self.assertEqual([event.reason for event in typed], ["query", "selection"])
            self.assertEqual([event.query for event in typed], ["Am", "Am"])
            self.assertEqual([event.node for event in typed], [region, region])
            self.assertEqual([event.selected_node for event in typed], [eu, us])
            self.assertEqual(query.frame_sequence, selection.frame_sequence)
            self.assertEqual(selection.selected_handle, selection.legacy.selected_handle)
            self.assertEqual((app.dispatch(), legacy), (0, []))

            region.disabled()
            app.step()
            app.queue_text("g")
            app.queue_key("down", "enter")
            app.step()
            self.assertEqual(app.dispatch(), 0)
        self.assertEqual(selection.query, "Am")
        self.assertNotEqual(selection.selected_handle, (0, 0))
        with self.assertRaises(FrozenInstanceError):
            selection.query = "different"

    def test_clear_during_dispatch_restores_the_next_record_and_keeps_other_types(self):
        seen = []
        region, eu, us = deployment_region()
        status = cui.label("Ready")

        class QueryHandler:
            def __bool__(self):
                return False

            def __call__(self, notice):
                seen.append(notice)
                status.label(notice.query)
                region.on_combobox_change(None)

        action = cui.item("export", "Export report").on_click(seen.append)
        command = cui.command("actions").children(action).on_command_activate(seen.append)
        region.on_combobox_change(QueryHandler()).on_change(seen.append)
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(region, command, status))
            app.step()
            choose_americas(app, region)
            click_bounds(app, command.item_bounds(action))
            self.assertEqual(app.dispatch(), 3)
            query, selection, activation = seen
            self.assertEqual((query.reason, query.selected_node), ("query", eu))
            self.assertIs(type(selection), cui.Event)
            self.assertEqual((selection.type, selection.selected_handle, selection.text),
                             ("change", (us._handle.slot, us._handle.generation), "Am"))
            self.assertEqual((activation.reason, activation.node), ("activate", action))
            self.assertEqual(app.dispatch(), 0)

    def test_manual_poll_drains_the_same_records_without_dispatch(self):
        typed, legacy = [], []
        region, _, us = deployment_region()
        region.on_change(legacy.append)
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(region))
            app.step()
            region.on_combobox_change(typed.append)
            choose_americas(app, region)
            query, selection = app.poll_combobox_notifications_v1()
            self.assertEqual((query.reason, selection.reason), ("query", "selection"))
            self.assertIs(selection.selected_node, us)
            self.assertEqual((app.dispatch(), typed, legacy), (0, [], []))

    def test_older_provider_preserves_ordinary_delivery_and_rejects_early(self):
        region, _, us = deployment_region()
        legacy = []
        root = cui.column().children(region.on_combobox_change(legacy.append).on_change(legacy.append))
        library = os.environ.get("CUI_COMBOBOX_OLD_LIBRARY") or None
        with cui.App(library=library, width=640, height=480) as app:
            poll, categories = app._value_notification_api_v1()
            if library:
                self.assertFalse(categories & cui._COMBOBOX_CATEGORY)
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, categories & ~cui._COMBOBOX_CATEGORY)):
                self.assertFalse(app.supports_combobox_notifications())
                with self.assertRaisesRegex(cui.BridgeError, "ComboBox notifications unavailable"):
                    app.mount(root)
                self.assertIsNone(region._app)
                region.on_combobox_change(None)
                app.mount(root)
                app.step()
                choose_americas(app, region)
                with self.assertRaisesRegex(cui.BridgeError, "ComboBox notifications unavailable"):
                    region.on_combobox_change(self.fail)
                self.assertEqual(app.dispatch(), 2)
                self.assertTrue(all(type(record) is cui.Event for record in legacy))
                self.assertEqual(legacy[-1].selected_handle, (us._handle.slot, us._handle.generation))

    def test_close_during_dispatch_releases_callback_and_discards_pending_changes(self):
        region, _, _ = deployment_region()
        seen = []
        app = cui.App(width=640, height=480)

        class Handler:
            def __call__(self, notice):
                seen.append(notice)
                app.close()

        handler = Handler()
        retained = weakref.ref(handler)
        region.on_combobox_change(handler)
        del handler
        with app:
            app.mount(cui.column().children(region))
            app.step()
            choose_americas(app, region)
            self.assertEqual(app.dispatch(), 1)
        self.assertEqual([event.reason for event in seen], ["query"])
        self.assertIsNone(retained())
        with self.assertRaisesRegex(RuntimeError, "disposed"):
            region.on_combobox_change(None)


if __name__ == "__main__":
    unittest.main()
