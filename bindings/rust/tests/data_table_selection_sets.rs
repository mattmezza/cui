// SPDX-License-Identifier: MIT
use cui_builders::{
    ActivationSourceV1, App, ButtonGroupMode, DataTableSelectionMode,
    DataTableSelectionPair as Pair, Error, InteractionNotificationCategoryV1 as Category,
    InteractionNotificationV1 as Event, Key, Kind, Node, NotificationV1, Phase, Rect,
    NOTIFICATION_PROTOCOL_ERROR,
};
use std::{cell::RefCell, rc::Rc};

const HEADERS: &[&str] = &["Subject", "Status"];
const ROWS: &[&[&str]] = &[
    &["First", "Ready"],
    &["Second", "Draft"],
    &["Third", "Ready"],
];
const KEYS: &[u32] = &[31, 11, u32::MAX];

fn row(row_key: u32) -> Pair {
    Pair { row_key, column: 0 }
}

fn table(app: &mut App, root: Node, mode: DataTableSelectionMode) -> Node {
    app.build_child(root, Kind::DataTable, "inbox")
        .unwrap()
        .data_table_keyed(HEADERS, ROWS, KEYS)
        .unwrap()
        .data_table_selection_mode(mode)
        .unwrap()
        .visual_size(340., 150.)
        .unwrap()
        .finish()
}

fn click(app: &mut App, bounds: Rect) {
    let x = bounds.x + bounds.width / 2.;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y).unwrap();
    app.pointer(Phase::Up, x, y).unwrap();
}

#[test]
fn dispatch_and_manual_poll_share_an_ordered_queue() {
    let mut app = App::headless(560., 378.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let inbox = table(&mut app, root, DataTableSelectionMode::Row);
    app.configure_table_multi_selection(inbox, 8).unwrap();
    assert!(app
        .interaction_notification_categories_v1()
        .unwrap()
        .contains(&Category::DataTableSelectionSet));
    let order = Rc::new(RefCell::new(Vec::new()));
    let events = Rc::new(RefCell::new(Vec::new()));
    let snapshots = events.clone();
    let log = order.clone();
    app.on_data_table_selection_set(inbox, move |event| {
        snapshots.borrow_mut().push(event.clone());
        log.borrow_mut().push("set");
    })
    .unwrap();
    let log = order.clone();
    app.on_change_event(inbox, move |_| log.borrow_mut().push("summary"))
        .unwrap();
    let group = app
        .build_button_group(Some(root), "group")
        .unwrap()
        .finish();
    let view = app.child(group, Kind::Button, "view").unwrap();
    app.text(view, "View").unwrap();
    let log = order.clone();
    app.on_click(view, move || log.borrow_mut().push("click"))
        .unwrap();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])
        .unwrap();
    let log = order.clone();
    app.on_button_group_change(group, move |_| log.borrow_mut().push("group"))
        .unwrap();

    app.step(0.016).unwrap();
    let cell = app.data_table_cell_bounds(inbox, 0, 0).unwrap();
    let button = app.bounds(view).unwrap();
    click(&mut app, cell);
    app.key(true, Key::Down, 1, false).unwrap();
    app.key(true, Key::Down, 1, false).unwrap();
    app.key(true, Key::Enter, 2, false).unwrap();
    click(&mut app, button);
    app.step(0.016).unwrap();
    assert!(order.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 7);
    assert_eq!(
        order.borrow().as_slice(),
        ["set", "set", "set", "set", "summary", "click", "group"]
    );
    assert_eq!(app.dispatch().unwrap(), 0);
    let mut live = app.table_selection_set(inbox).unwrap();
    live.sort();
    assert_eq!(live, [row(11), row(31)]);
    app.data_table_keyed(inbox, HEADERS, &[ROWS[2], ROWS[1]], &[KEYS[2], KEYS[1]])
        .unwrap();
    assert_eq!(app.table_selection_set(inbox).unwrap(), [row(11)]);

    app.clear_data_table_selection_set_handler(inbox).unwrap();
    app.step(0.016).unwrap();
    let first = app.data_table_cell_bounds(inbox, 0, 0).unwrap();
    click(&mut app, first);
    app.step(0.016).unwrap();
    app.set_data_table_selection_set_capture(inbox, false)
        .unwrap();
    assert!(matches!(
        app.poll_interaction_notification_v1().unwrap(),
        Some(Event::DataTableSelectionSet(event)) if event.value == [row(u32::MAX)]
    ));
    assert!(matches!(
        app.poll_notification_v1().unwrap(),
        Some(NotificationV1::TableChange(..))
    ));
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
    assert_eq!(app.dispatch().unwrap(), 0);

    app.set_data_table_selection_set_capture(inbox, true)
        .unwrap();
    let next = app.data_table_cell_bounds(inbox, 1, 0).unwrap();
    click(&mut app, next);
    app.step(0.016).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(order.borrow().last(), Some(&"summary"));

    click(&mut app, first);
    app.step(0.016).unwrap();
    assert!(matches!(
        app.poll_notification_v1().unwrap(),
        Some(NotificationV1::TableChange(..))
    ));
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());

    drop(app);
    let events = events.borrow();
    assert_eq!(events.len(), 4);
    let before = [
        vec![],
        vec![row(31)],
        vec![row(11), row(31)],
        vec![row(11), row(31), row(u32::MAX)],
    ];
    for (i, event) in events.iter().enumerate() {
        assert_eq!(event.previous, before[i]);
        assert_eq!(event.metadata.node, Some(inbox));
        assert!(event.metadata.has_frame);
        assert_eq!(event.metadata.frame, events[0].metadata.frame);
        assert_eq!(event.event_index, Some(i as u32 + 1));
        assert_eq!(
            event.source,
            Some(if i == 0 {
                ActivationSourceV1::Pointer
            } else {
                ActivationSourceV1::Keyboard
            })
        );
    }
    assert_eq!(events[3].primary, row(u32::MAX));
    assert_eq!(events[3].value, [row(11), row(31)]);
}

