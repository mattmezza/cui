use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn click_bounds(app: &mut App, bounds: Rect) -> Result<()> {
    let x = bounds.x + bounds.width / 2.;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.step(0.016)
}

fn click(app: &mut App, node: Node) -> Result<()> {
    let bounds = app.bounds(node)?;
    click_bounds(app, bounds)
}

fn queue_increase(app: &mut App) -> Result<()> {
    app.key(true, Key::Up, 0, false)?;
    app.key(false, Key::Up, 0, false)
}

#[test]
fn applied_values_share_the_activation_and_group_fifo() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    assert!(app.supports_scalar_change_callbacks());
    let root = app.root(Kind::Column, "root")?;
    let slider = app
        .build_child(root, Kind::Slider, "discount")?
        .range(0., 1., 0.125)?
        .finish();
    let receipt = app.child(root, Kind::Checkbox, "receipt")?;
    let number = app
        .build_child(root, Kind::NumberInput, "quantity")?
        .range(0., 100_000_000., 0.25)?
        .value(16_777_216.25)?
        .finish();
    let rating = app
        .build_child(root, Kind::Rating, "confidence")?
        .total(5)?
        .value(1.)?
        .finish();
    let group = app.create_button_group(Some(root), "layout")?;
    let grid = app
        .build_child(group, Kind::Button, "grid")?
        .text("Grid")?
        .finish();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])?;
    let page = app
        .build_child(root, Kind::Pagination, "page")?
        .total(5)?
        .value(1.)?
        .finish();

    let owners = Rc::new(RefCell::new(Vec::new()));
    let snapshots = Rc::new(RefCell::new(Vec::new()));
    for node in [slider, number, rating, page] {
        let seen = owners.clone();
        let out = snapshots.clone();
        app.on_scalar_change(node, move |event| {
            assert_eq!(event.metadata.node, Some(node));
            seen.borrow_mut().push(node);
            out.borrow_mut().push(event.clone());
        })?;
        app.on_change_event(node, |_| panic!("ordinary Change replayed"))?;
    }
    let seen = owners.clone();
    app.on_boolean_change(receipt, move |event| {
        assert!(event.value);
        seen.borrow_mut().push(receipt);
    })?;
    let seen = owners.clone();
    app.on_click(grid, move || seen.borrow_mut().push(grid))?;
    let seen = owners.clone();
    app.on_button_group_change(group, move |event| {
        assert_eq!(event.selected.len(), 1);
        assert_eq!(event.selected[0].node, Some(grid));
        seen.borrow_mut().push(group);
    })?;

    app.step(0.)?;
    click(&mut app, slider)?;
    let discount = app.current_value(slider)?;
    assert!(discount > 0.);
    click(&mut app, receipt)?;
    click(&mut app, number)?;
    queue_increase(&mut app)?;
    queue_increase(&mut app)?;
    app.step(0.016)?;
    app.value(number, 1.)?;
    let third_star = app.numeric_part_bounds(rating, 12)?;
    click_bounds(&mut app, third_star)?;
    click(&mut app, grid)?;
    let next_page = app.numeric_part_bounds(page, 3)?;
    click_bounds(&mut app, next_page)?;
    assert!(owners.borrow().is_empty());
    assert_eq!(app.dispatch()?, 7);
    assert_eq!(app.dispatch()?, 0);
    assert_eq!(
        *owners.borrow(),
        [slider, receipt, number, rating, grid, group, page]
    );

    app.close()?;
    drop(app);
    let changes = snapshots.borrow();
    assert_eq!(changes.len(), 4);
    let values = [discount, 16_777_216.75, 3., 2.];
    let kinds = [
        Kind::Slider,
        Kind::NumberInput,
        Kind::Rating,
        Kind::Pagination,
    ];
    for (index, event) in changes.iter().enumerate() {
        let meta = &event.metadata;
        assert!(meta.has_frame && meta.frame > 0);
        assert_eq!(meta.node_kind, kinds[index] as u32);
        assert_eq!(meta.frame, meta.legacy.frame);
        assert_eq!(meta.handle, meta.legacy.handle);
        assert_eq!(event.value, values[index]);
        assert_eq!(event.value, meta.legacy.value);
        if index > 0 {
            assert!(meta.frame > changes[index - 1].metadata.frame);
        }
    }
    Ok(())
}

