use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn click_at(app: &mut App, x: f32, y: f32) -> Result<()> {
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)
}

fn click(app: &mut App, node: Node) -> Result<()> {
    let bounds = app.bounds(node)?;
    click_at(app, bounds.x + 6., bounds.y + 6.)?;
    app.step(0.)
}

fn edit(app: &mut App, parts: &[&str]) -> Result<()> {
    for part in parts {
        app.queue_text(part)?;
    }
    app.step(0.)
}

#[test]
fn copies_final_text_and_empty_values_for_all_owners() -> Result<()> {
    for kind in [Kind::Input, Kind::Textarea, Kind::Editor, Kind::InputGroup] {
        let mut app = App::headless(640., 480.)?;
        assert!(app.supports_text_change_callbacks());
        let root = app.root(Kind::Column, "root")?;
        let snapshots = Rc::new(RefCell::new(Vec::new()));
        let output = snapshots.clone();
        let field = app
            .build_child(root, kind, "draft")?
            .on_text_change(move |event| output.borrow_mut().push(event.clone()))?
            .finish();
        app.on_change_event(field, |_| panic!("ordinary Change replayed"))?;
        app.step(0.)?;
        click(&mut app, field)?;
        let tail = if matches!(kind, Kind::Textarea | Kind::Editor) {
            "\nΩ"
        } else {
            " Ω"
        };
        edit(&mut app, &["Café", tail])?;
        app.edit_key(true, EditShortcutKey::A, 2, false)?;
        app.edit_key(true, EditShortcutKey::Backspace, 0, false)?;
        app.step(0.)?;
        app.text(field, "Later write")?;
        assert!(snapshots.borrow().is_empty());
        assert_eq!(app.dispatch()?, 2);
        assert_eq!(app.dispatch()?, 0);

        app.component_disabled(field, true)?;
        app.step(0.)?;
        edit(&mut app, &["Ignored"])?;
        assert_eq!(app.dispatch()?, 0);
        app.remove(field)?;
        app.close()?;
        drop(app);

        let snapshots = snapshots.borrow();
        for (event, expected) in snapshots.iter().zip([format!("Café{tail}"), String::new()]) {
            let meta = &event.metadata;
            assert_eq!(event.text(), expected);
            assert_eq!(meta.node, Some(field));
            assert_eq!(meta.node_kind, kind as u32);
            assert_eq!(meta.handle, meta.legacy.handle);
            assert_eq!(meta.frame, meta.legacy.frame);
            assert!(meta.has_frame && meta.frame > 0);
        }
        assert!(snapshots[0].metadata.frame < snapshots[1].metadata.frame);
    }
    Ok(())
}

