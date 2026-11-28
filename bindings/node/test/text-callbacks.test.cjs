'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');

const fixture = process.env.CUI_VALUE_FIXTURE;
const oldAddon = process.env.CUI_EXPECT_NO_TEXT_CALLBACKS === '1';
const current = {skip: Boolean(fixture) || oldAddon};

function queueClick(app, {x, y, width, height}, offsetX = width / 2, offsetY = height / 2) {
  app.pointer('down', x + offsetX, y + offsetY).pointer('up', x + offsetX, y + offsetY);
}

function focus(app, field) {
  queueClick(app, field.bounds(), 6, 6);
  app.step_only();
}

test('all four text controls report one copied UTF-8 snapshot per submission', current, () => {
  for (const makeField of [cui.input, cui.textarea, cui.editor, cui.input_group]) {
    const app = new cui.App();
    const seen = [];
    const field = makeField('draft').on_text_change(function (event) {
      assert.equal(this, field);
      seen.push(event);
    }).on_change(() => assert.fail('duplicate Change'));
    try {
      assert.equal(app.supports_text_change_callbacks(), true);
      app.mount(cui.column().children(field)).step_only();
      focus(app, field);
      app.text_input('café').text_input(' Ω').step_only();
      assert.equal(field.current_text(), 'café Ω');
      app.key('down', 'a', 2).key('down', 'backspace').step_only();
      field.label('Later write');
      assert.deepEqual(seen, []);
      assert.equal(app.step(), 2);
      assert.equal(app.step(), 0);
      assert.deepEqual(seen.map(event => [event.kind, event.text]),
        [['text-change', 'café Ω'], ['text-change', '']]);
      for (const event of seen) {
        assert.equal(event.node, field);
        assert.equal(event.nodeKind, field.kind);
        assert.equal(event.legacy.text, event.text);
        assert(Object.isFrozen(event) && Object.isFrozen(event.legacy));
        assert(event.hasFrame && typeof event.frame === 'bigint');
      }
      field.disabled();
      app.step_only();
      assert.equal(app.text_input('ignored').step(), 0);
      assert.equal(field.current_text(), 'Later write');
    } finally {
      app.dispose();
    }
    assert.equal(seen[0].text, 'café Ω');
  }
});

test('Submit, text, addon, scalar, boolean and ButtonGroup share FIFO order', current, () => {
  const app = new cui.App();
  const seen = [];
  const observe = event => seen.push(event);
  const addon = cui.item('apply', 'Apply').step_status(1).on_click(observe);
  const field = cui.input_group('draft', 'A').children(addon).on_submit(observe).on_text_change(observe);
  const quantity = cui.number_input('quantity').on_scalar_change(observe);
  const flag = cui.checkbox('flag', 'Flag').on_boolean_change(observe);
  const button = cui.button('grid', 'Grid').on_click(observe);
  const group = cui.button_group('layout').children(button).selection('single').on_change(observe);
  try {
    app.mount(cui.column().children(field, quantity, flag, group)).step_only();
    focus(app, field);
    app.key('down', 'end').key('down', 'enter')
      .text_input('é').key('down', 'enter').text_input('!');
    queueClick(app, addon.bounds());
    app.step_only();
    focus(app, quantity);
    app.key('down', 'up').step_only();
    queueClick(app, flag.bounds());
    app.step_only();
    queueClick(app, button.bounds());
    app.step_only();

    assert.equal(app.step(), 8);
    assert.equal(app.step(), 0);
    assert.deepEqual(seen.map(event => event.node),
      [field, field, field, addon, quantity, flag, button, group]);
    assert.deepEqual(seen.map(event => event.kind),
      ['input-submit', 'input-submit', 'text-change', undefined,
        'scalar-change', 'boolean-change', undefined, 'button-group-change']);
    assert.deepEqual(seen.slice(0, 3).map(event => event.text), ['A', 'Aé', 'Aé!']);
    assert.equal(seen[0].source, 'keyboard');
    assert(seen.slice(0, 3).every(event => event.frame === seen[0].frame));
    assert.equal(seen[0].frame, BigInt(seen[3].frame));
    assert.deepEqual(seen[7].selectedButtons, [button]);
  } finally {
    app.dispose();
  }
});