#[test]
fn typed_and_manual_routes_preserve_legacy_fallback_and_capture_lifetime() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let section = app.child(root, Kind::Column, "order")?;
    let number = app.child(section, Kind::NumberInput, "quantity")?;
    let progress = app.child(root, Kind::Progress, "summary")?;
    assert!(matches!(
        app.on_scalar_change(progress, |_| {}),
        Err(Error(8))
    ));
    let mut foreign = App::headless(320., 240.)?;
    let foreign_root = foreign.root(Kind::Column, "foreign")?;
    let foreign_node = foreign.child(foreign_root, Kind::Slider, "slider")?;
    assert!(app.on_scalar_change(foreign_node, |_| {}).is_err());
    drop(foreign);

    let typed = Rc::new(RefCell::new(Vec::new()));
    let ordinary = Rc::new(RefCell::new(Vec::new()));
    let out = typed.clone();
    app.on_scalar_change(number, move |event| out.borrow_mut().push(event.value))?;
    let out = ordinary.clone();
    app.on_change_event(number, move |event| out.borrow_mut().push(event.value))?;
    app.step(0.)?;
    click(&mut app, number)?;
    queue_increase(&mut app)?;
    app.step(0.016)?;
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(*typed.borrow(), [1.]);
    assert!(ordinary.borrow().is_empty());

    app.clear_scalar_change_handler(number)?;
    queue_increase(&mut app)?;
    app.step(0.016)?;
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(*ordinary.borrow(), [2.]);

    let kept = Rc::new(());
    let weak = Rc::downgrade(&kept);
    app.on_scalar_change(number, move |_| {
        let _ = &kept;
        panic!("manually polled, disabled or removed record dispatched");
    })?;
    queue_increase(&mut app)?;
    app.step(0.016)?;
    assert!(matches!(
        app.poll_value_notification_v1()?,
        Some(ValueNotificationV1::ScalarChange(meta, value)) if meta.node == Some(number) && value == 3.
    ));
    assert_eq!(app.dispatch()?, 0);
    app.component_disabled(number, true)?;
    app.step(0.)?;
    queue_increase(&mut app)?;
    app.step(0.016)?;
    assert_eq!(app.dispatch()?, 0);
    app.component_disabled(number, false)?;
    app.step(0.)?;
    click(&mut app, number)?;
    queue_increase(&mut app)?;
    app.step(0.016)?;
    app.remove(section)?;
    assert!(weak.upgrade().is_none());
    assert!(app.on_scalar_change(number, |_| {}).is_err());
    let replacement = app.child(root, Kind::NumberInput, "replacement")?;
    assert_ne!(replacement, number);
    assert_eq!(app.dispatch()?, 0);

    let kept = Rc::new(());
    let weak = Rc::downgrade(&kept);
    app.on_scalar_change(replacement, move |_| {
        let _ = &kept;
    })?;
    app.close()?;
    assert!(weak.upgrade().is_none());
    Ok(())
}

#[test]
fn settings_reset_delivers_an_applied_value_without_a_frame() -> Result<()> {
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
        .build_child(general, Kind::Item, "preferences")?
        .text("Preferences")?
        .finish();
    let changes = Rc::new(RefCell::new(Vec::new()));
    let out = changes.clone();
    let number = app
        .build_child(group, Kind::NumberInput, "quantity")?
        .range(0., 100., 0.25)?
        .value(2.25)?
        .on_scalar_change(move |event| out.borrow_mut().push(event.clone()))?
        .finish();
    app.step(0.)?;
    app.value(number, 3.5)?;
    assert_eq!(app.dispatch()?, 0);
    app.settings_reset_page(settings, general)?;
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(app.dispatch()?, 0);
    let changes = changes.borrow();
    assert_eq!(changes.len(), 1);
    assert_eq!(changes[0].metadata.node, Some(number));
    assert!(!changes[0].metadata.has_frame);
    assert_eq!(changes[0].metadata.frame, 0);
    assert_eq!(changes[0].value, 2.25);
    Ok(())
}

#[test]
fn provider_capability_and_capacity() -> Result<()> {
    let Ok(mode) = std::env::var("CUI_VALUE_FIXTURE") else {
        return Ok(());
    };
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let page = app
        .build_child(root, Kind::Pagination, "page")?
        .total(5)?
        .value(1.)?
        .finish();
    let ordinary = Rc::new(RefCell::new(Vec::new()));
    let out = ordinary.clone();
    app.on_change_event(page, move |event| out.borrow_mut().push(event.value))?;
    let registration = app.on_scalar_change(page, |_| panic!("unexpected typed callback"));
    match mode.as_str() {
        "base-only" => {
            assert!(matches!(
                registration,
                Err(Error::SCALAR_CHANGE_CALLBACKS_UNAVAILABLE)
            ));
            assert!(!app.supports_scalar_change_callbacks());
            app.step(0.)?;
            let next_page = app.numeric_part_bounds(page, 3)?;
            click_bounds(&mut app, next_page)?;
            assert_eq!(app.dispatch()?, 1);
            assert_eq!(*ordinary.borrow(), [2.]);
        }
        "scalar-callback-capacity" => {
            registration?;
            assert!(app.supports_scalar_change_callbacks());
            app.step(0.)?;
            assert!(matches!(app.dispatch(), Err(Error(5))));
            app.clear_scalar_change_handler(page)?;
            assert_eq!(app.dispatch()?, 0);
            assert!(matches!(
                app.poll_value_notification_v1()?,
                Some(ValueNotificationV1::ScalarChange(meta, value))
                    if meta.legacy.text.len() == 8192 && value == 16_777_216.5
            ));
            assert!(ordinary.borrow().is_empty());
        }
        _ => panic!("unknown provider fixture {mode}"),
    }
    Ok(())
}
