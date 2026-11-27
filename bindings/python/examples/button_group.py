"""Choose a reporting range. Pass --font to open an SDL window."""
from argparse import ArgumentParser

from cui_bridge import App, button, button_group, column, label


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="TTF font for the optional SDL window")
    font = parser.parse_args().font
    with App(title="Reporting range", width=520, height=260,
             backend="sdl" if font else "none", font_path=font) as app:
        if not app.supports_button_group_selection():
            raise RuntimeError("This example requires retained ButtonGroup selection")
        day, week, month = (button(value) for value in ("Day", "Week", "Month"))
        summary = label("Showing the last day.")
        summaries = {day: "Showing the last day.", week: "Showing the last week.",
                     month: "Showing the last month."}
        selected = day

        def range_changed(event):
            nonlocal selected
            if event.selected_buttons:
                selected = event.selected_buttons[0]
                summary.label(summaries[selected])

        ranges = (button_group("report-range").children(day, week, month)
                  .focus_treatment("outer-ring").selection("single", day).on_change(range_changed))
        app.mount(column().gap(12).children(label("Reporting range"), ranges, summary))
        if font:
            app.run()
            return

        app.step()
        x, y, width, height = app.bounds(week)
        for phase in ("down", "up"):
            app.queue_pointer(phase, x + width / 2, y + height / 2)
        app.step()
        app.dispatch()
        assert ranges.current_selection() == ("single", (week,))
        assert selected is week
        print(summaries[selected])


if __name__ == "__main__":
    main()
