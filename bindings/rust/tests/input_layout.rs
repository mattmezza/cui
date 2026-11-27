use cui_builders::{App, DesignSize, Error, InputLayout, InputTextAlign, Kind, Node, Phase};
use std::{cell::RefCell, rc::Rc};

fn focus(app: &mut App, node: Node) {
    let bounds = app.bounds(node).unwrap();
    let x = bounds.x + bounds.width / 2.;
    let y = bounds.y + bounds.height / 2.;
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, x, y).unwrap();
    }
    assert_eq!(app.frame(0.016).unwrap(), 0);
}

#[test]
fn input_layout_preserves_text_and_edit_dispatch() {
    let mut app = App::headless(640., 400.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let supported = app.supports_input_layout();
    assert_eq!(
        supported,
        std::env::var("CUI_EXPECT_LEGACY_INPUT").as_deref() != Ok("1")
    );
    let layout = InputLayout {
        width: 180.,
        design_size: DesignSize::Xs,
        text_align: InputTextAlign::Center,
        readonly: true,
        ..InputLayout::default()
    };
    let builder = app.build_child(root, Kind::Input, "city").unwrap();
    let city = if supported {
        builder
            .placeholder("Enter a city")
            .unwrap()
            .input_layout(Some(layout))
            .unwrap()
            .finish()
    } else {
        builder.finish()
    };
    let edits = Rc::new(RefCell::new(Vec::new()));
    let observed = edits.clone();
    app.on_change_event(city, move |event| {
        observed.borrow_mut().push((event.node, event.text.clone()));
    })
    .unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    focus(&mut app, city);
    if !supported {
        assert_eq!(
            app.input_layout(city, Some(layout)).err(),
            Some(Error::INPUT_LAYOUT_UNAVAILABLE)
        );
        assert_eq!(
            app.set_input_placeholder(city, "Unsupported").err(),
            Some(Error::INPUT_LAYOUT_UNAVAILABLE)
        );
        app.queue_text("Legacy").unwrap();
        assert_eq!(app.frame(0.016).unwrap(), 1);
        assert_eq!(app.editable_text(city).unwrap(), "Legacy");
        assert_eq!(&*edits.borrow(), &[(city, "Legacy".into())]);
        return;
    }

    let bounds = app.bounds(city).unwrap();
    assert_eq!((bounds.width, bounds.height), (180., 20.));
    app.queue_text("ignored").unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    assert!(app.editable_text(city).unwrap().is_empty());
    assert!(edits.borrow().is_empty());
    let invalid = InputLayout {
        height: f32::NAN,
        ..layout
    };
    assert_eq!(app.input_layout(city, Some(invalid)).err(), Some(Error(3)));
    assert_eq!(app.input_layout(root, Some(layout)).err(), Some(Error(8)));
    for invalid in ["bad\0hint".into(), "é".repeat(2049)] {
        assert_eq!(
            app.set_input_placeholder(city, &invalid).err(),
            Some(Error(3))
        );
    }
    assert_eq!(app.frame(0.016).unwrap(), 0);
    let preserved = app.bounds(city).unwrap();
    assert_eq!((preserved.width, preserved.height), (180., 20.));

    app.input_layout(
        city,
        Some(InputLayout {
            width: -1.,
            height: 56.,
            design_size: DesignSize::Xl,
            text_align: InputTextAlign::End,
            readonly: false,
        }),
    )
    .unwrap();
    app.queue_text("Z").unwrap();
    app.queue_text("ürich").unwrap();
    app.step(0.016).unwrap();
    assert!(edits.borrow().is_empty());
    let grown = app.bounds(city).unwrap();
    assert_eq!((grown.width, grown.height), (608., 56.));
    app.input_layout(city, None).unwrap();
    app.step(0.016).unwrap();
    let defaults = app.bounds(city).unwrap();
    assert_eq!((defaults.width, defaults.height), (280., 32.));
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(&*edits.borrow(), &[(city, "Zürich".into())]);
    assert_eq!(app.editable_text(city).unwrap(), "Zürich");
    app.set_input_placeholder(city, "").unwrap();
    app.remove(city).unwrap();
    assert_eq!(app.input_layout(city, Some(layout)).err(), Some(Error(4)));
}
