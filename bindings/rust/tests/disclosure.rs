use cui_builders::{
    ActivationSourceV1, App, ButtonGroupMode, DesignSize, DisclosureAlignment, DisclosureCard,
    DisclosureConfig, DisclosureCursor, DisclosureDivider, DisclosureHeading, DisclosureHeadingBox,
    DisclosureHeadingLayer, DisclosureTitleState, DisclosureTitleStyle, DisclosureTriggerStyle,
    DisclosureTypography, DisclosureWeight, Error, InteractionNotificationCategoryV1,
    InteractionNotificationV1, Key, Kind, Node, Phase, ValueNotificationV1,
};
use std::{cell::RefCell, rc::Rc};

fn click(app: &mut App, trigger: Node) {
    queue_click(app, trigger);
    app.step(0.016).unwrap();
}

fn queue_click(app: &mut App, trigger: Node) {
    let bounds = app.bounds(trigger).unwrap();
    assert!(bounds.width > 0. && bounds.height > 0.);
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, bounds.x + 20., bounds.y + 12.).unwrap();
    }
}

#[test]
fn typed_disclosure_routes_in_the_shared_queue() {
    if std::env::var("CUI_TEST_LEGACY_DISCLOSURE").as_deref() == Ok("1") {
        return;
    }
    let mut app = App::headless(430., 420.).unwrap();
    assert!(app.supports_disclosure_change_notifications());
    let root = app.root(Kind::Column, "root").unwrap();
    let accordion = app.child(root, Kind::Accordion, "accordion").unwrap();
    app.configure_disclosure(
        accordion,
        Some(&DisclosureConfig {
            single: true,
            allow_collapse: true,
            ..Default::default()
        }),
    )
    .unwrap();
    let first = app.child(accordion, Kind::Item, "first").unwrap();
    let second = app.child(accordion, Kind::Item, "second").unwrap();
    app.text(first, "First section").unwrap();
    app.text(second, "Second section").unwrap();
    app.checked(second, true)
        .unwrap()
        .component_disabled(second, true)
        .unwrap();
    let order = Rc::new(RefCell::new(Vec::new()));
    let snapshots = Rc::new(RefCell::new(Vec::new()));
    let model = snapshots.clone();
    let log = order.clone();
    app.on_disclosure_change(accordion, move |event| {
        log.borrow_mut()
            .push(if event.expanded { "open" } else { "close" });
        model.borrow_mut().push(event.clone());
    })
    .unwrap();
    assert!(app.on_disclosure_change(first, |_| {}).is_err());
    assert!(app
        .interaction_notification_categories_v1()
        .unwrap()
        .contains(&InteractionNotificationCategoryV1::DisclosureChange));
    for item in [first, second] {
        let log = order.clone();
        app.on_change_event(item, move |_| log.borrow_mut().push("ordinary"))
            .unwrap();
    }
    let group = app.build_button_group(Some(root), "view").unwrap().finish();
    let button = app.child(group, Kind::Button, "grid").unwrap();
    app.text(button, "Grid").unwrap();
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[])
        .unwrap();
    let log = order.clone();
    app.on_click(button, move || log.borrow_mut().push("click"))
        .unwrap();
    let log = order.clone();
    app.on_button_group_change(group, move |_| log.borrow_mut().push("selection"))
        .unwrap();

    app.step(0.016).unwrap();
    queue_click(&mut app, first);
    queue_click(&mut app, button);
    app.step(0.016).unwrap();
    assert!(order.borrow().is_empty());
    assert!(app.is_checked(first).unwrap() && !app.is_checked(second).unwrap());
    assert_eq!(app.dispatch().unwrap(), 4);
    assert_eq!(*order.borrow(), ["open", "close", "click", "selection"]);
    assert!(app.poll_interaction_notification_v1().unwrap().is_none());
    let saved = snapshots.borrow()[0].clone();
    for (index, (event, origin)) in snapshots.borrow().iter().zip([first, second]).enumerate() {
        assert_eq!(event.metadata.node, Some(origin));
        assert_eq!(event.owner_node, Some(accordion));
        assert_eq!(event.owner_handle, saved.owner_handle);
        assert_ne!(event.metadata.handle, saved.owner_handle);
        assert!(event.metadata.has_frame);
        assert_eq!(event.metadata.frame, saved.metadata.frame);
        assert_eq!(event.source, Some(ActivationSourceV1::Pointer));
        assert_eq!(event.event_index, Some(1));
        assert_eq!(event.previous, index == 1);
        assert_eq!(event.expanded, index == 0);
        assert_eq!(event.metadata.legacy.checked_raw, u32::from(event.expanded));
    }
    assert_eq!(snapshots.borrow().len(), 2);

    queue_click(&mut app, second);
    app.step(0.016).unwrap();
    assert_eq!(app.dispatch().unwrap(), 0);
    app.clear_disclosure_change_handler(accordion).unwrap();
    click(&mut app, first);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(order.borrow().last(), Some(&"ordinary"));
    app.checked(first, true).unwrap();
    app.step(0.016).unwrap();
    assert_eq!(app.dispatch().unwrap(), 0);
    let owned = Rc::new(());
    let handler = owned.clone();
    app.on_disclosure_change(accordion, move |_| {
        let _ = &handler;
        panic!("removed owner received a callback");
    })
    .unwrap();
    click(&mut app, first);
    app.remove(accordion).unwrap();
    assert_eq!(Rc::strong_count(&owned), 1);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert!(app.on_disclosure_change(accordion, |_| {}).is_err());
    assert!(saved.expanded && !saved.previous && saved.owner_handle.slot > 0);
}

