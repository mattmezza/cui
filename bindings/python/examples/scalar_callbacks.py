"""Preview an order with applied numeric changes. Pass a font for a native window."""
import sys

import cui_bridge as cui


def order_preview(app):
    if not app.supports_scalar_change_callbacks():
        raise RuntimeError("The order preview needs V1 scalar notifications.")

    quantity = cui.number_input("quantity", "Quantity").range(1, 100).value(2)
    discount = cui.slider("discount", "Discount (%)").range(0, 50, 5)
    rating = cui.rating("rating", "Order confidence").total(5).value(1)
    page = cui.pagination("page").total(5).value(1)
    current = {control: control.current_value() for control in (quantity, discount, rating, page)}
    summary = cui.label("")

    def update_summary():
        total = 25 * current[quantity] * (1 - current[discount] / 100)
        summary.label(f"${total:.2f} · Confidence {current[rating]:g}/5 · Page {current[page]:g}")

    def observe(event: cui.ScalarChangeNotificationV1):
        current[event.node] = event.value
        update_summary()

    update_summary()
    for control in current:
        control.on_scalar_change(observe)
    app.mount(cui.column().gap(10).children(
        cui.label("Order preview"), quantity, discount, rating, page, summary,
    ))
    return quantity, discount, rating, page, current


def click(app, bounds):
    x, y, width, height = bounds
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()


def main():
    font = sys.argv[1] if len(sys.argv) > 1 else None
    with cui.App(title="Order preview", backend="sdl" if font else "none",
                 font_path=font, width=560, height=360) as app:
        quantity, discount, rating, page, current = order_preview(app)
        if font:
            app.run()
            return
        app.step()
        click(app, app.bounds(quantity))
        app.queue_key("down", "up")
        app.queue_key("up", "up")
        app.step()
        click(app, app.bounds(discount))
        click(app, app.numeric_part_bounds(rating, 12))
        click(app, app.numeric_part_bounds(page, 3))
        assert app.dispatch() == 4
        assert current[discount] > 0
        assert (current[quantity], current[rating], current[page]) == (3, 3, 2)
        print("Order preview updated")


if __name__ == "__main__":
    main()
