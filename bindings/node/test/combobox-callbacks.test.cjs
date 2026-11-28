'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');
const native = require(process.env.CUI_NODE_ADDON || '../../../build-node/cui.node');

const olderProvider = Boolean(process.env.CUI_EXPECT_OLD_COMBOBOX);
const capacityFixture = process.env.CUI_VALUE_FIXTURE === 'combobox-capacity';
const current = {skip: olderProvider || capacityFixture};

function deploymentRegion() {
  const eu = cui.item('eu', 'Europe');
  const us = cui.item('us', 'Americas');
  const region = cui.combobox('region').detail('Choose a region').children(eu, us).select(eu);
  return {region, eu, us};
}

function click(app, {x, y, width, height}) {
  return app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
}

function chooseAmericas(app, region) {
  click(app, region.bounds());
  app.text_input('A').text_input('m').key('down', 'enter').key('up', 'enter').step_only();
}

test('ComboBox dispatches same-step changes once and copies historical identities', current, () => {
  const {region, eu, us} = deploymentRegion();
  const typed = [], legacy = [];
  region.on_change(notice => legacy.push(notice)).on_combobox_change(function (notice) {
    assert.equal(this, region);
    typed.push(notice);
  });
  const app = new cui.App();
  try {
    assert(app.supports_combobox_callbacks());
    app.mount(cui.column().children(region)).step_only();
    chooseAmericas(app, region);
    assert.deepEqual(typed, []);
    us.remove();
    assert.equal(app._dispatch(), 2);
    const [query, selection] = typed;
    assert.deepEqual(typed.map(n => n.reason), ['query', 'selection']);
    assert.deepEqual(typed.map(n => n.query), ['Am', 'Am']);
    assert.equal(query.node, region);
    assert.equal(query.selectedNode, eu);
    assert.equal(selection.selectedNode, undefined);
    assert.notEqual(selection.selectedHandle.slot, 0);
    assert.deepEqual(selection.legacy.selectedHandle, selection.selectedHandle);
    assert.equal(selection.frame, query.frame);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(legacy, []);

    region.disabled().label('programmatic');
    app.step_only().text_input('other').key('down', 'enter').step_only();
    assert.equal(app._dispatch(), 0);
  } finally {
    app.dispose();
  }
  assert.equal(typed[1].query, 'Am');
  assert(Object.isFrozen(typed[1]) && Object.isFrozen(typed[1].selectedHandle));
});

test('clearing during dispatch restores ordinary Change and keeps Command delivery ordered', current, () => {
  const {region, eu, us} = deploymentRegion();
  const calls = [];
  const status = cui.label('Ready');
  const action = cui.item('export', 'Export report').on_click(notice => calls.push(notice));
  const command = cui.command('actions').children(action).on_command_activate(notice => calls.push(notice));
  region.on_change(notice => calls.push(notice)).on_combobox_change(notice => {
    calls.push(notice);
    status.label(notice.query);
    region.on_combobox_change(null);
  });
  const app = new cui.App();
  try {
    app.mount(cui.column().children(region, command, status)).step_only();
    chooseAmericas(app, region);
    click(app, command.item_bounds(action));
    assert.equal(app._dispatch(), 3);
    const [query, selection, confirmation] = calls;
    assert.deepEqual([query.reason, query.selectedNode], ['query', eu]);
    assert.deepEqual([selection.kind, selection.node, selection.text], [undefined, region, 'Am']);
    assert.notDeepEqual(selection.selectedHandle, query.selectedHandle);
    assert.equal(region.selected(), us);
    assert.deepEqual([confirmation.reason, confirmation.node], ['activate', action]);
    assert.equal(app._dispatch(), 0);
  } finally {
    app.dispose();
  }
});

test('manual polling shares the queue and removing the origin drops pending changes', current, () => {
  const {region, eu} = deploymentRegion();
  const app = new cui.App();
  try {
    app.mount(cui.column().children(region)).step_only();
    region.on_combobox_change(() => assert.fail('unexpected callback'));
    chooseAmericas(app, region);
    assert.equal(app.poll_combobox_notification_v1().reason, 'query');
    assert.equal(app.poll_combobox_notification_v1().reason, 'selection');
    assert.equal(app._dispatch(), 0);

    region.label('').select(eu);
    app.step_only();
    chooseAmericas(app, region);
    region.remove();
    assert.equal(app._dispatch(), 0);
    assert.equal(app.poll_combobox_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
});

test('callback can dispose the app and stop the existing drain', current, () => {
  const {region} = deploymentRegion();
  const app = new cui.App();
  const reasons = [];
  try {
    region.on_combobox_change(notice => {
      reasons.push(notice.reason);
      app.dispose();
    });
    app.mount(cui.column().children(region)).step_only();
    chooseAmericas(app, region);
    assert.equal(app._dispatch(), 1);
    assert.deepEqual(reasons, ['query']);
    assert.throws(() => region.on_combobox_change(null), /disposed/);
  } finally {
    app.dispose();
  }
});

test('typed polling can remain available when the addon lacks the callback capability', current, () => {
  const {region} = deploymentRegion();
  const app = new cui.App();
  const probe = native.comboboxCallbackNotifications;
  try {
    native.comboboxCallbackNotifications = undefined;
    assert(app.supports_combobox_notifications());
    assert.equal(app.supports_combobox_callbacks(), false);
    const root = cui.column().children(region.on_combobox_change(() => assert.fail('unexpected callback')));
    assert.throws(() => app.mount(root), /ComboBox notifications unavailable/);
    assert.equal(region.owner, null);
    region.on_combobox_change(null);
    app.mount(root).step_only();
    assert.throws(() => region.on_combobox_change(() => {}), /ComboBox notifications unavailable/);
    chooseAmericas(app, region);
    assert.equal(app.poll_combobox_notification_v1().reason, 'query');
    assert.equal(app.poll_combobox_notification_v1().reason, 'selection');
  } finally {
    native.comboboxCallbackNotifications = probe;
    app.dispose();
  }
});

test('older provider preserves ordinary Change delivery', {skip: !olderProvider}, () => {
  const {region} = deploymentRegion();
  const ordinary = [];
  const app = new cui.App();
  try {
    assert.equal(app.supports_combobox_notifications(), false);
    assert.equal(app.supports_combobox_callbacks(), false);
    const root = cui.column().children(region.on_change(notice => ordinary.push(notice)));
    region.on_combobox_change(() => assert.fail('unexpected callback'));
    assert.throws(() => app.mount(root), /ComboBox notifications unavailable/);
    region.on_combobox_change(null);
    app.mount(root).step_only();
    chooseAmericas(app, region);
    assert.throws(() => region.on_combobox_change(() => {}), /ComboBox notifications unavailable/);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(ordinary.map(n => n.text), ['Am', 'Am']);
    assert.notDeepEqual(ordinary[0].selectedHandle, ordinary[1].selectedHandle);
  } finally {
    app.dispose();
  }
});

test('dispatch negotiates the exact ComboBox mask and keeps the ordinary capacity', {skip: !capacityFixture}, () => {
  const {region} = deploymentRegion();
  const app = new cui.App();
  try {
    const noop = () => {};
    const command = cui.command('actions').on_command_change(noop);
    app.mount(cui.column().children(region.on_combobox_change(noop), command));
    assert.throws(() => native.pollTypedDispatchEvent(app.handle, (1 << 11) | (1 << 30)),
      /invalid typed dispatch categories/);
    assert.throws(() => app._dispatch(), {message: 'capacity'});
  } finally {
    app.dispose();
  }
});
