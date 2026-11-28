use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

fn queue_click(app: &mut App, rect: Rect) -> Result<()> {
    let x = rect.x + rect.width / 2.;
    let y = rect.y + rect.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)
}

fn click(app: &mut App, node: Node) -> Result<()> {
    let bounds = app.bounds(node)?;
    queue_click(app, bounds)?;
    app.step(0.016)
}

fn choices(app: &mut App, owner: Node) -> Result<(Node, Node)> {
    let first = app
        .build_child(owner, Kind::Item, "first")?
        .text("First")?
        .finish();
    let second = app
        .build_child(owner, Kind::Item, "second")?
        .text("Second")?
        .finish();
    app.select(owner, first)?;
    Ok((first, second))
}

fn choose_second(app: &mut App, kind: Kind, owner: Node, second: Node) -> Result<()> {
    if kind == Kind::Stepper {
        let bounds = app.numeric_part_bounds(owner, 2)?;
        queue_click(app, bounds)?;
        return app.step(0.016);
    }
    if kind == Kind::Select {
        click(app, owner)?;
    }
    click(app, second)
}

#[test]
fn applies_all_five_owners_and_resumes_ordinary_change_after_clearing() -> Result<()> {
    for kind in [
        Kind::RadioGroup,
        Kind::Tabs,
        Kind::Select,
        Kind::List,
        Kind::Stepper,
    ] {
        let mut app = App::headless(640., 540.)?;
        assert!(app.supports_selection_change_callbacks());
        let root = app.root(Kind::Column, "root")?;
        let snapshots = Rc::new(RefCell::new(Vec::new()));
        let seen = snapshots.clone();
        let owner = app
            .build_child(root, kind, "choices")?
            .on_selection_change(move |event| seen.borrow_mut().push(event.clone()))?
            .finish();
        let ordinary = Rc::new(RefCell::new(Vec::new()));
        let output = ordinary.clone();
        app.on_change_event(owner, move |event| output.borrow_mut().push(event.selected))?;
        let (first, second) = choices(&mut app, owner)?;
        app.step(0.)?;
        assert_eq!(app.dispatch()?, 0);
        choose_second(&mut app, kind, owner, second)?;
        assert_eq!(app.selected(owner)?, Some(second));
        app.select(owner, first)?;
        assert!(snapshots.borrow().is_empty());
        assert_eq!(app.dispatch()?, 1);
        assert_eq!(app.dispatch()?, 0);
        assert!(ordinary.borrow().is_empty());
        {
            let snapshots = snapshots.borrow();
            let [notice] = snapshots.as_slice() else {
                panic!("expected one {kind:?} notice")
            };
            assert_eq!(notice.selection.node, Some(second));
            assert_eq!(
                notice.selection.handle,
                notice.metadata.legacy.selected_handle
            );
            assert_eq!(
                f64::from(notice.selection.handle.slot),
                notice.metadata.legacy.value
            );
            assert_eq!(notice.metadata.node, Some(owner));
            assert_eq!(notice.metadata.node_kind, kind as u32);
            assert_eq!(notice.metadata.handle, notice.metadata.legacy.handle);
            assert_eq!(notice.metadata.frame, notice.metadata.legacy.frame);
            assert!(notice.metadata.has_frame && notice.metadata.frame > 0);
        }
        app.component_disabled(owner, true)?;
        app.step(0.)?;
        if kind == Kind::Select {
            click(&mut app, owner)?;
        } else {
            choose_second(&mut app, kind, owner, second)?;
        }
        assert_eq!(app.dispatch()?, 0);
        app.component_disabled(owner, false)?;
        app.clear_selection_change_handler(owner)?;
        app.step(0.)?;
        choose_second(&mut app, kind, owner, second)?;
        assert_eq!(app.dispatch()?, 1);
        assert_eq!(*ordinary.borrow(), [Some(second)]);
        assert_eq!(snapshots.borrow().len(), 1);
    }
    Ok(())
}

