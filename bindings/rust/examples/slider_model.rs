//! Controlled selection. Pass --font FONT.ttf to open a native SDL window.
use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn value_text(value: SliderValue) -> String {
    match value {
        SliderValue::Single { end } => end.to_string(),
        SliderValue::Range { start, end } => format!("{start}–{end}"),
    }
}

fn policy_text(accepting: bool) -> &'static str {
    if accepting {
        "Policy: accept proposals"
    } else {
        "Policy: reject proposals"
    }
}

fn main() -> Result<()> {
    let args = std::env::args().collect::<Vec<_>>();
    let single = args.iter().any(|s| s == "--single");
    let vertical = args.iter().any(|s| s == "--vertical");
    let accepting = Rc::new(Cell::new(!args.iter().any(|s| s == "--reject")));
    let owner = Rc::new(Cell::new(if single {
        SliderValue::Single { end: 60. }
    } else {
        SliderValue::Range {
            start: 20.,
            end: 60.,
        }
    }));
    let font = args
        .iter()
        .position(|arg| arg == "--font")
        .map(|index| args.get(index + 1).ok_or(Error(2)))
        .transpose()?;
    let mut app = match font {
        Some(font) => App::sdl(480., 400., "Controlled Rust selection", font)?,
        None => App::headless(480., 400.)?,
    };
    app.enable_slider_requests(64)?;
    let root = app.root(Kind::Column, "root")?;
    app.gap_units(root, 3.)?;
    let heading = app.child(root, Kind::Label, "heading")?;
    app.text(heading, "Controlled Rust selection")?;
    let row = app.child(root, Kind::Row, "row")?;
    let nested = app.child(row, Kind::Column, "nested")?;
    let config = SliderConfig {
        source_generation: 0xfedcba9876543210,
        orientation: if vertical {
            SliderOrientation::Vertical
        } else {
            SliderOrientation::Horizontal
        },
        ..Default::default()
    };
    let slider = app.slider_model(nested, "selection", config, owner.get())?;
    let toggle = app.child(root, Kind::Button, "policy")?;
    app.text(toggle, "Toggle acceptance")?;
    let policy_label = app.child(root, Kind::Label, "policy-status")?;
    app.text(policy_label, policy_text(accepting.get()))?;
    let status = app.child(root, Kind::Label, "status")?;
    app.text(status, &format!("Confirmed: {}", value_text(owner.get())))?;
    let policy = accepting.clone();
    app.on_click(toggle, move || policy.set(!policy.get()))?;
    let confirmed = owner.clone();
    let policy = accepting.clone();
    let updates = Rc::new(Cell::new(0));
    let count = updates.clone();
    app.on_slider_request(slider, move |ctx, request| {
        if request.phase == SliderPhase::Update {
            count.set(count.get() + 1);
            if policy.get() {
                ctx.accept(&request.receipt, request.requested)?;
                confirmed.set(request.requested);
            }
            return ctx.text(
                status,
                &format!(
                    "Proposed: {} | confirmed: {}",
                    value_text(request.requested),
                    value_text(confirmed.get())
                ),
            );
        }
        Ok(())
    })?;
    if font.is_some() {
        let mut previous_policy = accepting.get();
        return app.run_with(|app| {
            let policy = accepting.get();
            if policy != previous_policy {
                app.text(policy_label, policy_text(policy))?;
                previous_policy = policy;
            }
            Ok(())
        });
    }
    app.step(0.016)?;
    let b = app
        .slider_part_bounds(slider, SliderPart::EndThumb)?
        .ok_or(Error(8))?;
    app.pointer(Phase::Down, b.x + b.width / 2., b.y + b.height / 2.)?;
    app.pointer(Phase::Up, b.x + b.width / 2., b.y + b.height / 2.)?;
    app.frame(0.016)?;
    let before = owner.get();
    let previous_updates = updates.get();
    app.key(true, if vertical { Key::Up } else { Key::Right }, 0, false)?;
    app.frame(0.016)?;
    assert_eq!(updates.get(), previous_updates + 1);
    assert_eq!(app.slider_value(slider)?, owner.get());
    if accepting.get() {
        assert_ne!(owner.get(), before)
    } else {
        assert_eq!(owner.get(), before)
    }
    println!("PASS Rust-authored controlled UI: {:?}", owner.get());
    Ok(())
}
