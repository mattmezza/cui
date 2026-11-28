"""Exercise opt-in Menu handlers on the real retained bridge queue."""
import ctypes as C
from dataclasses import FrozenInstanceError
import gc
import os
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, click_bounds


def command(app, menu):
    click(app, menu)
    app.queue_key("down", "enter")
    app.queue_key("up", "enter")
    app.step()


class MenuCallbacks(unittest.TestCase):
    def test_menu_repeat_manual_polls_and_silent_state_changes(self):
        notices, legacy = [], []
        item = cui.item("csv", "CSV")
        menu = (cui.menu("export", "Export").children(item)
                .on_change(legacy.append).on_menu_command(notices.append))
        with cui.App() as app:
            app.mount(cui.column().children(menu))
            app.step()
            menu.select(item)
            app.step()
            self.assertEqual(app.dispatch(), 0)
            menu.disabled()
            app.step()
            click(app, menu)
            self.assertEqual(app.dispatch(), 0)
            menu.disabled(False)
            app.step()

            command(app, menu)
            command(app, menu)
            self.assertEqual(notices + legacy, [])
            self.assertEqual(app.dispatch(), 2)
            first, second = notices
            self.assertLess(first.frame_sequence, second.frame_sequence)
            for event in notices:
                self.assertIsInstance(event, cui.MenuCommandNotificationV1)
                self.assertEqual((event.node, event.command_node), (menu, item))
                self.assertEqual((event.source, event.event_index), ("keyboard", 0))
                self.assertEqual((event.legacy.type, event.legacy.selected_handle),
                                 (2, event.command_handle))
            self.assertEqual(legacy, [])
            with self.assertRaises(FrozenInstanceError):
                first.command_handle = (0, 0)

            command(app, menu)
            ordinary, = app.poll_events()
            self.assertIs(type(ordinary), cui.Event)
            self.assertEqual((ordinary.type, ordinary.selected_handle), ("change", first.command_handle))
            command(app, menu)
            typed, = app.poll_menu_command_notifications_v1()
            self.assertIsInstance(typed, cui.MenuCommandNotificationV1)
            self.assertEqual(typed.command_handle, first.command_handle)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(len(notices), 2)
            self.assertEqual(legacy, [])
        self.assertEqual(first.command_handle, second.command_handle)
        self.assertIsNone(menu._menu_command_callback)

    def test_dropdown_click_and_pointer_command_are_independent(self):
        calls = []
        pdf, csv = cui.item("pdf", "PDF"), cui.item("csv", "CSV")
        dropdown = (cui.dropdown_button("export", "Export PDF").children(pdf, csv)
                    .on_click(calls.append).on_menu_command(calls.append))
        with cui.App() as app:
            app.mount(cui.column().children(dropdown))
            app.step()
            click_bounds(app, app.dropdown_bounds(dropdown, "action"))
            click_bounds(app, app.dropdown_bounds(dropdown, "menu"))
            click(app, csv)
            self.assertEqual(calls, [])
            self.assertEqual(app.dispatch(), 2)
            main, picked = calls
            self.assertIs(type(main), cui.Event)
            self.assertEqual((main.type, main.node), ("click", dropdown))
            self.assertIsInstance(picked, cui.MenuCommandNotificationV1)
            self.assertEqual((picked.command_node, picked.source, picked.event_index), (csv, "pointer", 1))
            self.assertLess(main.frame_sequence, picked.frame_sequence)

    def test_callback_changes_and_category_negotiation(self):
        states = []
        item = cui.item("csv", "CSV")
        menu = cui.menu("export", "Export").children(item).on_change(
            lambda event: states.append(event.type))
        field = cui.input("status", "Ready")

        class HandleCommand:
            def __bool__(self):
                return False

            def __call__(_handler, event):
                states.append(event.kind)
                self.assertIs(event.command_node, item)
                field.label("CSV")
                menu.on_menu_command(None)

        setup = cui.button("Enable typed commands").on_click(
            lambda _event: menu.on_menu_command(HandleCommand()))
        with cui.App() as app:
            app.mount(cui.column().children(setup, menu, field))
            app.step()
            click(app, setup)
            command(app, menu)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual(states, ["change"])
            self.assertEqual(field.current_text(), "Ready")

            command(app, menu)
            command(app, menu)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual(states, ["change", "menu-command", "change"])
            self.assertEqual(field.current_text(), "CSV")

    def test_coexists_with_group_submit_and_dialog_dispatch(self):
        calls = []
        entry = cui.item("csv", "CSV")
        menu = cui.menu("export", "Export").children(entry).on_menu_command(calls.append)
        field = cui.input("title", "Report").on_submit(calls.append)
        option = cui.button("Grid").on_click(calls.append)
        group = cui.button_group("layout").children(option).selection("single").on_change(calls.append)
        confirm = cui.button("Confirm").dialog_action("confirm").on_dialog_action(calls.append)
        dialog = (cui.dialog("publish", "Publish?").dialog_options(centered=True)
                  .children(cui.dialog_slot("footer", "footer").children(confirm))
                  .on_close_notification(calls.append))
        with cui.App() as app:
            app.mount(cui.column().gap(8).children(menu, field, group, dialog))
            app.step()
            command(app, menu)
            click(app, field)
            app.queue_key("down", "enter")
            app.queue_key("up", "enter")
            app.step()
            click(app, option)
            dialog.open()
            app.step()
            click(app, confirm)
            self.assertEqual(app.dispatch(), 6)
            self.assertEqual([type(event) for event in calls], [
                cui.MenuCommandNotificationV1, cui.InputSubmitNotificationV1, cui.Event,
                cui.ButtonGroupChange, cui.DialogActionNotificationV1, cui.SurfaceCloseNotificationV1,
            ])
            self.assertEqual((calls[0].command_node, calls[1].text, calls[3].selected_buttons),
                             (entry, "Report", (option,)))
            self.assertEqual(app.dispatch(), 0)

    def test_close_with_pending_records_releases_the_handler(self):
        calls = []
        menu = cui.menu("export", "Export").children(cui.item("csv", "CSV"))
        with cui.App() as app:
            def callback(event):
                calls.append(event)
                app.close()

            ref = weakref.ref(callback)
            menu.on_menu_command(callback)
            del callback
            app.mount(cui.column().children(menu))
            app.step()
            command(app, menu)
            command(app, menu)
            self.assertEqual(app.dispatch(), 1)
            self.assertIsNone(app._ptr)
            with self.assertRaisesRegex(RuntimeError, "disposed"):
                menu.on_menu_command(None)
        gc.collect()
        self.assertIsNone(ref())
        self.assertEqual(len(calls), 1)

    def test_remove_origin_drops_queued_commands_and_releases_the_handler(self):
        calls = []

        def remember(event):
            calls.append(event)

        ref = weakref.ref(remember)
        csv = cui.item("csv", "CSV")
        menu = cui.menu("export", "Export").children(csv).on_menu_command(remember)
        del remember
        row = cui.item("report", "Quarterly report").children(menu)
        reports = cui.virtual_list("reports").children(row)
        remove = cui.button("Remove report").on_click(
            lambda _event: reports.remove_virtual_list_item(row))
        with cui.App() as app:
            app.mount(cui.column().children(remove, reports))
            reports.set_virtual_list_rows([(row, 96)])
            app.step()
            command(app, menu)
            self.assertEqual(app.dispatch(), 1)
            first, = calls
            historical_item = first.command_handle
            self.assertIs(first.command_node, csv)

            click(app, remove)
            command(app, menu)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(calls, [first])
            self.assertEqual(first.command_handle, historical_item)
            self.assertIsNone(ref())
            with self.assertRaisesRegex(RuntimeError, "disposed"):
                menu.on_menu_command(None)

    def test_older_provider_rejects_opt_in_without_touching_mount_or_queue(self):
        library = os.environ.get("CUI_MENU_COMMAND_OLD_LIBRARY") or None
        legacy = []
        item = cui.item("csv", "CSV")
        menu = (cui.menu("export", "Export").children(item).on_change(legacy.append)
                .on_menu_command(lambda _: self.fail("unsupported callback")))
        tree = cui.column().children(menu)
        with cui.App(library=library) as app:
            poll, categories = app._value_notification_api_v1()
            if library:
                self.assertFalse(categories & cui._MENU_COMMAND_CATEGORY)
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, categories & ~cui._MENU_COMMAND_CATEGORY)):
                self.assertFalse(app.supports_menu_command_notifications())
                with self.assertRaisesRegex(cui.BridgeError, "Menu command notifications unavailable"):
                    app.mount(tree)
                self.assertIsNone(tree._handle)
                self.assertIsNone(menu._handle)
                self.assertEqual(app._by_handle, {})
                menu.on_menu_command(None)
                app.mount(tree)
                app.step()
                command(app, menu)
                with self.assertRaisesRegex(cui.BridgeError, "Menu command notifications unavailable"):
                    menu.on_menu_command(lambda _: self.fail("unsupported callback"))
                self.assertEqual(app.dispatch(), 1)
                self.assertIsNone(menu._menu_command_callback)
                self.assertEqual(len(legacy), 1)
                self.assertEqual(legacy[0].selected_handle, (item._handle.slot, item._handle.generation))

    def test_menu_only_keeps_the_ordinary_text_capacity(self):
        with self.assertRaisesRegex(TypeError, "requires Menu or DropdownButton"):
            cui.button("Save").on_menu_command(None)
        with self.assertRaisesRegex(TypeError, "requires a callable"):
            cui.menu("export").on_menu_command(2)

        with cui.App() as app:
            menu = cui.menu("export", "Export").on_menu_command(lambda _: None)
            app.mount(cui.column().children(menu))
            calls = []

            def capacity(_app, _size, mask, _raw, _buffer, size, required):
                calls.append((mask, size))
                C.cast(required, C.POINTER(C.c_uint32)).contents.value = 8193
                return 5

            with patch.object(app, "_value_notification_api_v1",
                              return_value=(capacity, cui._MENU_COMMAND_CATEGORY)):
                with self.assertRaises(cui.BridgeError) as error:
                    app.dispatch()
            self.assertEqual(error.exception.code, 5)
            self.assertEqual(calls, [(cui._MENU_COMMAND_CATEGORY, 4097)])


if __name__ == "__main__":
    unittest.main()
