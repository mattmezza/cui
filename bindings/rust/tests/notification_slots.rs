use cui_builders::{
    App, ButtonFocusMode, CornerRadii, Cursor, Error, Kind, Node, NotificationCardStyle,
    NotificationCloseStyle, NotificationSlot, Phase, Rect,
};
use std::{
    cell::{Cell, RefCell},
    rc::Rc,
    sync::Mutex,
};

static RUN: Mutex<()> = Mutex::new(());

fn click(app: &mut App, node: Node) {
    let bounds = app.bounds(node).unwrap();
    click_bounds(app, bounds);
}

fn click_bounds(app: &mut App, bounds: Rect) {
    assert!(bounds.width > 0. && bounds.height > 0.);
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(
            phase,
            bounds.x + bounds.width / 2.,
            bounds.y + bounds.height / 2.,
        )
        .unwrap();
    }
    app.step(0.016).unwrap();
}

#[test]
fn slot_ownership_keeps_one_action_position() {
    let _guard = RUN.lock().unwrap();
    let mut app = App::headless(320., 450.).unwrap();
    if !app.supports_notification_slots() {
        return;
    }
    let root = app.root(Kind::Column, "root").unwrap();
    let card = app.child(root, Kind::Notification, "card").unwrap();
    assert_eq!(
        app.create_notification_slot(root, NotificationSlot::Body, "not-a-card")
            .err(),
        Some(Error(8))
    );
    assert!(app
        .create_notification_slot(card, NotificationSlot::Body, "invalid\0key")
        .is_err());
    let body = app
        .create_notification_slot(card, NotificationSlot::Body, "body")
        .unwrap();
    assert_eq!(
        app.create_notification_slot(card, NotificationSlot::Body, "duplicate")
            .err(),
        Some(Error(8))
    );
    assert_eq!(
        app.child(card, Kind::Column, "ordinary").err(),
        Some(Error(8))
    );
    let row = app.child(body, Kind::Row, "row").unwrap();
    assert_eq!(app.child(row, Kind::Dialog, "portal").err(), Some(Error(8)));
    let legacy = app.notification_action(card, "legacy", "Review").unwrap();
    assert_eq!(
        app.create_notification_slot(card, NotificationSlot::Actions, "actions")
            .err(),
        Some(Error(8))
    );
    app.remove(legacy).unwrap();
    app.create_notification_slot(card, NotificationSlot::Actions, "actions")
        .unwrap();
    assert_eq!(
        app.notification_action(card, "other", "Review").err(),
        Some(Error(8))
    );
}

