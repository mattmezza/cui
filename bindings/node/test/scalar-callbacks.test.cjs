'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');

const fixture = process.env.CUI_VALUE_FIXTURE;
const oldAddon = process.env.CUI_EXPECT_NO_SCALAR_CALLBACKS === '1';
const current = {skip: Boolean(fixture) || oldAddon};

function click(app, {x, y, width, height}) {
  const px = x + width / 2;
  const py = y + height / 2;
  app.pointer('down', px, py).pointer('up', px, py).step_only();
}

function increase(app) {
  app.key('down', 'up').key('up', 'up');
}

test('scalar changes share the FIFO and report copied, applied values', current, () => {
  const seen = [];
  function observe(event) {
    assert.equal(event.node, this);
    seen.push(event);
  }
  const slider = cui.slider('discount').range(0, 1, .125);
  const number = cui.number_input('quantity').range(0, 100000000, .25).value(16777216.25);
  const rating = cui.rating('rating').total(5).value(1);
  const page = cui.pagination('page').total(5).value(1);
  for (const node of [slider, number, rating, page]) {
    node.on_scalar_change(observe).on_change(() => assert.fail('duplicate Change'));
  }
  const option = cui.checkbox('receipt').on_boolean_change(observe);
  const save = cui.button('save', 'Save').on_click(event => seen.push(event));
  const grid = cui.button('grid', 'Grid').on_click(event => seen.push(event));
  const layout = cui.button_group('layout').children(grid).selection('single').on_change(observe);
  const app = new cui.App();
  try {
    assert.equal(app.supports_scalar_change_callbacks(), true);
    app.mount(cui.column().children(slider, option, number, save, rating, layout, page)).step_only();
    click(app, slider.bounds());
    assert(slider.current_value() > 0);
    const discount = slider.current_value();
    click(app, option.bounds());
    click(app, number.bounds());
    increase(app);
    increase(app);
    app.step_only();
    assert.equal(number.current_value(), 16777216.75);
    number.value(1);
    click(app, save.bounds());
    click(app, rating.numeric_part_bounds(12));
    click(app, grid.bounds());
    click(app, page.numeric_part_bounds(3));
    assert.deepEqual(seen, []);
    assert.equal(app.step(), 8);
    assert.equal(app.step(), 0);
    assert.deepEqual(seen.map(event => event.node), [slider, option, number, save, rating, grid, layout, page]);
    assert.deepEqual(seen[6].selectedButtons, [grid]);
    const scalars = seen.filter(event => event.kind === 'scalar-change');
    assert.deepEqual(scalars.map(event => event.value), [discount, 16777216.75, 3, 2]);
    assert(scalars.every((event, i) => event.hasFrame && typeof event.frame === 'bigint' &&
      Object.isFrozen(event) && event.legacy.value === event.value &&
      (!i || event.frame > scalars[i - 1].frame)));
  } finally {
    app.dispose();
  }
  assert.equal(seen[2].value, 16777216.75);
  assert.equal(seen[2].node, number);
});

