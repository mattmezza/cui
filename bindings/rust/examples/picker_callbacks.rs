// A launch settings form that renders applied picker values in its summary.
use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(560., 680., "Launch settings", font)?,
        None => App::headless(560., 680.)?,
    };
    let available = app.interaction_notification_categories_v1()?;
    use InteractionNotificationCategoryV1::{ColorChange, DateChange, TimeChange};
    if ![DateChange, TimeChange, ColorChange]
        .iter()
        .all(|kind| available.contains(kind))
    {
        return Err(Error::PICKER_CALLBACKS_UNAVAILABLE);
    }

    let root = app
        .build_root(Kind::Column, "settings")?
        .gap_units(2.)?
        .finish();
    app.build_child(root, Kind::Label, "title")?
        .text("Launch settings")?;
    let date_value = Rc::new(Cell::new(None));
    let next = date_value.clone();
    let date = app
        .build_child(root, Kind::Calendar, "launch-date")?
        .date(Date {
            year: 2024,
            month: 2,
            day: 27,
        })?
        .on_date_change(move |event| next.set(Some(event.value)))?
        .finish();
    let date_label = app
        .build_child(root, Kind::Label, "date")?
        .text("Date: 2024-02-27")?
        .finish();

    let time_value = Rc::new(Cell::new(None));
    let next = time_value.clone();
    let time = app
        .build_child(root, Kind::TimeField, "opens-at")?
        .time(Time {
            hour: 9,
            minute: 45,
            second: 30,
        })?
        .on_time_value_change(move |event| next.set(Some(event.value)))?
        .finish();
    let time_label = app
        .build_child(root, Kind::Label, "time")?
        .text("Opens at: 09:45:30")?
        .finish();

    let color_value = Rc::new(Cell::new(None));
    let next = color_value.clone();
    let color = app
        .build_child(root, Kind::ColorPicker, "accent")?
        .color_rgba(0xff0000ff)?
        .on_color_change(move |event| next.set(Some(event.value)))?
        .finish();
    let color_label = app
        .build_child(root, Kind::Label, "color")?
        .text("Accent: #FF0000FF")?
        .finish();

    let update_summary = |app: &mut App| -> Result<()> {
        if let Some(Date { year, month, day }) = date_value.take() {
            app.text(date_label, &format!("Date: {year:04}-{month:02}-{day:02}"))?;
        }
        if let Some(Time {
            hour,
            minute,
            second,
        }) = time_value.take()
        {
            app.text(
                time_label,
                &format!("Opens at: {hour:02}:{minute:02}:{second:02}"),
            )?;
        }
        if let Some(rgba) = color_value.take() {
            app.text(color_label, &format!("Accent: #{rgba:08X}"))?;
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(update_summary);
    }
    app.step(0.016)?;
    let bounds = app.calendar_day_bounds(
        date,
        Date {
            year: 2024,
            month: 2,
            day: 29,
        },
    )?;
    click(&mut app, bounds, 0.5)?;
    let bounds = app.bounds(time)?;
    click(&mut app, bounds, 0.22)?;
    app.key(true, Key::Up, 0, false)?;
    app.key(false, Key::Up, 0, false)?;
    app.step(0.016)?;
    let bounds = app.color_part_bounds(color, 3)?;
    click(&mut app, bounds, 0.5)?;
    assert_eq!(app.dispatch()?, 3);
    update_summary(&mut app)?;
    assert_eq!(app.editable_text(date_label)?, "Date: 2024-02-29");
    assert_eq!(app.editable_text(time_label)?, "Opens at: 10:45:30");
    assert_eq!(app.editable_text(color_label)?, "Accent: #FF000080");
    println!("Launch settings updated");
    Ok(())
}

fn click(app: &mut App, bounds: Rect, fraction: f32) -> Result<()> {
    let x = bounds.x + bounds.width * fraction;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.step(0.016)
}
