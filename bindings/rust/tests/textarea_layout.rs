use cui_builders::{App, Error, Key, Kind, Node, Phase, TextareaLayout};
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
fn textarea_layout_preserves_text_and_edit_dispatch() {
    let mut app = App::headless(640., 400.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let supported = app.supports_textarea_layout();
    assert_eq!(
        supported,
        std::env::var("CUI_EXPECT_LEGACY_TEXTAREA").as_deref() != Ok("1")
    );
    let options = TextareaLayout {
        width: 90.,
        max_rows: 5,
        auto_grow: true,
        readonly: true,
        ..TextareaLayout::default()
    };
    let notes = app.build_child(root, Kind::Textarea, "notes").unwrap();
    if !supported {
        let notes = notes.finish();
        assert_eq!(
            app.textarea_layout(notes, Some(options)).err(),
            Some(Error::TEXTAREA_LAYOUT_UNAVAILABLE)
        );
        let edits = Rc::new(RefCell::new(Vec::new()));
        let captured = edits.clone();
        app.on_change_event(notes, move |event| {
            captured.borrow_mut().push(event.text.clone());
        })
        .unwrap();
        assert_eq!(app.frame(0.016).unwrap(), 0);
        focus(&mut app, notes);
        app.queue_text("Legacy").unwrap();
        assert_eq!(app.frame(0.016).unwrap(), 1);
        assert_eq!(app.editable_text(notes).unwrap(), "Legacy");
        assert_eq!(&*edits.borrow(), &["Legacy"]);
        return;
    }

    let original = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    let notes = notes
        .text(original)
        .unwrap()
        .detail_text("Write a note")
        .unwrap()
        .textarea_layout(Some(options))
        .unwrap()
        .finish();
    let next = app.child(root, Kind::Input, "next").unwrap();
    let changes = Rc::new(RefCell::new(Vec::new()));
    for node in [notes, next] {
        let changes = changes.clone();
        app.on_change_event(node, move |event| {
            changes.borrow_mut().push((event.node, event.text.clone()));
        })
        .unwrap();
    }
    assert_eq!(app.frame(0.016).unwrap(), 0);
    let wrapped = app.bounds(notes).unwrap();
    assert_eq!(wrapped.width, 90.);
    focus(&mut app, notes);
    app.queue_text("ignored").unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    assert_eq!(app.editable_text(notes).unwrap(), original);

    let invalid = TextareaLayout {
        height: f32::NAN,
        ..options
    };
    assert_eq!(
        app.textarea_layout(notes, Some(invalid)).err(),
        Some(Error(3))
    );
    assert_eq!(
        app.textarea_layout(next, Some(options)).err(),
        Some(Error(8))
    );
    assert_eq!(app.frame(0.016).unwrap(), 0);
    let after_error = app.bounds(notes).unwrap();
    assert_eq!(
        (after_error.width, after_error.height),
        (wrapped.width, wrapped.height)
    );

    app.textarea_layout(
        notes,
        Some(TextareaLayout {
            no_wrap: true,
            no_indent: true,
            readonly: false,
            ..options
        }),
    )
    .unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    assert!(app.bounds(notes).unwrap().height < wrapped.height);
    app.queue_text("é").unwrap();
    app.step(0.016).unwrap();
    assert!(changes.borrow().is_empty());
    assert_eq!(app.dispatch().unwrap(), 1);
    assert_eq!(changes.borrow()[0].0, notes);
    assert!(changes.borrow()[0].1.contains('é'));
    app.key(true, Key::Tab, 0, false).unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    app.queue_text("Next").unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 1);
    assert_eq!(changes.borrow()[1], (next, "Next".into()));

    app.textarea_layout(
        notes,
        Some(TextareaLayout {
            width: -1.,
            height: 105.,
            ..TextareaLayout::default()
        }),
    )
    .unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    let grown = app.bounds(notes).unwrap();
    assert_eq!((grown.width, grown.height), (608., 105.));
    app.textarea_layout(notes, None)
        .unwrap()
        .detail_text(notes, "")
        .unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    assert_eq!(app.bounds(notes).unwrap().width, 280.);
    assert_eq!(app.editable_text(notes).unwrap(), changes.borrow()[0].1);
    app.remove(notes).unwrap();
    assert_eq!(
        app.textarea_layout(notes, Some(options)).err(),
        Some(Error(4))
    );
}
