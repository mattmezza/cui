"""Run typed Dialog callbacks through the same real queue as legacy callbacks."""
from dataclasses import FrozenInstanceError
import gc
import os
import unittest
import weakref

import cui_bridge as cui
from test_dialog_action_notifications import handle, mount_dialog, queue_click
from test_dialog_close_notifications import key


class DialogCallbacks(unittest.TestCase):
    def test_multiplicity_order_and_owned_delivery(self):
        calls = []
        with cui.App() as app:
            owner, _, action, legacy = mount_dialog(app)
            identities = (handle(owner), handle(action))
            action.on_dialog_action(calls.append)
            owner.on_close_notification(calls.append)
            queue_click(app, action)
            queue_click(app, action)
            app.step()
            action.dialog_action("none")
            self.assertFalse(owner.is_open())
            self.assertEqual(calls + legacy, [])
            self.assertEqual(app.dispatch(), 3)
            first, second, closed = calls
            self.assertIsInstance(first, cui.DialogActionNotificationV1)
            self.assertIsInstance(second, cui.DialogActionNotificationV1)
            self.assertIsInstance(closed, cui.SurfaceCloseNotificationV1)
            for event in (first, second):
                self.assertEqual((event.role, event.source), ("confirm", "pointer"))
                self.assertEqual((event.dialog, event.node), (owner, action))
                self.assertEqual((event.dialog_handle, event.handle), identities)
                self.assertEqual(event.frame_sequence, closed.frame_sequence)
            self.assertLess(first.event_index, second.event_index)
            self.assertEqual((closed.node, closed.result), (owner, 1))
            self.assertEqual(legacy, [])
            self.assertEqual(app.dispatch(), 0)
            with self.assertRaises(FrozenInstanceError):
                first.role = "close"

            owner.open()
            app.step()
            queue_click(app, action)
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(legacy, ["click"])
            self.assertTrue(owner.is_open())
        self.assertEqual((first.dialog_handle, first.handle), identities)
        self.assertEqual((first.role, closed.result), ("confirm", 1))
        self.assertIsNone(action._dialog_action_callback)
        self.assertIsNone(owner._close_notification_callback)

    def test_manual_drain_keeps_legacy_projection_and_cannot_replay(self):
        calls = []
        with cui.App() as app:
            owner, _, action, legacy = mount_dialog(app)
            action.on_dialog_action(calls.append)
            owner.on_close_notification(calls.append)
            queue_click(app, action)
            app.step()
            records = list(app.poll_events())
            self.assertEqual([type(event) for event in records], [cui.Event, cui.Event])
            self.assertEqual([(event.type, event.node) for event in records],
                             [("click", action), ("close", owner)])

            owner.open()
            app.step()
            queue_click(app, action)
            app.step()
            activated, closed = app.poll_dialog_notifications_v1()
            self.assertIsInstance(activated, cui.DialogActionNotificationV1)
            self.assertEqual((activated.role, closed.result), ("confirm", 1))
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(calls + legacy, [])

    def test_unregistering_during_action_restores_ordinary_delivery_for_next_record(self):
        calls = []
        with cui.App() as app:
            owner, _, action, legacy = mount_dialog(app)

            class FirstActivation:
                def __bool__(self):
                    return False

                def __call__(self, event):
                    calls.append(event.role)
                    action.on_dialog_action(None)

            action.on_dialog_action(FirstActivation())
            queue_click(app, action)
            queue_click(app, action)
            app.step()
            self.assertFalse(owner.is_open())
            self.assertEqual(app.dispatch(), 3)
            self.assertEqual(calls, ["confirm"])
            self.assertEqual(legacy, ["click", 1])

    def test_keyboard_alert_callback_can_change_state_and_restore_legacy(self):
        calls = []
        legacy = []
        owner = (cui.alert_dialog("report", "Publish the report?").dialog_options(centered=True)
                 .on_close(legacy.append))

        def dismissed(event):
            calls.append(event)
            self.assertFalse(owner.is_open())
            owner.open()
            owner.on_close_notification(None)

        owner.on_close_notification(dismissed)
        with cui.App() as app:
            app.mount(cui.column().children(owner))
            owner.open()
            app.step()
            key(app, "escape")
            app.step()
            self.assertEqual(calls, [])
            self.assertEqual(app.dispatch(), 1)
            notification, = calls
            self.assertIsInstance(notification, cui.DialogCloseNotificationV1)
            self.assertEqual((notification.result, notification.cause), (2, "escape"))
            self.assertEqual((notification.source, notification.event_index), ("keyboard", 0))
            self.assertTrue(owner.is_open())

            app.step()
            key(app, "escape")
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual([(event.type, event.value) for event in legacy], [("close", 2)])
            self.assertEqual(len(calls), 1)

    def test_action_registers_before_mount_and_can_stop_dispatch(self):
        calls = []
        with cui.App() as app:
            def clicked(event):
                calls.append(event)
                app.close()

            ref = weakref.ref(clicked)
            action = cui.button("Continue").dialog_action("confirm").on_dialog_action(clicked)
            del clicked
            self.assertIsNotNone(ref())
            footer = cui.dialog_slot("actions", "footer").disabled().children(action)
            owner = (cui.dialog("report", "Publish the report?").dialog_options(centered=True)
                     .children(footer).on_close_notification(calls.append))
            app.mount(cui.column().children(owner))
            owner.open()
            app.step()
            queue_click(app, action)
            app.step()
            self.assertEqual(app.dispatch(), 0)
            self.assertTrue(owner.is_open())
            footer.disabled(False)
            app.step()
            queue_click(app, action)
            queue_click(app, action)
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertIsNone(app._ptr)
        gc.collect()
        self.assertIsNone(ref())
        self.assertEqual([event.role for event in calls], ["confirm"])

    def test_dispatch_with_button_group_and_input_submit(self):
        calls = []
        plain = cui.button("List").on_click(calls.append)
        group = cui.button_group("view").children(plain).selection("single").on_change(calls.append)
        field = cui.input("report-name", "Report").on_submit(calls.append).on_change(calls.append)
        owner = cui.dialog("report", "Publish the report?").on_close_notification(calls.append)
        action = cui.button("Continue").dialog_action("confirm").on_dialog_action(calls.append)
        owner.dialog_options(centered=True).children(cui.dialog_slot("actions", "footer").children(action))

        with cui.App() as app:
            app.mount(cui.column().gap(8).children(field, group, owner))
            app.step()
            queue_click(app, field)
            app.step()
            key(app, "enter")
            app.queue_text("!")
            app.step()
            queue_click(app, plain)
            app.step()
            owner.open()
            app.step()
            queue_click(app, action)
            app.step()

            self.assertEqual(app.dispatch(), 6)
            self.assertEqual([type(event) for event in calls], [
                cui.InputSubmitNotificationV1, cui.Event, cui.Event, cui.ButtonGroupChange,
                cui.DialogActionNotificationV1, cui.SurfaceCloseNotificationV1,
            ])
            self.assertEqual((calls[0].text, calls[3].selected_buttons), ("Report", (plain,)))
            self.assertEqual((calls[4].role, calls[5].result), ("confirm", 1))
            self.assertEqual(app.dispatch(), 0)

    def test_callback_validation(self):
        with self.assertRaisesRegex(ValueError, "Configure the Button's dialog_action"):
            cui.button("Open").on_dialog_action(lambda event: None)
        with self.assertRaisesRegex(TypeError, "requires a Button"):
            cui.label("Open").on_dialog_action(None)
        with self.assertRaisesRegex(TypeError, "requires Dialog or AlertDialog"):
            cui.sheet("report").on_close_notification(None)
        with self.assertRaisesRegex(TypeError, "requires a callable"):
            cui.dialog("report").on_close_notification(2)
        with cui.App() as app:
            button = cui.button("Open").dialog_action("confirm").on_dialog_action(lambda event: None)
            with self.assertRaisesRegex(ValueError, "direct Footer"):
                app.mount(cui.column().children(button))
            self.assertIsNone(button._handle)

    @unittest.skipUnless(os.getenv("CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY"),
                         "requires a real named-action provider without typed close causes")
    def test_action_only_provider_rejects_close_without_losing_records(self):
        calls = []
        with cui.App(library=os.environ["CUI_PY_DIALOG_CLOSE_LEGACY_LIBRARY"]) as app:
            owner = cui.dialog("report").on_close_notification(calls.append)
            root = cui.column().children(owner)
            with self.assertRaisesRegex(cui.BridgeError, "Dialog close notifications unavailable"):
                app.mount(root)
            self.assertIsNone(root._handle)
            mounted, _, action, legacy = mount_dialog(app)
            action.on_dialog_action(calls.append)
            queue_click(app, action)
            app.step()
            with self.assertRaisesRegex(cui.BridgeError, "Dialog close notifications unavailable"):
                mounted.on_close_notification(calls.append)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([event.role for event in calls], ["confirm"])
            self.assertEqual(legacy, [1])

    @unittest.skipUnless(os.getenv("CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY"),
                         "requires a real pre-notification Dialog provider")
    def test_legacy_provider_rejects_action_before_mount_or_registration(self):
        calls = []
        with cui.App(library=os.environ["CUI_PY_DIALOG_ACTION_LEGACY_LIBRARY"]) as app:
            action = cui.button("Continue").dialog_action("confirm").on_dialog_action(calls.append)
            footer = cui.dialog_slot("actions", "footer").children(action)
            owner = cui.dialog("report", "Publish?").dialog_options(centered=True).children(footer)
            root = cui.column().children(owner)
            with self.assertRaisesRegex(cui.BridgeError, "Dialog action notifications unavailable"):
                app.mount(root)
            self.assertIsNone(root._handle)
            action.on_dialog_action(None).on_click(calls.append)
            app.mount(root)
            owner.open()
            app.step()
            queue_click(app, action)
            app.step()
            with self.assertRaisesRegex(cui.BridgeError, "Dialog action notifications unavailable"):
                action.on_dialog_action(calls.append)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([(event.type, event.node) for event in calls], [("click", action)])


if __name__ == "__main__":
    unittest.main()
