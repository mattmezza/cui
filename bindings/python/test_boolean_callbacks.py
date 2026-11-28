"""Headless dispatch and compatibility checks for retained boolean controls."""
import ctypes as C
from dataclasses import FrozenInstanceError
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, click_bounds, queue_click


class BooleanCallbacks(unittest.TestCase):
    def test_applied_values_share_order_with_button_group_and_click(self):
        seen = []
        digest = cui.checkbox("digest", "Weekly digest")
        sync = cui.switch("sync", "Sync preferences")
        compact = cui.toggle("compact", "Compact layout")
        save = cui.button("save").label("Save").on_click(seen.append)
        grid = cui.button("grid").label("Grid").on_click(seen.append)
        layout = cui.button_group("layout").children(grid).selection("single").on_change(seen.append)
        for control in (digest, sync, compact):
            control.on_boolean_change(seen.append).on_change(self.fail)
        with cui.App() as app:
            app.mount(cui.column().children(digest, save, sync, layout, compact))
            app.step()
            # The existing reducer aggregates two activations in one submission.
            queue_click(app, app.bounds(digest))
            queue_click(app, app.bounds(digest))
            app.step()
            click(app, save)
            click(app, sync)
            app.queue_key("down", "space")
            app.queue_key("up", "space")
            app.step()
            click(app, grid)
            click(app, compact)
            compact.checked(False)
            self.assertFalse(compact.is_checked())
            app.step()

            self.assertEqual(seen, [])
            self.assertEqual(app.dispatch(), 7)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual([record.node for record in seen],
                             [digest, save, sync, sync, grid, layout, compact])
            change_records = [seen[index] for index in (0, 2, 3, 6)]
            self.assertTrue(all(type(record) is cui.BooleanChangeNotificationV1
                                and record.has_frame for record in change_records))
            self.assertIs(type(seen[1]), cui.Event)
            self.assertIs(type(seen[5]), cui.ButtonGroupChange)
            frames = [record.frame_sequence for record in seen]
            self.assertEqual(frames, sorted(frames))
            self.assertLess(seen[2].frame_sequence, seen[3].frame_sequence)
        self.assertEqual([record.value for record in change_records], [True, True, False, True])
        self.assertEqual([record.legacy.checked_raw for record in change_records], [1, 1, 0, 1])
        with self.assertRaises(FrozenInstanceError):
            change_records[0].value = False

    def test_combined_poll_clear_manual_poll_and_disabled(self):
        seen = []
        digest = cui.checkbox("digest", "Weekly digest").on_change(seen.append)
        calendar = cui.calendar("launch").date_value(2024, 2, 27).on_date_change(seen.append)
        status = cui.label("Weekly digest disabled")

        def change_digest(record):
            seen.append(record)
            status.label("Weekly digest enabled" if record.value else "Weekly digest disabled")
            digest.on_boolean_change(None)

        with cui.App(width=640, height=620) as app:
            app.mount(cui.column().children(digest, calendar, status))
            digest.on_boolean_change(change_digest)
            app.step()
            click(app, digest)
            click_bounds(app, app.calendar_day_bounds(calendar, 2024, 2, 29))
            click(app, digest)
            self.assertEqual(app.dispatch(), 3)
            self.assertEqual([type(record) for record in seen],
                             [cui.BooleanChangeNotificationV1, cui.DateChangeNotificationV1, cui.Event])
            self.assertTrue(seen[0].value)
            self.assertEqual(seen[1].date, (2024, 2, 29))
            self.assertFalse(seen[2].checked)
            digest.on_boolean_change(self.fail)
            click(app, digest)
            record, = app.poll_notifications_v1()
            self.assertIs(type(record), cui.BooleanChangeNotificationV1)
            self.assertTrue(record.value)
            self.assertEqual(app.dispatch(), 0)
            click(app, digest)
            record, = app.poll_events()
            self.assertIs(type(record), cui.Event)
            self.assertFalse(record.checked)
            self.assertEqual(app.dispatch(), 0)
            digest.disabled()
            app.step()
            click(app, digest)
            self.assertEqual(app.dispatch(), 0)

    def test_initial_only_and_pre_v1_provider_capabilities(self):
        seen = []
        digest = cui.checkbox("digest", "Weekly digest").on_change(seen.append)
        root = cui.column().children(digest)
        # Use the real headless provider but isolate the optional symbol view.
        with cui.App() as app:
            lib = app._api.lib
            initial_api = SimpleNamespace(
                cui_bridge_notification_v1_size=lib.cui_bridge_notification_v1_size,
                cui_bridge_notification_versions=lib.cui_bridge_notification_versions,
                cui_bridge_poll_notification_v1=lib.cui_bridge_poll_notification_v1,
            )
            with patch.object(app._api, "lib", SimpleNamespace()):
                self.assertFalse(app.supports_boolean_change_callbacks())
                digest.on_boolean_change(self.fail)
                with self.assertRaisesRegex(cui.BridgeError, "V1 notification symbols unavailable"):
                    app.mount(root)
                self.assertIsNone(digest._app)
                digest.on_boolean_change(None)
                app.mount(root)
                with self.assertRaisesRegex(cui.BridgeError, "V1 notification symbols unavailable"):
                    digest.on_boolean_change(self.fail)
                app.step()
                click(app, digest)
                self.assertEqual(app.dispatch(), 1)
                self.assertIs(type(seen[0]), cui.Event)

            with patch.object(app._api, "lib", initial_api):
                self.assertTrue(app.supports_boolean_change_callbacks())
                self.assertIsNone(app.interaction_notification_categories_v1())
                digest.on_boolean_change(seen.append)
                click(app, digest)
                self.assertEqual(app.dispatch(), 1)
                self.assertIs(type(seen[1]), cui.BooleanChangeNotificationV1)
                self.assertFalse(seen[1].value)

    def test_settings_page_reset_reports_boolean_without_frame(self):
        seen = []
        updates = cui.switch("updates", "Automatic updates").on_boolean_change(seen.append)
        general = cui.item("general", "General").children(cui.item("prefs", "Preferences").children(updates))
        settings = cui.settings("settings").visual_size(520, 360).children(general)
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(settings))
            app.step()
            updates.checked(True)
            self.assertEqual(app.dispatch(), 0)
            settings.settings_reset(general)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(app.dispatch(), 0)
        record, = seen
        self.assertIs(type(record), cui.BooleanChangeNotificationV1)
        self.assertIs(record.node, updates)
        self.assertFalse(record.value)
        self.assertFalse(record.has_frame)
        self.assertEqual(record.frame_sequence, 0)

    def test_dispatch_bound_and_invalid_applied_value(self):
        control = cui.toggle("compact", "Compact layout").on_boolean_change(self.fail)
        with cui.App() as app:
            app.mount(cui.column().children(control))
            app.step()
            click(app, control)
            poll = app._base_notification_api_v1()
            capacities = []

            def insufficient(ptr, size, output, buffer, capacity, required):
                capacities.append(capacity)
                C.cast(required, C.POINTER(C.c_uint32)).contents.value = 4100
                return 5

            def corrupt(*args):
                status = poll(*args)
                if status == 0:
                    C.cast(args[2], C.POINTER(cui._NotificationV1)).contents.payload.boolean_value = 0
                return status

            with patch.object(app, "_base_notification_api_v1", return_value=insufficient):
                with self.assertRaises(cui.BridgeError) as error:
                    app.dispatch()
                self.assertEqual(error.exception.code, 5)
                self.assertEqual(capacities, [4097])
            with patch.object(app, "_base_notification_api_v1", return_value=corrupt):
                with self.assertRaisesRegex(cui.BridgeError, "invalid V1 boolean payload"):
                    app.dispatch()
            self.assertEqual(app.dispatch(), 0)

    def test_removal_and_close_release_handlers(self):
        digest = cui.checkbox("digest", "Weekly digest")
        sync = cui.switch("sync", "Sync preferences")
        row = cui.item("digest-row", "Email").children(digest)
        preferences = cui.virtual_list("preferences").children(row)
        app = cui.App()
        seen = []

        class Capture:
            def __call__(self, record):
                seen.append(record.value)
                app.close()

        remove_callback, close_callback = Capture(), Capture()
        removed, closed = weakref.ref(remove_callback), weakref.ref(close_callback)
        digest.on_boolean_change(remove_callback)
        sync.on_boolean_change(close_callback)
        del remove_callback, close_callback
        with app:
            app.mount(cui.column().children(preferences, sync))
            preferences.set_virtual_list_rows([(row, 96)])
            app.step()
            click(app, digest)
            self.assertTrue(digest.is_checked())
            preferences.remove_virtual_list_item(row)
            self.assertIsNone(removed())
            app.step()
            click(app, sync)
            click(app, sync)
            self.assertEqual(app.dispatch(), 1)
        self.assertEqual(seen, [True])
        self.assertIsNone(closed())
        with self.assertRaises(RuntimeError):
            sync.on_boolean_change(None)
        with self.assertRaises(TypeError):
            cui.radio("radio", "Option").on_boolean_change(self.fail)


if __name__ == "__main__":
    unittest.main()
