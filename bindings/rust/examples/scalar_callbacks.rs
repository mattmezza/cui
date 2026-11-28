// Preview an order using applied numeric changes.
use cui_builders::*;
use std::{cell::Cell, rc::Rc};

fn main() -> Result<()> {
    let font = std::env::args().nth(1);
    let mut app = match &font {
        Some(font) => App::sdl(560., 360., "Order preview", font)?,
        None => App::headless(560., 360.)?,
    };
    if !app.supports_scalar_change_callbacks() {
        return Err(Error::SCALAR_CHANGE_CALLBACKS_UNAVAILABLE);
    }

    let root = app
        .build_root(Kind::Column, "order")?
        .gap_units(2.)?
        .finish();
    app.build_child(root, Kind::Label, "title")?
        .text("Order preview")?;
    app.build_child(root, Kind::Label, "quantity-label")?
        .text("Quantity")?;
    let quantity = app
        .build_child(root, Kind::NumberInput, "quantity")?
        .range(1., 100., 1.)?
        .value(2.)?
        .finish();
    app.build_child(root, Kind::Label, "discount-label")?
        .text("Discount (%)")?;
    let discount = app
        .build_child(root, Kind::Slider, "discount")?
        .range(0., 50., 5.)?
        .finish();
    app.build_child(root, Kind::Label, "confidence-label")?
        .text("Order confidence")?;
    let confidence = app
        .build_child(root, Kind::Rating, "confidence")?
        .total(5)?
        .value(1.)?
        .finish();
    let page = app
        .build_child(root, Kind::Pagination, "page")?
        .total(5)?
        .value(1.)?
        .finish();
    let summary = app.child(root, Kind::Label, "summary")?;
    let current = Rc::new(Cell::new([2., 0., 1., 1.]));
    for (index, node) in [quantity, discount, confidence, page]
        .into_iter()
        .enumerate()
    {
        let values = current.clone();
        app.on_scalar_change(node, move |change| {
            let mut updated = values.get();
            updated[index] = change.value;
            values.set(updated);
        })?;
    }
    let mut displayed = None;
    let mut update = |app: &mut App| -> Result<()> {
        let values = current.get();
        if displayed != Some(values) {
            let [quantity, discount, confidence, page] = values;
            let total = 25. * quantity * (1. - discount / 100.);
            app.text(
                summary,
                &format!("${total:.2} · Confidence {confidence}/5 · Page {page}"),
            )?;
            displayed = Some(values);
        }
        Ok(())
    };
    update(&mut app)?;
    if font.is_some() {
        return app.run_with(update);
    }

    app.step(0.)?;
    let bounds = app.bounds(quantity)?;
    click(&mut app, bounds)?;
    app.key(true, Key::Up, 0, false)?;
    app.key(false, Key::Up, 0, false)?;
    app.step(0.016)?;
    let bounds = app.bounds(discount)?;
    click(&mut app, bounds)?;
    let third_star = app.numeric_part_bounds(confidence, 12)?;
    click(&mut app, third_star)?;
    let next_page = app.numeric_part_bounds(page, 3)?;
    click(&mut app, next_page)?;
    assert_eq!(app.dispatch()?, 4);
    update(&mut app)?;
    let [quantity, discount, confidence, page] = current.get();
    assert!(discount > 0.);
    assert_eq!([quantity, confidence, page], [3., 3., 2.]);
    assert!(app
        .editable_text(summary)?
        .ends_with("Confidence 3/5 · Page 2"));
    println!("Order preview updated");
    Ok(())
}

fn click(app: &mut App, bounds: Rect) -> Result<()> {
    let x = bounds.x + bounds.width / 2.;
    let y = bounds.y + bounds.height / 2.;
    app.pointer(Phase::Down, x, y)?;
    app.pointer(Phase::Up, x, y)?;
    app.step(0.016)
}