#[test]
fn typed_disclosure_poll_and_older_provider_fallback() {
    let mut app = App::headless(430., 420.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let fold = app.child(root, Kind::Collapsible, "advanced").unwrap();
    app.text(fold, "Advanced settings").unwrap();
    let supported = std::env::var("CUI_TEST_LEGACY_DISCLOSURE").as_deref() != Ok("1");
    assert_eq!(app.supports_disclosure_change_notifications(), supported);
    if !supported {
        assert_eq!(
            app.on_disclosure_change(fold, |_| panic!("unexpected typed callback"))
                .err(),
            Some(Error::DISCLOSURE_CHANGE_NOTIFICATIONS_UNAVAILABLE)
        );
        let events = Rc::new(RefCell::new(Vec::new()));
        let model = events.clone();
        app.on_change_event(fold, move |event| model.borrow_mut().push(event.checked))
            .unwrap();
        app.step(0.016).unwrap();
        click(&mut app, fold);
        assert_eq!(app.dispatch().unwrap(), 1);
        assert_eq!(*events.borrow(), [true]);
        return;
    }

    let owned = Rc::new(());
    let handler = owned.clone();
    let builder_fold = app
        .build_child(root, Kind::Collapsible, "details")
        .unwrap()
        .text("More details")
        .unwrap()
        .on_disclosure_change(move |_| {
            let _ = &handler;
            panic!("manual poll dispatched a callback");
        })
        .unwrap()
        .finish();
    app.remove(fold).unwrap();
    app.step(0.016).unwrap();
    app.key(true, Key::Tab, 0, false).unwrap();
    app.key(false, Key::Tab, 0, false).unwrap();
    app.step(0.016).unwrap();
    app.key(true, Key::Space, 0, false).unwrap();
    app.step(0.016).unwrap();
    assert_eq!(app.dispatch().unwrap(), 0);
    app.key(false, Key::Space, 0, false).unwrap();
    app.step(0.016).unwrap();
    let Some(InteractionNotificationV1::DisclosureChange(saved)) =
        app.poll_interaction_notification_v1().unwrap()
    else {
        panic!("expected a typed keyboard disclosure change");
    };
    assert_eq!(saved.metadata.node, Some(builder_fold));
    assert_eq!(saved.owner_node, Some(builder_fold));
    assert_eq!(saved.metadata.handle, saved.owner_handle);
    assert!(saved.expanded && !saved.previous);
    assert_eq!(saved.source, Some(ActivationSourceV1::Keyboard));
    assert_eq!(saved.event_index, Some(0));
    assert_eq!(app.dispatch().unwrap(), 0);

    click(&mut app, builder_fold);
    assert!(matches!(
        app.poll_value_notification_v1().unwrap(),
        Some(ValueNotificationV1::Legacy(meta))
            if meta.node == Some(builder_fold) && meta.legacy.checked_raw == 0
    ));
    queue_click(&mut app, builder_fold);
    queue_click(&mut app, builder_fold);
    app.step(0.016).unwrap();
    let Some(InteractionNotificationV1::DisclosureChange(pulse)) =
        app.poll_interaction_notification_v1().unwrap()
    else {
        panic!("expected an aggregated Collapsible pulse");
    };
    assert!(!pulse.previous && !pulse.expanded);
    assert_eq!(pulse.source, Some(ActivationSourceV1::Pointer));
    assert_eq!(pulse.event_index, Some(3));
    assert_eq!(app.dispatch().unwrap(), 0);
    click(&mut app, builder_fold);
    app.close().unwrap();
    assert_eq!(Rc::strong_count(&owned), 1);
    assert_eq!(app.dispatch().err(), Some(Error(2)));
    assert!(saved.expanded && saved.event_index == Some(0));
}

#[test]
fn retained_disclosure_headings_and_divider() {
    let mut app = App::headless(430., 420.).unwrap();
    let supported = std::env::var("CUI_TEST_LEGACY_DISCLOSURE").as_deref() != Ok("1");
    assert_eq!(app.supports_disclosure_heading(), supported);
    assert_eq!(app.supports_disclosure_divider(), supported);
    let root = app.root(Kind::Column, "root").unwrap();
    let fold = app.child(root, Kind::Collapsible, "advanced").unwrap();
    app.text(fold, "Advanced").unwrap();
    let group = app.child(root, Kind::Accordion, "settings").unwrap();
    if !supported {
        assert_eq!(
            app.set_disclosure_heading(fold, DisclosureHeadingLayer::Normal, None)
                .err(),
            Some(Error::DISCLOSURE_OPTIONS_UNAVAILABLE)
        );
        assert_eq!(
            app.set_disclosure_divider(group, Some(&DisclosureDivider::default()))
                .err(),
            Some(Error::DISCLOSURE_OPTIONS_UNAVAILABLE)
        );
        app.step(0.016).unwrap();
        click(&mut app, fold);
        assert!(app.is_checked(fold).unwrap());
        return;
    }

    let divider = DisclosureDivider {
        thickness: 4.,
        inset_left: 10.,
        inset_right: 14.,
        color_rgba: 0x347a97ff,
    };
    app.configure_disclosure(
        group,
        Some(&DisclosureConfig {
            joined: true,
            allow_collapse: true,
            width: 220.,
            ..Default::default()
        }),
    )
    .unwrap();
    app.set_disclosure_divider(group, Some(&divider)).unwrap();
    let mut heading = DisclosureHeading {
        typography: Some(DisclosureTypography {
            font_size: 20.,
            line_height: 28.,
            wrap: true,
            weight: DisclosureWeight::Medium,
            align: DisclosureAlignment::Right,
            ..Default::default()
        }),
        ..Default::default()
    };
    app.set_disclosure_heading(group, DisclosureHeadingLayer::Normal, Some(&heading))
        .unwrap();
    heading.typography.as_mut().unwrap().font_size = f32::NAN;
    assert!(app
        .set_disclosure_heading(group, DisclosureHeadingLayer::Normal, Some(&heading))
        .is_err());
    let first = app.child(group, Kind::Item, "account").unwrap();
    app.text(first, "Workspace and access preferences").unwrap();
    let second = app
        .build_child(group, Kind::Item, "delivery")
        .unwrap()
        .text("Delivery")
        .unwrap()
        .disclosure_heading(
            DisclosureHeadingLayer::Normal,
            &DisclosureHeading {
                box_style: Some(DisclosureHeadingBox {
                    width: -1.,
                    height: 58.,
                    padding: 8.,
                    ..Default::default()
                }),
                title_rgba: Some(0),
                ..Default::default()
            },
        )
        .unwrap()
        .finish();
    app.set_disclosure_heading(
        group,
        DisclosureHeadingLayer::Expanded,
        Some(&DisclosureHeading {
            box_style: Some(DisclosureHeadingBox {
                width: -1.,
                height: 124.,
                padding: 8.,
                ..Default::default()
            }),
            ..Default::default()
        }),
    )
    .unwrap();
    assert!(app.set_disclosure_divider(second, None).is_err());
    let changes = Rc::new(RefCell::new(Vec::new()));
    let captured = changes.clone();
    app.on_change_event(first, move |e| captured.borrow_mut().push(e.checked))
        .unwrap();
    app.step(0.016).unwrap();
    let first_bounds = app.bounds(first).unwrap();
    let second_bounds = app.bounds(second).unwrap();
    assert_eq!(first_bounds.width, 220.);
    assert!(first_bounds.height > 45.);
    assert_eq!(second_bounds.height, 58.);
    assert_eq!(second_bounds.y, first_bounds.y + first_bounds.height + 4.);
    click(&mut app, first);
    assert!(changes.borrow().is_empty());
    let first_bounds = app.bounds(first).unwrap();
    let second_bounds = app.bounds(second).unwrap();
    assert_eq!(first_bounds.width, 220.);
    assert_eq!(first_bounds.height, 124.);
    app.set_disclosure_divider(group, Some(&DisclosureDivider::default()))
        .unwrap();
    app.step(0.016).unwrap();
    assert_eq!(app.bounds(second).unwrap().y, second_bounds.y - 4.);
    app.set_disclosure_divider(group, None).unwrap();
    app.set_disclosure_heading(second, DisclosureHeadingLayer::Normal, None)
        .unwrap();
    app.step(0.016).unwrap();
    let restored = app.bounds(second).unwrap();
    assert_eq!(restored.y, second_bounds.y - 3.);
    assert_ne!(restored.height, second_bounds.height);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(&*changes.borrow(), &[true]);
    assert_eq!(app.dispatch().unwrap(), 0);
}

#[test]
fn retained_disclosure_title_state() {
    let mut app = App::headless(430., 420.).unwrap();
    let supported = std::env::var("CUI_TEST_LEGACY_DISCLOSURE").as_deref() != Ok("1");
    assert_eq!(app.supports_disclosure_title_state(), supported);
    let root = app.root(Kind::Column, "root").unwrap();
    let fold = app
        .build_child(root, Kind::Collapsible, "advanced")
        .unwrap()
        .text("Advanced")
        .unwrap();
    let mut style = DisclosureTitleStyle {
        typography: Some(DisclosureTypography {
            font_size: 27.,
            line_height: 48.,
            weight: DisclosureWeight::Semibold,
            ..Default::default()
        }),
        title_rgba: Some(0),
    };
    if !supported {
        let fold = fold.finish();
        assert_eq!(
            app.set_disclosure_title_state(fold, DisclosureTitleState::Hovered, Some(&style))
                .err(),
            Some(Error::DISCLOSURE_OPTIONS_UNAVAILABLE)
        );
        app.step(0.016).unwrap();
        click(&mut app, fold);
        assert!(app.is_checked(fold).unwrap());
        return;
    }
    let fold = fold
        .disclosure_title_state(DisclosureTitleState::Hovered, &style)
        .unwrap()
        .finish();
    style.typography.as_mut().unwrap().font_size = f32::NAN;
    assert!(app
        .set_disclosure_title_state(fold, DisclosureTitleState::Hovered, Some(&style))
        .is_err());
    app.step(0.016).unwrap();
    let before = app.bounds(fold).unwrap();
    app.pointer(Phase::Move, before.x + 10., before.y + 10.)
        .unwrap();
    app.step(0.016).unwrap();
    assert!(app.bounds(fold).unwrap().height > before.height);
    app.set_disclosure_title_state(fold, DisclosureTitleState::Hovered, None)
        .unwrap();
    app.step(0.016).unwrap();
    assert_eq!(app.bounds(fold).unwrap().height, before.height);
    let changes = Rc::new(RefCell::new(Vec::new()));
    let captured = changes.clone();
    app.on_change_event(fold, move |e| captured.borrow_mut().push(e.checked))
        .unwrap();
    click(&mut app, fold);
    assert!(changes.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(&*changes.borrow(), &[true]);
    assert_eq!(app.dispatch().unwrap(), 0);
}

#[test]
fn retained_disclosure_presentation() {
    let mut app = App::headless(540., 320.).unwrap();
    let supported = std::env::var("CUI_TEST_LEGACY_DISCLOSURE").as_deref() != Ok("1");
    assert_eq!(app.supports_disclosure_presentation(), supported);
    let root = app.root(Kind::Column, "root").unwrap();
    if !supported {
        let fold = app.child(root, Kind::Collapsible, "fold").unwrap();
        app.text(fold, "Advanced").unwrap();
        let label = app.child(fold, Kind::Label, "cache").unwrap();
        app.text(label, "Cache preferences").unwrap();
        assert_eq!(
            app.configure_disclosure(fold, None).err(),
            Some(Error::DISCLOSURE_OPTIONS_UNAVAILABLE)
        );
        assert_eq!(
            app.set_disclosure_trigger_style(fold, None).err(),
            Some(Error::DISCLOSURE_OPTIONS_UNAVAILABLE)
        );
        app.step(0.016).unwrap();
        click(&mut app, fold);
        assert!(app.is_checked(fold).unwrap());
        return;
    }

    let name = String::from("plus");
    let group = app
        .build_child(root, Kind::Accordion, "settings")
        .unwrap()
        .disclosure_options(&DisclosureConfig {
            design_size: DesignSize::Lg,
            width: 320.,
            joined: true,
            bordered: true,
            single: true,
            allow_collapse: true,
            card: Some(DisclosureCard {
                padding: 8.,
                radius: 10.,
                clip: true,
                ..Default::default()
            }),
            collapsed_icon: &name,
            expanded_icon: "minus",
            ..Default::default()
        })
        .unwrap()
        .finish();
    drop(name); // The provider owns the icon name bytes after submission.
    let changes = Rc::new(RefCell::new(Vec::new()));
    let mut items = Vec::new();
    for (key, title) in [("account", "Account"), ("editor", "Editor")] {
        let item = app.child(group, Kind::Item, key).unwrap();
        app.text(item, title).unwrap();
        let body = app
            .child(item, Kind::Label, &format!("{key}-body"))
            .unwrap();
        app.text(body, "Workspace preferences").unwrap();
        let captured = changes.clone();
        app.on_change_event(item, move |e| {
            captured.borrow_mut().push((e.node, e.checked))
        })
        .unwrap();
        items.push(item);
    }
    let [account, editor] = items[..] else {
        unreachable!()
    };
    app.set_disclosure_trigger_style(
        editor,
        Some(&DisclosureTriggerStyle {
            hover_rgba: Some(0),
            cursor: Some(DisclosureCursor::Pointer),
            ..Default::default()
        }),
    )
    .unwrap();
    app.checked(account, true).unwrap();
    app.frame(0.016).unwrap();
    changes.borrow_mut().clear();
    assert_eq!(app.bounds(group).unwrap().width, 320.);
    assert!(app.configure_disclosure(editor, None).is_err());
    assert!(app
        .configure_disclosure(
            group,
            Some(&DisclosureConfig {
                collapsed_icon: "absent-catalog-icon",
                ..Default::default()
            })
        )
        .is_err());
    click(&mut app, editor);
    assert!(changes.borrow().is_empty());
    app.configure_disclosure(group, None).unwrap();
    app.set_disclosure_trigger_style(editor, None).unwrap();
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(&*changes.borrow(), &[(account, false), (editor, true)]);
    assert!(app.is_checked(editor).unwrap());
    assert_eq!(app.dispatch().unwrap(), 0);
    app.remove(editor).unwrap();
    assert!(app.set_disclosure_trigger_style(editor, None).is_err());
}
