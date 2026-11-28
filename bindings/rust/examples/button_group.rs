//! Change the reporting range with a retained single-selection ButtonGroup.
use cui_builders::{
    App, BoxShadow, ButtonFocusMode, ButtonGroupMode, ButtonGroupOrientation, ButtonPaint,
    ButtonPaintPhase, Error, Kind, Phase, Result, ShadowKind, WindowOptions,
};
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let args = std::env::args().skip(1).collect::<Vec<_>>();
    let font = args.iter().position(|arg| arg == "--font").map(|index| {
        args.get(index + 1)
            .expect("--font requires a path")
            .as_str()
    });
    let smoke = args.iter().any(|arg| arg == "--smoke");
    if smoke {
        assert!(
            font.is_some() && std::env::var("CUI_TEST_VIRTUAL_DISPLAY").as_deref() == Ok("1"),
            "--smoke requires a font and the private display from scripts/test_local.py"
        );
    }
    let mut app = if let Some(font) = font {
        App::sdl_with_window_options(
            520.,
            260.,
            "Reporting range",
            font,
            WindowOptions {
                initially_hidden: smoke,
            },
        )?
    } else {
        App::headless(520., 260.)?
    };
    if !app.supports_button_group_selection() {
        return Err(Error::BUTTON_GROUP_SELECTION_UNAVAILABLE);
    }
    let report = app
        .build_root(Kind::Column, "report")?
        .gap_units(3.)?
        .finish();
    app.build_child(report, Kind::Label, "heading")?
        .text("Reporting range")?
        .finish();
    let range = app
        .build_button_group(Some(report), "range")?
        .button_group_layout(
            ButtonGroupOrientation::Horizontal,
            ButtonFocusMode::OuterRing,
        )?
        .finish();
    let day = app
        .build_child(range, Kind::Button, "day")?
        .text("Day")?
        .finish();
    let week = app
        .build_child(range, Kind::Button, "week")?
        .text("Week")?
        .finish();
    if app.supports_button_paint() {
        let inset = [BoxShadow::css(
            0.,
            1.,
            2.,
            0.,
            0x00000066,
            ShadowKind::Inset,
        )?];
        for segment in [day, week] {
            app.button_paint(
                segment,
                ButtonPaintPhase::Hover,
                Some(ButtonPaint {
                    background_rgba: Some(0x20658aff),
                    foreground_rgba: Some(0xffffffff),
                    ..Default::default()
                }),
            )?;
            app.button_paint(
                segment,
                ButtonPaintPhase::Selected,
                Some(ButtonPaint {
                    background_rgba: Some(0x154467ff),
                    foreground_rgba: Some(0xffffffff),
                    shadows: Some(&inset),
                    ..Default::default()
                }),
            )?;
        }
    }
    let status = app
        .build_child(report, Kind::Label, "status")?
        .text("Showing the last day.")?
        .finish();
    app.set_button_group_selection(range, ButtonGroupMode::Single, &[day])?;

    let update = Rc::new(Cell::new(None));
    let pending = update.clone();
    app.on_button_group_change(range, move |change| {
        if let Some(selected) = change.selected.first().and_then(|item| item.node) {
            pending.set(Some(selected));
        }
    })?;
    let apply = |app: &mut App| {
        if let Some(selected) = update.take() {
            let summary = if selected == week {
                "Showing the last week."
            } else {
                "Showing the last day."
            };
            app.text(status, summary)?;
        }
        Ok(())
    };

    if font.is_some() && !smoke {
        return app.run_with(apply);
    }

    app.step(0.016)?;
    let b = app.bounds(week)?;
    let (x, y) = (b.x + b.width / 2.0, b.y + b.height / 2.0);
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    assert_eq!(app.frame(0.016)?, 1);
    apply(&mut app)?;
    assert_eq!(app.button_group_selection(range)?.selected, [week]);
    let summary = app.editable_text(status)?;
    assert_eq!(summary, "Showing the last week.");
    println!("{summary}");
    Ok(())
}
