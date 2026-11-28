// SPDX-License-Identifier: MIT
use cui_builders::{
    ActivationSourceV1, App, ButtonGroupMode, DataTableContextTargetV1,
    DataTableInteractionV1 as Operation, DataTableSelectionMode, DataTableSortDirectionV1 as Sort,
    Error, InteractionNotificationCategoryV1, InteractionNotificationV1, Key, Kind, Node,
    NotificationV1, Phase, PointerButton, RawHandle, Rect, ValueNotificationV1,
    NOTIFICATION_PROTOCOL_ERROR,
};
use std::{cell::RefCell, rc::Rc};

const HEADERS: &[&str] = &["Subject", "Status"];
const ROWS: &[&[&str]] = &[&["Notes", "Draft"], &["Guide", "Ready"]];
const KEYS: &[u32] = &[11, u32::MAX];

fn table(app: &mut App, parent: Node) -> Node {
    app.build_child(parent, Kind::DataTable, "table")
        .unwrap()
        .data_table_keyed(HEADERS, ROWS, KEYS)
        .unwrap()
        .data_table_selection_mode(DataTableSelectionMode::Cell)
        .unwrap()
        .visual_size(360., 180.)
        .unwrap()
        .finish()
}

fn press(app: &mut App, rect: Rect, button: PointerButton) {
    let (x, y) = (rect.x + rect.width / 2., rect.y + rect.height / 2.);
    app.pointer_button(Phase::Down, button, x, y).unwrap();
    app.pointer_button(Phase::Up, button, x, y).unwrap();
}

