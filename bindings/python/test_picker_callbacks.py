"""Exercise typed picker dispatch with ordinary input and existing providers."""
from dataclasses import FrozenInstanceError
import os
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, click_bounds, queue_click


def key(app, name):
    app.queue_key("down", name)
    app.queue_key("up", name)


def select_day(app, calendar, day):
    click_bounds(app, app.calendar_day_bounds(calendar, 2024, 2, day))


class PickerCallbacks(unittest.TestCase):
    def test_shared_fifo_copies_only_applied_values(self):
        seen = []
        calendar = cui.calendar("calendar").date_value(2024, 2, 27).on_date_change(seen.append)
        time = cui.time_field("opens").time_value(9, 45, 30).on_time_value_change(seen.append)
        color = cui.color_picker("accent").color_rgba(0xff0000ff).on_color_change(seen.append)
        date = cui.date_picker("launch").date_value(2024, 2, 27).on_date_change(seen.append)
        save = cui.button("save").label("Save").on_click(seen.append)
        for picker in (calendar, time, color, date):
            picker.on_change(lambda _: self.fail("duplicate ordinary change"))
        with cui.App(width=800, height=800) as app:
            app.mount(cui.column().children(calendar, time, color, date, save))
            app.step()
            select_day(app, calendar, 29)
            click(app, save)
            x, y, width, height = app.bounds(time)
            click_bounds(app, (x, y, width * .44, height))
            key(app, "up")
            key(app, "up")
            app.step()
            click_bounds(app, app.color_part_bounds(color, 3))
            click(app, date)
            for name in ("right", "enter"):
                key(app, name)
                app.step()
            calendar.date_value(2024, 1, 1)
            time.time_value(18, 0)
            color.color_rgba(0x12345678)
            date.date_value(2024, 1, 1)
            app.step()

            self.assertEqual(seen, [])
            self.assertEqual(app.dispatch(), 5)
            leap_day, click_record, clock, accent, chosen = seen
            self.assertEqual([type(record) for record in seen],
                             [cui.DateChangeNotificationV1, cui.Event, cui.TimeChangeNotificationV1,
                              cui.ColorChangeNotificationV1, cui.DateChangeNotificationV1])
            self.assertEqual([record.node for record in seen], [calendar, save, time, color, date])
            self.assertEqual(click_record.type, "click")
            self.assertEqual([record.legacy.text for record in (leap_day, clock, accent, chosen)],
                             ["2024-02-29", "11:45:30", "#FF000080", "2024-02-28"])
            frames = [record.frame_sequence for record in seen]
            self.assertEqual(frames, sorted(set(frames)))
            self.assertEqual(app.dispatch(), 0)
        self.assertEqual((leap_day.date, clock.time, accent.rgba, chosen.date),
                         ((2024, 2, 29), (11, 45, 30), 0xff000080, (2024, 2, 28)))
        with self.assertRaises(FrozenInstanceError):
            accent.rgba = 0

    def test_clear_during_dispatch_and_manual_poll(self):
        seen = []
        status = cui.label("Awaiting a date")
        calendar = cui.calendar("calendar").date_value(2024, 2, 27).on_change(seen.append)

        def clear(notice):
            seen.append(notice)
            status.label(notice.legacy.text)
            calendar.on_date_change(None)

        calendar.on_date_change(clear)
        with cui.App(width=640, height=620) as app:
            app.mount(cui.column().children(calendar, status))
            app.step()
            select_day(app, calendar, 28)
            select_day(app, calendar, 29)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([type(record) for record in seen], [cui.DateChangeNotificationV1, cui.Event])
            self.assertEqual((seen[0].date, seen[1].text), ((2024, 2, 28), "2024-02-29"))
            calendar.on_date_change(seen.append)
            select_day(app, calendar, 27)
            record, = app.poll_interaction_notifications_v1()
            self.assertEqual(record.date, (2024, 2, 27))
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(len(seen), 2)

            calendar.disabled()
            app.step()
            select_day(app, calendar, 28)
            self.assertEqual(app.dispatch(), 0)

    def test_partial_provider_registers_and_requests_only_available_category(self):
        date_records, color_records = [], []
        calendar = cui.calendar("calendar").date_value(2024, 2, 27).on_date_change(date_records.append)
        color = cui.color_picker("accent").on_color_change(color_records.append)
        root = cui.column().children(calendar, color.on_change(color_records.append))
        with cui.App(width=640, height=620) as app:
            poll, _ = app._value_notification_api_v1()
            masks = []

            def checked_poll(ptr, size, mask, output, buffer, capacity, required):
                masks.append(mask)
                return poll(ptr, size, mask, output, buffer, capacity, required)

            with patch.object(app, "_value_notification_api_v1",
                              return_value=(checked_poll, cui._DATE_CATEGORY | (1 << 30))):
                with self.assertRaisesRegex(cui.BridgeError, "Color change notifications unavailable"):
                    app.mount(root)
                self.assertIsNone(calendar._app)
                color.on_color_change(None)
                app.mount(root)
                app.step()
                with self.assertRaisesRegex(cui.BridgeError, "Color change notifications unavailable"):
                    color.on_color_change(self.fail)
                select_day(app, calendar, 29)
                click_bounds(app, app.color_part_bounds(color, 3))
                self.assertEqual(app.dispatch(), 2)
                self.assertEqual(set(masks), {cui._DATE_CATEGORY})
            self.assertEqual(date_records[0].date, (2024, 2, 29))
            self.assertIs(type(color_records[0]), cui.Event)
            self.assertEqual(color_records[0].type, "change")

    @unittest.skipUnless(os.environ.get("CUI_PICKER_OLD_LIBRARY"), "requires an older bridge")
    def test_older_bridge_keeps_ordinary_changes(self):
        seen = []
        calendar = cui.calendar("calendar").date_value(2024, 2, 27)
        calendar.on_change(seen.append).on_date_change(self.fail)
        root = cui.column().children(calendar)
        with cui.App(width=640, height=620, library=os.environ["CUI_PICKER_OLD_LIBRARY"]) as app:
            offered = app.interaction_notification_categories_v1() or ()
            self.assertFalse({"date-change", "time-change", "color-change"} & set(offered))
            with self.assertRaisesRegex(cui.BridgeError, "Date change notifications unavailable"):
                app.mount(root)
            calendar.on_date_change(None)
            app.mount(root)
            app.step()
            select_day(app, calendar, 29)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(type(seen[0]), cui.Event)
            self.assertEqual(seen[0].text, "2024-02-29")

    def test_localized_time_keeps_its_existing_change_queue(self):
        ordinary, localized = [], []
        clock = cui.time_field("plain").time_value(9, 45).on_time_value_change(ordinary.append)
        translated = cui.localized_time_field(
            "localized", cui.TimeFieldConfig(precision=cui.TimePrecision.SECOND),
            cui.TimeValue(9, 45, 30),
        ).on_time_change(localized.append)
        with self.assertRaisesRegex(TypeError, "default TimeField"):
            translated.on_time_value_change(self.fail)
        with self.assertRaisesRegex(TypeError, "ColorPicker"):
            clock.on_color_change(self.fail)
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(clock, translated))
            app.step()
            x, y, width, height = app.bounds(clock)
            click_bounds(app, (x, y, width * .44, height))
            key(app, "up")
            app.step()
            queue_click(app, app.bounds(translated))
            app.queue_text("12:34:56")
            app.step()
            self.assertEqual(clock.current_time(), (10, 45, 0))
            self.assertEqual(translated.get_value(), cui.TimeValue(12, 34, 56))
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual(ordinary[0].time, (10, 45, 0))
            self.assertEqual(localized[0].value, cui.TimeValue(12, 34, 56))
            self.assertEqual(app.dispatch(), 0)

    def test_close_during_callback_releases_captures_and_discards_pending_changes(self):
        calendar = cui.calendar("calendar").date_value(2024, 2, 27)
        app = cui.App(width=640, height=620)
        seen = []

        class Close:
            def __call__(self, notice):
                seen.append(notice.date)
                app.close()

        callback = Close()
        retained = weakref.ref(callback)
        calendar.on_date_change(callback)
        del callback
        with app:
            app.mount(cui.column().children(calendar))
            app.step()
            select_day(app, calendar, 28)
            select_day(app, calendar, 29)
            self.assertEqual(app.dispatch(), 1)
        self.assertEqual(seen, [(2024, 2, 28)])
        self.assertIsNone(retained())


if __name__ == "__main__":
    unittest.main()
