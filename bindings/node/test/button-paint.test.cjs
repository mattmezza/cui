'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const c = require('..');
const native = require(process.env.CUI_NODE_ADDON);
const {paintWire} = require('../button-paint.cjs');
const {ButtonPaintPhase: phase, BoxShadow, CornerRadii} = c;

function click(app, button) {
  const {x, y, width, height} = button.bounds();
  return app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2);
}

test('Button paint validates phases and retains explicit zeros and empty shadows', () => {
  const color = 0;
  const wire = paintWire(phase.HOVER, {backgroundRgba: color, radius: 0, opacity: 0,
    corners: new CornerRadii(1, 2, 3, 4), shadows: [new BoxShadow(0, 3, 1, 0, c.ShadowKind.INSET)]},
  CornerRadii, BoxShadow);
  const little = require('node:os').endianness() === 'LE';
  const view = new DataView(wire.buffer, wire.byteOffset, wire.byteLength);
  assert.deepEqual([0, 8, 16, 28, 72].map(offset => view.getUint32(offset, little)), [248, 121, 0, 1, 1]);
  assert.deepEqual([44, 52, 60].map(offset => view.getFloat32(offset, little)), [3, 0, 3]);
  const empty = paintWire(phase.ACTIVE, {shadows: []}, CornerRadii, BoxShadow);
  assert.equal(new DataView(empty.buffer, empty.byteOffset).getUint32(8, little), 64);
  assert.throws(() => c.column().button_paint(phase.HOVER, {}), TypeError);
  assert.throws(() => c.button().button_paint(6, {}), TypeError);
  for (const value of [{opacity: NaN}, {radius: 16385}, {foregroundRgba: true},
    {corners: {topLeft: 0}}, {shadows: Array(1)}, {shadows: Array(9).fill(new BoxShadow())},
    {imaginary: 1}, []]) {
    assert.throws(() => c.button().button_paint(phase.HOVER, value), TypeError);
  }
});

test('an older provider can use unstyled buttons following a rejected mount', () => {
  const app = new c.App({backend: 'headless'});
  const supports = native.supportsButtonPaint;
  try {
    const expected = process.env.CUI_EXPECT_BUTTON_PAINT;
    if (expected !== undefined) assert.equal(app.supports_button_paint(), expected === '1');
    native.supportsButtonPaint = undefined;
    const b = c.button('save').button_paint(phase.HOVER, {backgroundRgba: 0});
    const root = c.column().children(b);
    assert.throws(() => app.mount(root), /cui_bridge_button_set_paint_v1/);
    assert.equal(app.root, null);
    assert.equal(app.nodes.size, 0);
    assert.equal(b.button_paint(phase.HOVER, null), b);
    app.mount(root).step();
    const before = b.bounds();
    assert.throws(() => b.button_paint(phase.HOVER, {shadows: []}), /cui_bridge_button_set_paint_v1/);
    assert.equal(b.button_paint(phase.HOVER, {}), b);
    click(app, b).step();
    assert.deepEqual(b.bounds(), before);
  } finally {
    native.supportsButtonPaint = supports;
    app.dispose();
  }
});

test('copied paint preserves live group and named action behavior', t => {
  const app = new c.App({backend: 'headless', width: 640, height: 480});
  const set = native.setButtonPaint;
  try {
    if (!app.supports_button_paint()) return t.skip('provider has no Button paint');
    const observed = [];
    const list = c.button('list').label('List');
    const config = {backgroundRgba: 0x154467ff, foregroundRgba: 0xffffffff,
      shadows: [BoxShadow.css(0, 1, 2, 0, 0x00000066, c.ShadowKind.INSET)]};
    const grid = c.button('grid').label('Grid').button_paint(phase.SELECTED, config)
      .on_click(event => observed.push(['click', event.node]));
    const copy = paintWire(phase.SELECTED, config, CornerRadii, BoxShadow);
    config.backgroundRgba = 0;
    config.shadows.length = 0;
    const group = c.button_group('view').children(list, grid).selection('single', list)
      .on_change(event => observed.push(['change', event.node]));
    const save = c.button('save').label('Save').button_paint(phase.DISABLED, {opacity: 0.5});
    const publish = c.button('publish').label('Publish').dialog_action('confirm')
      .button_paint(phase.FOCUS, {borderRgba: 0x154467ff});
    const dialog = c.dialog('confirm', 'Publish report?').dialog_options({centered: true})
      .children(c.dialog_slot('actions', 'footer').children(publish));
    const undo = c.button('undo').label('Undo').button_paint(phase.HOVER, {radius: 2, shadows: []})
      .on_click(event => observed.push(event.node));
    const notice = c.notification('notice', 'Saved').action(undo);
    native.setButtonPaint = (...args) => {
      if (args[2] === phase.SELECTED && args[3]) assert.deepEqual(args[3], copy);
      return set(...args);
    };
    app.mount(c.column().gap(12).children(group, save, dialog, notice)).step();
    const before = grid.bounds();
    assert.equal(grid.button_paint(phase.ACTIVE, {shadows: []}), grid);
    app.step();
    assert.deepEqual(grid.bounds(), before);
    assert.deepEqual(observed, []);
    click(app, grid).step();
    assert.deepEqual(group.current_selection().selectedButtons, [grid]);
    assert.deepEqual(observed, [['click', grid], ['change', group]]);
    grid.button_paint(phase.SELECTED, null);
    dialog.open();
    app.step();
    click(app, publish).step();
    assert.equal(dialog.is_open(), false);
    notice.open();
    app.step_only().step();
    click(app, undo).step();
    assert.equal(observed.at(-1), undo);
    assert.equal(notice.is_open(), true);
    notice.remove();
    assert.throws(() => undo.button_paint(phase.ACTIVE, null), /removed/);
  } finally {
    native.setButtonPaint = set;
    app.dispose();
  }
});
