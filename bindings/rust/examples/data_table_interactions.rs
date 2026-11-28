// SPDX-License-Identifier: MIT
//! A keyed inbox with exact DataTable events. Pass --multi to archive selections,
//! --content for a custom cell and heading, or --font PATH to open it in SDL.
use cui_builders::{
    App, DataTableColumnChangeV1 as ColumnChange, DataTableColumnLayout,
    DataTableContextTargetV1 as Target, DataTableInteractionV1 as Operation,
    DataTableRowHeaderReasonV1 as RowAction, DataTableSelectionMode,
    DataTableSortDirectionV1 as Sort, Error, Key, Kind, Phase, Result,
};
use std::{
    cell::{Cell, RefCell},
    rc::Rc,
};

fn main() -> Result<()> {
    let args: Vec<_> = std::env::args().skip(1).collect();
    let multi = args.iter().any(|arg| arg == "--multi");
    let custom_content = args.iter().any(|arg| arg == "--content");
    let font = args
        .iter()
        .position(|arg| arg == "--font")
        .map(|index| args.get(index + 1).expect("--font requires a path"));
    let mut app = if let Some(path) = font {
        App::sdl(540., 360., "Workspace inbox", path)?
    } else {
        App::headless(540., 360.)?
    };
    if !app.supports_data_table_interactions() {
        return Err(Error::DATA_TABLE_INTERACTIONS_UNAVAILABLE);
    }

    if !app.supports_data_table_columns() {
        return Err(Error::DATA_TABLE_COLUMNS_UNAVAILABLE);
    }
    if !app.supports_data_table_column_events() {
        return Err(Error::DATA_TABLE_COLUMN_EVENTS_UNAVAILABLE);
    }

    if !app.supports_data_table_row_headers() {
        return Err(Error::DATA_TABLE_ROW_HEADERS_UNAVAILABLE);
    }
    if !app.supports_data_table_row_header_events() {
        return Err(Error::DATA_TABLE_ROW_HEADER_EVENTS_UNAVAILABLE);
    }

    let headers = ["Subject", "Sender"];
    let messages: [&[&str]; 3] = [
        &["Release notes", "Build team"],
        &["Design review", "Morgan"],
        &["Workspace audit", "Taylor"],
    ];
    let keys = [101, 205, 375];
    let root = app
        .build_root(Kind::RootView, "root")?
        .root_padding(16.)?
        .finish();
    let content = app
        .build_child(root, Kind::Column, "content")?
        .gap_units(2.)?
        .finish();
    app.build_child(content, Kind::Label, "title")?
        .text("Inbox")?
        .finish();
    let pending = Rc::new(RefCell::new(Vec::new()));
    let queued = pending.clone();
    let pending_columns = Rc::new(RefCell::new(Vec::new()));
    let queued_columns = pending_columns.clone();
    let pending_headers = Rc::new(RefCell::new(Vec::new()));
    let queued_headers = pending_headers.clone();
    let inbox = app
        .build_child(content, Kind::DataTable, "inbox")?
        .data_table_keyed(&headers, &messages, &keys)?
        .data_table_selection_mode(if multi {
            DataTableSelectionMode::Row
        } else {
            DataTableSelectionMode::Cell
        })?
        .visual_size(416., 156.)?
        .configure_table_row_headers(true, 0.)?
        .on_data_table_row_header_event(move |event| {
            queued_headers
                .borrow_mut()
                .push((event.reason, event.row_key));
        })?
        .configure_table_columns(Some(&[
            DataTableColumnLayout {
                width: 178.,
                minimum: 108.,
                maximum: 260.,
                resizable: true,
                movable: true,
            },
            DataTableColumnLayout {
                width: 142.,
                minimum: 100.,
                maximum: 200.,
                resizable: true,
                movable: true,
            },
        ]))?
        .on_data_table_column_event(move |event| {
            queued_columns
                .borrow_mut()
                .push((event.column, event.change));
        })?
        .on_data_table_interaction(move |event| {
            queued.borrow_mut().push(event.interaction);
        })?
        .finish();
    let subject_art = if custom_content {
        let subject = app
            .build_data_table_content(inbox, 205, 0, "review-subject")?
            .gap_units(1.5)?
            .finish();
        app.build_child(subject, Kind::Badge, "unread")?
            .text("New")?
            .finish();
        let label = app
            .build_child(subject, Kind::Label, "subject")?
            .text(messages[1][0])?
            .finish();
        let header = app
            .build_data_table_content(inbox, 0, 1, "sender-heading")?
            .finish();
        app.build_child(header, Kind::Label, "sender")?
            .text("From")?
            .finish();
        Some(label)
    } else {
        None
    };
    let status = app
        .build_child(content, Kind::Label, "status")?
        .text(if multi {
            "Shift+Down selects a range."
        } else {
            "Select a cell or sort a column."
        })?
        .finish();

    let layout_status = app
        .build_child(content, Kind::Label, "layout-status")?
        .text("Drag a header edge to resize. Drag the header to move.")?
        .finish();

    let header_status = app
        .build_child(content, Kind::Label, "header-status")?
        .text("Choose a row number to open a message.")?
        .finish();

    let selected_count = Rc::new(Cell::new(None));
    let archive_requested = Rc::new(Cell::new(false));
    let archive = if multi {
        app.configure_table_multi_selection(inbox, 64)?;
        let count = selected_count.clone();
        app.on_data_table_selection_set(inbox, move |change| count.set(Some(change.value.len())))?;
        let requested = archive_requested.clone();
        let button = app
            .build_child(content, Kind::Button, "archive")?
            .text("Archive selected")?
            .on_click(move || requested.set(true))?
            .finish();
        app.component_disabled(button, true)?;
        Some(button)
    } else {
        None
    };

    let mut visible = vec![0, 1, 2];
    let refresh = |app: &mut App, order: &[usize]| -> Result<()> {
        let rows: Vec<_> = order.iter().map(|&row| messages[row]).collect();
        let keys: Vec<_> = order.iter().map(|&row| keys[row]).collect();
        app.data_table_keyed(inbox, &headers, &rows, &keys)?;
        Ok(())
    };
    let mut update = |app: &mut App| -> Result<()> {
        for (column, change) in pending_columns.borrow_mut().drain(..) {
            let name = headers[usize::from(column - 1)];
            let message = match change {
                ColumnChange::Width { width, .. } => format!("{name} is {width:.0} points wide"),
                ColumnChange::Move { index, .. } => format!("{name} moved to column {}", index + 1),
                _ => continue,
            };
            app.text(layout_status, &message)?;
        }
        for operation in pending.borrow_mut().drain(..) {
            match operation {
                Operation::Sort {
                    column, direction, ..
                } => {
                    let index = usize::from(column - 1);
                    match direction {
                        Sort::Default => visible.sort_unstable(),
                        Sort::Ascending => visible.sort_by_key(|&row| messages[row][index]),
                        Sort::Descending => {
                            visible.sort_by_key(|&row| std::cmp::Reverse(messages[row][index]))
                        }
                    }
                    refresh(app, &visible)?;
                    app.text(status, &format!("Sorted by {}", headers[index]))?;
                }
                Operation::Selection { row_key, .. } if !multi => {
                    app.text(status, &format!("Selected message {row_key}"))?;
                }
                Operation::Activation { row_key, .. } => {
                    app.text(status, &format!("Opened message {row_key}"))?;
                }
                Operation::Context(Target::Cell { row_key, .. }) => {
                    app.text(status, &format!("Message actions for {row_key}"))?;
                }
                Operation::Context(Target::ColumnHeader { column }) => {
                    app.text(
                        status,
                        &format!("Column actions for {}", headers[usize::from(column - 1)]),
                    )?;
                }
                _ => {}
            }
        }
        for (action, key) in pending_headers.borrow_mut().drain(..) {
            let message = match action {
                RowAction::Activate => format!("Opened message {key}"),
                RowAction::ContextRequest => format!("Message actions for {key}"),
                _ => continue,
            };
            app.text(header_status, &message)?;
        }
        if let Some(button) = archive {
            if let Some(count) = selected_count.take() {
                app.text(status, &format!("{count} selected"))?;
                app.component_disabled(button, count == 0)?;
            }
            if archive_requested.replace(false) {
                let selection = app.table_selection_set(inbox)?;
                visible.retain(|&row| !selection.iter().any(|pair| pair.row_key == keys[row]));
                refresh(app, &visible)?;
                app.component_disabled(button, true)?;
                app.text(status, &format!("Archived {} messages", selection.len()))?;
            }
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(update);
    }

    app.step(0.016)?;
    let header = app.data_table_header_bounds(inbox, 0)?;
    let y = header.y + header.height / 2.;
    let edge = header.x + header.width - 6.;
    app.pointer(Phase::Down, edge, y)?;
    app.pointer(Phase::Move, edge + 16., y)?;
    app.pointer(Phase::Up, edge + 16., y)?;
    app.frame(0.016)?;
    update(&mut app)?;
    let x = header.x + header.width / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.key(true, Key::Right, 2, false)?;
    app.frame(0.016)?;
    update(&mut app)?;
    app.step(0.016)?;
    assert_eq!(app.data_table_cell(inbox, 0, 0)?, "Design review");
    if let Some(subject) = subject_art {
        let label = app.bounds(subject)?;
        let cell = app.data_table_cell_bounds(inbox, 0, 0)?;
        assert!(label.x >= cell.x && label.x < cell.x + cell.width);
        assert!(label.y >= cell.y && label.y + label.height <= cell.y + cell.height);
    }
    assert_eq!(app.editable_text(status)?, "Sorted by Subject");
    let layout = app.table_column_layout(inbox, 0)?;
    assert_eq!((layout.layout.width, layout.display_index), (194., 1));
    assert_eq!(
        app.editable_text(layout_status)?,
        "Subject moved to column 2"
    );
    if let Some(button) = archive {
        let row = app.table_row_header_bounds(inbox, 205)?;
        let x = row.x + row.width / 2.;
        let y = row.y + row.height / 2.;
        app.pointer(Phase::Down, x, y)?;
        app.pointer(Phase::Up, x, y)?;
        app.key(true, Key::Down, 1, false)?;
        app.frame(0.016)?;
        update(&mut app)?;
        assert_eq!(app.table_selection_set(inbox)?.len(), 2);
        app.step(0.016)?;

        let bounds = app.bounds(button)?;
        let x = bounds.x + bounds.width / 2.;
        let y = bounds.y + bounds.height / 2.;
        app.pointer(Phase::Down, x, y)?;
        app.pointer(Phase::Up, x, y)?;
        app.frame(0.016)?;
        update(&mut app)?;
        assert_eq!(app.editable_text(status)?, "Archived 2 messages");
        assert_eq!(app.data_table_cell(inbox, 0, 0)?, "Workspace audit");
        assert!(app.table_selection_set(inbox)?.is_empty());
        println!("Archived the selected range. Workspace audit remains.");
        return Ok(());
    }
    let row = app.table_row_header_bounds(inbox, 205)?;
    let x = row.x + row.width / 2.;
    let y = row.y + row.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.frame(0.016)?;
    update(&mut app)?;
    assert_eq!(app.editable_text(header_status)?, "Opened message 205");
    println!("Sorted inbox by subject and opened message 205 from its row header.");
    Ok(())
}
