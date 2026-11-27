"""Headless compatibility and ordered selection tests for retained ButtonGroup."""
import unittest

from cui_bridge import (
    App, BridgeError, ButtonGroupChange, Event, button, button_group, column, input, label,
)


def click(app, node):
    x, y, width, height = app.bounds(node)
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + width / 2, y + height / 2)


class ButtonGroupTests(unittest.TestCase):
    def test_optional_provider(self):
        with App() as app:
            self.assertTrue(app.supports_button_groups())
            self.assertTrue(app.supports_button_group_selection())
            group = button_group("group")
            root = column().children(group)
            configure = app._api.configure_button_group
            app._api.configure_button_group = None
            with self.assertRaisesRegex(RuntimeError, "requires a compatible bridge"):
                app.mount(root)
            self.assertIsNone(root._handle)
            app._api.configure_button_group = configure

            app._api.poll_button_group = None
            self.assertFalse(app.supports_button_group_selection())
            first, second = button("First"), button("Second")
            group.children(first, second).selection("single", first)
            with self.assertRaisesRegex(RuntimeError, "selection requires"):
                app.mount(root)
            self.assertIsNone(root._handle)
            action_clicks = []
            first.on_click(action_clicks.append)
            group.selection("action")
            app.mount(root)
            app.step()
            left, top, _, _ = app.bounds(first)
            next_left, next_top, _, _ = app.bounds(second)
            self.assertGreater(next_left, left)
            self.assertEqual(next_top, top)
            group.orientation("vertical").focus_treatment("outer-ring")
            app.step()
            next_left, next_top, _, _ = app.bounds(second)
            self.assertEqual(next_left, left)
            self.assertGreater(next_top, top)
            click(app, first)
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(type(action_clicks[0]), Event)
            with self.assertRaisesRegex(RuntimeError, "selection requires"):
                group.selection("single")
            self.assertEqual(group.current_selection(), ("action", ()))

    def test_preflight_and_atomic_live_config(self):
        first, second = button("First"), button("Second").focus_treatment("variant")
        group = button_group("group").children(first, second).selection("multiple", second, first)
        self.assertEqual(group.current_selection(), ("multiple", (first, second)))
        with self.assertRaises(TypeError):
            group.children(label("Invalid child"))
        with self.assertRaises(ValueError):
            group.children(*[button(str(i)) for i in range(256)])
        root = column().children(group)
        with App() as app:
            with self.assertRaisesRegex(ValueError, "focus treatment on its ButtonGroup"):
                app.mount(root)
            self.assertIsNone(root._handle)
            second.focus_treatment("legacy")
            app.mount(root)
            self.assertEqual(group.current_selection(), ("multiple", (first, second)))
            for mode, children in (("single", (first, second)), ("action", (first,)),
                                   ("multiple", (second, second)), ("multiple", (button("Other"),))):
                with self.assertRaises(ValueError):
                    group.selection(mode, *children)
                self.assertEqual(group.current_selection(), ("multiple", (first, second)))
            group.selection("single", second)
            self.assertEqual(group.current_selection(), ("single", (second,)))
            self.assertEqual(list(app.poll_events()), [])
        with self.assertRaises(RuntimeError):
            group.current_selection()

    def test_multiplicity_snapshot_and_dispatch(self):
        first, second, other = button("First"), button("Second"), button("Other")
        group = button_group("group").children(first, second).selection("multiple")
        observed = []
        for node in (first, second, other):
            node.on_click(observed.append)
        group.on_change(observed.append)
        with App() as app:
            app.mount(column().gap(12).children(group, other))
            app.step()
            for node in (second, first, other, second):
                click(app, node)
            app.step()
            self.assertEqual(observed, [])
            self.assertEqual(group.current_selection(), ("multiple", (first,)))
            group.selection("action")
            self.assertEqual(app.dispatch(), 7)
            self.assertEqual([(event.type, event.node) for event in observed],
                             [("click", second), ("change", group), ("click", first),
                              ("change", group), ("click", second), ("change", group),
                              ("click", other)])
            self.assertEqual(app.dispatch(), 0)
        changes = [event for event in observed if isinstance(event, ButtonGroupChange)]
        self.assertEqual([event.selected_buttons for event in changes], [(second,), (first, second), (first,)])
        self.assertEqual([event.activated_button for event in changes], [second, first, second])
        self.assertEqual([event.mode for event in changes], ["multiple"] * 3)
        self.assertEqual([event.source for event in changes], ["pointer"] * 3)
        self.assertTrue(all(event.event_index is not None and event.frame_sequence > 0 for event in changes))
        self.assertLess(changes[0].event_index, changes[1].event_index)
        self.assertLess(changes[1].event_index, changes[2].event_index)
        self.assertEqual(changes[0].selected_handles, (changes[0].activated_handle,))
        self.assertEqual(changes[1].selected_handles, (changes[1].activated_handle, changes[0].activated_handle))

    def test_manual_poll_and_keyboard(self):
        first, second = button("First"), button("Second")
        group = button_group("group").children(first, second)
        with App() as app:
            app.mount(column().children(group))
            app.step()
            group.selection("single")
            for key in ("tab", "space"):
                for phase in ("down", "up"):
                    app.queue_key(phase, key)
            app.step()
            fired = []
            group.on_change(fired.append)
            child_click, change = app.poll_events()
            self.assertEqual(child_click.node, first)
            self.assertEqual(change.selected_buttons, (first,))
            self.assertEqual(change.source, "keyboard")
            self.assertEqual(change.selected_handle, change.selected_handles[0])
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(fired, [])
            click(app, first)
            app.step()
            self.assertEqual([event.type for event in app.poll_events()], ["click"])
            click(app, second)
            app.step()
            notifications = list(app.poll_notifications_v1())
            self.assertEqual(len(notifications), 2)
            self.assertEqual(notifications[1].legacy.value, 1)
            self.assertEqual(notifications[1].node, group)
            self.assertEqual(app.dispatch(), 0)

    def test_disabled_and_capacity(self):
        first, second = button("First"), button("Second").disabled()
        group = button_group("group").children(first, second).selection("single")
        other = button("Other")
        with App(max_events=2) as app:
            app.mount(column().gap(12).children(group.disabled(), other))
            app.step()
            click(app, first)
            app.step()
            self.assertEqual(app.dispatch(), 0)
            group.disabled(False)
            app.step()
            click(app, second)
            app.step()
            self.assertEqual(app.dispatch(), 0)
            click(app, other)
            app.step()
            click(app, first)
            with self.assertRaises(BridgeError) as failure:
                app.step()
            self.assertEqual(failure.exception.code, 5)
            self.assertEqual(group.current_selection(), ("single", ()))
            self.assertEqual([event.node for event in app.poll_events()], [other])
            click(app, first)
            app.step()
            self.assertEqual([event.node for event in app.poll_events()], [first, group])
            self.assertEqual(group.current_selection(), ("single", (first,)))

    def test_ordinary_text_snapshot_and_callback_error(self):
        first, second = button("First"), button("Second")
        group = button_group("group").children(first, second).selection("single")
        field = input("filter")
        with App() as app:
            def changed(_):
                raise LookupError("dispatch error")

            app.mount(column().gap(12).children(group.on_change(changed), field))
            app.step()
            click(app, first)
            app.step()
            click(app, field)
            app.queue_text("é")
            app.step()
            with self.assertRaisesRegex(LookupError, "dispatch error"):
                app.dispatch()
            self.assertEqual(group.current_selection(), ("single", (first,)))
            edit, = app.poll_events()
            self.assertEqual(type(edit), Event)
            self.assertEqual((edit.type, edit.node, edit.text), ("change", field, "é"))

    def test_callback_mutation_and_close(self):
        first, second = button("First"), button("Second")
        group = button_group("group").children(first, second).selection("single")
        observed = []
        with App() as app:
            def changed(event):
                group.selection("single", second)
                observed.append((event.selected_buttons, group.current_selection()))
                app.close()

            app.mount(column().children(group.on_change(changed)))
            app.step()
            click(app, first)
            click(app, second)
            app.step()
            self.assertEqual(app.dispatch(), 2)
        self.assertEqual(observed, [((first,), ("single", (second,)))])


if __name__ == "__main__":
    unittest.main()