test('handler changes take effect according to the active dispatch and manual drains consume once',
  current, () => {
    const app = new cui.App();
    const seen = [];
    const summary = cui.label('Waiting');
    const field = cui.input('title').on_change(event => seen.push(event))
      .on_text_change(function (event) {
        summary.label(event.text);
        this.on_text_change(null);
        seen.push(event);
      });
    const enable = cui.button('enable', 'Show preview')
      .on_click(() => field.on_text_change(event => seen.push(event)));
    try {
      for (const control of [cui.combobox('query'), cui.number_input('amount'), cui.otp_input('code')])
        assert.throws(() => control.on_text_change(() => {}), /requires Input/);
      assert.throws(() => field.on_text_change(1), /callback or null/);
      app.mount(cui.column().children(field, enable, summary)).step_only();
      focus(app, field);
      app.text_input('A').step_only().text_input('B').step_only();
      assert.equal(app.step(), 2);
      assert.equal(summary.textValue, 'A');
      assert.deepEqual(seen.map(event => [event.kind, event.text]),
        [['text-change', 'A'], [undefined, 'AB']]);

      queueClick(app, enable.bounds());
      app.step_only();
      focus(app, field);
      app.key('down', 'end').text_input('C').step_only();
      assert.equal(app.step(), 2);
      assert.equal(seen.at(-1).kind, undefined);
      app.text_input('D').step_only();
      assert.equal(app.poll_value_notification_v1().text, 'ABCD');
      assert.equal(app.step(), 0);
      assert.equal(app.text_input('E').step(), 1);
      assert.equal(seen.at(-1).kind, 'text-change');
      assert.equal(seen.at(-1).text, 'ABCDE');

      field.input_layout({readonly: true});
      app.step_only();
      assert.equal(app.text_input('readonly').step(), 0);
      field.input_layout(null);
      app.step_only();
      app.text_input('pending').step_only();
      field.remove();
      assert.throws(() => field.on_text_change(null), /removed/);
      assert.equal(app.step(), 0);
    } finally {
      app.dispose();
    }
  });

test('Settings restores text outside a frame and closing in the handler stops the drain', current, () => {
  const app = new cui.App();
  const seen = [];
  const field = cui.input('name', 'Élodie').detail('Name').on_text_change(event => {
    seen.push(event);
    if (!event.hasFrame && seen.length === 3) app.close();
  });
  const section = cui.item('profile', 'Profile').children(field);
  const page = cui.item('general', 'General').children(section);
  const settings = cui.settings('settings').visual_size(520, 360).children(page);
  try {
    app.mount(cui.column().children(settings)).step_only();
    queueClick(app, settings.settings_field_bounds(field));
    app.step_only();
    assert.equal(app.key('down', 'end').text_input(' A').step(), 1);
    assert.equal(seen[0].text, 'Élodie A');
    assert(seen[0].hasFrame);
    field.label('Later');
    assert.equal(app.step(), 0);
    for (let i = 0; i < 3; i++) settings.settings_reset(page);
    assert.equal(app.step(), 2);
    assert.deepEqual(seen.slice(1).map(event => [event.text, event.frame, event.hasFrame]),
      [['Élodie', 0n, false], ['Élodie', 0n, false]]);
    assert.throws(() => field.on_text_change(null), /closed/);
  } finally {
    app.dispose();
  }
  assert.equal(seen[1].text, 'Élodie');
});

test('accepts a text snapshot at the UTF-8 byte limit', current, () => {
  const app = new cui.App();
  const maximum = 'é'.repeat(2048);
  const field = cui.input('title').on_text_change(event => assert.equal(event.text, maximum));
  try {
    app.mount(cui.column().children(field)).step_only();
    focus(app, field);
    assert.equal(app.text_input(maximum).step(), 1);
  } finally {
    app.dispose();
  }
});

test('an unsupported provider or old addon leaves ordinary Change and registry intact',
  {skip: fixture !== 'base-only' && !oldAddon}, () => {
    const app = new cui.App();
    const seen = [];
    const handler = () => assert.fail('unavailable typed handler');
    const field = cui.input('title').on_change(event => seen.push(event.text)).on_text_change(handler);
    const root = cui.column().children(field);
    try {
      assert.equal(app.supports_text_change_callbacks(), false);
      assert.throws(() => app.mount(root), /V1 text change notifications unavailable/);
      assert.throws(() => field.bounds(), /not mounted/);
      field.on_text_change(null);
      app.mount(root).step_only();
      assert.throws(() => field.on_text_change(handler), /V1 text change notifications unavailable/);
      focus(app, field);
      assert.equal(app.text_input('Legacy').step(), 1);
      assert.deepEqual(seen, ['Legacy']);
      if (oldAddon) {
        app.text_input(' text').step_only();
        assert.equal(app.poll_value_notification_v1().text, 'Legacy text');
      }
    } finally {
      app.dispose();
    }
  });

test('capacity failure preserves the pending record for a manual retry',
  {skip: fixture !== 'text-callback-capacity'}, () => {
    const app = new cui.App();
    const field = cui.input('title').on_text_change(() => assert.fail('requires retry'));
    try {
      assert.equal(app.supports_text_change_callbacks(), true);
      app.mount(cui.column().children(field)).step_only();
      assert.throws(() => app.step(), /capacity/i);
      const event = app.poll_value_notification_v1();
      assert.equal(event.kind, 'text-change');
      assert.equal(event.node, field);
      assert.equal(event.text.length, 8192);
      assert.equal(app.step(), 0);
    } finally {
      app.dispose();
    }
  });

test('an incompatible wire owner kind errors after consuming the record',
  {skip: fixture !== 'text-callback-bad-owner'}, () => {
    const app = new cui.App();
    const field = cui.input('title').on_text_change(() => assert.fail('wrong owner'));
    try {
      app.mount(cui.column().children(field)).step_only();
      assert.throws(() => app.step(), /invalid V1 text payload/);
      assert.equal(app.step(), 0);
    } finally {
      app.dispose();
    }
  });
