use cui_builders::{
    App, ButtonFocusMode, ButtonGroupMode, ButtonGroupNotificationV1, ButtonGroupOrientation,
    ButtonGroupSelection, ButtonGroupSource, Error, Key, Kind, Node, NotificationV1, Phase,
};
use std::{cell::RefCell, rc::Rc};

fn click(app: &mut App, node: Node) {
    let b = app.bounds(node).unwrap();
    let (x, y) = (b.x + b.width / 2.0, b.y + b.height / 2.0);
    app.pointer(Phase::Down, x, y).unwrap();
    app.pointer(Phase::Up, x, y).unwrap();
}

fn report(app: &mut App) -> (Node, Node, Node, Node) {
    let root = app
        .build_root(Kind::Column, "root")
        .unwrap()
        .gap_px(12.)
        .unwrap()
        .finish();
    let group = app
        .build_button_group(Some(root), "range")
        .unwrap()
        .button_group_layout(
            ButtonGroupOrientation::Horizontal,
            ButtonFocusMode::OuterRing,
        )
        .unwrap()
        .finish();
    let day = app
        .build_child(group, Kind::Button, "day")
        .unwrap()
        .text("Day")
        .unwrap()
        .finish();
    let week = app
        .build_child(group, Kind::Button, "week")
        .unwrap()
        .text("Week")
        .unwrap()
        .finish();
    (root, group, day, week)
}

fn legacy() -> bool {
    std::env::var("CUI_TEST_BUTTON_GROUP_LEGACY").as_deref() == Ok("1")
}

#[test]
fn ordered_events_and_copied_values() {
    if legacy() {
        return;
    }
    let mut app = App::headless(320., 220.).unwrap();
    assert!(app.supports_button_groups() && app.supports_button_group_selection());
    let (root, group, day, week) = report(&mut app);
    let checkbox = app
        .build_child(root, Kind::Checkbox, "totals")
        .unwrap()
        .text("Totals")
        .unwrap()
        .finish();
    app.set_button_group_selection(group, ButtonGroupMode::Multiple, &[])
        .unwrap();
    let order = Rc::new(RefCell::new(Vec::new()));
    let snapshots = Rc::new(RefCell::new(Vec::new()));
    for (i, child) in [day, week].into_iter().enumerate() {
        let order = order.clone();
        app.on_click(child, move || order.borrow_mut().push(i))
            .unwrap();
    }
    let ordinary = order.clone();
    app.on_change(group, move || ordinary.borrow_mut().push(3))
        .unwrap();
    let ordinary = order.clone();
    app.on_change_event(checkbox, move |event| {
        assert!(event.checked && event.node == checkbox);
        ordinary.borrow_mut().push(4);
    })
    .unwrap();
    let capture = snapshots.clone();
    let ordering = order.clone();
    app.on_button_group_change(group, move |event| {
        ordering.borrow_mut().push(2);
        capture.borrow_mut().push(event.clone());
    })
    .unwrap();

    app.step(0.).unwrap();
    for node in [week, day, week, checkbox] {
        click(&mut app, node);
    }
    app.step(0.).unwrap();
    assert!(order.borrow().is_empty());
    assert_eq!(app.button_group_selection(group).unwrap().selected, [day]);
    app.set_button_group_selection(group, ButtonGroupMode::Action, &[])
        .unwrap();
    assert_eq!(app.dispatch().unwrap(), 7);
    assert_eq!(*order.borrow(), [1, 2, 0, 2, 1, 2, 4]);
    assert_eq!(app.dispatch().unwrap(), 0);
    {
        let events = snapshots.borrow();
        for (i, selected) in [vec![week], vec![day, week], vec![day]]
            .into_iter()
            .enumerate()
        {
            assert_eq!(events[i].metadata.node, Some(group));
            assert_eq!(events[i].metadata.frame, events[0].metadata.frame);
            assert_eq!(events[i].mode, ButtonGroupMode::Multiple);
            assert_eq!(events[i].source, Some(ButtonGroupSource::Pointer));
            assert!(events[i].event_index.is_some());
            if i > 0 {
                assert!(events[i - 1].event_index < events[i].event_index);
            }
            assert_eq!(events[i].activated.node, Some([week, day, week][i]));
            assert_eq!(
                events[i]
                    .selected
                    .iter()
                    .map(|item| item.node.unwrap())
                    .collect::<Vec<_>>(),
                selected,
            );
        }
    }
    app.clear_button_group_change_handler(group).unwrap();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])
        .unwrap();
    click(&mut app, day);
    assert_eq!(app.frame(0.).unwrap(), 2);
    assert_eq!(order.borrow()[7..], [0, 3]);
}

