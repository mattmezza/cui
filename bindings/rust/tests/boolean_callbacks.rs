use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn queue_click(app: &mut App, bounds: Rect) -> Result<()> {
    let x = bounds.x + bounds.width / 2.;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)
}

fn click(app: &mut App, node: Node) -> Result<()> {
    let bounds = app.bounds(node)?;
    queue_click(app, bounds)?;
    app.step(0.016)
}

#[test]
fn applied_values_share_the_activation_and_group_fifo() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    assert!(app.supports_boolean_change_callbacks());
    let root = app.root(Kind::Column, "root")?;
    let owners = Rc::new(RefCell::new(Vec::new()));
    let snapshots = Rc::new(RefCell::new(Vec::new()));

    let mut boolean = |kind, label| -> Result<Node> {
        let seen = owners.clone();
        let changes = snapshots.clone();
        Ok(app
            .build_child(root, kind, label)?
            .text(label)?
            .on_change_event(|_| panic!("ordinary Change replayed"))?
            .on_boolean_change(move |event| {
                seen.borrow_mut().push(event.metadata.node.unwrap());
                changes.borrow_mut().push(event.clone());
            })?
            .finish())
    };
    let digest = boolean(Kind::Checkbox, "Weekly digest")?;
    let sync = boolean(Kind::Switch, "Sync preferences")?;
    let compact = boolean(Kind::Toggle, "Compact layout")?;
    let save = app
        .build_child(root, Kind::Button, "save")?
        .text("Save")?
        .finish();
    let group = app.create_button_group(Some(root), "layout")?;
    let grid = app
        .build_child(group, Kind::Button, "grid")?
        .text("Grid")?
        .finish();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])?;
    for node in [save, grid] {
        let seen = owners.clone();
        app.on_click(node, move || seen.borrow_mut().push(node))?;
    }
    let seen = owners.clone();
    app.on_button_group_change(group, move |event| {
        assert_eq!(event.selected.len(), 1);
        assert_eq!(event.selected[0].node, Some(grid));
        seen.borrow_mut().push(event.metadata.node.unwrap());
    })?;

    app.step(0.016)?;
    let bounds = app.bounds(digest)?;
    queue_click(&mut app, bounds)?;
    click(&mut app, digest)?;
    click(&mut app, save)?;
    click(&mut app, sync)?;
    app.key(true, Key::Space, 0, false)?;
    app.key(false, Key::Space, 0, false)?;
    app.step(0.016)?;
    click(&mut app, grid)?;
    click(&mut app, compact)?;
    app.checked(compact, false)?;
    assert!(owners.borrow().is_empty());
    assert_eq!(app.dispatch()?, 7);
    assert_eq!(app.dispatch()?, 0);
    assert_eq!(
        *owners.borrow(),
        [digest, save, sync, sync, grid, group, compact]
    );

    app.close()?;
    drop(app);
    let changes = snapshots.borrow();
    assert_eq!(changes.len(), 4);
    let values = [true, true, false, true];
    let kinds = [Kind::Checkbox, Kind::Switch, Kind::Switch, Kind::Toggle];
    for (index, event) in changes.iter().enumerate() {
        let meta = &event.metadata;
        assert!(meta.has_frame && meta.frame > 0);
        assert_eq!(meta.node_kind, kinds[index] as u32);
        assert_eq!(meta.frame, meta.legacy.frame);
        assert_eq!(meta.handle, meta.legacy.handle);
        assert_eq!(meta.legacy.checked_raw, u32::from(values[index]));
        assert_eq!(event.value, values[index]);
        if index > 0 {
            assert!(meta.frame > changes[index - 1].metadata.frame);
        }
    }
    Ok(())
}

