"""Real retained dismissal causes and bounded V1 protocol checks."""
import ctypes as C
from dataclasses import FrozenInstanceError
import os
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import cui_bridge as cui
from test_dialog_action_notifications import handle, mount_dialog, queue_click


def key(app, name):
    app.queue_key("down", name)
    app.queue_key("up", name)


class DialogCloseNotifications(unittest.TestCase):
    def test_builtin_lifecycle_copies_cause_and_keeps_ordinary_delivery(self):
        with cui.App(width=640, height=480) as app:
            self.assertTrue(app.supports_dialog_close_notifications())
            callbacks = []
            owner = (cui.alert_dialog("report", "Publish the report?")
                     .dialog_options(centered=True, outside_dismiss=True)
                     .on_close(lambda event: callbacks.append(int(event.value))))
            app.mount(cui.column().children(owner))
            owner.open()
            app.step()
            key(app, "escape")
            app.step()
            escaped, = app.poll_dialog_notifications_v1()
            identity = handle(owner)
            self.assertIsInstance(escaped, cui.DialogCloseNotificationV1)
            self.assertEqual(escaped.kind, "dialog-close")
            self.assertEqual(escaped.handle, identity)
            self.assertIs(escaped.node, owner)
            self.assertTrue(escaped.has_frame)
            self.assertEqual((escaped.result, escaped.cause), (2, "escape"))
            self.assertEqual((escaped.source, escaped.event_index), ("keyboard", 0))
            self.assertEqual(escaped.legacy.value, 2)
            self.assertFalse(owner.is_open())
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(callbacks, [])

            owner.open()
            app.step()
            for phase in ("down", "up"):
                app.queue_pointer(phase, 2, 2)
            app.step()
            outside, = app.poll_dialog_notifications_v1()
            self.assertEqual((outside.result, outside.cause), (2, "outside-press"))
            self.assertEqual((outside.source, outside.event_index), ("pointer", 0))

            owner.open()
            app.step()
            owner.open(False)
            key(app, "escape")
            app.step()
            request, = app.poll_dialog_notifications_v1()
            self.assertEqual((request.result, request.cause), (3, "request"))
            self.assertIsNone(request.source)
            self.assertIsNone(request.event_index)
            self.assertGreater(request.frame_sequence, escaped.frame_sequence)

            owner.open()
            app.step()
            owner.open(False)
            app.step()
            ordinary, = app.poll_dialog_action_notifications_v1()
            self.assertIsInstance(ordinary, cui.SurfaceCloseNotificationV1)
            self.assertEqual(ordinary.result, 3)

            owner.open()
            app.step()
            owner.open(False)
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(callbacks, [3])
            self.assertEqual(list(app.poll_dialog_notifications_v1()), [])
            with self.assertRaises(FrozenInstanceError):
                escaped.cause = "request"
        self.assertEqual((escaped.handle, escaped.cause), (identity, "escape"))

    def test_named_footer_keeps_its_own_click_and_ordinary_owner_close(self):
        with cui.App() as app:
            owner, _, action, callbacks = mount_dialog(app)
            queue_click(app, action)
            app.step()
            activated, closed = app.poll_dialog_notifications_v1()
            self.assertIsInstance(activated, cui.DialogActionNotificationV1)
            self.assertIsInstance(closed, cui.SurfaceCloseNotificationV1)
            self.assertIs(activated.node, action)
            self.assertIs(activated.dialog, owner)
            self.assertIs(closed.node, owner)
            self.assertEqual(closed.result, 1)
            self.assertEqual(activated.frame_sequence, closed.frame_sequence)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(callbacks, [])

    @unittest.skipUnless(os.environ.get("CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY"),
                         "requires a real provider with named actions and no close causes")
    def test_older_provider_retains_actions_and_close_when_new_poll_is_unavailable(self):
        with cui.App(library=os.environ["CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY"]) as app:
            self.assertTrue(app.supports_dialog_action_notifications())
            self.assertFalse(app.supports_dialog_close_notifications())
            owner, _, action, callbacks = mount_dialog(app)
            queue_click(app, action)
            app.step()
            with self.assertRaisesRegex(cui.BridgeError, "Dialog close notifications unavailable"):
                next(app.poll_dialog_notifications_v1())
            activated = next(app.poll_dialog_action_notifications_v1())
            self.assertIsInstance(activated, cui.DialogActionNotificationV1)
            self.assertIs(activated.dialog, owner)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(callbacks, [1])

    def test_v1_validation_and_independent_input_flags(self):
        with cui.App() as app:
            fields = {}
            masks = []
            categories = (1 << 31) | (1 << 10) | (1 << 9) | (1 << 2)

            def poll(_app, _size, mask, out, _text, _capacity, required):
                masks.append(mask)
                raw = C.cast(out, C.POINTER(cui._NotificationV1)).contents
                raw.struct_size = C.sizeof(raw)
                raw.schema_version = 1
                raw.kind = raw.legacy.type = 3
                raw.payload_kind = 10
                raw.node_kind = fields.get("node_kind", 24)
                raw.node = raw.legacy.node = cui._Handle(*fields.get("handle", (5, 7)))
                raw.flags = fields.get("frame_flag", 1)
                raw.frame_sequence = raw.legacy.frame_sequence = (
                    (1 << 64) - 1 if raw.flags else 0
                )
                raw.legacy.value = fields.get("legacy_value", 3)
                close = raw.payload.dialog_close
                close.result = fields.get("result", 3)
                close.cause = fields.get("cause", 3)
                close.flags = fields.get("flags", 0)
                close.source = fields.get("source", 0)
                close.event_index = fields.get("event_index", 0)
                C.cast(required, C.POINTER(C.c_uint32))[0] = 1
                return 0

            symbols = SimpleNamespace(
                cui_bridge_notification_v1_size=lambda: C.sizeof(cui._NotificationV1),
                cui_bridge_notification_versions=lambda: 1,
                cui_bridge_notification_value_payloads_v1=lambda: categories,
                cui_bridge_poll_value_notification_v1=poll,
            )
            with patch.object(app._api, "lib", symbols):
                self.assertTrue(app.supports_dialog_close_notifications())
                notice = next(app.poll_dialog_notifications_v1())
                self.assertEqual(masks[-1], (1 << 10) | (1 << 9) | (1 << 2))
                self.assertEqual(notice.frame_sequence, (1 << 64) - 1)
                self.assertEqual(notice.cause, "close-icon")
                self.assertIsNone(notice.node)
                self.assertIsNone(notice.source)
                self.assertIsNone(notice.event_index)

                categories &= ~(1 << 9)
                fields.update(flags=4, source=4)
                source_only = next(app.poll_dialog_notifications_v1())
                self.assertEqual(masks[-1], (1 << 10) | (1 << 2))
                self.assertEqual(source_only.source, "accessibility")
                self.assertIsNone(source_only.event_index)
                fields.update(flags=2, source=0)
                index_only = next(app.poll_dialog_notifications_v1())
                self.assertIsNone(index_only.source)
                self.assertEqual(index_only.event_index, 0)

                for invalid in ({"handle": (5, 0)}, {"node_kind": 4}, {"cause": 7},
                                {"flags": 1}, {"flags": 4}, {"source": 2}, {"event_index": 1},
                                {"flags": 2, "cause": 6}, {"legacy_value": 2}, {"result": 0},
                                {"frame_flag": 0}):
                    with self.subTest(invalid=invalid):
                        fields.clear()
                        fields.update(invalid)
                        with self.assertRaisesRegex(cui.BridgeError, "invalid Dialog close evidence"):
                            next(app.poll_dialog_notifications_v1())
                fields.clear()
                with self.assertRaisesRegex(cui.BridgeError, "kind/tag"):
                    next(app.poll_value_notifications_v1())
                self.assertEqual(masks[-1], 1 << 2)


if __name__ == "__main__":
    unittest.main()
