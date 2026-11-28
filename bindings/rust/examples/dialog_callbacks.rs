//! A Reports workspace that applies the outcome of a retained Dialog to its UI.
use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(560., 360., "Reports", font)?,
        None => App::headless(560., 360.)?,
    };
    let root = app
        .build_root(Kind::Column, "reports")?
        .gap_units(3.)?
        .finish();
    app.build_child(root, Kind::Label, "heading")?
        .text("Reports workspace")?;
    let status = app
        .build_child(root, Kind::Label, "status")?
        .text("Quarterly report · Draft")?
        .finish();

    let report_result = Rc::new(Cell::new(None));
    let completed = report_result.clone();
    let review = app
        .build_child(root, Kind::Dialog, "publish")?
        .text("Publish quarterly report?")?
        .detail_text("The report will be visible to your team.")?
        .dialog_options(Some(DialogOptions {
            centered: true,
            ..Default::default()
        }))?
        .on_close_notification(move |event| completed.set(Some(event.result)))?
        .finish();
    let actions = app.create_dialog_slot(review, DialogSlot::Footer, "actions")?;
    app.build_child(actions, Kind::Button, "cancel")?
        .text("Keep draft")?
        .dialog_action(DialogAction::Cancel)?;
    let frame = Rc::new(Cell::new(None));
    let published_in = frame.clone();
    let publish = app
        .build_child(actions, Kind::Button, "publish-now")?
        .text("Publish")?
        .dialog_action(DialogAction::Confirm)?
        .on_dialog_action(move |event| published_in.set(Some(event.metadata.frame)))?
        .finish();

    let open_requested = Rc::new(Cell::new(false));
    let request = open_requested.clone();
    let opener = app
        .build_child(root, Kind::Button, "review")?
        .text("Review and publish")?
        .on_click(move || request.set(true))?
        .finish();
    let apply_ui = |app: &mut App| -> Result<()> {
        if open_requested.replace(false) {
            app.open(review, true)?;
        }
        if let Some(result) = report_result.take() {
            app.text(
                status,
                match result {
                    SurfaceResultV1::Accepted => "Quarterly report · Published",
                    SurfaceResultV1::Cancelled => "Quarterly report · Draft kept",
                    SurfaceResultV1::Closed => "Quarterly report · Review closed",
                },
            )?;
        }
        Ok(())
    };
    if font.is_some() {
        return app.run_with(apply_ui);
    }

    app.step(0.016)?;
    click(&mut app, opener)?;
    apply_ui(&mut app)?;
    app.step(0.016)?;
    click(&mut app, publish)?;
    apply_ui(&mut app)?;
    let text = app.editable_text(status)?;
    assert_eq!(text, "Quarterly report · Published");
    println!(
        "Publish selected in frame {}",
        frame.get().expect("named action")
    );
    println!("{text}");
    Ok(())
}

fn click(app: &mut App, target: Node) -> Result<()> {
    let rect = app.bounds(target)?;
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, rect.x + rect.width / 2., rect.y + rect.height / 2.)?;
    }
    app.frame(0.016)?;
    Ok(())
}