#[test]
fn shares_fifo_with_submit_addons_scalar_boolean_and_button_group() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let field = app
        .build_child(root, Kind::InputGroup, "query")?
        .text("A")?
        .finish();
    let addon = app
        .build_child(field, Kind::Item, "apply")?
        .text("Apply")?
        .step_status(1)?
        .finish();
    let number = app.child(root, Kind::NumberInput, "quantity")?;
    let flag = app.child(root, Kind::Checkbox, "flag")?;
    let group = app.create_button_group(Some(root), "layout")?;
    let button = app
        .build_child(group, Kind::Button, "grid")?
        .text("Grid")?
        .finish();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])?;

    let order = Rc::new(RefCell::new(Vec::new()));
    let output = order.clone();
    app.on_input_submit(field, move |event| {
        assert_eq!(event.source, Some(ActivationSourceV1::Keyboard));
        output.borrow_mut().push((
            "submit",
            event.text().unwrap().to_owned(),
            event.metadata.frame,
        ));
    })?;
    let output = order.clone();
    app.on_text_change(field, move |event| {
        output
            .borrow_mut()
            .push(("change", event.text().to_owned(), event.metadata.frame));
    })?;
    app.on_change_event(field, |_| panic!("ordinary Change replayed"))?;
    for (node, label) in [(addon, "addon"), (button, "click")] {
        let output = order.clone();
        app.on_click(node, move || {
            output.borrow_mut().push((label, String::new(), 0))
        })?;
    }
    let output = order.clone();
    app.on_scalar_change(number, move |event| {
        assert_eq!(event.value, 1.);
        output.borrow_mut().push(("scalar", String::new(), 0));
    })?;
    let output = order.clone();
    app.on_boolean_change(flag, move |event| {
        assert!(event.value);
        output.borrow_mut().push(("boolean", String::new(), 0));
    })?;
    let output = order.clone();
    app.on_button_group_change(group, move |event| {
        assert_eq!(event.selected[0].node, Some(button));
        output.borrow_mut().push(("group", String::new(), 0));
    })?;

    app.step(0.)?;
    click(&mut app, field)?;
    app.edit_key(true, EditShortcutKey::End, 0, false)?;
    app.key(true, Key::Enter, 0, false)?;
    app.queue_text("é")?;
    app.key(true, Key::Enter, 0, false)?;
    app.queue_text("!")?;
    let bounds = app.bounds(addon)?;
    click_at(
        &mut app,
        bounds.x + bounds.width / 2.,
        bounds.y + bounds.height / 2.,
    )?;
    app.step(0.)?;
    click(&mut app, number)?;
    app.key(true, Key::Up, 0, false)?;
    app.step(0.)?;
    click(&mut app, flag)?;
    click(&mut app, button)?;

    assert!(order.borrow().is_empty());
    assert_eq!(app.dispatch()?, 8);
    assert_eq!(app.dispatch()?, 0);
    let order = order.borrow();
    let frame = order[0].2;
    assert!(frame > 0);
    assert_eq!(
        order
            .iter()
            .map(|(kind, text, frame)| (*kind, text.as_str(), *frame))
            .collect::<Vec<_>>(),
        [
            ("submit", "A", frame),
            ("submit", "Aé", frame),
            ("change", "Aé!", frame),
            ("addon", "", 0),
            ("scalar", "", 0),
            ("boolean", "", 0),
            ("click", "", 0),
            ("group", "", 0),
        ]
    );
    Ok(())
}

#[test]
fn clearing_or_removing_a_handler_and_manual_poll_do_not_replay() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let row = app.child(root, Kind::Column, "row")?;
    let title = app.child(row, Kind::Input, "title")?;
    let notes = app.child(root, Kind::Textarea, "notes")?;
    let other = app.child(root, Kind::NumberInput, "quantity")?;
    assert!(matches!(app.on_text_change(other, |_| {}), Err(Error(8))));
    let mut foreign = App::headless(320., 240.)?;
    let foreign_root = foreign.root(Kind::Column, "foreign")?;
    let foreign_input = foreign.child(foreign_root, Kind::Input, "input")?;
    assert!(app.on_text_change(foreign_input, |_| {}).is_err());

    let observed = Rc::new(RefCell::new(Vec::new()));
    let output = observed.clone();
    app.on_change_event(title, move |event| {
        output.borrow_mut().push(event.text.clone())
    })?;
    app.on_text_change(notes, |_| panic!("notes never receive focus"))?;
    app.on_text_change(title, |_| panic!("cleared handler called"))?;
    app.step(0.)?;
    click(&mut app, title)?;
    edit(&mut app, &["A"])?;
    app.clear_text_change_handler(title)?;
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(*observed.borrow(), ["A"]);

    let typed = Rc::new(RefCell::new(Vec::new()));
    let output = typed.clone();
    app.on_text_change(title, move |event| output.borrow_mut().push(event.clone()))?;
    edit(&mut app, &["B"])?;
    assert!(matches!(
        app.poll_value_notification_v1()?,
        Some(ValueNotificationV1::TextChange(meta, text)) if meta.node == Some(title) && text == "AB"
    ));
    assert_eq!(app.dispatch()?, 0);
    let maximum = "é".repeat(2048);
    app.text(title, "")?;
    edit(&mut app, &[&maximum])?;
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(typed.borrow()[0].text(), maximum);
    app.text(title, "Review")?;
    app.input_layout(
        title,
        Some(InputLayout {
            readonly: true,
            ..Default::default()
        }),
    )?;
    app.step(0.)?;
    edit(&mut app, &["Ignored"])?;
    assert_eq!(app.editable_text(title)?, "Review");
    assert_eq!(app.dispatch()?, 0);

    let kept = Rc::new(());
    let weak = Rc::downgrade(&kept);
    app.on_text_change(title, move |_| {
        let _ = &kept;
        panic!("removed handler called");
    })?;
    app.input_layout(title, None)?;
    app.step(0.)?;
    edit(&mut app, &["pending"])?;
    app.remove(row)?;
    assert!(weak.upgrade().is_none());
    assert!(app.on_text_change(title, |_| {}).is_err());
    assert_eq!(app.dispatch()?, 0);

    let kept = Rc::new(());
    let weak = Rc::downgrade(&kept);
    app.on_text_change(notes, move |_| {
        let _ = &kept;
    })?;
    app.close()?;
    assert!(weak.upgrade().is_none());
    Ok(())
}