#[test]
fn typed_and_manual_routes_preserve_legacy_fallback_and_capture_lifetime() -> Result<()> {
    let mut app = App::headless(640., 620.)?;
    let root = app.root(Kind::Column, "root")?;
    let sidebar = app.child(root, Kind::Column, "preferences")?;
    let digest = app
        .build_child(sidebar, Kind::Checkbox, "digest")?
        .text("Weekly digest")?
        .finish();
    let initial = Date {
        year: 2024,
        month: 2,
        day: 27,
    };
    let leap_day = Date { day: 29, ..initial };
    let calendar = app
        .build_child(root, Kind::Calendar, "launch")?
        .date(initial)?
        .finish();
    let radio = app.child(root, Kind::Radio, "radio")?;
    assert!(matches!(
        app.on_boolean_change(radio, |_| {}),
        Err(Error(8))
    ));

    let order = Rc::new(RefCell::new(Vec::new()));
    let seen = order.clone();
    app.on_boolean_change(digest, move |event| {
        assert!(event.value);
        seen.borrow_mut().push("typed");
    })?;
    let seen = order.clone();
    app.on_date_change(calendar, move |event| {
        assert_eq!(event.value, leap_day);
        seen.borrow_mut().push("date");
    })?;
    let seen = order.clone();
    app.on_change_event(digest, move |event| {
        assert!(!event.checked);
        seen.borrow_mut().push("ordinary");
    })?;
    app.step(0.016)?;
    click(&mut app, digest)?;
    let bounds = app.calendar_day_bounds(calendar, leap_day)?;
    queue_click(&mut app, bounds)?;
    app.step(0.016)?;
    assert_eq!(app.dispatch()?, 2);
    app.clear_boolean_change_handler(digest)?;
    click(&mut app, digest)?;
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(*order.borrow(), ["typed", "date", "ordinary"]);

    let kept = Rc::new(());
    let weak = Rc::downgrade(&kept);
    app.on_boolean_change(digest, move |_| {
        let _ = &kept;
        panic!("consumed, disabled or removed record dispatched");
    })?;
    click(&mut app, digest)?;
    assert!(matches!(
        app.poll_notification_v1()?,
        Some(NotificationV1::BooleanChange(meta, true)) if meta.node == Some(digest)
    ));
    app.component_disabled(digest, true)?;
    app.step(0.016)?;
    click(&mut app, digest)?;
    assert_eq!(app.dispatch()?, 0);
    app.component_disabled(digest, false)?;
    app.step(0.016)?;
    click(&mut app, digest)?;
    app.remove(sidebar)?;
    assert!(weak.upgrade().is_none());
    let replacement = app.child(root, Kind::Checkbox, "replacement")?;
    assert_ne!(digest, replacement);
    assert_eq!(app.dispatch()?, 0);
    assert!(app.on_boolean_change(digest, |_| {}).is_err());

    let kept = Rc::new(());
    let weak = Rc::downgrade(&kept);
    app.on_boolean_change(replacement, move |_| {
        let _ = &kept;
    })?;
    app.close()?;
    assert!(weak.upgrade().is_none());
    Ok(())
}

#[test]
fn settings_reset_delivers_boolean_without_frame() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let settings = app
        .build_child(root, Kind::Settings, "settings")?
        .visual_size(520., 360.)?
        .finish();
    let general = app
        .build_child(settings, Kind::Item, "general")?
        .text("General")?
        .finish();
    let group = app
        .build_child(general, Kind::Item, "prefs")?
        .text("Preferences")?
        .finish();
    let seen = Rc::new(RefCell::new(Vec::new()));
    let out = seen.clone();
    let updates = app
        .build_child(group, Kind::Switch, "updates")?
        .text("Automatic updates")?
        .on_boolean_change(move |event| out.borrow_mut().push(event.clone()))?
        .finish();
    app.step(0.016)?;
    app.checked(updates, true)?;
    assert_eq!(app.dispatch()?, 0);
    app.settings_reset_page(settings, general)?;
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(app.dispatch()?, 0);
    let records = seen.borrow();
    assert_eq!(records.len(), 1);
    let event = &records[0];
    assert_eq!(event.metadata.node, Some(updates));
    assert!(!event.value && !event.metadata.has_frame);
    assert_eq!(event.metadata.frame, 0);
    Ok(())
}

#[test]
fn provider_capability_and_capacity() -> Result<()> {
    let Ok(mode) = std::env::var("CUI_BOOLEAN_PROVIDER") else {
        return Ok(());
    };
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let digest = app
        .build_child(root, Kind::Checkbox, "digest")?
        .text("Weekly digest")?
        .finish();
    let ordinary = Rc::new(RefCell::new(Vec::new()));
    let out = ordinary.clone();
    app.on_change_event(digest, move |event| out.borrow_mut().push(event.checked))?;
    let typed = Rc::new(RefCell::new(Vec::new()));
    let out = typed.clone();
    let registration =
        app.on_boolean_change(digest, move |event| out.borrow_mut().push(event.value));
    if mode == "unavailable" {
        assert!(matches!(
            registration,
            Err(Error::BOOLEAN_CHANGE_CALLBACKS_UNAVAILABLE)
        ));
        assert!(!app.supports_boolean_change_callbacks());
    } else {
        registration?;
        assert!(app.supports_boolean_change_callbacks());
    }
    app.step(0.016)?;
    click(&mut app, digest)?;
    match mode.as_str() {
        "capacity" => {
            assert!(matches!(app.dispatch(), Err(Error(5))));
            assert!(matches!(
                app.poll_notification_v1()?,
                Some(NotificationV1::Activation(meta)) if meta.legacy.text.len() == 8192
            ));
            assert!(typed.borrow().is_empty() && ordinary.borrow().is_empty());
        }
        "unavailable" => {
            assert_eq!(app.dispatch()?, 1);
            assert_eq!(*ordinary.borrow(), [true]);
            assert!(typed.borrow().is_empty());
        }
        "base-only" => {
            assert!(app.interaction_notification_categories_v1()?.is_empty());
            assert_eq!(app.dispatch()?, 1);
            assert_eq!(*typed.borrow(), [true]);
            assert!(ordinary.borrow().is_empty());
        }
        _ => panic!("unknown provider fixture {mode}"),
    }
    Ok(())
}
