"""Run a keyed inbox with sortable columns and numbered row headers."""

import argparse

from cui_bridge import (
    App, button, DataTableActivationNotificationV1, DataTableContextRequestV1,
    DataTableColumnLayout, DataTableColumnMoveNotificationV1,
    DataTableColumnWidthNotificationV1, DataTableInteractionNotificationV1,
    DataTableRowHeaderNotificationV1,
    DataTableSelectionPair, DataTableSelectionSetNotificationV1, DataTableSortNotificationV1,
    badge, column, data_table, data_table_content, label, root_view,
)

SHIFT, CTRL = 1, 2


def click(app, bounds):
    x, y, width, height = bounds
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", help="TTF path for an interactive native SDL window")
    parser.add_argument("--multi", action="store_true", help="Show row selection and bulk archive")
    parser.add_argument("--content", action="store_true", help="Show a badge inside a keyed cell")
    args = parser.parse_args()
    options = {"width": 560, "height": 330, "title": "Message inbox"}
    if args.font:
        options.update(backend="sdl", font_path=args.font)

    original = {
        410: ("Weekly update", "Morgan"),
        80: ("Design feedback", "Alex"),
        926: ("Release notes", "Build team"),
    }
    table = data_table("messages").visual_size(480, 190)
    table.selection_mode("row" if args.multi else "cell")
    status = label("Click a message or drag a column header.", key="status")
    selection_status = label("Select messages with Shift or Ctrl.", key="selection")
    headers = ("Subject", "Sender")
    visible_keys = list(original)
    archived = set()
    selection_changes: list[DataTableSelectionSetNotificationV1] = []
    opened_row = None

    def show(keys):
        visible_keys[:] = keys
        table.table_data(headers, [original[key] for key in keys], row_keys=keys)

    def interact(event: DataTableInteractionNotificationV1):
        if isinstance(event, DataTableSortNotificationV1):
            keys = [key for key in original if key not in archived]
            if event.direction != "default":
                keys.sort(key=lambda key: original[key][event.column - 1].casefold(),
                          reverse=event.direction == "descending")
            show(keys)
        elif isinstance(event, DataTableActivationNotificationV1):
            status.label(f"Open message · {original[event.row_key][0]}")
        elif isinstance(event, DataTableContextRequestV1):
            subject = (headers[event.column - 1] if event.area == "column-header"
                       else original[event.row_key][0])
            status.label(f"Context requested · {subject}")

    def column_change(event):
        header = headers[event.column - 1]
        if isinstance(event, DataTableColumnWidthNotificationV1):
            status.label(f"{header} width {event.width:.0f} px")
        elif isinstance(event, DataTableColumnMoveNotificationV1):
            status.label(f"{header} moved to position {event.index + 1}")

    def row_header(event: DataTableRowHeaderNotificationV1):
        nonlocal opened_row
        subject = original[event.row_key][0]
        if event.reason == "context":
            status.label(f"Row menu requested · {subject}")
        else:
            opened_row = event.row_key
            status.label(f"Open message · {subject}")

    def on_selection(event):
        if not args.font:
            selection_changes.append(event)
        selection_status.label(f"{len(event.value)} selected")

    def archive_selected(_):
        keys = {pair.row_key for pair in table.table_selection_set()}
        if keys:
            archived.update(keys)
            show([key for key in visible_keys if key not in keys])
            selection_status.label(f"Archived {len(keys)} messages")

    show(list(original))
    subject_art = label(original[80][0])
    if args.content:
        table.children(
            data_table_content("review-subject", 80, 0).gap(6).children(
                badge("unread", "New"), subject_art),
            data_table_content("sender-heading", 0, 1).children(label("From")),
        )
    table.configure_table_columns([
        DataTableColumnLayout(220, 120, 320, resizable=True, movable=True),
        DataTableColumnLayout(140, 80, 220, resizable=True, movable=True),
    ]).on_data_table_interaction(interact).on_data_table_column_event(column_change)
    table.configure_table_row_headers().on_data_table_row_header_event(row_header)
    content = column("inbox").gap(8).children(label("Inbox", key="heading"), table, status)
    archive = button("archive").label("Archive selected").on_click(archive_selected)
    if args.multi:
        table.configure_table_multi_selection(8).on_data_table_selection_set(on_selection)
        content.children(archive, selection_status)
    with App(**options) as app:
        if not (app.supports_data_table_interactions() and app.supports_data_table_columns() and
                app.supports_data_table_column_events()):
            raise RuntimeError("A bridge with DataTable interaction and column geometry APIs is required")
        if not (app.supports_data_table_row_headers() and app.supports_data_table_row_header_events()):
            raise RuntimeError("A bridge with retained DataTable row headers is required")
        if args.multi and not (app.supports_data_table_multi_selection() and
                               app.supports_data_table_selection_set_events()):
            raise RuntimeError("A bridge with DataTable selection-set APIs is required")
        if args.content and not app.supports_data_table_content():
            raise RuntimeError("A bridge with DataTable content slots is required")
        app.mount(root_view("root").padding(16).children(content))
        if args.font:
            app.run()
            return

        app.step()
        click(app, table.table_header_bounds(0))
        app.queue_key("down", "right", CTRL)
        app.step()
        assert app.dispatch() == 3
        assert table.current_cell(0, 0) == "Design feedback"
        assert table.table_column_layout(0).display_index == 1
        assert table.table_column_layout(0).layout.width == 220
        app.step()
        if args.content:
            x, y, _, h = app.bounds(subject_art)
            cell_x, cell_y, cell_w, cell_h = table.table_cell_bounds(0, 0)
            assert cell_x <= x < cell_x + cell_w and cell_y <= y and y + h <= cell_y + cell_h
        click(app, table.table_row_header_bounds(80))
        if args.multi:
            app.queue_key("down", "down", SHIFT)
        app.step()
        app.dispatch()
        assert opened_row == 80
        print("The inbox sorted by subject, moved a column and opened a row by key.")
        if args.multi:
            assert set(table.table_selection_set()) == {DataTableSelectionPair(80),
                                                       DataTableSelectionPair(926)}
            assert len(selection_changes) == 2
            click(app, app.bounds(archive))
            app.step()
            app.dispatch()
            assert visible_keys == [410] and table.current_cell(0, 0) == "Weekly update"
            assert table.table_selection_set() == ()
            print("The inbox selected and archived two messages.")


if __name__ == "__main__":
    main()
