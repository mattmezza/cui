"""Exercise applied text callbacks through real retained UI input."""
import ctypes as C
from dataclasses import FrozenInstanceError
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, queue_click


def focus(app, field):
    x, y, _, _ = app.bounds(field)
    app.queue_pointer("down", x + 6, y + 6)
    app.queue_pointer("up", x + 6, y + 6)
    app.step()


def edit(app, *parts):
    for part in parts:
        app.queue_text(part)
    app.step()


class TextCallbacks(unittest.TestCase):
    def test_four_producers_copy_original_utf8_and_only_dispatch_once(self):
        for make_field in (cui.input, cui.textarea, cui.editor, cui.input_group):
            with self.subTest(field=make_field.__name__), cui.App() as app:
                seen = []
                field = make_field("document").on_text_change(seen.append).on_change(self.fail)
                app.mount(cui.column().children(field))
                app.step()
                focus(app, field)
                edit(app, "café", " Ω")
                self.assertEqual(field.current_text(), "café Ω")
                field.label("A later programmatic write")
                app.step()
                self.assertEqual(seen, [])
                self.assertEqual(app.dispatch(), 1)
                self.assertEqual(app.dispatch(), 0)
                notice, = seen
                self.assertIs(type(notice), cui.TextChangeNotificationV1)
                self.assertIs(notice.node, field)
                self.assertEqual(notice.node_kind, cui._KIND[field.kind])
                self.assertEqual((notice.text, notice.legacy.text), ("café Ω", "café Ω"))
                self.assertTrue(notice.has_frame)
                with self.assertRaises(FrozenInstanceError):
                    notice.text = ""
                field.disabled()
                app.step()
                edit(app, "ignored")
                self.assertEqual(app.dispatch(), 0)
            self.assertEqual(notice.text, "café Ω")

    def test_shared_fifo_with_submit_addon_scalar_boolean_and_group(self):
        seen = []
        addon = cui.item("save", "Save").step_status(1).on_click(seen.append)
        query = cui.input_group("query", "A").children(addon)
        query.on_submit(seen.append).on_text_change(seen.append).on_change(self.fail)
        amount = cui.number_input("amount").on_scalar_change(seen.append)
        flag = cui.checkbox("flag", "Flag").on_boolean_change(seen.append)
        button = cui.button("grid").label("Grid").on_click(seen.append)
        group = cui.button_group("layout").children(button).selection("single").on_change(seen.append)
        with cui.App(width=640, height=520) as app:
            app.mount(cui.column().children(query, amount, flag, group))
            app.step()
            focus(app, query)
            app.queue_key("down", "end")
            app.queue_key("down", "enter")
            app.queue_text("é")
            app.queue_key("down", "enter")
            app.queue_text("!")
            queue_click(app, app.bounds(addon))
            app.step()

            click(app, amount)
            app.queue_key("down", "up")
            app.step()
            click(app, flag)
            click(app, button)
            self.assertEqual(app.dispatch(), 8)
            self.assertEqual(app.dispatch(), 0)
        self.assertEqual([event.node for event in seen],
                         [query, query, query, addon, amount, flag, button, group])
        self.assertEqual([type(event) for event in seen],
                         [cui.InputSubmitNotificationV1, cui.InputSubmitNotificationV1,
                          cui.TextChangeNotificationV1, cui.Event,
                          cui.ScalarChangeNotificationV1, cui.BooleanChangeNotificationV1,
                          cui.Event, cui.ButtonGroupChange])
        self.assertEqual([event.text for event in seen[:3]], ["A", "Aé", "Aé!"])
        self.assertEqual(len({event.frame_sequence for event in seen[:4]}), 1)

    def test_clear_mid_drain_manual_consumption_and_readonly(self):
        seen = []
        field = cui.input("title").on_change(seen.append)
        status = cui.label("Waiting")

        def observe(event):
            status.label(event.text)
            field.on_text_change(None)
            seen.append(event)

        with cui.App() as app:
            app.mount(cui.column().children(field, status))
            self.assertTrue(app.supports_text_change_callbacks())
            field.on_text_change(observe)
            app.step()
            focus(app, field)
            edit(app, "A")
            edit(app, "B")
            self.assertEqual(app.dispatch(), 2)
            self.assertIs(type(seen[0]), cui.TextChangeNotificationV1)
            self.assertIs(type(seen[1]), cui.Event)
            self.assertEqual([event.text for event in seen], ["A", "AB"])
            self.assertEqual(status._text, "A")

            edit(app, "C")
            with patch.object(app, "_value_notification_api_v1", side_effect=AssertionError):
                self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[-1]), cui.Event)

            field.on_text_change(self.fail)
            app.queue_key("down", "a", 2)
            app.queue_key("down", "backspace")
            app.step()
            record, = app.poll_value_notifications_v1()
            self.assertIs(record.node, field)
            self.assertEqual(record.text, "")
            self.assertEqual(app.dispatch(), 0)

            field.input_layout(readonly=True)
            app.step()
            edit(app, "readonly")
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(field.current_text(), "")

    def test_settings_reset_and_inactive_page_preserve_original_records(self):
        seen = []
        name = cui.input("name", "Élodie").detail("Name").on_text_change(seen.append)
        general = cui.item("general", "General").children(cui.item("profile", "Profile").children(name))
        advanced = cui.item("advanced", "Advanced").children(
            cui.item("defaults", "Defaults").children(cui.input("other", "Other")))
        settings = cui.settings("settings").visual_size(600, 400).children(general, advanced)
        with cui.App(width=680, height=480) as app:
            app.mount(cui.column().children(settings))
            app.step()
            queue_click(app, settings.settings_field_bounds(name))
            app.step()
            app.queue_key("down", "end")
            edit(app, " A")
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(seen[0].text, "Élodie A")
            self.assertTrue(seen[0].has_frame)

            name.label("Later")
            self.assertEqual(app.dispatch(), 0)
            settings.settings_reset(general)
            settings.settings_reset(general)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([(record.text, record.has_frame, record.frame_sequence)
                              for record in seen[1:]], [("Élodie", False, 0)] * 2)

            settings.settings_select(advanced)
            app.step()
            app.dispatch()
            edit(app, "hidden")
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(name.current_text(), "Élodie")

    def test_unavailable_category_and_registration_during_a_drain(self):
        seen = []
        field = cui.input("title").on_change(seen.append)
        enable = cui.button("enable").label("Show preview")
        enable.on_click(lambda _event: field.on_text_change(seen.append))
        root = cui.column().children(enable, field)
        with cui.App() as app:
            field.on_text_change(self.fail)
            with patch.object(app._api, "lib", SimpleNamespace()):
                self.assertFalse(app.supports_text_change_callbacks())
                with self.assertRaisesRegex(cui.BridgeError, "V1 value notification symbols unavailable"):
                    app.mount(root)
                self.assertIsNone(field._app)
            field.on_text_change(None)
            app.mount(root)
            app.step()
            click(app, enable)
            focus(app, field)
            edit(app, "A")
            self.assertEqual(app.dispatch(), 2)
            self.assertIs(type(seen[0]), cui.Event)
            edit(app, "B")
            poll, categories = app._value_notification_api_v1()
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, categories & ~cui._TEXT_CHANGE_CATEGORY)):
                self.assertFalse(app.supports_text_change_callbacks())
                with self.assertRaisesRegex(cui.BridgeError, "Text change notifications unavailable"):
                    field.on_text_change(self.fail)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[1]), cui.TextChangeNotificationV1)
            self.assertEqual([event.text for event in seen], ["A", "AB"])
        for unsupported in (cui.combobox("search"), cui.number_input("count"), cui.otp_input("code")):
            with self.subTest(kind=unsupported.kind), self.assertRaises(TypeError):
                unsupported.on_text_change(self.fail)

    def test_exact_byte_bound_capacity_retry_and_bad_wire(self):
        seen = []
        field = cui.input("title").on_text_change(seen.append)
        with cui.App() as app:
            app.mount(cui.column().children(field))
            app.step()
            focus(app, field)
            maximum = "é" * 2048
            edit(app, maximum)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(seen[0].text, maximum)

            field.label("")
            edit(app, "abc")
            poll, categories = app._value_notification_api_v1()
            calls = []

            def insufficient(_app, _size, mask, _out, _buffer, capacity, required):
                calls.append((mask, capacity))
                C.cast(required, C.POINTER(C.c_uint32)).contents.value = 8193
                return 5

            with patch.object(app, "_value_notification_api_v1", return_value=(insufficient, categories)):
                with self.assertRaises(cui.BridgeError) as error:
                    app.dispatch()
                self.assertEqual(error.exception.code, 5)
            self.assertEqual(calls, [(cui._TEXT_CHANGE_CATEGORY, 4097)])
            record, = app.poll_value_notifications_v1()
            self.assertEqual(record.text, "abc")

            for bad_utf8 in (False, True):
                edit(app, "d")

                def corrupt(*args):
                    status = poll(*args)
                    if status == 0:
                        if bad_utf8:
                            args[4][0] = b"\xff"
                        else:
                            C.cast(args[3], C.POINTER(cui._NotificationV1)).contents.node_kind = cui._KIND["editor"]
                    return status

                with patch.object(app, "_value_notification_api_v1", return_value=(corrupt, categories)):
                    with self.assertRaisesRegex(cui.BridgeError, "invalid V1 (text payload|value notification UTF-8)"):
                        app.dispatch()
                self.assertEqual(app.dispatch(), 0)
            self.assertEqual(len(seen), 1)

    def test_removal_and_shutdown_release_handlers_and_keep_delivered_copy(self):
        seen = []
        removed = cui.input("removed")
        entry = cui.item("entry", "Entry").children(removed)
        listing = cui.virtual_list("list").children(entry)
        closed = cui.input("close")
        app = cui.App(width=640, height=520)

        class Capture:
            def __call__(self, notice):
                seen.append(notice)
                app.close()

        def attach(field):
            handler = Capture()
            field.on_text_change(handler)
            return weakref.ref(handler)

        removed_handler, closing_handler = attach(removed), attach(closed)
        with app:
            app.mount(cui.column().children(listing, closed))
            listing.set_virtual_list_rows([(entry, 72)])
            app.step()
            focus(app, removed)
            edit(app, "Never dispatched")
            listing.remove_virtual_list_item(entry)
            self.assertIsNone(removed_handler())
            self.assertEqual(app.dispatch(), 0)
            focus(app, closed)
            edit(app, "before close")
            edit(app, "another queued notification")
            self.assertEqual(app.dispatch(), 1)
            self.assertIsNone(closing_handler())
        self.assertEqual([notice.text for notice in seen], ["before close"])


if __name__ == "__main__":
    unittest.main()