#[test]
fn manual_fifo_and_removed_children() {
    if legacy() {
        return;
    }
    let mut app = App::headless(320., 220.).unwrap();
    let (_, group, day, week) = report(&mut app);
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])
        .unwrap();
    app.on_button_group_change(group, |_| panic!("polling invoked callback"))
        .unwrap();
    app.step(0.).unwrap();
    for key in [Key::Tab, Key::Space] {
        app.key(true, key, 0, false).unwrap();
        app.key(false, key, 0, false).unwrap();
    }
    app.step(0.).unwrap();
    let Some(NotificationV1::Activation(press)) = app.poll_notification_v1().unwrap() else {
        panic!("expected the legacy projection of the Click");
    };
    assert_eq!(press.node, Some(day));
    let Some(ButtonGroupNotificationV1::Change(event)) =
        app.poll_button_group_notification_v1().unwrap()
    else {
        panic!("expected the keyboard selection snapshot");
    };
    assert_eq!(event.activated.node, Some(day));
    assert_eq!(event.source, Some(ButtonGroupSource::Keyboard));
    assert!(event.event_index.is_some());
    assert_eq!(event.selected, [event.activated]);
    assert_eq!(app.dispatch().unwrap(), 0);

    click_again_without_change(&mut app, day);
    click(&mut app, week);
    app.step(0.).unwrap();
    app.remove(week).unwrap();
    let Some(ButtonGroupNotificationV1::Change(event)) =
        app.poll_button_group_notification_v1().unwrap()
    else {
        panic!("expected retained snapshot after removing the child");
    };
    assert_eq!(event.activated.node, None);
    assert_eq!(event.selected, [event.activated]);
    assert_eq!(
        event.metadata.legacy.selected_handle,
        event.activated.handle
    );
    assert!(app
        .button_group_selection(group)
        .unwrap()
        .selected
        .is_empty());
}

fn click_again_without_change(app: &mut App, day: Node) {
    click(app, day);
    app.step(0.).unwrap();
    let Some(ButtonGroupNotificationV1::Ordinary(NotificationV1::Activation(click))) =
        app.poll_button_group_notification_v1().unwrap()
    else {
        panic!("expected ordinary Click on reselect");
    };
    assert_eq!(click.node, Some(day));
    assert!(app.poll_button_group_notification_v1().unwrap().is_none());
}

#[test]
fn layout_validation_and_handler_lifetime() {
    if legacy() {
        return;
    }
    let mut app = App::headless(320., 220.).unwrap();
    let (root, group, day, week) = report(&mut app);
    assert!(app.child(group, Kind::Label, "bad").is_err());
    assert!(app.button_focus(day, ButtonFocusMode::Variant).is_err());
    assert!(app.on_button_group_change(root, |_| {}).is_err());
    assert_eq!(
        app.button_group_selection(group).unwrap(),
        ButtonGroupSelection::default()
    );
    app.set_button_group_selection(group, ButtonGroupMode::Multiple, &[week, day])
        .unwrap();
    for (mode, buttons) in [
        (ButtonGroupMode::Action, &[day][..]),
        (ButtonGroupMode::Single, &[day, week][..]),
        (ButtonGroupMode::Multiple, &[day, day][..]),
        (ButtonGroupMode::Single, &[root][..]),
    ] {
        assert!(app
            .set_button_group_selection(group, mode, buttons)
            .is_err());
    }
    app.step(0.).unwrap();
    let first = app.bounds(day).unwrap();
    let second = app.bounds(week).unwrap();
    assert!(first.x < second.x && first.y == second.y);
    app.button_group_layout(
        group,
        ButtonGroupOrientation::Vertical,
        ButtonFocusMode::Variant,
    )
    .unwrap();
    app.step(0.).unwrap();
    let first = app.bounds(day).unwrap();
    let second = app.bounds(week).unwrap();
    assert!(first.y < second.y && first.x == second.x);
    assert_eq!(
        app.button_group_selection(group).unwrap().selected,
        [day, week]
    );
    assert!(app.poll_button_group_notification_v1().unwrap().is_none());
    app.component_disabled(group, true).unwrap();
    app.step(0.).unwrap();
    click(&mut app, day);
    app.step(0.).unwrap();
    assert!(app.poll_button_group_notification_v1().unwrap().is_none());
    app.component_disabled(group, false).unwrap();
    app.step(0.).unwrap();
    let token = Rc::new(());
    let captured = token.clone();
    app.on_button_group_change(group, move |_| panic!("removed handler {captured:?}"))
        .unwrap();
    click(&mut app, day);
    app.step(0.).unwrap();
    app.remove(root).unwrap();
    assert_eq!(Rc::strong_count(&token), 1);
    assert_eq!(app.dispatch().unwrap(), 0);
}

#[test]
fn older_provider_runs_ordinary_buttons() {
    if !legacy() {
        return;
    }
    let mut app = App::headless(320., 220.).unwrap();
    assert!(!app.supports_button_groups());
    assert!(!app.supports_button_group_selection());
    assert_eq!(
        app.create_button_group(None, "unavailable").unwrap_err(),
        Error::BUTTON_GROUP_UNAVAILABLE
    );
    assert!(matches!(
        app.poll_button_group_notification_v1(),
        Err(Error::BUTTON_GROUP_SELECTION_UNAVAILABLE)
    ));
    let root = app.root(Kind::Column, "root").unwrap();
    let button = app
        .build_child(root, Kind::Button, "save")
        .unwrap()
        .text("Save")
        .unwrap()
        .finish();
    app.on_click(button, || {}).unwrap();
    app.step(0.).unwrap();
    click(&mut app, button);
    app.step(0.).unwrap();
    assert!(app.poll_button_group_notification_v1().is_err());
    assert_eq!(app.dispatch().unwrap(), 1);
}
