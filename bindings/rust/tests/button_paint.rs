use cui_builders::{
    App, BoxShadow, ButtonGroupMode, ButtonPaint, ButtonPaintPhase as PaintPhase, DialogAction,
    DialogOptions, DialogSlot, Error, Kind, Node, Phase, ShadowKind,
};
use std::{cell::RefCell, rc::Rc};

fn click(app: &mut App, node: Node) {
    let rect = app.bounds(node).unwrap();
    let x = rect.x + rect.width / 2.;
    let y = rect.y + rect.height / 2.;
    app.pointer(Phase::Down, x, y).unwrap();
    app.pointer(Phase::Up, x, y).unwrap();
}

#[test]
fn copied_button_paint_and_older_provider_behavior() {
    let mut app = App::headless(640., 480.).unwrap();
    let supported = app.supports_button_paint();
    assert_eq!(
        supported,
        std::env::var("CUI_EXPECT_BUTTON_PAINT").as_deref() != Ok("0")
    );
    if supported {
        exercise_paint(&mut app);
    } else {
        exercise_legacy(&mut app);
    }
}

fn exercise_legacy(app: &mut App) {
    let root = app.root(Kind::Column, "root").unwrap();
    let save = app.child(root, Kind::Button, "save").unwrap();
    app.text(save, "Save").unwrap();
    assert_eq!(
        app.button_paint(
            save,
            PaintPhase::Hover,
            Some(ButtonPaint {
                shadows: Some(&[]),
                ..Default::default()
            }),
        )
        .err(),
        Some(Error::BUTTON_PAINT_UNAVAILABLE)
    );
    app.button_paint(save, PaintPhase::Hover, Some(ButtonPaint::default()))
        .unwrap()
        .button_paint(save, PaintPhase::Hover, None)
        .unwrap();
    let hits = Rc::new(std::cell::Cell::new(0));
    let capture = hits.clone();
    app.on_click(save, move || capture.set(capture.get() + 1))
        .unwrap();
    app.step(0.).unwrap();
    click(app, save);
    app.step(0.).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(hits.get(), 1);
    app.remove(save).unwrap();
    assert_eq!(
        app.button_paint(save, PaintPhase::Hover, None).err(),
        Some(Error(4))
    );
}

fn exercise_paint(app: &mut App) {
    let root = app.root(Kind::Column, "root").unwrap();
    let group = app.build_button_group(Some(root), "view").unwrap().finish();
    let list = app.child(group, Kind::Button, "list").unwrap();
    app.text(list, "List").unwrap();
    let paint = ButtonPaint {
        background_rgba: Some(0x154467ff),
        foreground_rgba: Some(0xffffffff),
        ..Default::default()
    };
    let grid = {
        let layers = [BoxShadow::css(0., 1., 2., 0., 0x00000066, ShadowKind::Inset).unwrap()];
        app.build_child(group, Kind::Button, "grid")
            .unwrap()
            .text("Grid")
            .unwrap()
            .button_paint(
                PaintPhase::Selected,
                Some(ButtonPaint {
                    shadows: Some(&layers),
                    ..paint
                }),
            )
            .unwrap()
            .finish()
    };
    app.set_button_group_selection(group, ButtonGroupMode::Single, &[list])
        .unwrap();
    let save = app.child(root, Kind::Button, "save").unwrap();
    app.text(save, "Save")
        .unwrap()
        .button_paint(save, PaintPhase::Disabled, Some(paint))
        .unwrap();
    assert_eq!(
        app.button_paint(root, PaintPhase::Active, None).err(),
        Some(Error(8))
    );
    for rejected in [
        ButtonPaint {
            opacity: Some(f64::NAN),
            ..paint
        },
        ButtonPaint {
            radius: Some(-1.),
            ..paint
        },
        ButtonPaint {
            shadows: Some(&[BoxShadow {
                offset_x: 0.,
                offset_y: 0.,
                sigma: -1.,
                spread: 0.,
                kind: ShadowKind::Drop,
                rgba: 0,
            }]),
            ..paint
        },
    ] {
        assert_eq!(
            app.button_paint(grid, PaintPhase::Selected, Some(rejected))
                .err(),
            Some(Error(3))
        );
    }

    let dialog = app.child(root, Kind::Dialog, "confirm").unwrap();
    app.text(dialog, "Publish report?")
        .unwrap()
        .dialog_options(
            dialog,
            Some(DialogOptions {
                centered: true,
                ..Default::default()
            }),
        )
        .unwrap();
    let footer = app
        .create_dialog_slot(dialog, DialogSlot::Footer, "footer")
        .unwrap();
    let publish = app
        .build_child(footer, Kind::Button, "publish")
        .unwrap()
        .text("Publish")
        .unwrap()
        .dialog_action(DialogAction::Confirm)
        .unwrap()
        .button_paint(PaintPhase::Focus, Some(paint))
        .unwrap()
        .finish();
    let notice = app.child(root, Kind::Notification, "notice").unwrap();
    app.text(notice, "Saved").unwrap();
    let undo = app
        .build_notification_action(notice, "undo", "Undo")
        .unwrap()
        .button_paint(PaintPhase::Hover, Some(paint))
        .unwrap()
        .finish();
    let order = Rc::new(RefCell::new(Vec::new()));
    for node in [grid, undo] {
        let order = order.clone();
        app.on_click(node, move || order.borrow_mut().push(node))
            .unwrap();
    }
    let capture = order.clone();
    app.on_button_group_change(group, move |_| capture.borrow_mut().push(group))
        .unwrap();

    app.step(0.).unwrap();
    let before = app.bounds(grid).unwrap();
    app.button_paint(
        grid,
        PaintPhase::Active,
        Some(ButtonPaint {
            shadows: Some(&[]),
            ..Default::default()
        }),
    )
    .unwrap();
    app.step(0.).unwrap();
    let after = app.bounds(grid).unwrap();
    assert_eq!(
        [before.x, before.y, before.width, before.height],
        [after.x, after.y, after.width, after.height]
    );
    assert_eq!(app.dispatch().unwrap(), 0);
    click(app, grid);
    app.step(0.).unwrap();
    assert_eq!(app.button_group_selection(group).unwrap().selected, [grid]);
    assert_eq!(app.dispatch().unwrap(), 2);
    assert_eq!(*order.borrow(), [grid, group]);

    app.button_paint(grid, PaintPhase::Selected, None).unwrap();
    app.open(dialog, true).unwrap();
    app.step(0.016).unwrap();
    click(app, publish);
    app.step(0.016).unwrap();
    assert!(!app.is_open(dialog).unwrap());
    app.dispatch().unwrap();
    app.open(notice, true).unwrap();
    app.step(0.016).unwrap();
    click(app, undo);
    app.step(0.016).unwrap();
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(*order.borrow(), [grid, group, undo]);
    assert!(app.is_open(notice).unwrap());
    app.remove(notice).unwrap();
    assert_eq!(
        app.button_paint(undo, PaintPhase::Hover, None).err(),
        Some(Error(4))
    );
}
