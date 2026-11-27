'use strict';
const assert = require('node:assert/strict');
const native = require(process.env.CUI_NODE_ADDON);
const {App, button, button_group, column, input, label} = require('..');

function click(app, node) {
  const {x, y, width, height} = node.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
     .pointer('up', x + width / 2, y + height / 2);
}

function withApp(run, options) {
  const app = new App(options);
  try { run(app); } finally { app.dispose(); }
}

withApp(app => {
  assert.equal(app.supports_button_groups(), true);
  assert.equal(app.supports_button_group_selection(), true);
  const a = button('First'), b = button('Second'), other = button('Other');
  const group = button_group('group').children(a, [b]).selection('multiple');
  const events = [];
  for (const node of [a, b, other]) node.on_click(event => events.push(event));
  group.on_change(event => events.push(event));
  app.mount(column().gap(12).children(group, other)).step();
  for (const node of [b, a, b]) click(app, node);
  app.step_only();
  assert.deepEqual(events, []);
  assert.deepEqual(group.current_selection(), {mode: 'multiple', selectedButtons: [a]});
  group.selection('action');
  click(app, other);
  assert.equal(app.step(), 7);
  assert.deepEqual(events.map(event => event.node), [b, group, a, group, b, group, other]);
  const changes = events.filter(event => event.kind === 'button-group-change');
  assert.deepEqual(changes.map(event => event.selectedButtons), [[b], [a, b], [a]]);
  assert.deepEqual(changes.map(event => event.activatedButton), [b, a, b]);
  assert.deepEqual(changes[1].selectedHandles, [changes[1].activatedHandle, changes[0].activatedHandle]);
  assert(changes.every(event => event.mode === 'multiple' && event.source === 'pointer' &&
    Number.isInteger(event.eventIndex) && typeof event.frame === 'number'));
  assert(changes[0].eventIndex < changes[1].eventIndex && changes[1].eventIndex < changes[2].eventIndex);
  assert(Object.isFrozen(changes[1].selectedButtons) && Object.isFrozen(changes[1].selectedHandles[0]));
  assert.deepEqual(Object.keys(events[0]), ['node', 'frame']);
  assert.equal(app.step(), 0);
});

withApp(app => {
  const a = button('First'), b = button('Second');
  const changes = [];
  const group = button_group('group').children(a, b).selection('single').on_change(e => changes.push(e));
  app.mount(column().children(group)).step();
  for (const key of ['tab', 'space']) app.key('down', key).key('up', key);
  app.step_only();
  const activation = app.poll_button_group_notification_v1();
  const change = app.poll_button_group_notification_v1();
  assert.equal(activation.kind, 'activation');
  assert.equal(activation.node, a);
  assert.equal(change.node, group);
  assert.equal(change.kind, 'button-group-change');
  assert.equal(change.source, 'keyboard');
  assert.equal(typeof change.frame, 'bigint');
  assert.deepEqual(change.selectedButtons, [a]);
  assert.deepEqual(change.legacy.selectedHandle, change.selectedHandles[0]);
  assert.equal(app.poll_button_group_notification_v1(), undefined);
  assert.deepEqual(changes, []);

  click(app, a);
  app.step_only();
  assert.equal(app.poll_notification_v1().node, a);
  assert.equal(app.poll_button_group_notification_v1(), undefined);
  click(app, b);
  app.step_only();
  b.remove();
  const stale = app.poll_button_group_notification_v1();
  assert.equal(stale.kind, 'button-group-change');
  assert.equal(stale.activatedButton, undefined);
  assert.deepEqual(stale.selectedButtons, [undefined]);
  assert.deepEqual(stale.selectedHandles, [stale.activatedHandle]);
  assert.deepEqual(group.current_selection().selectedButtons, []);
  assert.equal(app.poll_button_group_notification_v1(), undefined);
});

