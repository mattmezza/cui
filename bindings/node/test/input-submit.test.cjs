'use strict';
const assert = require('node:assert/strict');
const c = require('../index.cjs');

function focus(app, node) {
  const {x, y, height} = node.bounds();
  app.pointer('down', x + 10, y + height / 2).pointer('up', x + 10, y + height / 2).step_only();
}

const legacy = Boolean(process.env.CUI_EXPECT_LEGACY_INPUT_SUBMIT);
{
  const app = new c.App();
  try {
    assert.equal(app.supports_input_submit(), !legacy);
    if (legacy) {
      const calls = [];
      const field = c.input('query').on_submit(event => calls.push(event)).on_change(event => calls.push(event));
      const root = c.column().children(field);
      assert.throws(() => app.mount(root), /Input submit notifications unavailable/);
      field.capture_submit(false);
      app.mount(root).step_only();
      focus(app, field);
      assert.equal(app.key('down', 'enter').text_input('Legacy').step(), 1);
      assert.deepEqual(calls.map(event => event.text), ['Legacy']);
    } else {
      assert(app.interaction_notification_categories_v1().includes('input-submit'));
    }
  } finally {
    app.dispose();
  }
}

if (!legacy) {
  for (const makeField of [c.input, c.input_group]) {
    const app = new c.App();
    try {
      const calls = [];
      const field = makeField('query', 'A').on_change(event => calls.push(event));
      const button = c.button('grid').label('Grid').on_click(event => calls.push(event));
      const group = c.button_group('layout').children(button).selection('multiple').on_change(event => calls.push(event));
      app.mount(c.column().children(field, group)).step_only();
      focus(app, field);
      assert.equal(app.key('down', 'enter').step(), 0);

      field.on_submit(event => calls.push(event));
      app.key('down', 'end').key('down', 'enter', 1).key('down', 'enter', 2, true)
        .text_input('é').key('down', 'enter', 2).text_input('!').step_only();
      field.capture_submit(false).label('Later');
      focus(app, button);

      assert.deepEqual(calls, []);
      assert.equal(app.step(), 5);
      const [first, second, change, click, selected] = calls;
      assert.deepEqual(calls.slice(0, 2).map(e => [e.kind, e.text, e.source, e.eventIndex, e.modifiers]),
        [['input-submit', 'A', 'keyboard', 1, 1], ['input-submit', 'Aé', 'keyboard', 4, 2]]);
      assert.equal(first.node, field);
      assert.equal(second.node, field);
      assert(Object.isFrozen(first) && Object.isFrozen(second));
      assert.equal(change.text, 'Aé!');
      assert.equal(change.checked, false);
      assert.equal(typeof change.frame, 'number');
      assert.equal(first.frame, BigInt(change.frame));
      assert.equal(second.frame, first.frame);
      assert.deepEqual(click, {node: button, frame: Number(selected.frame)});
      assert.equal(typeof selected.frame, 'number');
      assert.deepEqual(selected.selectedButtons, [button]);
      assert.equal(app.step(), 0);
      assert.equal(app.poll_interaction_notification_v1(), undefined);
    } finally {
      app.dispose();
    }
  }

  const app = new c.App();
  try {
    const calls = [];
    assert.throws(() => c.textarea('notes').capture_submit(), /requires Input or InputGroup/);
    assert.throws(() => c.input('query').capture_submit(1), /must be boolean/);
    assert.throws(() => c.input('query').on_submit(null), /requires a function/);
    const field = c.input('query').on_submit(event => calls.push(event));
    const settings = c.settings('prefs').children(
      c.item('page').children(c.item('group').children(c.input('name').capture_submit())),
    );
    assert.throws(() => app.mount(c.column().children(settings)), /built-in Settings/);
    app.mount(c.column().children(field)).step_only();
    focus(app, field);
    app.key('down', 'enter').step_only();
    const notice = app.poll_interaction_notification_v1();
    assert.deepEqual([notice.text, notice.kind, notice.source, notice.eventIndex],
      ['', 'input-submit', 'keyboard', 0]);
    assert.equal(app.step(), 0);
    assert.deepEqual(calls, []);

    app.key('down', 'enter').step_only();
    field.remove();
    assert.equal(app.step(), 0);
    assert.equal(notice.text, '');
  } finally {
    app.dispose();
  }
}
