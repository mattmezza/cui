//! A Reports workspace. Pass a TTF or OTF font path to launch an SDL window.
use cui_builders::{
    App, ButtonFocusMode, CornerRadii, Cursor, Error, Kind, Node, NotificationCardStyle,
    NotificationCloseStyle, NotificationSlot, Phase, Result, ShadowPart, ShadowPreset, Variant,
};
use std::{cell::RefCell, rc::Rc};

enum Update {
    Pin(bool),
    Review,
    Archive,
    Show,
}

fn tap(app: &mut App, node: Node) -> Result<()> {
    let b = app.bounds(node)?;
    assert!(b.width > 0. && b.height > 0.);
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, b.x + b.width / 2., b.y + b.height / 2.)?;
    }
    app.step(0.016)?;
    assert_eq!(app.dispatch()?, 1);
    Ok(())
}

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match font.as_deref() {
        Some(path) => App::sdl(360., 480., "Reports workspace", path)?,
        None => App::headless(360., 480.)?,
    };
    if !app.supports_notification_slots() {
        return Err(Error::NOTIFICATION_SLOTS_UNAVAILABLE);
    }
    let root = app
        .build_root(Kind::Column, "reports")?
        .gap_px(12.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Reports workspace")?;
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("No report selected")?
        .finish();
    let updates = Rc::new(RefCell::new(Vec::new()));
    app.build_child(root, Kind::Button, "show")?
        .text("Show draft")?
        .on_click({
            let updates = Rc::clone(&updates);
            move || updates.borrow_mut().push(Update::Show)
        })?;
    let card = app
        .build_child(root, Kind::Notification, "draft")?
        .text("Weekly report ready")?
        .detail_text("Your team's draft is ready for feedback.")?
        .finish();

    if app.supports_notification_card_style() {
        let surface = NotificationCardStyle {
            border_rgba: Some(0x8a9cb4ff),
            border_width: Some(2),
            corners: Some(CornerRadii {
                top_left: 10.,
                top_right: 10.,
                bottom_left: 10.,
                bottom_right: 10.,
            }),
            ..NotificationCardStyle::default()
        };
        app.set_notification_card_style(card, Some(&surface))?;
    }
    if app.supports_notification_close_style() {
        let close = NotificationCloseStyle {
            hover_rgba: Some(0x8a9cb433),
            pressed_rgba: Some(0x8a9cb455),
            cursor: Some(Cursor::Pointer),
            focus_mode: Some(ButtonFocusMode::OuterRing),
            corners: Some(CornerRadii {
                top_left: 5.,
                top_right: 5.,
                bottom_left: 5.,
                bottom_right: 5.,
            }),
            ..NotificationCloseStyle::default()
        };
        app.set_notification_close_style(card, Some(&close))?;
    }

    let body = app.create_notification_slot(card, NotificationSlot::Body, "draft-content")?;
    app.build_child(body, Kind::Label, "visibility")?
        .text("Visibility · Private")?;
    let pin = app
        .build_child(body, Kind::Checkbox, "pin")?
        .text("Pin this draft")?
        .on_change_event({
            let updates = Rc::clone(&updates);
            move |event| updates.borrow_mut().push(Update::Pin(event.checked))
        })?
        .finish();
    let actions = app
        .build_notification_slot(card, NotificationSlot::Actions, "draft-actions")?
        .gap_px(6.)?
        .finish();
    let review = app
        .build_child(actions, Kind::Button, "review")?
        .text("Review")?
        .variant(Variant::Primary)?
        .on_click({
            let updates = Rc::clone(&updates);
            move || updates.borrow_mut().push(Update::Review)
        })?
        .finish();
    let archive = app
        .build_child(actions, Kind::Button, "archive")?
        .text("Archive")?
        .variant(Variant::Outline)?
        .on_click({
            let updates = Rc::clone(&updates);
            move || updates.borrow_mut().push(Update::Archive)
        })?
        .finish();

    let apply = |app: &mut App| -> Result<()> {
        for update in updates.borrow_mut().drain(..) {
            let message = match update {
                Update::Pin(true) => "Draft pinned",
                Update::Pin(false) => "Draft unpinned",
                Update::Review => "Reviewing the weekly report",
                Update::Archive => {
                    app.open(card, false)?;
                    "Archived the weekly report"
                }
                Update::Show => {
                    app.open(card, true)?;
                    "Weekly report ready"
                }
            };
            app.text(status, message)?;
        }
        Ok(())
    };
    if app.shadow_target(card, ShadowPart::Main)?.supported() {
        app.part_shadow_preset(
            card,
            ShadowPart::Card,
            ShadowPreset::MD,
            CornerRadii {
                top_left: 10.,
                top_right: 10.,
                bottom_left: 10.,
                bottom_right: 10.,
            },
        )?;
    }
    app.open(card, true)?;
    if font.is_some() {
        return app.run_with(apply);
    }
    app.step(0.4)?;
    app.step(0.016)?;
    for (control, expected, still_open) in [
        (pin, "Draft pinned", true),
        (review, "Reviewing the weekly report", true),
        (archive, "Archived the weekly report", false),
    ] {
        tap(&mut app, control)?;
        apply(&mut app)?;
        assert_eq!(app.editable_text(status)?, expected);
        assert_eq!(app.is_open(card)?, still_open);
        println!("{expected}");
    }
    app.step(0.4)?;
    Ok(())
}
