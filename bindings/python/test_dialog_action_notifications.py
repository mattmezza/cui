"""Real retained Footer activations and separate synthetic protocol checks."""
import ctypes as C
from dataclasses import FrozenInstanceError
import os
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import cui_bridge as cui


def mount_dialog(app, *, factory=cui.dialog, role="confirm", disabled=False):
    callbacks = []
    action = cui.button("Continue").dialog_action(role)
    action.on_click(lambda event: callbacks.append(event.type))
    footer = cui.dialog_slot("actions", "footer").disabled(disabled).children(action)
    dialog = factory("report", "Publish the report?").dialog_options(centered=True)
    dialog.children(footer).on_close(lambda event: callbacks.append(int(event.value)))
    app.mount(cui.column().children(dialog))
    dialog.open()
    app.step()
    return dialog, footer, action, callbacks


def queue_click(app, node):
    x, y, width, height = app.bounds(node)
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + width / 2, y + height / 2)


def handle(node):
    return node._handle.slot, node._handle.generation


class DialogActionNotifications(unittest.TestCase):
    def test_repeated_pointer_actions_copy_the_role_and_preserve_close_delivery(self):
        with cui.App(width=640, height=480) as app:
            self.assertTrue(app.supports_dialog_action_notifications())
            owner, _, action, callbacks = mount_dialog(app)
            handles = (handle(owner), handle(action))
            queue_click(app, action)
            queue_click(app, action)
            app.step()
            self.assertFalse(owner.is_open())
            action.dialog_action("close")
            events = app.poll_dialog_action_notifications_v1()
            first, second = next(events), next(events)
            events.close()
            for event in (first, second):
                self.assertIsInstance(event, cui.DialogActionNotificationV1)
                self.assertEqual(event.kind, "dialog-action")
                self.assertIs(event.dialog, owner)
                self.assertIs(event.node, action)
                self.assertEqual((event.dialog_handle, event.handle), handles)
                self.assertEqual((event.role, event.source), ("confirm", "pointer"))
                self.assertEqual(event.legacy.type, 1)
                self.assertEqual(event.legacy.value, 0)
            self.assertEqual(first.frame_sequence, second.frame_sequence)
            self.assertLess(first.event_index, second.event_index)
            self.assertEqual(callbacks, [])
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(callbacks, [1])
            self.assertEqual(list(app.poll_dialog_action_notifications_v1()), [])
            with self.assertRaises(FrozenInstanceError):
                first.role = "close"
        self.assertEqual((first.dialog_handle, first.handle), handles)
        self.assertEqual(first.role, "confirm")

    def test_keyboard_and_disabled_alert_footer_and_ordinary_projection(self):
        with cui.App(width=640, height=480) as app:
            owner, footer, action, callbacks = mount_dialog(
                app, factory=cui.alert_dialog, role="cancel", disabled=True,
            )
            queue_click(app, action)
            app.step()
            self.assertEqual(list(app.poll_dialog_action_notifications_v1()), [])
            self.assertTrue(owner.is_open())

            footer.disabled(False)
            app.step()
            for key in ("tab", "enter"):
                for phase in ("down", "up"):
                    app.queue_key(phase, key)
                app.step()
            event = next(app.poll_dialog_action_notifications_v1())
            self.assertIsInstance(event, cui.DialogActionNotificationV1)
            self.assertEqual((event.role, event.source), ("cancel", "keyboard"))
            self.assertIsNotNone(event.event_index)
            close = next(app.poll_notifications_v1())
            self.assertIsInstance(close, cui.SurfaceCloseNotificationV1)
            self.assertEqual((close.frame_sequence, close.result), (event.frame_sequence, 2))
            self.assertEqual(callbacks, [])
            self.assertFalse(owner.is_open())

            owner.open()
            app.step()
            queue_click(app, action)
            app.step()
            activation, dismissal = app.poll_value_notifications_v1()
            self.assertIsInstance(activation, cui.ActivationNotificationV1)
            self.assertEqual(activation.kind, "activation")
            self.assertEqual(dismissal.result, 2)

            action.dialog_action("none")
            owner.open()
            app.step()
            queue_click(app, action)
            app.step()
            ordinary, = app.poll_dialog_action_notifications_v1()
            self.assertIsInstance(ordinary, cui.ActivationNotificationV1)
            self.assertTrue(owner.is_open())
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(callbacks, [])

    def test_removing_the_button_keeps_the_pending_surface_close(self):
        with cui.App() as app:
            owner, _, action, callbacks = mount_dialog(app, role="close")
            queue_click(app, action)
            app.step()
            # Exercise native per-node removal, which Python does not expose.
            app._api.check(app._api.node_remove(app._ptr, action._handle))
            app._by_handle.pop(handle(action))
            close, = app.poll_dialog_action_notifications_v1()
            self.assertIsInstance(close, cui.SurfaceCloseNotificationV1)
            self.assertIs(close.node, owner)
            self.assertEqual(close.result, 3)
            self.assertEqual(callbacks, [])

    @unittest.skipUnless(os.environ.get("CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY"),
                         "requires a real pre-notification Dialog provider")
    def test_old_provider_keeps_queued_click_and_close(self):
        with cui.App(library=os.environ["CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY"]) as app:
            self.assertTrue(app.supports_dialog_composition())
            self.assertFalse(app.supports_dialog_action_notifications())
            _, _, action, callbacks = mount_dialog(app)
            queue_click(app, action)
            app.step()
            with self.assertRaisesRegex(cui.BridgeError, "Dialog action notifications unavailable"):
                next(app.poll_dialog_action_notifications_v1())
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual(callbacks, ["click", 1])

    def test_synthetic_protocol_validation_and_optional_evidence(self):
        with cui.App() as app:
            changes = {}
            masks = []

            def poll(_app, _size, mask, out, _text, _capacity, required):
                masks.append(mask)
                raw = C.cast(out, C.POINTER(cui._NotificationV1)).contents
                raw.struct_size = C.sizeof(raw)
                raw.schema_version = 1
                raw.kind = raw.legacy.type = 1
                raw.payload_kind = changes.get("tag", 9)
                raw.node_kind = 4
                raw.flags = 1
                raw.frame_sequence = raw.legacy.frame_sequence = (1 << 64) - 1
                raw.node = raw.legacy.node = cui._Handle(5, 7)
                action = raw.payload.dialog_action
                action.dialog = cui._Handle(*changes.get("dialog", ((1 << 32) - 1, 8)))
                action.role = changes.get("role", 3)
                action.flags = changes.get("flags", 0)
                action.source = changes.get("source", 0)
                action.event_index = changes.get("event_index", 0)
                C.cast(required, C.POINTER(C.c_uint32))[0] = 1
                return 0

            symbols = SimpleNamespace(
                cui_bridge_notification_v1_size=lambda: C.sizeof(cui._NotificationV1),
                cui_bridge_notification_versions=lambda: 1,
                cui_bridge_notification_value_payloads_v1=lambda: (1 << 31) | (1 << 9) | (1 << 2),
                cui_bridge_poll_value_notification_v1=poll,
            )
            with patch.object(app._api, "lib", symbols):
                self.assertTrue(app.supports_dialog_action_notifications())
                notice = next(app.poll_dialog_action_notifications_v1())
                self.assertEqual(masks, [(1 << 9) | (1 << 2)])
                self.assertEqual(notice.frame_sequence, (1 << 64) - 1)
                self.assertEqual(notice.dialog_handle, ((1 << 32) - 1, 8))
                self.assertEqual(notice.role, "close")
                self.assertIsNone(notice.dialog)
                self.assertIsNone(notice.source)
                self.assertIsNone(notice.event_index)
                changes.update(flags=6, source=4)
                evidence = next(app.poll_dialog_action_notifications_v1())
                self.assertEqual((evidence.source, evidence.event_index), ("accessibility", 0))

                for invalid in ({"dialog": (5, 7)}, {"dialog": (5, 0)}, {"role": 4},
                                {"flags": 1}, {"flags": 4}, {"source": 2}, {"event_index": 1}):
                    with self.subTest(invalid=invalid):
                        changes.clear()
                        changes.update(invalid)
                        with self.assertRaisesRegex(cui.BridgeError, "invalid Dialog action evidence"):
                            next(app.poll_dialog_action_notifications_v1())
                with self.assertRaisesRegex(cui.BridgeError, "kind/tag"):
                    next(app.poll_value_notifications_v1())
                self.assertEqual(masks[-1], 1 << 2)


if __name__ == "__main__":
    unittest.main()
