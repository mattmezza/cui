import {App, column, label, number_input, pagination, rating, slider} from '../../node/index.cjs';
import type {Bounds, ScalarChangeControl} from '../../node/index.cjs';

declare const process: {argv: string[]};

function orderPreview(app: App) {
  if (!app.supports_scalar_change_callbacks())
    throw new Error('The order preview needs V1 scalar notifications.');

  const quantity = number_input('quantity').range(1, 100, 1).value(2);
  const discount = slider('discount').range(0, 50, 5);
  const confidence = rating('confidence').total(5).value(1);
  const page = pagination('page').total(5).value(1);
  const controls = [quantity, discount, confidence, page];
  const current = new Map<ScalarChangeControl, number>(
    controls.map(control => [control, control.current_value()]),
  );
  const summary = label();

  function updateSummary() {
    const subtotal = 25 * current.get(quantity)!;
    const total = subtotal * (1 - current.get(discount)! / 100);
    summary.label(`$${total.toFixed(2)} · Confidence ${current.get(confidence)}/5 · Page ${current.get(page)}`);
  }

  updateSummary();
  for (const control of controls) {
    control.on_scalar_change(event => {
      current.set(event.node, event.value);
      updateSummary();
    });
  }
  app.mount(column().gap(8).children(
    label('Order preview'), label('Quantity'), quantity, label('Discount (%)'), discount,
    label('Order confidence'), confidence, page, summary,
  ));
  return {quantity, discount, confidence, page, current};
}

function click(app: App, {x, y, width, height}: Bounds) {
  const px = x + width / 2;
  const py = y + height / 2;
  app.pointer('down', px, py).pointer('up', px, py).step_only();
}

const fontPath = process.argv[2];
const app = new App({
  backend: fontPath ? 'sdl' : 'headless', fontPath, title: 'Order preview',
  width: 560, height: 360,
});
try {
  const {quantity, discount, confidence, page, current} = orderPreview(app);
  if (fontPath) {
    app.run();
  } else {
    app.step_only();
    click(app, quantity.bounds());
    app.key('down', 'up').key('up', 'up').step_only();
    click(app, discount.bounds());
    click(app, confidence.numeric_part_bounds(12));
    click(app, page.numeric_part_bounds(3));
    if (app.step() !== 4 || current.get(quantity) !== 3 || (current.get(discount) ?? 0) <= 0 ||
        current.get(confidence) !== 3 || current.get(page) !== 2)
      throw new Error('Expected four applied order updates');
    console.log('Order preview updated');
  }
} finally {
  app.dispose();
}
