"""Exercise retained single-selection callbacks through CUI input."""
import ctypes as C
from dataclasses import FrozenInstanceError
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, click_bounds, queue_click


def make_choices(factory, key="choices"):
    first = cui.item(f"{key}-first", "First")
    second = cui.item(f"{key}-second", "Second")
    owner = factory(key).children(first, second).select(first)
    return owner, first, second


def choose(app, owner, item, index):
    if owner.kind == "select":
        click(app, owner)
    if owner.kind == "stepper":
        click_bounds(app, app.numeric_part_bounds(owner, index))
    else:
        click(app, item)


def handle(node):
    return node._handle.slot, node._handle.generation


class SelectionCallbacks(unittest.TestCase):
    def test_all_producers_keep_enqueue_time_handles_and_default_fallback(self):
        for factory in (cui.radio_group, cui.tabs, cui.select, cui.list_view, cui.stepper):
            with self.subTest(owner=factory.__name__), cui.App(width=800, height=600) as app:
                owner, first, second = make_choices(factory)
                seen = []
                owner.on_change(self.fail).on_selection_change(seen.append)
                app.mount(cui.column().children(owner))
                app.step()
                self.assertTrue(app.supports_selection_change_callbacks())
                self.assertEqual(app.dispatch(), 0)
                choose(app, owner, second, 2)
                self.assertIs(owner.selected(), second)
                owner.select(first)
                self.assertIs(owner.selected(), first)
                self.assertEqual(seen, [])
                self.assertEqual(app.dispatch(), 1)
                self.assertEqual(app.dispatch(), 0)
                notice, = seen
                self.assertIs(type(notice), cui.SelectionChangeNotificationV1)
                self.assertIs(notice.node, owner)
                self.assertIs(notice.selected_node, second)
                self.assertEqual(notice.node_kind, cui._KIND[owner.kind])
                self.assertEqual(notice.selected_handle, handle(second))
                self.assertEqual(notice.legacy.selected_handle, handle(second))
                self.assertEqual(notice.legacy.value, handle(second)[0])
                self.assertTrue(notice.has_frame)
                with self.assertRaises(FrozenInstanceError):
                    notice.selected_handle = (0, 0)
                if owner.kind == "select":
                    click(app, owner)
                owner.disabled()
                app.step()
                if owner.kind == "select":
                    click(app, owner)
                else:
                    choose(app, owner, second, 2)
                self.assertEqual(app.dispatch(), 0)
                owner.disabled(False)
                owner.on_selection_change(None).on_change(seen.append)
                app.step()
                choose(app, owner, second, 2)
                self.assertEqual(app.dispatch(), 1)
                ordinary = seen[-1]
                self.assertIs(type(ordinary), cui.Event)
                self.assertEqual(ordinary.selected_handle, notice.selected_handle)
            self.assertEqual(notice.selected_handle, ordinary.selected_handle)

    def test_select_net_zero_frame_stays_silent(self):
        owner, first, second = make_choices(cui.select)
        owner.on_selection_change(self.fail).on_change(self.fail)
        with cui.App(width=640, height=520) as app:
            app.mount(cui.column().children(owner))
            app.step()
            click(app, owner)
            queue_click(app, app.bounds(second))
            queue_click(app, app.bounds(first))
            app.step()
            self.assertIs(owner.selected(), first)
            self.assertEqual(app.dispatch(), 0)

    def test_radio_keyboard_selection_uses_the_same_applied_snapshot(self):
        seen = []
        owner, first, second = make_choices(cui.radio_group)
        owner.on_selection_change(seen.append)
        with cui.App() as app:
            app.mount(cui.column().children(owner))
            app.step()
            click(app, first)
            self.assertEqual(app.dispatch(), 0)
            app.queue_key("down", "down")
            app.step()
            self.assertIs(owner.selected(), second)
            self.assertEqual(app.dispatch(), 1)
            event, = seen
            self.assertIs(event.selected_node, second)
            self.assertEqual(event.selected_handle, handle(second))

    def test_selection_shares_fifo_with_text_submit_boolean_and_button_group(self):
        seen = []
        owner, first, second = make_choices(cui.list_view)
        owner.on_selection_change(seen.append).on_change(self.fail)
        title = cui.input("title").on_submit(seen.append).on_text_change(seen.append)
        flag = cui.checkbox("flag", "Flag").on_boolean_change(seen.append)
        button = cui.button("grid").label("Grid").on_click(seen.append)
        group = cui.button_group("layout").children(button).selection("single").on_change(seen.append)
        with cui.App(width=640, height=520) as app:
            app.mount(cui.column().children(owner, title, flag, group))
            app.step()
            click(app, first)
            click(app, title)
            app.queue_text("Draft")
            app.queue_key("down", "enter")
            app.step()
            click(app, second)
            click(app, second)
            click(app, flag)
            click(app, button)
            self.assertEqual(seen, [])
            self.assertEqual(app.dispatch(), 8)
            self.assertEqual(app.dispatch(), 0)
        self.assertEqual([type(event) for event in seen], [
            cui.SelectionChangeNotificationV1, cui.InputSubmitNotificationV1,
            cui.TextChangeNotificationV1, cui.SelectionChangeNotificationV1,
            cui.SelectionChangeNotificationV1, cui.BooleanChangeNotificationV1,
            cui.Event, cui.ButtonGroupChange,
        ])
        self.assertEqual([seen[i].selected_node for i in (0, 3, 4)], [first, second, second])
        self.assertEqual(seen[1].text, "Draft")
        self.assertEqual(seen[2].text, "Draft")
        self.assertLess(seen[3].frame_sequence, seen[4].frame_sequence)

    def test_handler_change_during_dispatch_and_manual_consumption(self):
        owner, first, second = make_choices(cui.list_view)
        seen = []
        status = cui.label("Waiting")

        def observe(event):
            seen.append(event)
            status.label("Selection applied")
            owner.select(first)
            owner.on_selection_change(None)

        enable = cui.button("enable").label("Enable handler")
        enable.on_click(lambda _event: owner.on_selection_change(seen.append))
        owner.on_selection_change(observe).on_change(seen.append)
        with cui.App() as app:
            app.mount(cui.column().children(owner, enable, status))
            app.step()
            click(app, second)
            click(app, second)
            self.assertEqual(app.dispatch(), 2)
            self.assertIs(type(seen[0]), cui.SelectionChangeNotificationV1)
            self.assertIs(type(seen[1]), cui.Event)
            self.assertIs(owner.selected(), first)
            self.assertEqual(status._text, "Selection applied")
            self.assertEqual(app.dispatch(), 0)
            click(app, second)
            with patch.object(app, "_value_notification_api_v1", side_effect=AssertionError):
                self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[-1]), cui.Event)

            click(app, enable)
            click(app, first)
            self.assertEqual(app.dispatch(), 2)
            self.assertIs(type(seen[-1]), cui.Event)
            click(app, second)
            manual, = app.poll_value_notifications_v1()
            self.assertIs(manual.selected_node, second)
            self.assertEqual(app.dispatch(), 0)
            click(app, first)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[-1]), cui.SelectionChangeNotificationV1)

    def test_selected_item_generation_survives_removal_and_reuse(self):
        seen = []
        owner, _, second = make_choices(cui.radio_group)
        owner.on_selection_change(seen.append)
        with cui.App() as app:
            app.mount(cui.column().children(owner))
            app.step()
            click(app, second)
            historical = handle(second)
            # Python has no generic per-node removal API. Mutate the real C
            # tree and mirror its handle map as the binding would on removal.
            app._api.check(app._api.node_remove(app._ptr, second._handle))
            app._by_handle.pop(historical)
            replacement = cui.item("replacement", "Replacement")
            raw = cui._Handle()
            app._api.check(app._api.node_create(
                app._ptr, owner._handle, cui._KIND["item"], b"replacement", C.byref(raw)))
            replacement._handle = raw
            self.assertEqual(raw.slot, historical[0])
            self.assertNotEqual(raw.generation, historical[1])
            app._by_handle[handle(replacement)] = replacement
            self.assertEqual(app.dispatch(), 1)
            notice, = seen
            self.assertEqual(notice.selected_handle, historical)
            self.assertIsNone(notice.selected_node)

    def test_provider_capability_and_handler_argument_checks(self):
        owner, _, second = make_choices(cui.radio_group)
        seen = []
        root = cui.column().children(owner.on_change(seen.append).on_selection_change(self.fail))
        with cui.App() as app:
            poll, categories = app._value_notification_api_v1()
            with patch.object(app._api, "lib", SimpleNamespace()):
                self.assertFalse(app.supports_selection_change_callbacks())
                with self.assertRaisesRegex(cui.BridgeError, "V1 value notification symbols unavailable"):
                    app.mount(root)
                self.assertIsNone(owner._app)
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, categories & ~cui._SELECTION_CHANGE_CATEGORY)):
                self.assertFalse(app.supports_selection_change_callbacks())
                with self.assertRaisesRegex(cui.BridgeError, "Selection change notifications unavailable"):
                    app.mount(root)
                owner.on_selection_change(None)
                app.mount(root)
                with self.assertRaisesRegex(cui.BridgeError, "Selection change notifications unavailable"):
                    owner.on_selection_change(self.fail)
                app.step()
                click(app, second)
                self.assertEqual(app.dispatch(), 1)
        self.assertIs(type(seen[0]), cui.Event)
        with self.assertRaisesRegex(RuntimeError, "disposed"):
            owner.on_selection_change(None)
        with self.assertRaises(TypeError):
            cui.select("choice").on_selection_change("handler")
        for factory in (cui.radio, cui.combobox, cui.tree, cui.carousel, cui.dropdown_button):
            with self.subTest(unsupported=factory.__name__), self.assertRaises(TypeError):
                factory("other").on_selection_change(self.fail)

    def test_bounded_dispatch_and_malformed_selection_metadata(self):
        owner, first, second = make_choices(cui.list_view)
        owner.on_selection_change(self.fail)
        with cui.App() as app:
            app.mount(cui.column().children(owner))
            app.step()
            click(app, second)
            poll, categories = app._value_notification_api_v1()
            reads = []

            def insufficient(_app, _size, mask, _out, _buffer, capacity, required):
                reads.append((mask, capacity))
                C.cast(required, C.POINTER(C.c_uint32)).contents.value = 8193
                return 5

            with patch.object(app, "_value_notification_api_v1", return_value=(insufficient, categories)):
                with self.assertRaises(cui.BridgeError) as error:
                    app.dispatch()
                self.assertEqual(error.exception.code, 5)
            self.assertEqual(reads, [(cui._SELECTION_CHANGE_CATEGORY, 4097)])
            record, = app.poll_value_notifications_v1()
            self.assertIs(record.selected_node, second)

            def wrong_owner(raw):
                raw.node_kind = cui._KIND["radio_group"]

            def wrong_slot(raw):
                raw.legacy.value += 1

            def incomplete_handle(raw):
                raw.payload.selected.generation = raw.legacy.selected.generation = 0

            for corrupt in (wrong_owner, wrong_slot, incomplete_handle):
                with self.subTest(corrupt=corrupt.__name__):
                    click(app, first)

                    def malformed(*args):
                        result = poll(*args)
                        if result == 0:
                            corrupt(C.cast(args[3], C.POINTER(cui._NotificationV1)).contents)
                        return result

                    with patch.object(app, "_value_notification_api_v1", return_value=(malformed, categories)):
                        with self.assertRaisesRegex(cui.BridgeError, "invalid V1 selection payload"):
                            app.dispatch()
                    self.assertEqual(app.dispatch(), 0)

    def test_subtree_removal_and_shutdown_release_callbacks(self):
        class Observe:
            def __call__(self, event):
                raise AssertionError("disposed callback delivered")

        owner, _, second = make_choices(cui.radio_group)
        removed = cui.item("removed", "Removed").children(owner)
        virtual = cui.virtual_list("virtual").children(removed)
        persistent, first_tab, next_tab = make_choices(cui.tabs, "persistent")
        seen = []
        with cui.App(width=640, height=520) as app:
            class CloseOnSelection:
                def __call__(self, notice):
                    seen.append(notice)
                    app.close()

            retained = Observe()
            weak_removed = weakref.ref(retained)
            owner.on_selection_change(retained)
            del retained
            closer = CloseOnSelection()
            weak_closed = weakref.ref(closer)
            persistent.on_selection_change(closer)
            del closer
            app.mount(cui.column().children(virtual, persistent))
            virtual.set_virtual_list_rows([(removed, 100)])
            app.step()
            click(app, second)
            self.assertIs(owner.selected(), second)
            virtual.remove_virtual_list_item(removed)
            self.assertIsNone(weak_removed())
            self.assertEqual(app.dispatch(), 0)
            app.step()
            click(app, next_tab)
            click(app, first_tab)
            self.assertIs(persistent.selected(), first_tab)
            self.assertEqual(app.dispatch(), 1)
        self.assertIsNone(weak_closed())
        self.assertEqual(len(seen), 1)
        self.assertIs(seen[0].selected_node, next_tab)


if __name__ == "__main__":
    unittest.main()
