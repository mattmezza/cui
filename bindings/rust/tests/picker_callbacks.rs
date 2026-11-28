use cui_builders::*;
use std::{cell::RefCell, rc::Rc};

const LEAP_DAY: Date = Date {
    year: 2024,
    month: 2,
    day: 29,
};
const INITIAL_DATE: Date = Date {
    day: 27,
    ..LEAP_DAY
};
const INITIAL_TIME: Time = Time {
    hour: 9,
    minute: 45,
    second: 30,
};

fn click(app: &mut App, bounds: Rect, fraction: f32) {
    let x = bounds.x + bounds.width * fraction;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y).unwrap();
    app.pointer(Phase::Up, x, y).unwrap();
    app.step(0.016).unwrap();
}

fn day(app: &mut App, calendar: Node, day: i32) {
    let bounds = app
        .calendar_day_bounds(calendar, Date { day, ..LEAP_DAY })
        .unwrap();
    click(app, bounds, 0.5);
}

fn key(app: &mut App, key: Key) {
    app.key(true, key, 0, false).unwrap();
    app.key(false, key, 0, false).unwrap();
}

#[test]
fn dispatches_all_picker_values_on_the_shared_fifo() -> Result<()> {
    let mut app = App::headless(800., 800.)?;
    let root = app.root(Kind::Column, "root")?;
    let seen = Rc::new(RefCell::new(Vec::new()));

    let out = seen.clone();
    let calendar = app
        .build_child(root, Kind::Calendar, "calendar")?
        .date(INITIAL_DATE)?
        .on_date_change(move |event| {
            out.borrow_mut().push(InteractionNotificationV1::DateChange(
                event.metadata.clone(),
                event.value,
            ));
        })?
        .finish();
    let out = seen.clone();
    let time = app
        .build_child(root, Kind::TimeField, "opens")?
        .time(INITIAL_TIME)?
        .on_time_value_change(move |event| {
            out.borrow_mut().push(InteractionNotificationV1::TimeChange(
                event.metadata.clone(),
                event.value,
            ));
        })?
        .finish();
    let out = seen.clone();
    let color = app
        .build_child(root, Kind::ColorPicker, "accent")?
        .color_rgba(0xff0000ff)?
        .on_color_change(move |event| {
            out.borrow_mut()
                .push(InteractionNotificationV1::ColorChange(
                    event.metadata.clone(),
                    event.value,
                ));
        })?
        .finish();
    let out = seen.clone();
    let date = app
        .build_child(root, Kind::DatePicker, "launch")?
        .date(INITIAL_DATE)?
        .on_date_change(move |event| {
            out.borrow_mut().push(InteractionNotificationV1::DateChange(
                event.metadata.clone(),
                event.value,
            ));
        })?
        .finish();
    let out = seen.clone();
    let save = app
        .build_child(root, Kind::Button, "save")?
        .text("Save")?
        .on_click(move || {
            let seen = out.borrow();
            assert!(matches!(
                &seen[..],
                [InteractionNotificationV1::DateChange(_, LEAP_DAY)]
            ));
        })?
        .finish();
    for node in [calendar, time, color, date] {
        app.on_change(node, || panic!("ordinary Change replayed"))?;
    }
    app.step(0.016)?;
    day(&mut app, calendar, 29);
    let bounds = app.bounds(save)?;
    click(&mut app, bounds, 0.5);
    let bounds = app.bounds(time)?;
    click(&mut app, bounds, 0.22);
    key(&mut app, Key::Up);
    key(&mut app, Key::Up);
    app.step(0.016)?;
    let bounds = app.color_part_bounds(color, 3)?;
    click(&mut app, bounds, 0.5);
    let bounds = app.bounds(date)?;
    click(&mut app, bounds, 0.5);
    for action in [Key::Right, Key::Enter] {
        key(&mut app, action);
        app.step(0.016)?;
    }
    app.date(
        calendar,
        Date {
            month: 1,
            day: 1,
            ..LEAP_DAY
        },
    )?
    .time(
        time,
        Time {
            hour: 18,
            ..Time::default()
        },
    )?
    .color_rgba(color, 0x12345678)?
    .date(date, INITIAL_DATE)?;
    app.step(0.016)?;
    assert!(seen.borrow().is_empty());
    assert_eq!(app.dispatch()?, 5);
    assert_eq!(app.dispatch()?, 0);
    drop(app);

    use InteractionNotificationV1::{ColorChange, DateChange, TimeChange};
    let notices = seen.borrow();
    let [DateChange(first, LEAP_DAY), TimeChange(second, clock), ColorChange(third, 0xff000080), DateChange(fourth, chosen)] =
        &notices[..]
    else {
        panic!("unexpected picker notices {notices:?}");
    };
    assert_eq!(
        *clock,
        Time {
            hour: 11,
            ..INITIAL_TIME
        }
    );
    assert_eq!(
        *chosen,
        Date {
            day: 28,
            ..LEAP_DAY
        }
    );
    assert_eq!(
        [first.node, second.node, third.node, fourth.node],
        [Some(calendar), Some(time), Some(color), Some(date)]
    );
    assert!(first.frame < second.frame && second.frame < third.frame && third.frame < fourth.frame);
    Ok(())
}