#[test]
fn slot_children_can_interact_reopen_and_be_removed() {
    let _guard = RUN.lock().unwrap();
    let mut app = App::headless(300., 450.).unwrap();
    if !app.supports_notification_slots() {
        return;
    }
    let root = app.root(Kind::Column, "root").unwrap();
    let card = app
        .build_child(root, Kind::Notification, "draft")
        .unwrap()
        .text("Weekly report ready")
        .unwrap()
        .detail_text("Your team's draft is ready.")
        .unwrap()
        .open(true)
        .unwrap()
        .finish();
    app.step(0.016).unwrap();
    let actions = app
        .build_notification_slot(card, NotificationSlot::Actions, "actions")
        .unwrap()
        .gap_px(6.)
        .unwrap()
        .finish();
    let body = app
        .create_notification_slot(card, NotificationSlot::Body, "body")
        .unwrap();
    let summary = app.child(body, Kind::Label, "summary").unwrap();
    app.text(summary, "Private").unwrap();

    let checked = Rc::new(Cell::new(None));
    let pin = app.child(body, Kind::Checkbox, "pin").unwrap();
    app.text(pin, "Pin")
        .unwrap()
        .on_change_event(pin, {
            let checked = Rc::clone(&checked);
            move |event| {
                assert_eq!(event.node, pin);
                checked.set(Some(event.checked));
            }
        })
        .unwrap();
    let reviewed = Rc::new(Cell::new(0));
    let review = app.child(actions, Kind::Button, "review").unwrap();
    app.text(review, "Review")
        .unwrap()
        .on_click(review, {
            let reviewed = Rc::clone(&reviewed);
            move || reviewed.set(reviewed.get() + 1)
        })
        .unwrap();
    let capture = Rc::new(());
    let lifetime = Rc::downgrade(&capture);
    let archive = app.child(actions, Kind::Button, "archive").unwrap();
    app.text(archive, "Archive")
        .unwrap()
        .on_click(archive, move || {
            let _ = &capture;
            panic!("the inert or removed Archive must not dispatch");
        })
        .unwrap();
    let card_clicks = Rc::new(Cell::new(0));
    app.on_click(card, {
        let card_clicks = Rc::clone(&card_clicks);
        move || card_clicks.set(card_clicks.get() + 1)
    })
    .unwrap();
    let closes = Rc::new(Cell::new(0));
    app.on_close_event(card, {
        let closes = Rc::clone(&closes);
        move |event| {
            assert_eq!(event.node, card);
            closes.set(closes.get() + 1);
        }
    })
    .unwrap();
    app.step(0.4).unwrap();
    app.step(0.016).unwrap();

    let pin_bounds = app.bounds(pin).unwrap();
    let review_bounds = app.bounds(review).unwrap();
    let archive_bounds = app.bounds(archive).unwrap();
    assert!(pin_bounds.y + pin_bounds.height <= review_bounds.y);
    assert!(review_bounds.y + review_bounds.height + 5. <= archive_bounds.y);
    click(&mut app, pin);
    assert_eq!(checked.get(), None);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(checked.get(), Some(true));
    click(&mut app, review);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(reviewed.get(), 1);
    assert!(app.is_open(card).unwrap());

    app.component_disabled(actions, true).unwrap();
    app.step(0.016).unwrap();
    click(&mut app, archive);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(card_clicks.get(), 1);
    assert!(!app.is_open(card).unwrap());
    app.step(0.4).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(closes.get(), 1);

    app.component_disabled(actions, false)
        .unwrap()
        .open(card, true)
        .unwrap();
    app.step(0.4).unwrap();
    app.step(0.016).unwrap();
    click(&mut app, archive);
    app.remove(actions).unwrap();
    assert!(lifetime.upgrade().is_none());
    assert_eq!(app.dispatch().unwrap(), 0);
    assert_eq!(app.bounds(archive).err(), Some(Error(4)));
    assert!(app.bounds(pin).unwrap().height > 0.);

    let legacy = app.notification_action(card, "legacy", "Keep").unwrap();
    let kept = Rc::new(Cell::new(false));
    app.on_click(legacy, {
        let kept = Rc::clone(&kept);
        move || kept.set(true)
    })
    .unwrap();
    app.step(0.016).unwrap();
    app.step(0.016).unwrap();
    click(&mut app, legacy);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert!(kept.get() && app.is_open(card).unwrap());
    app.remove(card).unwrap();
    assert_eq!(app.bounds(pin).err(), Some(Error(4)));
    assert_eq!(app.bounds(legacy).err(), Some(Error(4)));
}

