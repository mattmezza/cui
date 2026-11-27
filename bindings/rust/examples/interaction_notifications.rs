//! Build a report toolbar and read commands, selection and schedule changes.
use cui_builders::*;

fn main() -> Result<()> {
    let mut app = App::headless(600., 540.)?;
    let categories = app.interaction_notification_categories_v1()?;
    assert!(categories.contains(&InteractionNotificationCategoryV1::MenuCommand));
    assert!(categories.contains(&InteractionNotificationCategoryV1::ButtonGroupChange));
    assert!(categories.contains(&InteractionNotificationCategoryV1::DateChange));

    let root = app
        .build_root(Kind::Column, "reports")?
        .gap_px(12.)?
        .finish();
    let export = app
        .build_child(root, Kind::Menu, "export")?
        .text("Export")?
        .finish();
    let csv = app
        .build_child(export, Kind::Item, "csv")?
        .text("CSV")?
        .finish();
    app.select(export, csv)?;
    let layout = app.build_button_group(Some(root), "layout")?.finish();
    let grid = app
        .build_child(layout, Kind::Button, "grid")?
        .text("Grid")?
        .finish();
    app.set_button_group_selection(layout, ButtonGroupMode::Multiple, &[])?;
    let calendar = app.child(root, Kind::Calendar, "schedule")?;
    let february = |day| Date {
        year: 2024,
        month: 2,
        day,
    };
    app.date(calendar, february(27))?;
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("Ready to export")?
        .finish();
    app.step(0.016)?;

    let click = |app: &mut App, bounds: Rect| -> Result<()> {
        let (x, y) = (bounds.x + bounds.width / 2., bounds.y + bounds.height / 2.);
        app.pointer(Phase::Down, x, y)?;
        app.pointer(Phase::Up, x, y)?;
        app.step(0.016)
    };
    for node in [export, csv, grid] {
        let bounds = app.bounds(node)?;
        click(&mut app, bounds)?;
    }
    let bounds = app.calendar_day_bounds(calendar, february(29))?;
    click(&mut app, bounds)?;
    while let Some(event) = app.poll_interaction_notification_v1()? {
        match event {
            InteractionNotificationV1::MenuCommand(event) if event.command_node == Some(csv) => {
                println!("Export CSV");
                app.text(status, "CSV export requested")?;
            }
            InteractionNotificationV1::ButtonGroupChange(event)
                if event.metadata.node == Some(layout) =>
            {
                println!(
                    "Grid selected: {}",
                    event.selected.iter().any(|entry| entry.node == Some(grid))
                );
            }
            InteractionNotificationV1::DateChange(metadata, date)
                if metadata.node == Some(calendar) =>
            {
                let message = format!(
                    "Run date: {:04}-{:02}-{:02}",
                    date.year, date.month, date.day
                );
                println!("{message}");
                app.text(status, &message)?;
            }
            _ => {}
        }
    }
    app.step(0.016)?;
    Ok(())
}
