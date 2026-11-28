"""Applied expansion snapshots and callback routing on the retained bridge."""
import ctypes as C
from dataclasses import FrozenInstanceError
import os
import unittest
import weakref

import cui_bridge as c
from test_value_notifications_v1 import click


LEGACY = os.getenv("CUI_TEST_LEGACY_DISCLOSURE") == "1"


def queue_header_click(app, widget):
    x, y, _, _ = app.bounds(widget)
    app.queue_pointer("down", x + 20, y + 12)
    app.queue_pointer("up", x + 20, y + 12)


def click_header(app, widget):
    queue_header_click(app, widget)
    app.step()


def handle(widget):
    return widget._handle.slot, widget._handle.generation


class DisclosureCallbacks(unittest.TestCase):
    @unittest.skipIf(LEGACY, "legacy runtime")
    def test_accordion_applied_values_in_existing_order(self):
        calls = []
        status = c.input("status", "Ready")

        def changed(event):
            calls.append(event)
            if event.expanded:
                status.label(event.node.key)

        alpha = c.item("alpha", "Alpha").on_change(self.fail)
        beta = c.item("beta", "Beta").open(True).disabled(True).on_change(self.fail)
        group = c.accordion("group").children(alpha, beta).on_disclosure_change(changed)
        group.disclosure_configure(c.DisclosureConfig(single=True, allow_collapse=True))
        button = c.button("Continue").on_click(calls.append)
        with c.App() as app:
            self.assertTrue(app.supports_disclosure_change_notifications())
            self.assertIn("disclosure-change", app.interaction_notification_categories_v1())
            app.mount(c.column().children(group, button, status))
            app.step()
            click_header(app, alpha)
            click(app, button)
            self.assertEqual(calls, [])
            self.assertTrue(alpha.is_open())
            self.assertFalse(beta.is_open())
            self.assertEqual(app.dispatch(), 3)
            first, second, ordinary = calls
            self.assertIs(ordinary.node, button)
            self.assertEqual(first.frame_sequence, second.frame_sequence)
            for event, node, previous, expanded in (
                (first, alpha, False, True), (second, beta, True, False),
            ):
                self.assertIsInstance(event, c.DisclosureChangeNotificationV1)
                self.assertEqual(event.kind, "disclosure-change")
                self.assertIs(event.node, node)
                self.assertIs(event.owner_node, group)
                self.assertEqual(event.handle, handle(node))
                self.assertEqual(event.owner_handle, handle(group))
                self.assertEqual((event.previous, event.expanded), (previous, expanded))
                self.assertEqual(event.legacy.checked_raw, int(expanded))
                self.assertEqual((event.source, event.event_index), ("pointer", 1))
            self.assertEqual(status.current_text(), "alpha")
            click_header(app, beta)
            beta.open(True)
            app.step()
            self.assertEqual(app.dispatch(), 0)
        self.assertTrue(first.expanded)
        self.assertFalse(second.expanded)
        with self.assertRaises(FrozenInstanceError):
            first.expanded = False

    @unittest.skipIf(LEGACY, "legacy runtime")
    def test_keyboard_manual_poll_and_ordinary_projection(self):
        calls = []
        card = c.collapsible("fold", "Advanced").on_disclosure_change(calls.append)
        with c.App() as app:
            app.mount(c.column().children(card))
            app.step()
            app.queue_key("down", "tab")
            app.queue_key("up", "tab")
            app.step()
            app.queue_key("down", "space")
            app.step()
            self.assertEqual(app.dispatch(), 0)
            app.queue_key("up", "space")
            app.step()
            change, = app.poll_interaction_notifications_v1()
            self.assertIs(change.node, card)
            self.assertIs(change.owner_node, card)
            self.assertEqual(change.handle, change.owner_handle)
            self.assertEqual((change.previous, change.expanded), (False, True))
            self.assertEqual((change.source, change.event_index), ("keyboard", 0))
            click_header(app, card)
            legacy, = app.poll_events()
            self.assertIs(type(legacy), c.Event)
            self.assertEqual((legacy.node, legacy.type, legacy.checked), (card, "change", False))
            queue_header_click(app, card)
            queue_header_click(app, card)
            app.step()
            pulse, = app.poll_interaction_notifications_v1()
            self.assertEqual((pulse.previous, pulse.expanded), (False, False))
            self.assertEqual((pulse.source, pulse.event_index), ("pointer", 3))
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(calls, [])

    @unittest.skipIf(LEGACY, "legacy runtime")
    def test_handler_updates_during_dispatch_and_releases_on_shutdown(self):
        calls = []
        leaf = c.item("leaf", "Item").on_change(calls.append)
        group = c.accordion("group").children(leaf).disclosure_configure(
            c.DisclosureConfig(allow_collapse=True),
        )

        class Handler:
            def __bool__(self):
                return False

            def __call__(self, event):
                calls.append(event)
                group.on_disclosure_change(None)

        enable = c.button("Enable").on_click(lambda _: group.on_disclosure_change(Handler()))
        with c.App() as app:
            app.mount(c.column().children(enable, group))
            app.step()
            click(app, enable)
            click_header(app, leaf)
            self.assertEqual(app.dispatch(), 2)
            self.assertIs(type(calls[0]), c.Event)
            click_header(app, leaf)
            click_header(app, leaf)
            self.assertEqual(app.dispatch(), 2)
            self.assertIsInstance(calls[1], c.DisclosureChangeNotificationV1)
            self.assertIs(type(calls[2]), c.Event)
            self.assertIs(calls[2].node, leaf)
            handler = Handler()
            ref = weakref.ref(handler)
            group.on_disclosure_change(handler)
            del handler
            self.assertIsNotNone(ref())
            click_header(app, leaf)
        self.assertIsNone(ref())
        self.assertEqual(len(calls), 3)
        with self.assertRaises(RuntimeError):
            group.on_disclosure_change(None)

    @unittest.skipIf(LEGACY, "legacy runtime")
    def test_post_step_handler_can_close_app_with_pending_work(self):
        calls = []
        card = c.collapsible("fold", "Advanced")
        with c.App() as app:
            def changed(event):
                calls.append(event)
                app.close()

            app.mount(c.column().children(card.on_disclosure_change(changed)))
            app.step()
            click_header(app, card)
            click_header(app, card)
            self.assertEqual(app.dispatch(), 1)
        self.assertEqual(len(calls), 1)
        self.assertTrue(calls[0].expanded)

    def test_registration_and_older_provider(self):
        with self.assertRaises(TypeError):
            c.item("item", "Item").on_disclosure_change(self.fail)
        with self.assertRaises(TypeError):
            c.collapsible("fold", "Fold").on_disclosure_change("not a handler")
        if not LEGACY:
            return

        events = []
        card = c.collapsible("older", "Fold").on_change(events.append)
        root = c.column().children(card.on_disclosure_change(self.fail))
        with c.App() as app:
            self.assertFalse(app.supports_disclosure_change_notifications())
            with self.assertRaisesRegex(c.BridgeError, "unavailable"):
                app.mount(root)
            self.assertIsNone(root._handle)
            self.assertIsNone(card._handle)
            self.assertIs(card.on_disclosure_change(None), card)
            app.mount(root)
            with self.assertRaisesRegex(c.BridgeError, "unavailable"):
                card.on_disclosure_change(self.fail)
            app.step()
            click_header(app, card)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(events[0]), c.Event)
            self.assertTrue(events[0].checked)

    def test_reject_malformed_wire_and_preserve_absent_evidence(self):
        expected_mask = c._DISCLOSURE_CATEGORY
        with c.App() as app:
            for invalid in (None, "owner", "previous", "legacy", "same-value",
                            "flags", "source", "index", "self-item"):
                with self.subTest(invalid=invalid):
                    notice = c._NotificationV1()
                    notice.struct_size = C.sizeof(notice)
                    notice.schema_version = 1
                    notice.kind = notice.legacy.type = 2
                    notice.payload_kind, notice.node_kind = c._DISCLOSURE_TAG, c._KIND["item"]
                    notice.flags = 1
                    notice.frame_sequence = notice.legacy.frame_sequence = 8
                    notice.node = notice.legacy.node = c._Handle(3, 9)
                    notice.legacy.checked = 1
                    change = notice.payload.disclosure
                    change.owner = c._Handle(2, 8)
                    change.expanded = 1
                    if invalid == "owner":
                        change.owner.generation = 0
                    elif invalid == "previous":
                        change.previous = 2
                    elif invalid == "legacy":
                        notice.legacy.checked = 0
                    elif invalid == "same-value":
                        change.previous = 1
                    elif invalid == "flags":
                        change.flags = 1
                    elif invalid == "source":
                        change.flags, change.source = 4, 1
                    elif invalid == "index":
                        change.event_index = 5
                    elif invalid == "self-item":
                        change.owner = notice.node

                    def poll(_app, size, mask, out, _buffer, _capacity, required):
                        self.assertEqual(mask, expected_mask)
                        C.memmove(out, C.byref(notice), size)
                        C.cast(required, C.POINTER(C.c_uint32)).contents.value = 1
                        return 0

                    stream = app._read_value_notifications_v1(poll, expected_mask)
                    if invalid is None:
                        observed = next(stream)
                        self.assertEqual(observed.owner_handle, (2, 8))
                        self.assertIsNone(observed.owner_node)
                        self.assertIsNone(observed.node)
                        self.assertIsNone(observed.source)
                        self.assertIsNone(observed.event_index)
                    else:
                        with self.assertRaisesRegex(c.BridgeError, "invalid disclosure"):
                            next(stream)


if __name__ == "__main__":
    unittest.main()
