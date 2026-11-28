"""Update a launch summary from typed picker changes. Pass a font for SDL."""
import sys

import cui_bridge as cui


def launch_settings(app):
    categories = set(app.interaction_notification_categories_v1() or ())
    if {"date-change", "time-change", "color-change"} - categories:
        raise RuntimeError("Launch settings requires typed date, time and color changes.")

    date_label = cui.label("Date: 2024-02-27")
    time_label = cui.label("Opens at: 09:45:30")
    color_label = cui.label("Accent: #FF0000FF")
    date = cui.calendar("launch-date").date_value(2024, 2, 27)
    time = cui.time_field("opens-at").time_value(9, 45, 30)
    accent = cui.color_picker("accent").color_rgba(0xff0000ff)
    values = {}

    def change_date(event: cui.DateChangeNotificationV1):
        year, month, day = event.date
        values["date"] = event.date
        date_label.label(f"Date: {year:04d}-{month:02d}-{day:02d}")

    def change_time(event: cui.TimeChangeNotificationV1):
        hour, minute, second = event.time
        values["time"] = event.time
        time_label.label(f"Opens at: {hour:02d}:{minute:02d}:{second:02d}")

    def change_color(event: cui.ColorChangeNotificationV1):
        values["accent"] = event.rgba
        color_label.label(f"Accent: #{event.rgba:08X}")

    date.on_date_change(change_date)
    time.on_time_value_change(change_time)
    accent.on_color_change(change_color)
    app.mount(cui.column().gap(8).children(
        cui.label("Launch settings"), date, date_label, time, time_label, accent, color_label,
    ))
    return date, time, accent, values


def click(app, bounds):
    x, y, width, height = bounds
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()


def main():
    font = sys.argv[1] if len(sys.argv) > 1 else None
    with cui.App(title="Launch settings", backend="sdl" if font else "none",
                 font_path=font, width=560, height=680) as app:
        date, time, accent, values = launch_settings(app)
        if font:
            app.run()
            return
        app.step()
        click(app, app.calendar_day_bounds(date, 2024, 2, 29))
        x, y, width, height = app.bounds(time)
        click(app, (x, y, width * .44, height))
        app.queue_key("down", "up")
        app.step()
        click(app, app.color_part_bounds(accent, 3))
        assert app.dispatch() == 3
        assert values == {"date": (2024, 2, 29), "time": (10, 45, 30), "accent": 0xff000080}
        print("Launch settings updated")


if __name__ == "__main__":
    main()