#[test]
fn ordered_callbacks_with_legacy_summaries_and_button_group() {
    let mut app = App::headless(560., 378.).unwrap();
    assert!(app.supports_data_table_interactions());
    assert!(app
        .interaction_notification_categories_v1()
        .unwrap()
        .contains(&InteractionNotificationCategoryV1::DataTableInteraction));
    let root = app.root(Kind::Column, "root").unwrap();
    let table = table(&mut app, root);
    let group = app
        .build_button_group(Some(root), "actions")
        .unwrap()
        .finish();
    let refresh = app.child(group, Kind::Button, "refresh").unwrap();
    app.text(refresh, "Refresh").unwrap();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])
        .unwrap();
    let group_events = Rc::new(RefCell::new(Vec::new()));
    let captured = group_events.clone();
    app.on_button_group_change(group, move |change| {
        captured.borrow_mut().push(
            change
                .selected
                .iter()
                .map(|item| item.node)
                .collect::<Vec<_>>(),
        );
    })
    .unwrap();

    let summaries = Rc::new(RefCell::new(Vec::new()));
    let captured = summaries.clone();
    app.on_change_event(table, move |event| {
        captured.borrow_mut().push(event.text.clone());
    })
    .unwrap();
    app.step(0.016).unwrap();
    let first = app.data_table_cell_bounds(table, 0, 0).unwrap();
    press(&mut app, first, PointerButton::Primary);
    app.step(0.016).unwrap();
    assert!(matches!(
        app.poll_interaction_notification_v1().unwrap(),
        Some(InteractionNotificationV1::Value(
            ValueNotificationV1::TableChange(_, _)
        ))
    ));
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());

    let exact = Rc::new(RefCell::new(Vec::new()));
    let captured = exact.clone();
    app.on_data_table_interaction(table, move |notice| {
        captured.borrow_mut().push(notice.clone());
    })
    .unwrap();
    app.data_table_keyed(
        table,
        HEADERS,
        &[&["Notes", "Revised"], &["Guide", "Ready"]],
        KEYS,
    )
    .unwrap();
    app.step(0.016).unwrap();
    let heading = app.data_table_header_bounds(table, 1).unwrap();
    let body = app.data_table_cell_bounds(table, 1, 1).unwrap();
    press(&mut app, body, PointerButton::Primary);
    app.key(true, Key::Enter, 0, false).unwrap();
    press(&mut app, heading, PointerButton::Primary);
    press(&mut app, heading, PointerButton::Primary);
    press(&mut app, heading, PointerButton::Secondary);
    app.step(0.016).unwrap();
    assert!(exact.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 8);
    assert_eq!(app.dispatch().unwrap(), 0);

    let cell_activation = Operation::Activation {
        row_key: u32::MAX,
        column: 2,
    };
    let expected = [
        (
            Operation::Selection {
                previous_row_key: 11,
                row_key: u32::MAX,
                previous_column: 1,
                column: 2,
                mode: DataTableSelectionMode::Cell,
            },
            1,
        ),
        (cell_activation, 1),
        (cell_activation, 2),
        (
            Operation::Sort {
                previous_column: 0,
                column: 2,
                previous_direction: Sort::Default,
                direction: Sort::Ascending,
            },
            4,
        ),
        (
            Operation::Sort {
                previous_column: 2,
                column: 2,
                previous_direction: Sort::Ascending,
                direction: Sort::Descending,
            },
            6,
        ),
        (
            Operation::Context(DataTableContextTargetV1::ColumnHeader { column: 2 }),
            7,
        ),
    ];
    for (i, (notice, (operation, index))) in exact.borrow().iter().zip(expected).enumerate() {
        assert_eq!(notice.interaction, operation);
        assert_eq!(notice.event_index, Some(index));
        assert_eq!(notice.metadata.node, Some(table));
        assert!(notice.metadata.has_frame);
        assert_eq!(notice.metadata.frame, exact.borrow()[0].metadata.frame);
        let source = if i == 2 {
            ActivationSourceV1::Keyboard
        } else {
            ActivationSourceV1::Pointer
        };
        assert_eq!(notice.source, Some(source));
    }
    assert_eq!(exact.borrow().len(), 6);
    assert_eq!(summaries.borrow().len(), 2);
    assert!(summaries.borrow()[0].contains("\"reason\":\"selection\""));
    assert!(summaries.borrow()[1].contains("\"reason\":\"sort\""));

    let trigger = app.bounds(refresh).unwrap();
    press(&mut app, trigger, PointerButton::Primary);
    app.step(0.016).unwrap();
    assert!(app.dispatch().unwrap() > 0);
    assert_eq!(group_events.borrow().as_slice(), &[vec![Some(refresh)]]);

    press(&mut app, heading, PointerButton::Primary);
    app.step(0.016).unwrap();
    app.clear_data_table_interaction_handler(table).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(exact.borrow().len(), 6);
    assert!(summaries.borrow()[2].contains("\"reason\":\"sort\""));

    press(&mut app, body, PointerButton::Secondary);
    app.step(0.016).unwrap();
    app.set_data_table_interaction_capture(table, false)
        .unwrap();
    assert!(matches!(
        app.poll_interaction_notification_v1().unwrap(),
        Some(InteractionNotificationV1::DataTableInteraction(event))
            if event.interaction == Operation::Context(
                DataTableContextTargetV1::Cell { row_key: u32::MAX, column: 2 })
    ));
    press(&mut app, body, PointerButton::Secondary);
    app.step(0.016).unwrap();
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
    drop(app);
    assert_eq!(exact.borrow()[0].interaction, expected[0].0);
}