test('clearing and installing callbacks preserves fallback, manual polling and removal', current, () => {
  const seen = [];
  const number = cui.number_input('quantity').range(0, 100, 1)
    .on_change(event => seen.push(event))
    .on_scalar_change(function (event) {
      seen.push(event);
      this.on_scalar_change(null);
    });
  const change = event => seen.push(event);
  const activate = cui.button('activate', 'Watch quantity').on_click(() => number.on_scalar_change(change));
  const app = new cui.App();
  try {
    assert.throws(() => cui.progress('progress').on_scalar_change(change), /requires Slider/);
    assert.throws(() => number.on_scalar_change(1), /callback or null/);
    app.mount(cui.column().children(number, activate)).step_only();
    click(app, number.bounds());
    increase(app);
    app.step_only();
    increase(app);
    app.step_only();
    assert.equal(app.step(), 2);
    assert.deepEqual(seen.map(event => [event.kind, event.value]), [['scalar-change', 1], [undefined, 2]]);

    click(app, activate.bounds());
    click(app, number.bounds());
    increase(app);
    app.step_only();
    assert.equal(app.step(), 2);
    assert.equal(seen.at(-1).kind, undefined);
    increase(app);
    app.step_only();
    assert.equal(app.poll_value_notification_v1().value, 4);
    assert.equal(app.step(), 0);
    increase(app);
    assert.equal(app.step(), 1);
    assert.equal(seen.at(-1).kind, 'scalar-change');
    assert.equal(seen.at(-1).value, 5);

    number.disabled();
    app.step_only();
    increase(app);
    assert.equal(app.step(), 0);
    number.disabled(false);
    app.step_only();
    click(app, number.bounds());
    increase(app);
    app.step_only();
    number.remove();
    assert.throws(() => number.on_scalar_change(change), /removed/);
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
});

test('Settings reset has no frame and a scalar callback can close the app', current, () => {
  const seen = [];
  const quantity = cui.number_input('quantity').range(0, 100, .25).value(2.25)
    .on_scalar_change(event => {
      seen.push(event);
      assert.equal(quantity.current_value(), 2.25);
      app.close();
    });
  const general = cui.item('general', 'General').children(cui.item('prefs', 'Preferences').children(quantity));
  const settings = cui.settings('settings').visual_size(520, 360).children(general);
  const app = new cui.App();
  try {
    app.mount(cui.column().children(settings)).step_only();
    quantity.value(3.5);
    assert.equal(app.step(), 0);
    settings.settings_reset(general);
    assert.equal(app.step(), 1);
    assert.equal(seen[0].kind, 'scalar-change');
    assert.equal(seen[0].value, 2.25);
    assert.equal(seen[0].hasFrame, false);
    assert.equal(seen[0].frame, 0n);
    assert.throws(() => quantity.on_scalar_change(null), /closed/);
  } finally {
    app.dispose();
  }
});

test('unsupported providers or older addons keep ordinary Change',
  {skip: fixture !== 'base-only' && !oldAddon}, () => {
    const seen = [];
    const page = cui.pagination('page').total(5).value(1)
      .on_change(event => seen.push(event.value));
    const callback = () => assert.fail('unavailable callback');
    const root = cui.column().children(page.on_scalar_change(callback));
    const app = new cui.App();
    try {
      assert.equal(app.supports_scalar_change_callbacks(), false);
      assert.throws(() => app.mount(root), /V1 scalar change notifications unavailable/);
      assert.throws(() => page.bounds(), /not mounted/);
      page.on_scalar_change(null);
      app.mount(root).step_only();
      assert.throws(() => page.on_scalar_change(callback), /V1 scalar change notifications unavailable/);
      click(app, page.numeric_part_bounds(3));
      assert.equal(app.step(), 1);
      assert.deepEqual(seen, [2]);
      if (oldAddon) {
        click(app, page.numeric_part_bounds(3));
        const event = app.poll_value_notification_v1();
        assert.equal(event.kind, 'scalar-change');
        assert.equal(event.value, 3);
      }
    } finally {
      app.dispose();
    }
  });

test('scalar dispatch has the ordinary text bound and permits manual retry',
  {skip: fixture !== 'scalar-callback-capacity'}, () => {
    const number = cui.number_input('quantity').on_scalar_change(() => assert.fail('requires retry'));
    const app = new cui.App();
    try {
      assert.equal(app.supports_scalar_change_callbacks(), true);
      app.mount(cui.column().children(number)).step_only();
      assert.throws(() => app.step(), /capacity/i);
      number.on_scalar_change(null);
      assert.equal(app.step(), 0);
      const event = app.poll_value_notification_v1();
      assert.equal(event.kind, 'scalar-change');
      assert.equal(event.value, 16777216.5);
      assert.equal(event.legacy.text.length, 8192);
    } finally {
      app.dispose();
    }
  });