#[test]
fn keyboard_history_preserves_generation_through_item_reuse() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let owner = app.child(root, Kind::RadioGroup, "choices")?;
    let (first, second) = choices(&mut app, owner)?;
    let snapshots = Rc::new(RefCell::new(Vec::new()));
    let seen = snapshots.clone();
    app.on_selection_change(owner, move |event| seen.borrow_mut().push(event.clone()))?;
    app.step(0.)?;
    click(&mut app, second)?;
    let Some(ValueNotificationV1::SelectionChange(_, original)) =
        app.poll_value_notification_v1()?
    else {
        panic!("expected manual selection")
    };
    assert_eq!(original.node, Some(second));
    assert_eq!(app.dispatch()?, 0);
    click(&mut app, first)?;
    assert_eq!(app.dispatch()?, 1);
    app.key(true, Key::Down, 0, false)?;
    app.step(0.)?;
    assert_eq!(app.selected(owner)?, Some(second));
    app.remove(second)?;
    let replacement = app
        .build_child(owner, Kind::Item, "replacement")?
        .text("Replacement")?
        .finish();
    app.select(owner, first)?.step(0.)?;
    click(&mut app, replacement)?;
    assert_eq!(app.dispatch()?, 2);
    app.close()?;
    drop(app);
    let snapshots = snapshots.borrow();
    assert_eq!(snapshots[1].selection.handle, original.handle);
    assert_eq!(snapshots[1].selection.node, None);
    assert_eq!(snapshots[2].selection.node, Some(replacement));
    assert_eq!(snapshots[2].selection.handle.slot, original.handle.slot);
    assert_ne!(
        snapshots[2].selection.handle.generation,
        original.handle.generation
    );
    Ok(())
}

#[test]
fn shares_fifo_with_submit_text_boolean_and_button_group() -> Result<()> {
    let mut app = App::headless(640., 520.)?;
    let root = app.root(Kind::Column, "root")?;
    let owner = app.child(root, Kind::List, "choices")?;
    let (first, second) = choices(&mut app, owner)?;
    let title = app.child(root, Kind::Input, "title")?;
    let flag = app
        .build_child(root, Kind::Checkbox, "flag")?
        .text("Flag")?
        .finish();
    let group = app.create_button_group(Some(root), "layout")?;
    let button = app
        .build_child(group, Kind::Button, "grid")?
        .text("Grid")?
        .finish();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])?;

    let order = Rc::new(RefCell::new(Vec::new()));
    let frames = Rc::new(RefCell::new(Vec::new()));
    let output = order.clone();
    let selection_frames = frames.clone();
    app.on_selection_change(owner, move |event| {
        selection_frames.borrow_mut().push(event.metadata.frame);
        output.borrow_mut().push(match event.selection.node {
            Some(node) if node == first => "first",
            Some(node) if node == second => "second",
            unexpected => panic!("unexpected selection {unexpected:?}"),
        });
    })?;
    app.on_change_event(owner, |_| panic!("ordinary Change replayed"))?;
    let output = order.clone();
    app.on_input_submit(title, move |event| {
        assert_eq!(event.text(), Some("Draft"));
        output.borrow_mut().push("submit");
    })?;
    let output = order.clone();
    app.on_text_change(title, move |event| {
        assert_eq!(event.text(), "Draft");
        output.borrow_mut().push("text");
    })?;
    let output = order.clone();
    app.on_boolean_change(flag, move |event| {
        assert!(event.value);
        output.borrow_mut().push("boolean");
    })?;
    let output = order.clone();
    app.on_click(button, move || output.borrow_mut().push("click"))?;
    let output = order.clone();
    app.on_button_group_change(group, move |event| {
        assert_eq!(event.selected[0].node, Some(button));
        output.borrow_mut().push("group");
    })?;

    app.step(0.)?;
    click(&mut app, first)?;
    click(&mut app, title)?;
    app.queue_text("Draft")?;
    app.key(true, Key::Enter, 0, false)?;
    app.step(0.)?;
    click(&mut app, second)?;
    click(&mut app, second)?;
    click(&mut app, flag)?;
    click(&mut app, button)?;
    assert!(order.borrow().is_empty());
    assert_eq!(app.dispatch()?, 8);
    assert_eq!(app.dispatch()?, 0);
    assert_eq!(
        *order.borrow(),
        ["first", "submit", "text", "second", "second", "boolean", "click", "group"]
    );
    assert!(frames.borrow().windows(2).all(|pair| pair[0] < pair[1]));
    Ok(())
}