#[test]
fn clearing_preserves_ordinary_delivery_and_removal_releases_captures() -> Result<()> {
    let mut app = App::headless(640., 620.)?;
    let root = app.root(Kind::Column, "root")?;
    let group = app.child(root, Kind::Column, "group")?;
    let calendar = app
        .build_child(group, Kind::Calendar, "calendar")?
        .date(INITIAL_DATE)?
        .finish();
    let keep = Rc::new(());
    let reference = Rc::downgrade(&keep);
    app.on_date_change(calendar, move |_| {
        let _ = &keep;
        panic!("manual poll called a handler");
    })?;
    app.step(0.016)?;
    day(&mut app, calendar, 29);
    assert!(matches!(
        app.poll_interaction_notification_v1()?,
        Some(InteractionNotificationV1::DateChange(_, LEAP_DAY))
    ));
    assert_eq!(app.dispatch()?, 0);
    app.clear_date_change_handler(calendar)?;
    assert!(reference.upgrade().is_none());

    let ordinary = Rc::new(RefCell::new(Vec::new()));
    let out = ordinary.clone();
    app.on_change_event(calendar, move |event| {
        out.borrow_mut().push(event.text.clone())
    })?;
    day(&mut app, calendar, 28);
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(*ordinary.borrow(), ["2024-02-28"]);

    let keep = Rc::new(());
    let reference = Rc::downgrade(&keep);
    app.on_date_change(calendar, move |_| {
        let _ = &keep;
        panic!("disabled or removed Calendar delivered");
    })?;
    app.component_disabled(calendar, true)?;
    app.step(0.016)?;
    day(&mut app, calendar, 27);
    assert_eq!(app.dispatch()?, 0);
    app.component_disabled(calendar, false)?;
    app.step(0.016)?;
    day(&mut app, calendar, 27);
    app.remove(group)?;
    assert!(reference.upgrade().is_none());
    assert_eq!(app.dispatch()?, 0);
    assert!(app.on_date_change(calendar, |_| {}).is_err());
    Ok(())
}

#[test]
fn localized_time_uses_its_own_route_and_close_releases_default_handlers() -> Result<()> {
    let mut app = App::headless(640., 480.)?;
    let root = app.root(Kind::Column, "root")?;
    let clock = app.child(root, Kind::TimeField, "default")?;
    app.time(clock, INITIAL_TIME)?;
    let config = TimeFieldConfig {
        precision: TimePrecision::Second,
        ..TimeFieldConfig::english()
    };
    let localized = app.localized_time_field(root, "localized", INITIAL_TIME, &config)?;
    let seen = Rc::new(RefCell::new(Vec::new()));
    let out = seen.clone();
    app.on_time_value_change(clock, move |event| out.borrow_mut().push(event.value))?;
    let out = seen.clone();
    app.on_time_field_change(localized, move |event| out.borrow_mut().push(event.value))?;
    assert!(app.on_time_value_change(localized, |_| {}).is_err());
    assert!(app.configure_localized_time(clock, &config).is_err());
    app.step(0.016)?;
    let bounds = app.bounds(clock)?;
    click(&mut app, bounds, 0.22);
    key(&mut app, Key::Up);
    app.step(0.016)?;
    let bounds = app.bounds(localized)?;
    click(&mut app, bounds, 0.22);
    app.queue_text("12:34:56")?;
    app.step(0.016)?;
    assert_eq!(app.dispatch()?, 2);
    assert_eq!(
        *seen.borrow(),
        [
            Time {
                hour: 10,
                ..INITIAL_TIME
            },
            Time {
                hour: 12,
                minute: 34,
                second: 56
            },
        ]
    );

    let keep = Rc::new(());
    let reference = Rc::downgrade(&keep);
    app.on_time_value_change(clock, move |_| {
        let _ = &keep;
    })?;
    app.close()?;
    assert!(reference.upgrade().is_none());
    Ok(())
}

#[test]
fn older_provider_preserves_ordinary_picker_delivery() -> Result<()> {
    if std::env::var_os("CUI_EXPECT_OLD_PICKER_CALLBACKS").is_none() {
        return Ok(());
    }
    let mut app = App::headless(640., 620.)?;
    assert!(!app
        .interaction_notification_categories_v1()?
        .contains(&InteractionNotificationCategoryV1::DateChange));
    let root = app.root(Kind::Column, "root")?;
    let calendar = app
        .build_child(root, Kind::Calendar, "calendar")?
        .date(INITIAL_DATE)?
        .finish();
    let ordinary = Rc::new(RefCell::new(Vec::new()));
    let out = ordinary.clone();
    app.on_change_event(calendar, move |event| {
        out.borrow_mut().push(event.text.clone())
    })?;
    assert!(matches!(
        app.on_date_change(calendar, |_| panic!("unsupported handler")),
        Err(Error::PICKER_CALLBACKS_UNAVAILABLE)
    ));
    app.step(0.016)?;
    day(&mut app, calendar, 29);
    assert_eq!(app.dispatch()?, 1);
    assert_eq!(*ordinary.borrow(), ["2024-02-29"]);
    Ok(())
}
