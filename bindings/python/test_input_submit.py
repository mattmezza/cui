"""Retained input submission using the real bridge and its shared queue."""
import os
import unittest

import cui_bridge as c


def focus(app, node):
    x, y, _, h = app.bounds(node)
    app.queue_pointer("down", x + 10, y + h / 2)
    app.queue_pointer("up", x + 10, y + h / 2)
    app.step()


class InputSubmit(unittest.TestCase):
    def test_current_bridge_and_legacy_probe(self):
        with c.App() as app:
            legacy = bool(os.getenv("CUI_EXPECT_LEGACY_INPUT_SUBMIT"))
            self.assertEqual(app.supports_input_submit(), not legacy)
            calls = []
            field = c.input("query").on_submit(calls.append).on_change(calls.append)
            root = c.column().children(field)
            if not legacy:
                self.assertIn("input-submit", app.interaction_notification_categories_v1())
                return
            with self.assertRaisesRegex(RuntimeError, "Input submit notifications unavailable"):
                app.mount(root)
            field.capture_submit(False)
            app.mount(root)
            app.step()
            focus(app, field)
            app.queue_key("down", "enter")
            app.queue_text("Legacy")
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual([(event.type, event.text) for event in calls], [("change", "Legacy")])

    @unittest.skipIf(os.getenv("CUI_EXPECT_LEGACY_INPUT_SUBMIT"), "current provider required")
    def test_submit_order_and_original_change_and_click_shapes(self):
        for make_field in (c.input, c.input_group):
            with self.subTest(field=make_field.__name__), c.App() as app:
                calls = []
                field = make_field("query", "A").on_change(calls.append)
                button = c.button("grid").label("Grid").on_click(calls.append)
                group = c.button_group("layout").children(button).selection("multiple")
                group.on_change(calls.append)
                app.mount(c.column().children(field, group))
                app.step()
                focus(app, field)
                app.queue_key("down", "enter")
                app.step()
                self.assertEqual(app.dispatch(), 0)

                field.on_submit(calls.append)
                app.queue_key("down", "end")
                app.queue_key("down", "enter", 1)
                app.queue_key("down", "enter", 2, repeat=True)
                app.queue_text("é")
                app.queue_key("down", "enter", 2)
                app.queue_text("!")
                app.step()
                field.capture_submit(False).label("Later")
                focus(app, button)

                self.assertEqual(calls, [])
                self.assertEqual(app.dispatch(), 5)
                first, second, change, click, selected = calls
                self.assertIsInstance(first, c.InputSubmitNotificationV1)
                self.assertIsInstance(second, c.InputSubmitNotificationV1)
                self.assertEqual(
                    [(e.kind, e.node, e.text, e.source, e.event_index, e.modifiers) for e in calls[:2]],
                    [("input-submit", field, "A", "keyboard", 1, 1),
                     ("input-submit", field, "Aé", "keyboard", 4, 2)],
                )
                self.assertEqual(change.type, "change")
                self.assertEqual(change.text, "Aé!")
                self.assertEqual(first.frame_sequence, change.frame_sequence)
                self.assertEqual(second.frame_sequence, change.frame_sequence)
                self.assertEqual((click.type, click.node), ("click", button))
                self.assertIsInstance(selected, c.ButtonGroupChange)
                self.assertEqual(selected.selected_buttons, (button,))
                self.assertEqual(app.dispatch(), 0)
                self.assertEqual(list(app.poll_interaction_notifications_v1()), [])
                self.assertEqual((first.text, second.text), ("A", "Aé"))

    @unittest.skipIf(os.getenv("CUI_EXPECT_LEGACY_INPUT_SUBMIT"), "current provider required")
    def test_manual_drain_empty_text_and_shutdown_in_dispatch(self):
        with c.App() as app:
            calls = []
            field = c.input("query").on_submit(calls.append)
            app.mount(c.column().children(field))
            app.step()
            focus(app, field)
            app.queue_key("down", "enter")
            app.step()
            notice, = app.poll_interaction_notifications_v1()
            self.assertEqual((notice.text, notice.kind, notice.source, notice.event_index),
                             ("", "input-submit", "keyboard", 0))
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(calls, [])

            def submit_and_close(event):
                calls.append(event)
                app.close()

            field.on_submit(submit_and_close)
            app.queue_key("down", "enter")
            app.queue_key("down", "enter")
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual([event.text for event in calls], [""])
            self.assertEqual(notice.text, "")

    @unittest.skipIf(os.getenv("CUI_EXPECT_LEGACY_INPUT_SUBMIT"), "current provider required")
    def test_preflight_and_arguments(self):
        with c.App() as app:
            with self.assertRaises(TypeError):
                c.textarea("notes").capture_submit()
            with self.assertRaises(TypeError):
                c.input("title").capture_submit(1)
            with self.assertRaises(TypeError):
                c.input("title").on_submit(None)
            field = c.input("title").capture_submit()
            section = c.item("page").children(c.item("group").children(field))
            root = c.column().children(c.settings("prefs").children(section))
            with self.assertRaisesRegex(ValueError, "built-in Settings"):
                app.mount(root)
            app.mount(c.column().children(c.input("other")))
            app.step()


if __name__ == "__main__":
    unittest.main()