#[test]
fn drops_removed_or_closed_owners_and_their_handlers() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let parent = app.child(root, Kind::Column, "container")?;
    let list = app.child(parent, Kind::List, "list")?;
    let (_, second) = choices(&mut app, list)?;
    let capture = Rc::new(());
    let weak = Rc::downgrade(&capture);
    app.on_selection_change(list, move |_| panic!("removed owner: {capture:?}"))?;
    app.step(0.)?;
    click(&mut app, second)?;
    app.remove(parent)?;
    assert!(weak.upgrade().is_none());
    assert!(app.on_selection_change(list, |_| {}).is_err());
    assert_eq!(app.dispatch()?, 0);

    let replacement = app.child(root, Kind::List, "other")?;
    let (_, second) = choices(&mut app, replacement)?;
    let capture = Rc::new(());
    let weak = Rc::downgrade(&capture);
    app.on_selection_change(replacement, move |_| panic!("closed owner: {capture:?}"))?;
    app.step(0.)?;
    click(&mut app, second)?;
    app.close()?;
    assert!(weak.upgrade().is_none());
    assert_eq!(app.dispatch(), Err(Error(2)));
    Ok(())
}

#[test]
fn select_keeps_net_zero_frame_and_owners_are_restricted() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    for kind in [
        Kind::Radio,
        Kind::ComboBox,
        Kind::Tree,
        Kind::Carousel,
        Kind::DropdownButton,
    ] {
        let other = app.child(root, kind, "other")?;
        assert!(matches!(
            app.on_selection_change(other, |_| {}),
            Err(Error(8))
        ));
        app.remove(other)?;
    }
    let owner = app.child(root, Kind::Select, "choices")?;
    let (first, second) = choices(&mut app, owner)?;
    app.on_selection_change(owner, |_| panic!("net-zero selection"))?;
    app.step(0.)?;
    click(&mut app, owner)?;
    let second_bounds = app.bounds(second)?;
    let first_bounds = app.bounds(first)?;
    queue_click(&mut app, second_bounds)?;
    queue_click(&mut app, first_bounds)?;
    app.step(0.)?;
    assert_eq!(app.selected(owner)?, Some(first));
    assert_eq!(app.dispatch()?, 0);
    Ok(())
}

#[test]
fn provider_capability_and_capacity() -> Result<()> {
    let Ok(mode) = std::env::var("CUI_VALUE_FIXTURE") else {
        return Ok(());
    };
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let owner = app.child(root, Kind::RadioGroup, "choices")?;
    let (_, second) = choices(&mut app, owner)?;
    let ordinary = Rc::new(RefCell::new(Vec::new()));
    let output = ordinary.clone();
    app.on_change_event(owner, move |event| output.borrow_mut().push(event.selected))?;
    let registered = app.on_selection_change(owner, |_| panic!("unexpected typed callback"));
    match mode.as_str() {
        "base-only" => {
            assert!(matches!(
                registered,
                Err(Error::SELECTION_CHANGE_CALLBACKS_UNAVAILABLE)
            ));
            assert!(!app.supports_selection_change_callbacks());
            app.step(0.)?;
            click(&mut app, second)?;
            assert_eq!(app.dispatch()?, 1);
            assert_eq!(*ordinary.borrow(), [Some(second)]);
        }
        "selection-callback-capacity" => {
            registered?;
            app.step(0.)?;
            assert_eq!(app.dispatch(), Err(Error(5)));
            assert!(matches!(
                app.poll_value_notification_v1()?,
                Some(ValueNotificationV1::SelectionChange(meta, selected))
                    if meta.node == Some(owner) && selected.node == Some(second) &&
                       meta.legacy.text.len() == 8192
            ));
            assert_eq!(app.dispatch()?, 0);
        }
        "selection-callback-bad-owner" | "selection-callback-bad-slot" => {
            registered?;
            app.step(0.)?;
            assert_eq!(app.dispatch(), Err(NOTIFICATION_PROTOCOL_ERROR));
            assert_eq!(app.dispatch()?, 0);
        }
        _ => panic!("unknown provider fixture {mode}"),
    }
    Ok(())
}
