"""Verify typed numeric dispatch over real retained UI events."""
import ctypes as C
from dataclasses import FrozenInstanceError
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, click_bounds


def step_number(app, control, count=1):
    click(app, control)
    for _ in range(count):
        app.queue_key("down", "up")
        app.queue_key("up", "up")
    app.step()


class ScalarCallbacks(unittest.TestCase):
    def test_four_controls_share_fifo_with_bool_click_and_group(self):
        seen = []
        slider = cui.slider("discount").range(0, 1, .125)
        number = cui.number_input("amount").range(0, 100000000, .25).value(16777216.25)
        rating = cui.rating("score").total(5).value(1)
        page = cui.pagination("page").total(5).value(1)
        digest = cui.checkbox("digest", "Weekly digest").on_boolean_change(seen.append)
        grid = cui.button("grid").label("Grid").on_click(seen.append)
        layout = cui.button_group("layout").children(grid).selection("single").on_change(seen.append)
        for control in (slider, number, rating, page):
            control.on_scalar_change(seen.append).on_change(self.fail)

        with cui.App(width=640, height=560) as app:
            app.mount(cui.column().children(slider, number, digest, layout, rating, page))
            app.step()
            click(app, slider)
            self.assertNotEqual(slider.current_value(), 0)
            discount = slider.current_value()
            step_number(app, number, 2)
            click(app, digest)
            click(app, grid)
            click_bounds(app, app.numeric_part_bounds(rating, 12))
            click_bounds(app, app.numeric_part_bounds(page, 3))
            number.value(20_000_000)
            slider.value(0)
            app.step()
            self.assertFalse(seen)
            self.assertEqual(app.dispatch(), 7)
            self.assertEqual(app.dispatch(), 0)
        self.assertEqual([event.node for event in seen],
                         [slider, number, digest, grid, layout, rating, page])
        self.assertIs(type(seen[2]), cui.BooleanChangeNotificationV1)
        self.assertIs(type(seen[3]), cui.Event)
        self.assertIs(type(seen[4]), cui.ButtonGroupChange)
        numbers = [seen[index] for index in (0, 1, 5, 6)]
        self.assertEqual([event.value for event in numbers], [discount, 16777216.75, 3, 2])
        for event in numbers:
            self.assertIs(type(event), cui.ScalarChangeNotificationV1)
            self.assertEqual(event.value, event.legacy.value)
            self.assertTrue(event.has_frame)
        self.assertEqual([event.frame_sequence for event in seen],
                         sorted(event.frame_sequence for event in seen))
        with self.assertRaises(FrozenInstanceError):
            numbers[1].value = 0

    def test_clear_during_dispatch_restores_ordinary_and_manual_poll_is_consuming(self):
        seen = []
        number = cui.number_input("amount").range(0, 100).on_change(seen.append)
        status = cui.label("Waiting")

        def observe(event):
            status.label(f"Applied {event.value:g}")
            number.on_scalar_change(None)
            seen.append(event)

        with cui.App() as app:
            app.mount(cui.column().children(number, status))
            self.assertTrue(app.supports_scalar_change_callbacks())
            number.on_scalar_change(observe)
            app.step()
            step_number(app, number)
            step_number(app, number)
            self.assertEqual(app.dispatch(), 2)
            self.assertIs(type(seen[0]), cui.ScalarChangeNotificationV1)
            self.assertIs(type(seen[1]), cui.Event)
            self.assertEqual([event.value for event in seen], [1, 2])
            step_number(app, number)
            with patch.object(app, "_value_notification_api_v1", side_effect=AssertionError):
                self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[2]), cui.Event)

            number.on_scalar_change(self.fail)
            step_number(app, number)
            record, = app.poll_value_notifications_v1()
            self.assertIs(record.node, number)
            self.assertEqual(record.value, 4)
            self.assertEqual(app.dispatch(), 0)
            number.disabled()
            app.step()
            step_number(app, number)
            self.assertEqual(app.dispatch(), 0)

    def test_settings_reset_keeps_existing_notification(self):
        seen = []
        amount = cui.number_input("amount").range(0, 100).value(8).detail("Amount")
        amount.on_scalar_change(seen.append)
        general = cui.item("general", "General").children(cui.item("limits", "Limits").children(amount))
        settings = cui.settings("settings").visual_size(600, 400).children(general)
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(settings))
            app.step()
            amount.value(12)
            self.assertEqual(app.dispatch(), 0)
            settings.settings_reset(general)
            self.assertFalse(seen)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(amount.current_value(), 8)
        self.assertIs(type(seen[0]), cui.ScalarChangeNotificationV1)
        self.assertIs(seen[0].node, amount)
        self.assertEqual(seen[0].value, 8)
        self.assertFalse(seen[0].has_frame)
        self.assertEqual(seen[0].frame_sequence, 0)

    def test_new_category_registered_during_dispatch_applies_to_next_dispatch(self):
        seen = []
        number = cui.number_input("amount").range(0, 100).on_change(seen.append)
        enable = cui.button("enable").label("Track changes")
        enable.on_click(lambda _event: number.on_scalar_change(seen.append))
        with cui.App() as app:
            app.mount(cui.column().children(number, enable))
            app.step()
            click(app, enable)
            step_number(app, number)
            self.assertEqual(app.dispatch(), 2)
            self.assertIs(type(seen[0]), cui.Event)
            step_number(app, number)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[1]), cui.ScalarChangeNotificationV1)
        self.assertEqual([event.value for event in seen], [1, 2])

    def test_missing_category_does_not_replace_handler_mount_or_drain(self):
        seen = []
        number = cui.number_input("amount").range(0, 100).on_change(seen.append)
        root = cui.column().children(number)
        with cui.App() as app:
            with patch.object(app._api, "lib", SimpleNamespace()):
                self.assertFalse(app.supports_scalar_change_callbacks())
                number.on_scalar_change(self.fail)
                with self.assertRaisesRegex(cui.BridgeError, "V1 value notification symbols unavailable"):
                    app.mount(root)
                self.assertIsNone(number._app)

            number.on_scalar_change(None)
            app.mount(root)
            app.step()
            step_number(app, number)
            poll, categories = app._value_notification_api_v1()
            without_scalar = categories & ~cui._SCALAR_CHANGE_CATEGORY
            with patch.object(app, "_value_notification_api_v1", return_value=(poll, without_scalar)):
                self.assertFalse(app.supports_scalar_change_callbacks())
                with self.assertRaisesRegex(cui.BridgeError, "Scalar change notifications unavailable"):
                    number.on_scalar_change(self.fail)
                self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[0]), cui.Event)
            self.assertEqual(seen[0].value, 1)
            number.on_scalar_change(seen.append)
            step_number(app, number)
            with patch.object(app, "_value_notification_api_v1", return_value=(poll, without_scalar)):
                with self.assertRaisesRegex(cui.BridgeError, "Scalar change notifications unavailable"):
                    number.on_scalar_change(self.fail)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[1]), cui.ScalarChangeNotificationV1)
            self.assertEqual(seen[1].value, 2)
        for unsupported in (cui.progress("progress"), cui.slider_model("model", cui.SliderConfig(), cui.SliderSingle(40))):
            with self.assertRaises(TypeError):
                unsupported.on_scalar_change(self.fail)

    def test_bounded_dispatch_and_malformed_wire(self):
        number = cui.number_input("amount").range(0, 100).on_scalar_change(self.fail)
        with cui.App() as app:
            app.mount(cui.column().children(number))
            app.step()
            step_number(app, number)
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
            self.assertEqual(calls, [(cui._SCALAR_CHANGE_CATEGORY, 4097)])
            record, = app.poll_value_notifications_v1()
            self.assertEqual(record.value, 1)

            for field, value in (("node_kind", cui._KIND["rating"]), ("scalar_value", float("inf"))):
                with self.subTest(field=field):
                    step_number(app, number)

                    def corrupt(*args):
                        status = poll(*args)
                        if status == 0:
                            raw = C.cast(args[3], C.POINTER(cui._NotificationV1)).contents
                            target = raw.payload if field == "scalar_value" else raw
                            setattr(target, field, value)
                        return status

                    with patch.object(app, "_value_notification_api_v1", return_value=(corrupt, categories)):
                        with self.assertRaisesRegex(cui.BridgeError, "invalid V1 scalar payload"):
                            app.dispatch()
                    self.assertEqual(app.dispatch(), 0)

    def test_removal_and_close_release_owned_handlers(self):
        limits = cui.number_input("limits").range(0, 100)
        discount = cui.slider("discount").range(0, 1, .125)
        cap = cui.number_input("cap").range(0, 100)
        row = cui.item("limits-row", "Limits").children(limits)
        table = cui.virtual_list("preferences").children(row)
        badge = cui.configured_badge("badge").children(discount)
        seen = []
        app = cui.App(width=640, height=560)

        class Capture:
            def __call__(self, event):
                seen.append(event.value)
                app.close()

        def attach(control):
            callback = Capture()
            control.on_scalar_change(callback)
            return weakref.ref(callback)

        removed_row, removed_badge, closed = map(attach, (limits, discount, cap))
        with app:
            app.mount(cui.column().children(table, badge, cap))
            table.set_virtual_list_rows([(row, 96)])
            app.step()
            step_number(app, limits)
            table.remove_virtual_list_item(row)
            self.assertIsNone(removed_row())
            click(app, discount)
            badge.remove()
            self.assertIsNone(removed_badge())
            app.step()
            step_number(app, cap)
            step_number(app, cap)
            self.assertEqual(app.dispatch(), 1)
        self.assertEqual(seen, [1])
        self.assertIsNone(closed())
        with self.assertRaises(RuntimeError):
            cap.on_scalar_change(None)


if __name__ == "__main__":
    unittest.main()