#[test]
fn retained_set_validates_replacement_and_capacity() {
    let mut app = App::headless(560., 378.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let table = app
        .build_child(root, Kind::DataTable, "table")
        .unwrap()
        .data_table_keyed(HEADERS, ROWS, KEYS)
        .unwrap()
        .data_table_selection_mode(DataTableSelectionMode::Cell)
        .unwrap()
        .configure_table_multi_selection(8)
        .unwrap()
        .capture_data_table_selection_sets(true)
        .unwrap()
        .replace_table_selection_set(&[
            Pair {
                row_key: 31,
                column: 1,
            },
            Pair {
                row_key: 11,
                column: 2,
            },
        ])
        .unwrap()
        .finish();
    let initial = app.table_selection_set(table).unwrap();
    assert!(app
        .replace_table_selection_set(table, &[initial[0]; 2])
        .is_err());
    assert!(app.replace_table_selection_set(table, &[row(11)]).is_err());
    assert!(app.configure_table_multi_selection(table, 1).is_err());
    assert!(app.configure_table_multi_selection(table, 4097).is_err());
    assert_eq!(app.table_selection_set(table).unwrap(), initial);
    app.data_table_keyed(table, HEADERS, &ROWS[1..], &KEYS[1..])
        .unwrap();
    assert_eq!(app.table_selection_set(table).unwrap(), [initial[1]]);
    app.data_table(table, HEADERS, ROWS).unwrap();
    assert!(app.table_selection_set(table).unwrap().is_empty());
    app.data_table_selection_mode(table, DataTableSelectionMode::Column)
        .unwrap();
    app.replace_table_selection_set(
        table,
        &[Pair {
            row_key: 0,
            column: 2,
        }],
    )
    .unwrap();
    assert_eq!(
        app.table_selection_set(table).unwrap(),
        [Pair {
            row_key: 0,
            column: 2
        }]
    );
    app.replace_table_selection_set(table, &[]).unwrap();
    app.configure_table_multi_selection(table, 0).unwrap();
    assert!(app.table_selection_set(table).is_err());
    app.step(0.016).unwrap();
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
}

#[test]
fn optional_provider_and_wire_validation() {
    let Ok(mode) = std::env::var("CUI_DATA_TABLE_INTERACTION_FIXTURE") else {
        return;
    };
    let mut app = App::headless(560., 378.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let inbox = table(&mut app, root, DataTableSelectionMode::Row);
    if matches!(mode.as_str(), "no-category" | "set-legacy") {
        let live = mode == "no-category";
        assert_eq!(app.supports_data_table_multi_selection(), live);
        assert!(!app.supports_data_table_selection_set_events());
        assert_eq!(
            app.set_data_table_selection_set_capture(inbox, true).err(),
            Some(Error::DATA_TABLE_SELECTION_SET_EVENTS_UNAVAILABLE)
        );
        if live {
            app.configure_table_multi_selection(inbox, 2).unwrap();
            app.replace_table_selection_set(inbox, &[row(31)]).unwrap();
            assert_eq!(app.table_selection_set(inbox).unwrap(), [row(31)]);
        } else {
            assert_eq!(
                app.configure_table_multi_selection(inbox, 2).err(),
                Some(Error::DATA_TABLE_MULTI_SELECTION_UNAVAILABLE)
            );
            app.step(0.016).unwrap();
            let cell = app.data_table_cell_bounds(inbox, 0, 0).unwrap();
            click(&mut app, cell);
            app.step(0.016).unwrap();
            assert!(matches!(
                app.poll_notification_v1().unwrap(),
                Some(NotificationV1::TableChange(..))
            ));
        }
        return;
    }
    let event = app.poll_interaction_notification_v1();
    if mode != "set-valid" {
        assert_eq!(event.err(), Some(NOTIFICATION_PROTOCOL_ERROR), "{mode}");
        return;
    }
    let Some(Event::DataTableSelectionSet(event)) = event.unwrap() else {
        panic!("missing owned snapshot");
    };
    let before = Pair {
        row_key: u32::MAX,
        column: 16,
    };
    let after = Pair {
        row_key: 31,
        column: 1,
    };
    assert_eq!(event.metadata.frame, u64::MAX);
    assert_eq!(event.metadata.node, None);
    assert_eq!(event.mode, DataTableSelectionMode::Cell);
    assert_eq!((event.previous_primary, event.primary), (before, after));
    assert_eq!(event.previous, [before]);
    assert_eq!(event.value, [after, before]);
    assert_eq!(event.source, Some(ActivationSourceV1::Accessibility));
    assert_eq!(event.event_index, Some(0));
}