withApp(app => {
  const a = button('First'), b = button('Second').focus_treatment('variant');
  const group = button_group('group').children(a, b).selection('multiple', b, a);
  const root = column().children(group);
  assert.throws(() => group.children(button('Valid'), label('Invalid')), /direct|unattached/);
  assert.throws(() => group.children(...Array.from({length: 255}, () => button())), /256/);
  assert.throws(() => app.mount(root), /focus treatment on its ButtonGroup/);
  b.focus_treatment('legacy');

  const versions = native.buttonGroupVersions;
  try {
    native.buttonGroupVersions = () => 0;
    assert.equal(app.supports_button_groups(), false);
    assert.throws(() => app.mount(root), /compatible bridge/);
    native.buttonGroupVersions = () => 1;
    assert.equal(app.supports_button_groups(), true);
    assert.equal(app.supports_button_group_selection(), false);
    assert.throws(() => app.mount(root), /selection requires/);
    assert.throws(() => app.poll_button_group_notification_v1(), /selection requires/);
    const clicks = [];
    a.on_click(evt => clicks.push(evt));
    group.selection('action').orientation('vertical').focus_treatment('outer-ring');
    app.mount(root).step();
    assert(b.bounds().y > a.bounds().y);
    click(app, a);
    assert.equal(app.step(), 1);
    assert.equal(clicks.length, 1);
    assert.throws(() => group.selection('single'), /selection requires/);
    assert.deepEqual(group.current_selection(), {mode: 'action', selectedButtons: []});
  } finally {
    native.buttonGroupVersions = versions;
  }
  group.selection('multiple', b, a).orientation('horizontal');
  app.step();
  assert(b.bounds().x > a.bounds().x);
  assert.deepEqual(group.current_selection().selectedButtons, [a, b]);
  assert.throws(() => group.selection('single', a, b), /mode/);
  assert.throws(() => group.selection('multiple', a, a), /distinct/);
  assert.throws(() => group.selection('single', button()), /direct children/);
  assert.deepEqual(group.current_selection().selectedButtons, [a, b]);
  assert.equal(app.poll_button_group_notification_v1(), undefined);
});

withApp(app => {
  const a = button('First'), b = button('Second').disabled(), outside = button('Other');
  const group = button_group('group').children(a, b).selection('single').disabled();
  app.mount(column().gap(12).children(group, outside)).step();
  click(app, a);
  assert.equal(app.step(), 0);
  group.disabled(false);
  app.step();
  click(app, b);
  assert.equal(app.step(), 0);
  click(app, outside);
  app.step_only();
  click(app, a);
  assert.throws(() => app.step_only(), /capacity/i);
  assert.deepEqual(group.current_selection().selectedButtons, []);
  assert.equal(app.poll_button_group_notification_v1().node, outside);
  assert.equal(app.poll_button_group_notification_v1(), undefined);
  click(app, a);
  app.step_only();
  assert.equal(app.poll_button_group_notification_v1().node, a);
  assert.deepEqual(app.poll_button_group_notification_v1().selectedButtons, [a]);
}, {maxEvents: 2});

withApp(app => {
  const a = button('First'), b = button('Second');
  const field = input('Filter');
  const group = button_group('group').children(a, b).selection('single').on_change(change => {
    assert.deepEqual(change.selectedButtons, [a]);
    group.selection('single', b);
    throw new Error('callback failed outside C');
  });
  const edits = [];
  field.on_change(event => edits.push(event));
  app.mount(column().gap(12).children(group, field)).step();
  click(app, a);
  app.step_only();
  click(app, field);
  app.text_input('é');
  assert.throws(() => app.step(), /callback failed outside C/);
  assert.deepEqual(group.current_selection().selectedButtons, [b]);
  assert.equal(app.step(), 1);
  assert.equal(edits[0].text, 'é');
  assert.equal(edits[0].kind, undefined);
  assert.equal(typeof edits[0].frame, 'number');
  group.on_change(() => app.dispose());
  click(app, a);
  click(app, b);
  assert.equal(app.step(), 1);
});