#[test]
fn expanded_inline_children_dispatch_in_order() {
    let _guard = RUN.lock().unwrap();
    let mut app = App::headless(260., 440.).unwrap();
    let inline_kinds = [Kind::Alert, Kind::GroupBox, Kind::Collapsible, Kind::Rating];
    let expanded = app.supports_notification_slot_kind(Kind::Rating);
    if let Ok(expected) = std::env::var("CUI_EXPECT_EXPANDED_NOTIFICATION_SLOTS") {
        assert_eq!(expanded, expected == "1");
    }
    for kind in inline_kinds {
        assert_eq!(app.supports_notification_slot_kind(kind), expanded);
    }
    assert!(!app.supports_notification_slot_kind(Kind::Dialog));
    if !expanded {
        return;
    }

    let root = app.root(Kind::Column, "root").unwrap();
    let card = app
        .build_child(root, Kind::Notification, "notice")
        .unwrap()
        .text("Report ready")
        .unwrap()
        .open(true)
        .unwrap()
        .finish();
    let body = app
        .create_notification_slot(card, NotificationSlot::Body, "body")
        .unwrap();
    let details = app
        .build_child(body, Kind::Collapsible, "details")
        .unwrap()
        .text("Review details")
        .unwrap()
        .finish();
    let checks = app
        .build_child(details, Kind::GroupBox, "checks")
        .unwrap()
        .text("Checks")
        .unwrap()
        .finish();
    let summary = app
        .build_child(checks, Kind::Alert, "summary")
        .unwrap()
        .text("Checks passed")
        .unwrap()
        .detail_text("Ready to publish.")
        .unwrap()
        .finish();
    let score = app
        .build_child(checks, Kind::Rating, "rating")
        .unwrap()
        .text("Rate this draft")
        .unwrap()
        .total(3)
        .unwrap()
        .finish();
    assert_eq!(
        app.child(checks, Kind::Dialog, "portal").err(),
        Some(Error(8))
    );

    let events = Rc::new(RefCell::new(Vec::new()));
    app.on_change_event(details, {
        let events = Rc::clone(&events);
        move |event| {
            assert!(event.checked);
            events.borrow_mut().push((event.node, None));
        }
    })
    .unwrap();
    app.on_scalar_change(score, {
        let events = Rc::clone(&events);
        move |event| {
            events
                .borrow_mut()
                .push((event.metadata.node.unwrap(), Some(event.value)))
        }
    })
    .unwrap();
    app.step(0.4).unwrap();
    app.step(0.016).unwrap();
    assert!(app.numeric_part_bounds(score, 11).is_err());
    click(&mut app, details);
    assert!(app.is_checked(details).unwrap());
    assert!(app.bounds(summary).unwrap().height > 0.);
    let second_star = app.numeric_part_bounds(score, 11).unwrap();
    click_bounds(&mut app, second_star);
    assert!(events.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(*events.borrow(), [(details, None), (score, Some(2.))]);
    assert_eq!(app.dispatch().unwrap(), 0);
    assert!(app.is_open(card).unwrap());
}

#[test]
fn provider_capability_and_single_button_fallback() {
    let _guard = RUN.lock().unwrap();
    let mut app = App::headless(320., 450.).unwrap();
    let supported = app.supports_notification_slots();
    if let Ok(expected) = std::env::var("CUI_EXPECT_NOTIFICATION_SLOTS") {
        assert_eq!(supported, expected == "1");
        assert!(app.supports_notification_action());
    }
    assert_eq!(
        app.supports_notification_slot_kind(Kind::Checkbox),
        supported
    );
    if supported {
        if !app.supports_notification_slot_kind(Kind::Rating) {
            let root = app.root(Kind::Column, "root").unwrap();
            let card = app.child(root, Kind::Notification, "card").unwrap();
            let body = app
                .create_notification_slot(card, NotificationSlot::Body, "body")
                .unwrap();
            assert_eq!(
                app.child(body, Kind::Rating, "candidate").err(),
                Some(Error(8))
            );
            let checkbox = app.child(body, Kind::Checkbox, "candidate").unwrap();
            app.text(checkbox, "Pin").unwrap().open(card, true).unwrap();
            app.step(0.4).unwrap();
            app.step(0.016).unwrap();
            assert!(app.bounds(checkbox).unwrap().width > 0.);
        }
        return;
    }
    let root = app.root(Kind::Column, "root").unwrap();
    let card = app.child(root, Kind::Notification, "card").unwrap();
    assert_eq!(
        app.create_notification_slot(card, NotificationSlot::Body, "body")
            .err(),
        Some(Error::NOTIFICATION_SLOTS_UNAVAILABLE)
    );
    if !app.supports_notification_action() {
        return;
    }
    let action = app.notification_action(card, "review", "Review").unwrap();
    let clicked = Rc::new(Cell::new(false));
    app.on_click(action, {
        let clicked = Rc::clone(&clicked);
        move || clicked.set(true)
    })
    .unwrap();
    app.text(card, "Report ready")
        .unwrap()
        .open(card, true)
        .unwrap();
    app.step(0.4).unwrap();
    app.step(0.016).unwrap();
    click(&mut app, action);
    assert_eq!(app.dispatch().unwrap(), 1);
    assert!(clicked.get() && app.is_open(card).unwrap());
}

#[test]
fn card_style_supports_copied_values_and_older_providers() {
    let _guard = RUN.lock().unwrap();
    let mut app = App::headless(320., 450.).unwrap();
    let supported = app.supports_notification_card_style();
    if let Ok(expected) = std::env::var("CUI_EXPECT_NOTIFICATION_CARD_STYLE") {
        assert_eq!(supported, expected == "1");
    }
    let root = app.root(Kind::Column, "root").unwrap();
    let style = NotificationCardStyle {
        fill_rgba: Some(0),
        border_rgba: Some(0x8a9cb4ff),
        border_width: Some(2),
        corners: Some(CornerRadii {
            top_left: 9.5,
            bottom_left: 7.,
            bottom_right: 3.,
            ..CornerRadii::default()
        }),
    };
    let builder = app
        .build_child(root, Kind::Notification, "card")
        .unwrap()
        .text("Report ready")
        .unwrap();
    let card = if supported {
        builder.notification_card_style(&style).unwrap().finish()
    } else {
        builder.finish()
    };
    assert!(!app.is_open(card).unwrap());
    if supported {
        assert_eq!(
            app.set_notification_card_style(root, Some(&style)).err(),
            Some(Error(8))
        );
        for invalid in [
            NotificationCardStyle {
                border_width: Some(4097),
                ..style
            },
            NotificationCardStyle {
                corners: Some(CornerRadii {
                    top_left: f64::NAN,
                    ..CornerRadii::default()
                }),
                ..style
            },
        ] {
            assert_eq!(
                app.set_notification_card_style(card, Some(&invalid)).err(),
                Some(Error(3))
            );
        }
        let replacement = NotificationCardStyle {
            border_width: Some(0),
            ..NotificationCardStyle::default()
        };
        app.set_notification_card_style(card, Some(&replacement))
            .unwrap();
        app.set_notification_card_style(card, Some(&NotificationCardStyle::default()))
            .unwrap();
        app.set_notification_card_style(card, None).unwrap();
    } else {
        assert_eq!(
            app.set_notification_card_style(card, Some(&style)).err(),
            Some(Error::NOTIFICATION_CARD_STYLE_UNAVAILABLE),
        );
    }
    app.open(card, true).unwrap();
    app.step(0.4).unwrap();
    assert!(app.is_open(card).unwrap());
    assert_eq!(app.dispatch().unwrap(), 0);
    app.remove(card).unwrap();
    if supported {
        assert_eq!(
            app.set_notification_card_style(card, Some(&style)).err(),
            Some(Error(4))
        );
    }
}

#[test]
fn close_style_supports_icon_ownership_and_older_providers() {
    let _guard = RUN.lock().unwrap();
    let mut app = App::headless(320., 450.).unwrap();
    let supported = app.supports_notification_close_style();
    if let Ok(expected) = std::env::var("CUI_EXPECT_NOTIFICATION_CLOSE_STYLE") {
        assert_eq!(supported, expected == "1");
    }
    let root = app.root(Kind::Column, "root").unwrap();
    let owned_icon = String::from("check");
    let style = NotificationCloseStyle {
        fill_rgba: Some(0),
        hover_rgba: Some(0x11223344),
        pressed_rgba: Some(0x22334455),
        icon_rgba: Some(0x33445566),
        focus_rgba: Some(0x44556677),
        cursor: Some(Cursor::Crosshair),
        focus_mode: Some(ButtonFocusMode::OuterRing),
        corners: Some(CornerRadii {
            top_left: 9.5,
            bottom_left: 7.,
            bottom_right: 3.,
            ..CornerRadii::default()
        }),
        icon: Some(&owned_icon),
    };
    let builder = app
        .build_child(root, Kind::Notification, "card")
        .unwrap()
        .text("Report ready")
        .unwrap();
    let card = if supported {
        builder.notification_close_style(&style).unwrap().finish()
    } else {
        builder.finish()
    };
    if supported {
        assert_eq!(
            app.set_notification_close_style(root, Some(&style)).err(),
            Some(Error(8))
        );
    } else {
        assert_eq!(
            app.set_notification_close_style(card, Some(&style)).err(),
            Some(Error::NOTIFICATION_CLOSE_STYLE_UNAVAILABLE),
        );
    }
    drop(owned_icon);
    app.open(card, true).unwrap();
    app.step(0.4).unwrap();
    if supported {
        for invalid in [
            NotificationCloseStyle {
                icon: Some("a\0b"),
                ..NotificationCloseStyle::default()
            },
            NotificationCloseStyle {
                icon: Some("unknown-notification-icon"),
                ..NotificationCloseStyle::default()
            },
            NotificationCloseStyle {
                corners: Some(CornerRadii {
                    top_left: f64::NAN,
                    ..CornerRadii::default()
                }),
                ..NotificationCloseStyle::default()
            },
        ] {
            assert_eq!(
                app.set_notification_close_style(card, Some(&invalid)).err(),
                Some(Error(3))
            );
        }
        let replacement = NotificationCloseStyle {
            cursor: Some(Cursor::Default),
            focus_mode: Some(ButtonFocusMode::Legacy),
            ..NotificationCloseStyle::default()
        };
        app.set_notification_close_style(card, Some(&replacement))
            .unwrap();
        app.set_notification_close_style(card, Some(&NotificationCloseStyle::default()))
            .unwrap();
        app.set_notification_close_style(card, None).unwrap();
    }
    app.step(0.016).unwrap();
    assert!(app.is_open(card).unwrap());
    assert_eq!(app.dispatch().unwrap(), 0);
    app.remove(card).unwrap();
    if supported {
        assert_eq!(
            app.set_notification_close_style(card, None).err(),
            Some(Error(4))
        );
    }
}
