use cui_builders::*;
fn press(a: &mut App, n: Node) {
    let b = a.bounds(n).unwrap();
    a.pointer(Phase::Down, b.x + b.width / 2., b.y + b.height / 2.)
        .unwrap();
    a.pointer(Phase::Up, b.x + b.width / 2., b.y + b.height / 2.)
        .unwrap();
    a.step(0.016).unwrap();
}
fn real() -> bool {
    std::env::var_os("CUI_VALUE_REAL").is_some()
}

#[test]
fn real_menu_command_notification_v1() {
    let old = std::env::var_os("CUI_EXPECT_OLD_MENU_COMMAND").is_some();
    if !real() && !old {
        return;
    }
    let mut app = App::headless(800., 800.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let menu = app.child(root, Kind::Menu, "menu").unwrap();
    let item = app.child(menu, Kind::Item, "first").unwrap();
    app.text(menu, "Commands").unwrap();
    app.text(item, "First").unwrap();
    app.select(menu, item).unwrap();
    let callbacks = std::rc::Rc::new(std::cell::RefCell::new(Vec::new()));
    let seen = callbacks.clone();
    app.on_change_event(menu, move |event| {
        seen.borrow_mut().push(event.selected);
    })
    .unwrap();
    app.step(0.016).unwrap();
    press(&mut app, menu);
    app.key(true, Key::Enter, 0, false).unwrap();
    app.step(0.016).unwrap();
    assert_eq!(app.supports_menu_command_notifications(), !old);
    if old {
        assert!(matches!(
            app.poll_menu_command_notification_v1(),
            Err(Error(9))
        ));
        assert_eq!(app.dispatch().unwrap(), 1);
        assert_eq!(*callbacks.borrow(), vec![Some(item)]);
        return;
    }

    let Some(MenuNotificationV1::Command(command)) =
        app.poll_menu_command_notification_v1().unwrap()
    else {
        panic!("missing typed command");
    };
    assert_eq!(command.metadata.node, Some(menu));
    assert_eq!(command.metadata.legacy.kind, 2);
    assert_eq!(command.command_node, Some(item));
    assert_eq!(command.source, Some(ActivationSourceV1::Keyboard));
    assert_eq!(command.event_index, Some(0));

    press(&mut app, menu);
    press(&mut app, item);
    app.remove(item).unwrap();
    let Some(MenuNotificationV1::Command(historic)) =
        app.poll_menu_command_notification_v1().unwrap()
    else {
        panic!("missing repeated command");
    };
    assert_eq!(historic.command_node, None);
    assert_eq!(historic.source, Some(ActivationSourceV1::Pointer));
    assert_eq!(historic.event_index, Some(1));
    assert!(historic.metadata.frame > command.metadata.frame);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert!(callbacks.borrow().is_empty());
    drop(app);
    assert_eq!(historic.command_handle, command.command_handle);
    assert_eq!(
        historic.command_handle,
        historic.metadata.legacy.selected_handle
    );
}

#[test]
fn real_combobox_notification_v1() {
    let old = std::env::var_os("CUI_EXPECT_OLD_COMBOBOX").is_some();
    if !real() && !old {
        return;
    }
    let mut a = App::headless(800., 800.).unwrap();
    let root = a.root(Kind::Column, "root").unwrap();
    let group = a.child(root, Kind::ComboBox, "region").unwrap();
    let first = a.child(group, Kind::Item, "first").unwrap();
    let second = a.child(group, Kind::Item, "second").unwrap();
    a.text(first, "First").unwrap();
    a.text(second, "Second").unwrap();
    a.select(group, first).unwrap();
    let callbacks = std::rc::Rc::new(std::cell::RefCell::new(Vec::new()));
    let retained = callbacks.clone();
    a.on_change_event(group, move |event| {
        retained
            .borrow_mut()
            .push((event.text.clone(), event.selected));
    })
    .unwrap();
    a.step(0.016).unwrap();
    press(&mut a, group);
    a.queue_text("S").unwrap();
    a.queue_text("ec").unwrap();
    a.key(true, Key::Enter, 0, false).unwrap();
    a.step(0.016).unwrap();

    assert_eq!(a.supports_combobox_notifications(), !old);
    if old {
        assert!(matches!(a.poll_combobox_notification_v1(), Err(Error(9))));
        match a.poll_value_notification_v1().unwrap().unwrap() {
            ValueNotificationV1::Legacy(meta) => assert_eq!(meta.legacy.text, "Sec"),
            unexpected => panic!("{unexpected:?}"),
        }
        assert_eq!(a.dispatch().unwrap(), 1);
        assert_eq!(*callbacks.borrow(), vec![("Sec".to_owned(), Some(second))]);
        return;
    }

    a.text(group, "later").unwrap();
    a.remove(second).unwrap();
    let next_change = |app: &mut App| match app.poll_combobox_notification_v1().unwrap().unwrap() {
        ComboBoxNotificationV1::Change(change) => change,
        other => panic!("{other:?}"),
    };
    let query = next_change(&mut a);
    let selection = next_change(&mut a);
    assert_eq!(query.reason, ComboBoxChangeReason::Query);
    assert_eq!(selection.reason, ComboBoxChangeReason::Selection);
    assert_eq!(query.metadata.node, Some(group));
    assert_eq!(query.metadata.frame, selection.metadata.frame);
    assert_eq!(query.selected_node, Some(first));
    assert_ne!(query.selected_handle, selection.selected_handle);
    assert_eq!(
        selection.selected_handle,
        selection.metadata.legacy.selected_handle
    );
    assert_eq!(selection.selected_node, None);
    assert!(a.poll_combobox_notification_v1().unwrap().is_none());
    assert_eq!(a.dispatch().unwrap(), 0);
    assert!(callbacks.borrow().is_empty());
    drop(a);
    assert_eq!((query.query(), selection.query()), ("Sec", "Sec"));
}

#[test]
fn real_scalar_precision_silence_and_lifetime() {
    if !real() {
        return;
    }
    let saved;
    {
        let mut a = App::headless(800., 800.).unwrap();
        let root = a.root(Kind::Column, "root").unwrap();
        let n = a.child(root, Kind::NumberInput, "number").unwrap();
        a.range(n, 0., 100000000., 0.25)
            .unwrap()
            .value(n, 16777216.25)
            .unwrap();
        let calls = std::rc::Rc::new(std::cell::Cell::new(0));
        let counter = calls.clone();
        a.on_change(n, move || counter.set(counter.get() + 1))
            .unwrap();
        a.step(0.016).unwrap();
        press(&mut a, n);
        a.key(true, Key::Up, 0, false).unwrap();
        a.step(0.016).unwrap();
        saved = a.poll_value_notification_v1().unwrap().unwrap();
        match &saved {
            ValueNotificationV1::ScalarChange(m, v) => {
                assert_eq!(*v, 16777216.5);
                assert_eq!(m.legacy.value, *v);
                assert_eq!(m.node, Some(n));
            }
            x => panic!("{x:?}"),
        }
        assert_eq!(calls.get(), 0);
        a.value(n, 42.).unwrap();
        a.step(0.016).unwrap();
        assert!(a.poll_value_notification_v1().unwrap().is_none());
        a.component_disabled(n, true).unwrap();
        press(&mut a, n);
        a.key(true, Key::Up, 0, false).unwrap();
        a.step(0.016).unwrap();
        assert!(a.poll_value_notification_v1().unwrap().is_none());
    }
    assert!(matches!(
        saved,
        ValueNotificationV1::ScalarChange(_, 16777216.5)
    ));
}
#[test]
fn real_text_fifo_or_older_library_no_drain() {
    if !real() && std::env::var_os("CUI_VALUE_OLD").is_none() {
        return;
    }
    let saved;
    {
        let mut a = App::headless(600., 400.).unwrap();
        let root = a.root(Kind::Column, "root").unwrap();
        let n = a.child(root, Kind::Input, "text").unwrap();
        a.step(0.016).unwrap();
        press(&mut a, n);
        a.queue_text("héllo ✓").unwrap();
        a.step(0.016).unwrap();
        if std::env::var_os("CUI_VALUE_OLD").is_some() {
            if std::env::var("CUI_VALUE_FIXTURE").as_deref() != Ok("unavailable") {
                assert!(a.interaction_notification_categories_v1().is_err());
                assert!(a.poll_interaction_notification_v1().is_err());
            }
            assert!(a.poll_value_notification_v1().is_err());
            match a.poll_notification_v1().unwrap().unwrap() {
                NotificationV1::Legacy(m) => assert_eq!(m.legacy.text, "héllo ✓"),
                x => panic!("{x:?}"),
            };
            return;
        }
        assert!(matches!(
            a.poll_notification_v1().unwrap(),
            Some(NotificationV1::Legacy(_))
        ));
        a.queue_text("!").unwrap();
        a.step(0.016).unwrap();
        a.queue_text("?").unwrap();
        a.step(0.016).unwrap();
        saved = a.poll_value_notification_v1().unwrap().unwrap();
        match &saved {
            ValueNotificationV1::TextChange(m, text) => {
                assert_eq!(text, "héllo ✓!");
                assert_eq!(m.legacy.text, *text);
            }
            x => panic!("{x:?}"),
        }
        match a.poll_notification_v1().unwrap().unwrap() {
            NotificationV1::Legacy(m) => assert_eq!(m.legacy.text, "héllo ✓!?"),
            x => panic!("{x:?}"),
        }
    }
    assert!(matches!(saved,ValueNotificationV1::TextChange(_,ref s) if s=="héllo ✓!"));
}
#[test]
fn real_selection_remove_reuse_full_generation() {
    if !real() {
        return;
    }
    let mut a = App::headless(800., 800.).unwrap();
    let root = a.root(Kind::Column, "root").unwrap();
    let group = a.child(root, Kind::RadioGroup, "group").unwrap();
    let first = a.child(group, Kind::Item, "first").unwrap();
    let second = a.child(group, Kind::Item, "second").unwrap();
    a.text(first, "First")
        .unwrap()
        .text(second, "Second")
        .unwrap()
        .select(group, first)
        .unwrap();
    a.step(0.016).unwrap();
    press(&mut a, second);
    let old_handle = match a.poll_value_notification_v1().unwrap().unwrap() {
        ValueNotificationV1::SelectionChange(_, v) => {
            assert_eq!(v.node, Some(second));
            v.handle
        }
        x => panic!("{x:?}"),
    };
    press(&mut a, first);
    assert!(matches!(
        a.poll_notification_v1().unwrap(),
        Some(NotificationV1::Legacy(_))
    ));
    press(&mut a, second);
    a.remove(second).unwrap();
    let replacement = a.child(group, Kind::Item, "replacement").unwrap();
    a.text(replacement, "Replacement")
        .unwrap()
        .select(group, first)
        .unwrap();
    a.step(0.016).unwrap();
    press(&mut a, replacement);
    match a.poll_value_notification_v1().unwrap().unwrap() {
        ValueNotificationV1::SelectionChange(_, v) => {
            assert_eq!(v.handle, old_handle);
            assert_eq!(v.node, None);
        }
        x => panic!("{x:?}"),
    }
    match a.poll_value_notification_v1().unwrap().unwrap() {
        ValueNotificationV1::SelectionChange(_, v) => {
            assert_eq!(v.node, Some(replacement));
            assert_eq!(v.handle.slot, old_handle.slot);
            assert_ne!(v.handle.generation, old_handle.generation);
        }
        x => panic!("{x:?}"),
    }
}
#[test]
fn synthetic_protocol() {
    let Ok(mode) = std::env::var("CUI_VALUE_FIXTURE") else {
        return;
    };
    let mut a = App::headless(100., 100.).unwrap();
    if mode != "edges" && mode != "capacity" {
        assert!(a.poll_value_notification_v1().is_err());
        return;
    }
    for (i, frame) in [
        9007199254740991,
        9007199254740992,
        9007199254740993,
        u64::MAX,
    ]
    .into_iter()
    .enumerate()
    {
        let event = a.poll_value_notification_v1().unwrap().unwrap();
        let meta = match event {
            ValueNotificationV1::ScalarChange(m, v) => {
                assert_eq!(i, 0);
                assert_eq!(v, 16777216.5);
                m
            }
            ValueNotificationV1::TextChange(m, s) => {
                assert_eq!(i, 1);
                assert_eq!(s.len(), if mode == "capacity" { 8192 } else { 3 });
                m
            }
            ValueNotificationV1::SelectionChange(m, v) => {
                assert!(i >= 2);
                assert_eq!(
                    v.handle,
                    RawHandle {
                        slot: u32::MAX,
                        generation: u32::MAX
                    }
                );
                assert_eq!(v.node, None);
                m
            }
            x => panic!("{x:?}"),
        };
        assert_eq!(meta.frame, frame);
        assert_eq!(meta.handle.slot, u32::MAX);
        assert_eq!(meta.node, None);
    }
}
// Deliberately exhaustive: additive value API does not extend the original enum.
fn old_exhaustive(n: NotificationV1) {
    match n {
        NotificationV1::Activation(_)
        | NotificationV1::BooleanChange(_, _)
        | NotificationV1::TableChange(_, _)
        | NotificationV1::SurfaceClose(_, _)
        | NotificationV1::Legacy(_) => {}
    }
}
#[test]
fn old_enum_remains_exhaustive() {
    let _ = old_exhaustive as fn(NotificationV1);
}

#[test]
fn real_initial_boolean_and_table_views() {
    if !real() {
        return;
    }
    let mut a = App::headless(1000., 600.).unwrap();
    let root = a.root(Kind::Column, "root").unwrap();
    let check = a.child(root, Kind::Checkbox, "check").unwrap();
    a.text(check, "Check").unwrap();
    let table = a.child(root, Kind::DataTable, "table").unwrap();
    a.data_table_selection_mode(table, DataTableSelectionMode::Cell)
        .unwrap();
    a.data_table(table, &["A", "B", "C"], &[&["a", "b", "c"]])
        .unwrap();
    a.step(0.016).unwrap();
    press(&mut a, check);
    assert!(matches!(
        a.poll_value_notification_v1().unwrap(),
        Some(ValueNotificationV1::BooleanChange(_, true))
    ));
    let b = a.data_table_cell_bounds(table, 0, 2).unwrap();
    a.pointer(Phase::Down, b.x + b.width / 2., b.y + b.height / 2.)
        .unwrap();
    a.pointer(Phase::Up, b.x + b.width / 2., b.y + b.height / 2.)
        .unwrap();
    a.step(0.016).unwrap();
    match a.poll_value_notification_v1().unwrap().unwrap() {
        ValueNotificationV1::TableChange(m, t) => {
            assert_eq!(t.column, 3);
            assert_eq!(m.legacy.checked_raw, 3);
        }
        x => panic!("{x:?}"),
    }
}

#[test]
fn real_interaction_notification_v1_mixed_fifo() {
    use InteractionNotificationCategoryV1::*;
    let partial = std::env::var_os("CUI_EXPECT_PARTIAL_INTERACTIONS").is_some();
    if !real() && !partial {
        return;
    }
    let mut app = App::headless(800., 800.).unwrap();
    let categories = app.interaction_notification_categories_v1().unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    if partial {
        assert_eq!(categories, [Scalar, Text, Selection]);
        let field = app.child(root, Kind::Input, "filter").unwrap();
        app.step(0.).unwrap();
        press(&mut app, field);
        app.queue_text("Quarterly ✓").unwrap();
        app.step(0.).unwrap();
        assert!(matches!(
            app.poll_interaction_notification_v1().unwrap(),
            Some(InteractionNotificationV1::Value(ValueNotificationV1::TextChange(meta, text)))
                if meta.node == Some(field) && text == "Quarterly ✓"
        ));
        return;
    }
    assert_eq!(
        categories,
        [
            Scalar,
            Text,
            Selection,
            AttachmentAction,
            DialogAction,
            DialogClose,
            ComboBoxChange,
            MenuCommand,
            ButtonGroupChange
        ]
    );

    let menu = app.child(root, Kind::Menu, "commands").unwrap();
    let refresh = app.child(menu, Kind::Item, "refresh").unwrap();
    app.text(menu, "Commands")
        .unwrap()
        .text(refresh, "Refresh")
        .unwrap();
    app.select(menu, refresh).unwrap();
    let field = app.child(root, Kind::Input, "filter").unwrap();
    let group = app
        .build_button_group(Some(root), "range")
        .unwrap()
        .finish();
    let day = app.child(group, Kind::Button, "day").unwrap();
    let week = app.child(group, Kind::Button, "week").unwrap();
    app.text(day, "Day").unwrap().text(week, "Week").unwrap();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[day])
        .unwrap();

    let legacy = std::rc::Rc::new(std::cell::RefCell::new(Vec::new()));
    let seen = legacy.clone();
    app.on_change_event(menu, move |event| seen.borrow_mut().push(event.selected))
        .unwrap();
    app.on_button_group_change(group, |_| panic!("manual poll replayed a group callback"))
        .unwrap();
    app.step(0.).unwrap();
    press(&mut app, menu);
    press(&mut app, refresh);
    press(&mut app, field);
    app.queue_text("Quarterly ✓").unwrap();
    app.step(0.).unwrap();
    press(&mut app, week);

    let next = |app: &mut App| app.poll_interaction_notification_v1().unwrap().unwrap();
    let InteractionNotificationV1::MenuCommand(command) = next(&mut app) else {
        panic!("missing Menu command");
    };
    let InteractionNotificationV1::Value(ValueNotificationV1::TextChange(edit, text)) =
        next(&mut app)
    else {
        panic!("missing Input change");
    };
    let InteractionNotificationV1::Value(ValueNotificationV1::Activation(click)) = next(&mut app)
    else {
        panic!("missing Button activation");
    };
    app.remove(week).unwrap();
    let InteractionNotificationV1::ButtonGroupChange(change) = next(&mut app) else {
        panic!("missing ButtonGroup change");
    };

    assert_eq!(command.metadata.node, Some(menu));
    assert_eq!(command.command_node, Some(refresh));
    assert_eq!(command.metadata.legacy.kind, 2);
    assert_eq!(command.source, Some(ActivationSourceV1::Pointer));
    assert_eq!(edit.node, Some(field));
    assert_eq!(text, "Quarterly ✓");
    assert!(command.metadata.frame < edit.frame && edit.frame < click.frame);
    assert_eq!(click.node, Some(week));
    assert_eq!(change.metadata.node, Some(group));
    assert_eq!(change.metadata.frame, click.frame);
    assert_eq!(change.mode, ButtonGroupMode::Single);
    assert_eq!(change.metadata.legacy.selected_handle, click.handle);
    assert_eq!(change.activated.handle, click.handle);
    assert_eq!(change.activated.node, None);
    assert_eq!(change.selected.len(), 1);
    assert_eq!(change.selected[0].node, None);
    assert_eq!(change.selected[0].handle, click.handle);
    assert_eq!(change.source, Some(ButtonGroupSource::Pointer));
    assert!(change.event_index.is_some());
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
    assert_eq!(app.dispatch().unwrap(), 0);
    assert!(legacy.borrow().is_empty());

    press(&mut app, menu);
    press(&mut app, refresh);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*legacy.borrow(), vec![Some(refresh)]);
    drop(app);
    assert_eq!(edit.legacy.text, "Quarterly ✓");
    assert_eq!(change.selected[0].handle, click.handle);
}

#[test]
fn interaction_notification_negotiation() {
    let mode = std::env::var("CUI_VALUE_FIXTURE");
    if !matches!(mode.as_deref(), Ok("unavailable" | "no-v1")) {
        return;
    }
    let mut app = App::headless(800., 800.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let button = app.child(root, Kind::Button, "save").unwrap();
    app.text(button, "Save").unwrap();
    app.step(0.).unwrap();
    press(&mut app, button);
    if mode.as_deref() == Ok("no-v1") {
        assert!(app.interaction_notification_categories_v1().is_err());
        assert!(app.poll_interaction_notification_v1().is_err());
        let calls = std::rc::Rc::new(std::cell::Cell::new(0));
        let seen = calls.clone();
        app.on_click(button, move || seen.set(seen.get() + 1))
            .unwrap();
        assert_eq!(app.dispatch().unwrap(), 1);
        assert_eq!(calls.get(), 1);
        return;
    }
    assert!(app
        .interaction_notification_categories_v1()
        .unwrap()
        .is_empty());
    assert!(matches!(
        app.poll_interaction_notification_v1().unwrap(),
        Some(InteractionNotificationV1::Value(ValueNotificationV1::Activation(meta)))
            if meta.node == Some(button)
    ));
}