#[test]
fn manual_queue_and_subtree_removal() {
    let mut app = App::headless(560., 378.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let panel = app.child(root, Kind::Column, "panel").unwrap();
    let empty = app.child(root, Kind::DataTable, "empty").unwrap();
    assert!(app.set_data_table_interaction_capture(empty, true).is_err());
    assert!(app.set_data_table_interaction_capture(root, true).is_err());
    let table = table(&mut app, panel);
    app.set_data_table_interaction_capture(table, true).unwrap();
    app.step(0.016).unwrap();
    let header = app.data_table_header_bounds(table, 0).unwrap();
    press(&mut app, header, PointerButton::Secondary);
    app.step(0.016).unwrap();
    assert!(app.poll_notification_v1().unwrap().is_none());
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());

    press(&mut app, header, PointerButton::Primary);
    app.step(0.016).unwrap();
    assert!(matches!(
        app.poll_interaction_notification_v1().unwrap(),
        Some(InteractionNotificationV1::DataTableInteraction(event))
            if event.metadata.node == Some(table)
                && matches!(event.interaction, Operation::Sort { column: 1, .. })
    ));
    assert!(matches!(
        app.poll_notification_v1().unwrap(),
        Some(NotificationV1::TableChange(_, _))
    ));

    app.component_disabled(table, true).unwrap();
    app.step(0.016).unwrap();
    press(&mut app, header, PointerButton::Primary);
    app.step(0.016).unwrap();
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
    app.component_disabled(table, false).unwrap();
    app.step(0.016).unwrap();

    let scope = Rc::new(());
    let weak = Rc::downgrade(&scope);
    app.on_data_table_interaction(table, move |_| {
        let _ = &scope;
    })
    .unwrap();
    press(&mut app, header, PointerButton::Primary);
    app.step(0.016).unwrap();
    app.remove(panel).unwrap();
    assert!(app.clear_data_table_interaction_handler(table).is_err());
    assert!(weak.upgrade().is_none());
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
}

