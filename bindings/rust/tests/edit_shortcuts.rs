use cui_builders::{App, EditKeyChord, EditShortcutKey as EditKey, Error, Key, Kind, Node, Phase};
use std::{cell::RefCell, rc::Rc};

const CTRL: u32 = 2;
const SHIFT: u32 = 1;
const SELECT_ALL: EditKeyChord = EditKeyChord {
    key: EditKey::A,
    modifiers: CTRL,
};

fn focus(app: &mut App, field: Node) {
    let bounds = app.bounds(field).unwrap();
    for phase in [Phase::Down, Phase::Up] {
        app.pointer(phase, bounds.x + 12., bounds.y + 12.).unwrap();
    }
    assert_eq!(app.frame(0.016).unwrap(), 0);
}

#[test]
fn retained_edit_shortcuts() {
    let mut app = App::headless(640., 480.).unwrap();
    let root = app.root(Kind::Column, "root").unwrap();
    let supported = app.supports_edit_shortcuts();
    assert_eq!(
        supported,
        std::env::var("CUI_EXPECT_LEGACY_EDIT_SHORTCUTS").as_deref() != Ok("1")
    );
    if !supported {
        let field = app.child(root, Kind::Input, "field").unwrap();
        assert_eq!(
            app.suppress_edit_keys(field, &[SELECT_ALL]).err(),
            Some(Error::EDIT_SHORTCUTS_UNAVAILABLE)
        );
        assert_eq!(
            app.edit_key(true, EditKey::End, 0, false),
            Err(Error::EDIT_SHORTCUTS_UNAVAILABLE)
        );
        app.frame(0.016).unwrap();
        focus(&mut app, field);
        app.queue_text("Legacy").unwrap();
        app.key(true, Key::Left, 0, false).unwrap();
        app.queue_text("!").unwrap();
        app.frame(0.016).unwrap();
        assert_eq!(app.editable_text(field).unwrap(), "Legac!y");
        return;
    }

    for kind in [Kind::Input, Kind::Textarea, Kind::Editor, Kind::InputGroup] {
        let mut app = App::headless(640., 480.).unwrap();
        let root = app.root(Kind::Column, "root").unwrap();
        let mut chords = [
            SELECT_ALL,
            EditKeyChord {
                key: EditKey::Left,
                modifiers: CTRL,
            },
        ];
        let field = app
            .build_child(root, kind, "field")
            .unwrap()
            .text("Release notes")
            .unwrap()
            .suppress_edit_keys(&chords)
            .unwrap()
            .finish();
        chords[0].key = EditKey::End;

        let ordinary = app.child(root, Kind::Input, "ordinary").unwrap();
        app.text(ordinary, "Ordinary").unwrap();
        let edits = Rc::new(RefCell::new(Vec::new()));
        let observed = Rc::clone(&edits);
        app.on_change_event(field, move |event| {
            observed.borrow_mut().push((event.node, event.text.clone()));
        })
        .unwrap();
        app.frame(0.016).unwrap();
        focus(&mut app, field);

        assert_eq!(
            app.suppress_edit_keys(
                field,
                &[EditKeyChord {
                    key: EditKey::A,
                    modifiers: 0,
                }]
            )
            .err(),
            Some(Error(3))
        );
        assert_eq!(
            app.suppress_edit_keys(field, &[SELECT_ALL; 33]).err(),
            Some(Error(3))
        );
        app.edit_key(true, EditKey::End, 0, false).unwrap();
        app.edit_key(true, EditKey::Left, CTRL, true).unwrap();
        app.edit_key(true, EditKey::A, CTRL, true).unwrap();
        app.queue_text(" updated").unwrap();
        assert_eq!(app.frame(0.016).unwrap(), 1);
        assert_eq!(app.editable_text(field).unwrap(), "Release notes updated");
        assert_eq!(&*edits.borrow(), &[(field, "Release notes updated".into())]);

        focus(&mut app, ordinary);
        app.edit_key(true, EditKey::A, CTRL, false).unwrap();
        app.queue_text("default").unwrap();
        app.frame(0.016).unwrap();
        assert_eq!(app.editable_text(ordinary).unwrap(), "default");

        focus(&mut app, field);
        app.edit_key(true, EditKey::A, CTRL | SHIFT, false).unwrap();
        app.queue_text("exact").unwrap();
        app.frame(0.016).unwrap();
        assert_eq!(app.editable_text(field).unwrap(), "exact");

        app.suppress_edit_keys(field, &[]).unwrap();
        app.edit_key(true, EditKey::A, CTRL, false).unwrap();
        app.queue_text("restored").unwrap();
        app.frame(0.016).unwrap();
        assert_eq!(app.editable_text(field).unwrap(), "restored");
        app.remove(field).unwrap();
        assert_eq!(
            app.suppress_edit_keys(field, &[SELECT_ALL]).err(),
            Some(Error(4))
        );
    }

    assert_eq!(
        app.suppress_edit_keys(root, &[SELECT_ALL]).err(),
        Some(Error(8))
    );
    let other_root = App::headless(300., 240.)
        .unwrap()
        .root(Kind::Column, "other")
        .unwrap();
    assert_eq!(
        app.suppress_edit_keys(other_root, &[SELECT_ALL]).err(),
        Some(Error(3))
    );
    let settings = app.child(root, Kind::Settings, "settings").unwrap();
    let page = app.child(settings, Kind::Item, "page").unwrap();
    let group = app.child(page, Kind::Item, "group").unwrap();
    let settings_field = app.child(group, Kind::Input, "name").unwrap();
    assert_eq!(
        app.suppress_edit_keys(settings_field, &[SELECT_ALL]).err(),
        Some(Error(8))
    );
    app.remove(settings).unwrap();

    let number = app.child(root, Kind::NumberInput, "quantity").unwrap();
    app.value(number, 12.).unwrap();
    app.suppress_edit_keys(
        number,
        &[EditKeyChord {
            key: EditKey::Up,
            modifiers: 0,
        }],
    )
    .unwrap();
    app.frame(0.016).unwrap();
    focus(&mut app, number);
    app.edit_key(true, EditKey::Up, 0, false).unwrap();
    assert_eq!(app.frame(0.016).unwrap(), 0);
    assert_eq!(app.current_value(number).unwrap(), 12.);
    app.suppress_edit_keys(number, &[]).unwrap();
    app.edit_key(true, EditKey::Up, 0, false).unwrap();
    app.frame(0.016).unwrap();
    assert_eq!(app.current_value(number).unwrap(), 13.);
}