#[test]
fn settings_reset_keeps_existing_notifications_without_frames() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let settings = app
        .build_child(root, Kind::Settings, "settings")?
        .visual_size(520., 360.)?
        .finish();
    let page = app
        .build_child(settings, Kind::Item, "general")?
        .text("General")?
        .finish();
    let group = app
        .build_child(page, Kind::Item, "profile")?
        .text("Profile")?
        .finish();
    let field = app
        .build_child(group, Kind::Input, "name")?
        .text("Élodie")?
        .finish();
    let snapshots = Rc::new(RefCell::new(Vec::new()));
    let output = snapshots.clone();
    app.on_text_change(field, move |event| output.borrow_mut().push(event.clone()))?;
    app.step(0.)?;
    let bounds = app.settings_field_bounds(settings, field)?;
    click_at(
        &mut app,
        bounds.x + bounds.width / 2.,
        bounds.y + bounds.height / 2.,
    )?;
    app.step(0.)?;
    app.edit_key(true, EditShortcutKey::End, 0, false)?;
    edit(&mut app, &[" A"])?;
    app.text(field, "Later")?;
    app.settings_reset_page(settings, page)?;
    app.settings_reset_page(settings, page)?;
    assert_eq!(app.dispatch()?, 3);
    assert_eq!(app.dispatch()?, 0);
    let snapshots = snapshots.borrow();
    assert_eq!(snapshots[0].text(), "Élodie A");
    assert!(snapshots[0].metadata.has_frame);
    for event in &snapshots[1..] {
        assert_eq!(event.text(), "Élodie");
        assert_eq!(event.metadata.node, Some(field));
        assert!(!event.metadata.has_frame);
        assert_eq!(event.metadata.frame, 0);
    }
    Ok(())
}

#[test]
fn provider_capability_and_capacity() -> Result<()> {
    let Ok(mode) = std::env::var("CUI_VALUE_FIXTURE") else {
        return Ok(());
    };
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let field = app.child(root, Kind::Input, "title")?;
    let ordinary = Rc::new(RefCell::new(Vec::new()));
    let output = ordinary.clone();
    app.on_change_event(field, move |event| {
        output.borrow_mut().push(event.text.clone())
    })?;
    let registered = app.on_text_change(field, |_| panic!("unexpected callback"));
    match mode.as_str() {
        "base-only" => {
            assert!(matches!(
                registered,
                Err(Error::TEXT_CHANGE_CALLBACKS_UNAVAILABLE)
            ));
            assert!(!app.supports_text_change_callbacks());
            app.step(0.)?;
            click(&mut app, field)?;
            edit(&mut app, &["Legacy"])?;
            assert_eq!(app.dispatch()?, 1);
            assert_eq!(*ordinary.borrow(), ["Legacy"]);
        }
        "text-callback-capacity" => {
            registered?;
            app.step(0.)?;
            assert!(matches!(app.dispatch(), Err(Error(5))));
            assert!(matches!(
                app.poll_value_notification_v1()?,
                Some(ValueNotificationV1::TextChange(meta, text)) if meta.node == Some(field) && text.len() == 8192
            ));
            assert_eq!(app.dispatch()?, 0);
        }
        "text-callback-bad-owner" => {
            registered?;
            app.step(0.)?;
            assert_eq!(app.dispatch(), Err(NOTIFICATION_PROTOCOL_ERROR));
            assert_eq!(app.dispatch()?, 0);
        }
        _ => panic!("unknown provider fixture {mode}"),
    }
    Ok(())
}