#[test]
fn app_close_releases_interaction_handler() {
    let mut app = App::headless(560., 378.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let table = table(&mut app, root);
    let scope = Rc::new(());
    let weak = Rc::downgrade(&scope);
    app.on_data_table_interaction(table, move |_| {
        let _ = &scope;
    })
    .unwrap();
    assert!(weak.upgrade().is_some());
    app.close().unwrap();
    assert!(weak.upgrade().is_none());
}

#[test]
fn optional_provider_and_wire_validation() {
    let Ok(mode) = std::env::var("CUI_DATA_TABLE_INTERACTION_FIXTURE") else {
        return;
    };
    let mut app = App::headless(560., 378.).unwrap();
    if mode == "no-category" {
        assert!(!app.supports_data_table_interactions());
        let root = app.root(Kind::Column, "root").unwrap();
        let table = table(&mut app, root);
        assert_eq!(
            app.on_data_table_interaction(table, |_| {}).err(),
            Some(Error::DATA_TABLE_INTERACTIONS_UNAVAILABLE),
        );
        app.step(0.016).unwrap();
        let bounds = app.data_table_cell_bounds(table, 0, 0).unwrap();
        press(&mut app, bounds, PointerButton::Primary);
        app.step(0.016).unwrap();
        assert!(matches!(
            app.poll_notification_v1().unwrap(),
            Some(NotificationV1::TableChange(_, _))
        ));
        return;
    }
    let result = app.poll_interaction_notification_v1();
    if matches!(
        mode.as_str(),
        "wrong-phase" | "wrong-target" | "unknown-source"
    ) {
        assert_eq!(result.unwrap_err(), NOTIFICATION_PROTOCOL_ERROR);
        return;
    }
    let Some(InteractionNotificationV1::DataTableInteraction(event)) = result.unwrap() else {
        panic!("expected context request");
    };
    assert_eq!(event.metadata.frame, u64::MAX);
    assert_eq!(
        event.metadata.handle,
        RawHandle {
            slot: u32::MAX,
            generation: u32::MAX - 1
        }
    );
    assert!(event.metadata.node.is_none());
    assert_eq!(event.source, None);
    assert_eq!(event.event_index, (mode == "index-only").then_some(0));
    assert_eq!(
        event.interaction,
        Operation::Context(DataTableContextTargetV1::Cell {
            row_key: u32::MAX,
            column: 16
        })
    );
}

fn column_layouts() -> [cui_builders::DataTableColumnLayout; 2] {
    use cui_builders::DataTableColumnLayout;
    [
        DataTableColumnLayout {
            width: 104.,
            minimum: 80.,
            maximum: 150.,
            resizable: true,
            movable: true,
        },
        DataTableColumnLayout {
            movable: true,
            ..DataTableColumnLayout::fixed(112.)
        },
    ]
}

fn resize_column(app: &mut App, table: Node, deltas: &[f32]) {
    let header = app.data_table_header_bounds(table, 0).unwrap();
    let (x, y) = (header.x + header.width - 6., header.y + header.height / 2.);
    app.pointer(Phase::Down, x, y).unwrap();
    for &delta in deltas {
        app.pointer(Phase::Move, x + delta, y).unwrap();
    }
    app.pointer(Phase::Up, x + deltas.last().unwrap(), y)
        .unwrap();
}

#[test]
fn column_geometry_with_independent_sort_and_manual_poll() {
    use cui_builders::{
        DataTableColumnChangeV1 as Change, DataTableColumnLayout, DataTableColumnState,
    };

    let mut app = App::headless(540., 370.).unwrap();
    assert!(app.supports_data_table_columns());
    assert!(app.supports_data_table_column_events());
    assert!(app
        .interaction_notification_categories_v1()
        .unwrap()
        .contains(&InteractionNotificationCategoryV1::DataTableColumn));
    let root = app.root(Kind::Column, "root").unwrap();
    let seen = Rc::new(RefCell::new(Vec::new()));
    let capture = seen.clone();
    let table = app
        .build_child(root, Kind::DataTable, "table")
        .unwrap()
        .data_table_keyed(HEADERS, ROWS, KEYS)
        .unwrap()
        .configure_table_columns(Some(&column_layouts()))
        .unwrap()
        .on_data_table_column_event(move |event| capture.borrow_mut().push(event.clone()))
        .unwrap()
        .visual_size(360., 180.)
        .unwrap()
        .finish();
    let sorted = Rc::new(RefCell::new(0));
    let sorts = sorted.clone();
    app.on_data_table_interaction(table, move |event| {
        if matches!(event.interaction, Operation::Sort { .. }) {
            *sorts.borrow_mut() += 1;
        }
    })
    .unwrap();
    let mut invalid = column_layouts();
    invalid[0].maximum = f32::NAN;
    assert_eq!(
        app.configure_table_columns(table, Some(&invalid)).err(),
        Some(Error(3))
    );
    assert_eq!(
        app.table_column_layout(table, 0).unwrap(),
        DataTableColumnState {
            layout: column_layouts()[0],
            display_index: 0,
        }
    );

    app.step(0.016).unwrap();
    resize_column(&mut app, table, &[10., 100.]);
    app.step(0.016).unwrap();
    assert!(seen.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 2);
    for (index, (previous_width, width)) in [(104., 114.), (114., 150.)].into_iter().enumerate() {
        let entries = seen.borrow();
        let event = &entries[index];
        assert_eq!(event.metadata.node, Some(table));
        assert_eq!(event.metadata.frame, entries[0].metadata.frame);
        assert_eq!(event.source, Some(ActivationSourceV1::Pointer));
        assert_eq!(event.event_index, Some(index as u32 + 1));
        assert_eq!(event.column, 1);
        assert_eq!(
            event.change,
            Change::Width {
                previous_width,
                width
            }
        );
    }

    let header = app.data_table_header_bounds(table, 0).unwrap();
    press(&mut app, header, PointerButton::Primary);
    app.key(true, Key::Right, 2, false).unwrap();
    app.step(0.016).unwrap();
    app.dispatch().unwrap();
    assert_eq!(*sorted.borrow(), 1);
    let event = seen.borrow()[2].clone();
    assert_eq!(event.column, 1);
    assert_eq!(event.source, Some(ActivationSourceV1::Keyboard));
    assert_eq!(event.event_index, Some(2));
    assert_eq!(
        event.change,
        Change::Move {
            previous_index: 0,
            index: 1
        }
    );

    app.data_table_keyed(table, HEADERS, &[ROWS[1], ROWS[0]], &[KEYS[1], KEYS[0]])
        .unwrap();
    let layout = app.table_column_layout(table, 0).unwrap();
    assert_eq!((layout.layout.width, layout.display_index), (150., 1));

    app.clear_data_table_column_event_handler(table).unwrap();
    app.step(0.016).unwrap();
    resize_column(&mut app, table, &[-30.]);
    app.step(0.016).unwrap();
    let Some(InteractionNotificationV1::DataTableColumn(manual)) =
        app.poll_interaction_notification_v1().unwrap()
    else {
        panic!("expected the copied resize");
    };
    assert_eq!(
        manual.change,
        Change::Width {
            previous_width: 150.,
            width: 120.
        }
    );
    app.data_table(table, HEADERS, ROWS).unwrap();
    assert_eq!(
        app.table_column_layout(table, 0).unwrap(),
        DataTableColumnState {
            layout: DataTableColumnLayout {
                minimum: 20.,
                ..DataTableColumnLayout::fixed(100.)
            },
            display_index: 0,
        }
    );
    app.configure_table_columns(table, Some(&column_layouts()))
        .unwrap();
    app.configure_table_columns(table, None).unwrap();
    assert_eq!(
        app.table_column_layout(table, 0).unwrap().layout.width,
        100.
    );
    assert_eq!(
        event.change,
        Change::Move {
            previous_index: 0,
            index: 1
        }
    );
}

#[test]
fn column_optional_provider() {
    use cui_builders::DataTableColumnChangeV1;

    let Ok(mode) = std::env::var("CUI_DATA_TABLE_INTERACTION_FIXTURE") else {
        return;
    };
    let mut app = App::headless(540., 370.).unwrap();
    assert!(app.supports_data_table_columns());
    assert_eq!(
        app.supports_data_table_column_events(),
        mode != "no-category"
    );
    if mode == "no-category" {
        let root = app.root(Kind::Column, "root").unwrap();
        let table = table(&mut app, root);
        app.configure_table_columns(table, Some(&column_layouts()))
            .unwrap();
        assert_eq!(
            app.set_data_table_column_event_capture(table, true).err(),
            Some(Error::DATA_TABLE_COLUMN_EVENTS_UNAVAILABLE)
        );
        app.step(0.016).unwrap();
        resize_column(&mut app, table, &[10.]);
        app.step(0.016).unwrap();
        assert_eq!(
            app.table_column_layout(table, 0).unwrap().layout.width,
            114.
        );
        return;
    }
    let message = app.poll_interaction_notification_v1();
    if mode == "geometry-nan" {
        assert_eq!(message.unwrap_err(), NOTIFICATION_PROTOCOL_ERROR);
        return;
    }
    let Some(InteractionNotificationV1::DataTableColumn(event)) = message.unwrap() else {
        panic!("expected a column change");
    };
    assert_eq!(event.column, 16);
    assert!(event.metadata.node.is_none());
    assert_eq!(event.event_index, Some(0));
    assert_eq!(event.source, None);
    assert_eq!(
        event.change,
        DataTableColumnChangeV1::Move {
            previous_index: 0,
            index: 15
        }
    );
}

#[test]
fn passive_content_follows_keyed_rows_and_source_columns() {
    use cui_builders::DataTableColumnLayout;

    let mut app = App::headless(560., 378.).unwrap();
    assert!(app.supports_data_table_content());
    let root = app.root(Kind::Column, "root").unwrap();
    let table = table(&mut app, root);
    let movable = DataTableColumnLayout {
        movable: true,
        ..DataTableColumnLayout::fixed(110.)
    };
    app.configure_table_columns(table, Some(&[movable, movable]))
        .unwrap();
    let slot = app
        .build_data_table_content(table, u32::MAX, 0, "guide")
        .unwrap()
        .finish();
    let subject = app
        .build_child(slot, Kind::Label, "subject")
        .unwrap()
        .text("Guide")
        .unwrap()
        .finish();
    let heading = app
        .build_data_table_content(table, 0, 1, "status")
        .unwrap()
        .finish();
    let stage = app
        .build_child(heading, Kind::Label, "heading")
        .unwrap()
        .text("Stage")
        .unwrap()
        .finish();
    assert!(app
        .build_data_table_content(table, u32::MAX, 0, "duplicate")
        .is_err());
    assert!(app
        .build_data_table_content(root, 0, 0, "wrong-owner")
        .is_err());
    assert!(app
        .build_data_table_content(table, 99, 0, "missing")
        .is_err());
    assert!(app.child(slot, Kind::Button, "active").is_err());

    app.step(0.016).unwrap();
    let before = app.bounds(subject).unwrap();
    let trigger = app.data_table_header_bounds(table, 0).unwrap();
    press(&mut app, trigger, PointerButton::Primary);
    app.key(true, Key::Right, 2, false).unwrap();
    app.step(0.016).unwrap();
    app.data_table_keyed(table, HEADERS, &[ROWS[1], ROWS[0]], &[KEYS[1], KEYS[0]])
        .unwrap();
    app.step(0.016).unwrap();
    let after = app.bounds(subject).unwrap();
    let cell = app.data_table_cell_bounds(table, 0, 0).unwrap();
    let stage = app.bounds(stage).unwrap();
    let status = app.data_table_header_bounds(table, 1).unwrap();
    assert!(after.x > before.x && after.y < before.y && after.x >= cell.x && after.y >= cell.y);
    assert!(stage.x >= status.x && stage.x + stage.width <= status.x + status.width);
    app.remove(slot).unwrap();
    assert!(app.bounds(subject).is_err());
}

#[test]
fn loading_keeps_the_matrix_but_pauses_paging_until_cleared() {
    let mut app = App::headless(540., 370.).unwrap();
    assert!(app.supports_data_table_loading());
    let root = app.root(Kind::Column, "root").unwrap();
    let table = app
        .build_child(root, Kind::DataTable, "inbox")
        .unwrap()
        .data_table_keyed(HEADERS, ROWS, KEYS)
        .unwrap()
        .table_loading(true)
        .unwrap()
        .data_table_load_more(16)
        .unwrap()
        .finish();
    app.step(0.016).unwrap();
    assert!(app.data_table_cell_bounds(table, 0, 0).is_err());
    assert!(app.poll_data_table_load_more(table).unwrap().is_none());
    app.data_table_keyed(table, HEADERS, &[ROWS[0]], &[11])
        .unwrap();
    app.step(0.016).unwrap();
    assert!(app.data_table_cell_bounds(table, 0, 0).is_err());
    app.set_data_table_loading(table, false).unwrap();
    app.step(0.016).unwrap();
    assert!(app.data_table_cell_bounds(table, 0, 0).is_ok());
    assert_eq!(
        app.poll_data_table_load_more(table)
            .unwrap()
            .unwrap()
            .last_row_key,
        11
    );
}

#[test]
fn pinned_columns_keep_current_geometry_during_horizontal_scroll() {
    let mut app = App::headless(360., 280.).unwrap();
    assert!(app.supports_data_table_column_pinning());
    let root = app.root(Kind::Column, "root").unwrap();
    let table = app
        .build_child(root, Kind::DataTable, "table")
        .unwrap()
        .data_table_keyed(HEADERS, ROWS, KEYS)
        .unwrap()
        .visual_size(168., 160.)
        .unwrap()
        .pin_table_columns(1)
        .unwrap()
        .finish();
    app.step(0.016).unwrap();
    assert_eq!(app.table_pinned_column_count(table).unwrap(), 1);
    let fixed = app.data_table_cell_bounds(table, 0, 0).unwrap();
    let moving = app.data_table_cell_bounds(table, 0, 1).unwrap();
    app.scroll(moving.x + 8., moving.y + 8., -1., 0.).unwrap();
    app.step(0.016).unwrap();
    assert_eq!(app.data_table_cell_bounds(table, 0, 0).unwrap().x, fixed.x);
    assert!(app.data_table_cell_bounds(table, 0, 1).unwrap().x < moving.x);
    assert_eq!(app.pin_table_columns(table, 3).err(), Some(Error(3)));
    app.data_table_keyed(table, HEADERS, &[ROWS[1]], &[u32::MAX])
        .unwrap();
    app.configure_table_columns(table, None).unwrap();
    assert_eq!(app.table_pinned_column_count(table).unwrap(), 1);
    app.data_table(table, HEADERS, &[ROWS[1]]).unwrap();
    assert_eq!(app.table_pinned_column_count(table).unwrap(), 0);
    app.step(0.016).unwrap();
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
}

#[test]
fn row_headers_preserve_cell_selection_and_dispatch_owned_events() {
    use cui_builders::DataTableRowHeaderReasonV1 as Reason;

    let mut app = App::headless(560., 378.).unwrap();
    assert!(app.supports_data_table_row_headers());
    assert!(app.supports_data_table_row_header_events());
    assert!(app
        .interaction_notification_categories_v1()
        .unwrap()
        .contains(&InteractionNotificationCategoryV1::DataTableRowHeader));
    let root = app.root(Kind::Column, "root").unwrap();
    let inbox = table(&mut app, root);
    for width in [15., 257., f32::NAN] {
        assert!(app.configure_table_row_headers(inbox, true, width).is_err());
    }
    app.configure_table_row_headers(inbox, true, 64.).unwrap();
    app.step(0.016).unwrap();
    let header = app.table_row_header_bounds(inbox, u32::MAX).unwrap();
    assert_eq!(header.width, 64.);
    press(&mut app, header, PointerButton::Primary);
    app.step(0.016).unwrap();
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());

    let cell = app.data_table_cell_bounds(inbox, 0, 1).unwrap();
    press(&mut app, cell, PointerButton::Primary);
    app.step(0.016).unwrap();
    assert!(matches!(
        app.poll_interaction_notification_v1().unwrap(),
        Some(InteractionNotificationV1::Value(
            ValueNotificationV1::TableChange(_, _)
        ))
    ));
    let selection = app.data_table_state(inbox).unwrap();
    assert_eq!((selection.row, selection.column), (11, 2));
    let events = Rc::new(RefCell::new(Vec::new()));
    let received = events.clone();
    app.on_data_table_row_header_event(inbox, move |event| {
        received.borrow_mut().push(event.clone());
    })
    .unwrap();
    let other = app.table_row_header_bounds(inbox, 11).unwrap();
    press(&mut app, other, PointerButton::Secondary);
    press(&mut app, header, PointerButton::Primary);
    press(&mut app, header, PointerButton::Primary);
    app.key(true, Key::Enter, 0, false).unwrap();
    app.step(0.016).unwrap();
    assert!(events.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 4);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(app.data_table_state(inbox).unwrap(), selection);
    {
        let events = events.borrow();
        assert_eq!(events.len(), 4);
        let expected = [
            (11, Reason::ContextRequest, ActivationSourceV1::Pointer, 0),
            (u32::MAX, Reason::Activate, ActivationSourceV1::Pointer, 3),
            (u32::MAX, Reason::Activate, ActivationSourceV1::Pointer, 5),
            (u32::MAX, Reason::Activate, ActivationSourceV1::Keyboard, 6),
        ];
        for (event, (key, reason, source, index)) in events.iter().zip(expected) {
            assert_eq!(event.metadata.node, Some(inbox));
            assert_eq!(event.metadata.frame, events[0].metadata.frame);
            assert_eq!(event.row_key, key);
            assert_eq!(event.reason, reason);
            assert_eq!(event.source, Some(source));
            assert_eq!(event.event_index, Some(index));
        }
    }

    app.data_table_keyed(inbox, HEADERS, &[ROWS[1], ROWS[0]], &[u32::MAX, 11])
        .unwrap();
    app.step(0.016).unwrap();
    let moved = app.table_row_header_bounds(inbox, u32::MAX).unwrap();
    assert_eq!(moved.width, 64.);
    assert!(moved.y < header.y);
    press(&mut app, moved, PointerButton::Primary);
    app.step(0.016).unwrap();
    app.clear_data_table_row_header_event_handler(inbox)
        .unwrap();
    app.set_data_table_row_header_event_capture(inbox, false)
        .unwrap();
    let Some(InteractionNotificationV1::DataTableRowHeader(queued)) =
        app.poll_interaction_notification_v1().unwrap()
    else {
        panic!("missing queued activation after disabling capture");
    };
    assert_eq!(queued.row_key, u32::MAX);
    assert_eq!(queued.reason, Reason::Activate);
    assert_eq!(events.borrow().len(), 4);
    press(&mut app, moved, PointerButton::Primary);
    app.step(0.016).unwrap();
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
    app.configure_table_row_headers(inbox, false, 0.).unwrap();
    app.step(0.016).unwrap();
    assert!(app.table_row_header_bounds(inbox, u32::MAX).is_err());
    drop(app);
    assert_eq!(events.borrow()[0].row_key, 11);
    assert_eq!(events.borrow()[3].event_index, Some(6));
}

