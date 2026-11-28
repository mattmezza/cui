"""Verify that typed Command handlers dispatch the existing retained records."""
import ctypes as C
from dataclasses import FrozenInstanceError
import os
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, click_bounds


def filter_palette(app, palette, query):
    palette.label(query)
    app.step()


class CommandCallbacks(unittest.TestCase):
    def test_same_step_selection_and_repeated_confirmations(self):
        seen, legacy = [], []
        open_report = cui.item("open", "Open report").on_click(legacy.append)
        export = cui.item("export", "Export report").on_click(legacy.append)
        palette = (cui.command("actions").children(open_report, export).on_change(legacy.append)
                   .on_command_change(seen.append).on_command_activate(seen.append))
        with cui.App(width=640, height=480) as app:
            self.assertTrue(app.supports_command_notifications())
            app.mount(cui.column().children(palette))
            app.step()
            app.queue_key("down", "tab")
            app.queue_key("up", "tab")
            app.step()
            for key in ("down", "enter", "enter"):
                app.queue_key("down", key)
                app.queue_key("up", key)
            app.step()
            self.assertEqual(seen, [])
            self.assertEqual(app.dispatch(), 3)
            selection, first, second = seen
            self.assertEqual([event.reason for event in seen], ["selection", "activate", "activate"])
            self.assertEqual([event.event_index for event in seen], [0, 2, 4])
            self.assertEqual({event.source for event in seen}, {"keyboard"})
            self.assertEqual({event.frame_sequence for event in seen}, {selection.frame_sequence})
            self.assertEqual((selection.node, selection.related_node, selection.query), (palette, export, ""))
            self.assertEqual((first.node, first.related_node, first.query), (export, palette, None))
            self.assertEqual((first.legacy.type, selection.legacy.type), (1, 2))
            self.assertEqual(legacy, [])
            self.assertEqual(app.dispatch(), 0)
            palette.disabled()
            app.step()
            app.queue_key("down", "enter")
            app.step()
            self.assertEqual(app.dispatch(), 0)
        self.assertEqual(first.handle, second.handle)
        with self.assertRaises(FrozenInstanceError):
            first.related_handle = (0, 0)

    def test_optional_handlers_and_manual_drain(self):
        legacy, seen = [], []
        status = cui.input("status", "Ready")
        export = cui.item("export", "Résumé export").on_click(legacy.append)
        palette = (cui.command("actions").children(cui.item("open", "Open"), export)
                   .on_change(legacy.append).on_command_change(seen.append))
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(palette, status))
            app.step()
            filter_palette(app, palette, "  résumé ")
            click_bounds(app, palette.item_bounds(export))
            self.assertEqual(app.dispatch(), 3)
            self.assertEqual([event.reason for event in seen], ["selection", "query"])
            self.assertEqual([event.query for event in seen], ["  résumé "] * 2)
            self.assertTrue(all(event.source == "programmatic" and event.event_index is None
                                for event in seen))
            self.assertEqual([(event.type, event.node) for event in legacy], [("click", export)])

            class Activate:
                def __bool__(self):
                    return False

                def __call__(_handler, event):
                    seen.append(event)
                    status.label("Exported")
                    palette.on_command_activate(None)

            palette.on_command_change(None).on_command_activate(Activate())
            filter_palette(app, palette, "résumé")
            click_bounds(app, palette.item_bounds(export))
            click_bounds(app, palette.item_bounds(export))
            self.assertEqual(app.dispatch(), 3)
            self.assertEqual([event.type for event in legacy], ["click", "change", "click"])
            picked = seen[-1]
            self.assertEqual((picked.reason, picked.source, picked.event_index), ("activate", "pointer", 1))
            self.assertIs(picked.node, export)
            self.assertEqual(status.current_text(), "Exported")

            palette.on_command_activate(seen.append)
            click_bounds(app, palette.item_bounds(export))
            ordinary, = app.poll_events()
            self.assertIs(type(ordinary), cui.Event)
            click_bounds(app, palette.item_bounds(export))
            typed, = app.poll_interaction_notifications_v1()
            self.assertEqual((typed.reason, typed.handle), ("activate", picked.handle))
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(len(seen), 3)

    def test_enabling_mid_drain_preserves_order_with_menu_and_submit(self):
        calls = []
        csv = cui.item("csv", "CSV")
        menu = cui.menu("formats", "Formats").children(csv).on_menu_command(calls.append)
        field = cui.input("note", "Audit").on_submit(calls.append)
        grid = cui.button("Grid").on_click(calls.append)
        layout = cui.button_group("layout").children(grid).selection("single").on_change(calls.append)
        export = cui.item("export", "Export").on_click(calls.append)
        palette = (cui.command("actions").children(cui.item("open", "Open"), export)
                   .on_change(calls.append))
        configure = cui.button("Enable").on_click(
            lambda _: palette.on_command_change(calls.append).on_command_activate(calls.append))
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().gap(8).children(configure, palette, menu, layout, field))
            app.step()
            click(app, configure)
            filter_palette(app, palette, "export")
            click_bounds(app, palette.item_bounds(export))
            self.assertEqual(app.dispatch(), 4)
            self.assertEqual([event.type for event in calls], ["change", "change", "click"])
            calls.clear()

            click(app, menu)
            click(app, csv)
            click(app, grid)
            filter_palette(app, palette, "Export")
            click_bounds(app, palette.item_bounds(export))
            click(app, field)
            app.queue_key("down", "enter")
            app.step()
            self.assertEqual(app.dispatch(), 6)
            self.assertEqual([type(event) for event in calls], [
                cui.MenuCommandNotificationV1, cui.Event, cui.ButtonGroupChange,
                cui.CommandNotificationV1, cui.CommandNotificationV1, cui.InputSubmitNotificationV1,
            ])
            self.assertEqual(calls[2].selected_buttons, (grid,))
            self.assertEqual((calls[3].reason, calls[4].reason, calls[5].text),
                             ("query", "activate", "Audit"))

    def test_removed_origin_and_shutdown_release_handlers(self):
        events = []
        export = cui.item("export", "Export")
        palette = cui.command("actions").children(export)
        row = cui.item("recent", "Recent").children(palette)
        reports = cui.virtual_list("reports").children(row)
        remove = cui.button("Remove").on_click(lambda _: reports.remove_virtual_list_item(row))

        def remember(event):
            events.append(event)

        ref = weakref.ref(remember)
        palette.on_command_change(remember).on_command_activate(remember)
        del remember
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(remove, reports))
            reports.set_virtual_list_rows([(row, 180)])
            app.step()
            click_bounds(app, palette.item_bounds(export))
            self.assertEqual(app.dispatch(), 1)
            click(app, remove)
            click_bounds(app, palette.item_bounds(export))
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(len(events), 1)
            self.assertIsNone(ref())
            with self.assertRaisesRegex(RuntimeError, "disposed"):
                palette.on_command_activate(None)
        self.assertEqual(events[0].reason, "activate")

        with cui.App(width=640, height=480) as app:
            export = cui.item("second", "Export")
            palette = cui.command("another").children(export)

            def close(event):
                events.append(event)
                app.close()

            ref = weakref.ref(close)
            palette.on_command_activate(close)
            del close
            app.mount(cui.column().children(palette))
            app.step()
            click_bounds(app, palette.item_bounds(export))
            click_bounds(app, palette.item_bounds(export))
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(len(events), 2)
            self.assertIsNone(ref())

    def test_old_provider_rejects_opt_in_before_mount_or_mutation(self):
        path = os.environ.get("CUI_COMMAND_CALLBACKS_OLD_LIBRARY") or None
        legacy = []

        def reject(_):
            self.fail("unsupported handler reached")

        export = cui.item("export", "Export").on_click(legacy.append)
        palette = (cui.command("actions").children(cui.item("open", "Open"), export)
                   .on_change(legacy.append).on_command_activate(reject).on_command_change(reject))
        tree = cui.column().children(palette)
        with cui.App(library=path, width=640, height=480) as app:
            poll, categories = app._value_notification_api_v1()
            if path:
                self.assertFalse(categories & cui._COMMAND_CATEGORY)
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, categories & ~cui._COMMAND_CATEGORY)):
                self.assertFalse(app.supports_command_notifications())
                with self.assertRaisesRegex(cui.BridgeError, "Command notifications unavailable"):
                    app.mount(tree)
                self.assertIsNone(tree._handle)
                self.assertEqual(app._by_handle, {})
                palette.on_command_change(None).on_command_activate(None)
                app.mount(tree)
                app.step()
                filter_palette(app, palette, "export")
                click_bounds(app, palette.item_bounds(export))
                for register in (palette.on_command_change, palette.on_command_activate):
                    with self.assertRaisesRegex(cui.BridgeError, "Command notifications unavailable"):
                        register(reject)
                self.assertEqual(app.dispatch(), 3)
        self.assertEqual([event.type for event in legacy], ["change", "change", "click"])

    def test_command_and_menu_keep_the_ordinary_text_capacity(self):
        with self.assertRaisesRegex(TypeError, "require Command"):
            cui.item("export").on_command_activate(None)
        with self.assertRaisesRegex(TypeError, "callable or None"):
            cui.command("actions").on_command_change(1)
        with cui.App() as app:
            menu = cui.menu("menu").on_menu_command(lambda _: None)
            palette = cui.command("actions").on_command_activate(lambda _: None)
            app.mount(cui.column().children(menu, palette))
            calls = []

            def capacity(_app, _size, mask, _raw, _buffer, size, required):
                calls.append((mask, size))
                C.cast(required, C.POINTER(C.c_uint32)).contents.value = 8193
                return 5

            mask = cui._MENU_COMMAND_CATEGORY | cui._COMMAND_CATEGORY
            with patch.object(app, "_value_notification_api_v1", return_value=(capacity, mask)):
                with self.assertRaises(cui.BridgeError) as error:
                    app.dispatch()
            self.assertEqual(error.exception.code, 5)
            self.assertEqual(calls, [(mask, 4097)])


if __name__ == "__main__":
    unittest.main()