#[test]
fn row_header_optional_provider() {
    use cui_builders::DataTableRowHeaderReasonV1 as Reason;

    let Ok(mode) = std::env::var("CUI_DATA_TABLE_INTERACTION_FIXTURE") else {
        return;
    };
    let mut app = App::headless(560., 378.).unwrap();
    if mode == "row-header-legacy" || mode == "no-category" {
        let legacy = mode == "row-header-legacy";
        assert_eq!(app.supports_data_table_row_headers(), !legacy);
        assert!(!app.supports_data_table_row_header_events());
        let root = app.root(Kind::Column, "root").unwrap();
        let inbox = table(&mut app, root);
        let layout = app.configure_table_row_headers(inbox, true, 0.);
        if legacy {
            assert_eq!(
                layout.err(),
                Some(Error::DATA_TABLE_ROW_HEADERS_UNAVAILABLE)
            );
        } else {
            layout.unwrap();
        }
        assert_eq!(
            app.set_data_table_row_header_event_capture(inbox, true)
                .err(),
            Some(Error::DATA_TABLE_ROW_HEADER_EVENTS_UNAVAILABLE)
        );
        app.step(0.016).unwrap();
        if legacy {
            assert!(!app.supports_data_table_column_pinning());
            assert!(!app.supports_data_table_content());
            assert_eq!(
                app.build_data_table_content(inbox, 0, 0, "legacy").err(),
                Some(Error::DATA_TABLE_CONTENT_UNAVAILABLE)
            );
            assert!(!app.supports_data_table_loading());
            assert_eq!(
                app.set_data_table_loading(inbox, true).err(),
                Some(Error::DATA_TABLE_LOADING_UNAVAILABLE)
            );
            app.set_data_table_loading(inbox, false).unwrap();
            assert_eq!(
                app.pin_table_columns(inbox, 1).err(),
                Some(Error::DATA_TABLE_COLUMN_PINNING_UNAVAILABLE)
            );
            app.pin_table_columns(inbox, 0).unwrap();
            let cell = app.data_table_cell_bounds(inbox, 0, 0).unwrap();
            press(&mut app, cell, PointerButton::Primary);
            app.step(0.016).unwrap();
            assert!(matches!(
                app.poll_interaction_notification_v1().unwrap(),
                Some(InteractionNotificationV1::Value(
                    ValueNotificationV1::TableChange(_, _)
                ))
            ));
        } else {
            assert_eq!(app.table_row_header_bounds(inbox, 11).unwrap().width, 40.);
        }
        return;
    }
    assert!(app.supports_data_table_row_headers());
    assert!(app.supports_data_table_row_header_events());
    let message = app.poll_interaction_notification_v1();
    let (reason, source) = match mode.as_str() {
        "row-header-context" => (Reason::ContextRequest, ActivationSourceV1::Pointer),
        "row-header-accessibility" => (Reason::Activate, ActivationSourceV1::Accessibility),
        _ => {
            assert_eq!(message.unwrap_err(), NOTIFICATION_PROTOCOL_ERROR);
            return;
        }
    };
    let Some(InteractionNotificationV1::DataTableRowHeader(notice)) = message.unwrap() else {
        panic!("expected a row-header record");
    };
    assert_eq!(notice.row_key, u32::MAX);
    assert_eq!(notice.metadata.frame, u64::MAX);
    assert!(notice.metadata.node.is_none());
    assert_eq!(notice.reason, reason);
    assert_eq!(notice.source, Some(source));
    assert_eq!(notice.event_index, Some(0));
}
