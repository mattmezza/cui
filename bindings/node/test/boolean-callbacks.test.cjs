'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');

const fixture = process.env.CUI_NOTIFICATION_FIXTURE;
const initialOnly = process.env.CUI_VALUE_FIXTURE === 'base-only';
const current = {skip: Boolean(fixture) || initialOnly};

function queueClick(app, {x, y, width, height}) {
  const px = x + width / 2;
  const py = y + height / 2;
  app.pointer('down', px, py).pointer('up', px, py);
}

function click(app, bounds) {
  queueClick(app, bounds);
  app.step_only();
}

test('boolean dispatch preserves applied values, ordinary Click and ButtonGroup Change', current, () => {
  const seen = [];
  function remember(event) {
    assert.equal(event.node, this);
    seen.push(event);
  }
  const digest = cui.checkbox('digest', 'Weekly digest');
  const sync = cui.switch_control('sync', 'Sync preferences');
  const compact = cui.toggle('compact', 'Compact layout');
  for (const control of [digest, sync, compact]) {
    control.on_boolean_change(remember).on_change(() => assert.fail('duplicate ordinary Change'));
  }
  const save = cui.button('save', 'Save').on_click(event => seen.push(event));
  const grid = cui.button('grid', 'Grid').on_click(event => seen.push(event));
  const layout = cui.button_group('layout').children(grid).selection('single')
    .on_change(event => seen.push(event));
  const app = new cui.App();
  try {
    assert.equal(app.supports_boolean_change_callbacks(), true);
    app.mount(cui.column().children(digest, save, sync, layout, compact)).step_only();
    queueClick(app, digest.bounds());
    click(app, digest.bounds());
    click(app, save.bounds());
    click(app, sync.bounds());
    app.key('down', 'space').key('up', 'space').step_only();
    click(app, grid.bounds());
    click(app, compact.bounds());
    compact.checked(false);
    assert.equal(compact.is_checked(), false);
    assert.deepEqual(seen, []);
    assert.equal(app.step(), 7);
    assert.equal(app.step(), 0);
    assert.deepEqual(seen.map(event => event.node), [digest, save, sync, sync, grid, layout, compact]);
    assert.deepEqual(seen[5].selectedButtons, [grid]);
  } finally {
    app.dispose();
  }
  const changes = seen.filter(event => event.kind === 'boolean-change');
  assert.deepEqual(changes.map(event => event.value), [true, true, false, true]);
  assert.deepEqual(changes.map(event => event.legacy.checkedRaw), [1, 1, 0, 1]);
  assert(changes.every(event => typeof event.frame === 'bigint' && event.hasFrame && Object.isFrozen(event)));
  assert(changes.every((event, i) => !i || event.frame > changes[i - 1].frame));
});

test('combined dispatch respects clearing, manual polling, disable and removal', current, () => {
  const seen = [];
  const digest = cui.checkbox('digest', 'Weekly digest').on_change(event => seen.push(event));
  const calendar = cui.calendar('launch').date_value(2024, 2, 27).on_date_change(event => seen.push(event));
  const status = cui.label('Digest disabled');
  const app = new cui.App({width: 640, height: 620});
  try {
    app.mount(cui.column().children(digest, calendar, status));
    digest.on_boolean_change(event => {
      seen.push(event);
      status.label(event.value ? 'Digest enabled' : 'Digest disabled');
      digest.on_boolean_change(null);
    });
    app.step_only();
    click(app, digest.bounds());
    click(app, calendar.calendar_day_bounds(2024, 2, 29));
    click(app, digest.bounds());
    assert.equal(app.step(), 3);
    assert.deepEqual(seen.map(event => event.kind), ['boolean-change', 'date-change', undefined]);
    assert.deepEqual([seen[0].value, seen[1].date, seen[2].checked], [true, [2024, 2, 29], false]);

    digest.on_boolean_change(() => assert.fail('consumed, disabled or removed record'));
    click(app, digest.bounds());
    assert.equal(app.poll_notification_v1().value, true);
    assert.equal(app.step(), 0);
    digest.disabled();
    app.step_only();
    click(app, digest.bounds());
    assert.equal(app.step(), 0);
    digest.disabled(false);
    app.step_only();
    click(app, digest.bounds());
    digest.remove();
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
});

test('initial V1 dispatch can stop when a callback closes the app', current, () => {
  const app = new cui.App();
  const flags = [];
  const digest = cui.checkbox('digest', 'Weekly digest').on_boolean_change(event => {
    flags.push(event.value);
    app.close();
  });
  assert.throws(() => cui.radio('radio', 'Option').on_boolean_change(() => {}), /Checkbox, Switch or Toggle/);
  assert.throws(() => digest.on_boolean_change(1), /callback or null/);
  try {
    app.mount(cui.column().children(digest)).step_only();
    click(app, digest.bounds());
    click(app, digest.bounds());
    assert.equal(app.step(), 1);
    assert.deepEqual(flags, [true]);
    assert.throws(() => digest.on_boolean_change(null), /closed/);
  } finally {
    app.dispose();
  }
});

test('Settings page reset delivers a Boolean Change without a frame', current, () => {
  const seen = [];
  const updates = cui.switch_control('updates', 'Automatic updates')
    .on_boolean_change(event => seen.push(event));
  const general = cui.item('general', 'General').children(cui.item('prefs', 'Preferences').children(updates));
  const settings = cui.settings('settings').visual_size(520, 360).children(general);
  const app = new cui.App({width: 640, height: 480});
  try {
    app.mount(cui.column().children(settings)).step_only();
    updates.checked(true);
    assert.equal(app.step(), 0);
    settings.settings_reset(general);
    assert.equal(app.step(), 1);
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
  const [event] = seen;
  assert.equal(event.kind, 'boolean-change');
  assert.equal(event.node, updates);
  assert.equal(event.value, false);
  assert.equal(event.hasFrame, false);
  assert.equal(event.frame, 0n);
});

test('initial V1 does not use the optional value poll', {skip: !initialOnly}, () => {
  const app = new cui.App();
  try {
    assert.equal(app.supports_boolean_change_callbacks(), true);
    assert.deepEqual(app.interaction_notification_categories_v1(), []);
    const seen = [];
    const compact = cui.toggle('compact', 'Compact layout')
      .on_boolean_change(event => seen.push(event.value));
    app.mount(cui.column().children(compact)).step_only();
    queueClick(app, compact.bounds());
    assert.equal(app.step(), 1);
    assert.deepEqual(seen, [true]);
  } finally {
    app.dispose();
  }
});

test('unavailable initial V1 keeps legacy fallback before and after mount',
  {skip: fixture !== 'unavailable'}, () => {
    const seen = [];
    const digest = cui.checkbox('digest', 'Weekly digest').on_change(event => seen.push(event));
    const root = cui.column().children(digest.on_boolean_change(() => assert.fail('unavailable')));
    const app = new cui.App();
    try {
      assert.equal(app.supports_boolean_change_callbacks(), false);
      assert.throws(() => app.mount(root), /V1 boolean change notifications unavailable/);
      assert.throws(() => digest.bounds(), /not mounted/);
      digest.on_boolean_change(null);
      app.mount(root).step_only();
      assert.throws(() => digest.on_boolean_change(() => {}), /V1 boolean change notifications unavailable/);
      queueClick(app, digest.bounds());
      assert.equal(app.step(), 1);
      assert.equal(seen[0].checked, true);
    } finally {
      app.dispose();
    }
  });

test('boolean-only dispatch preserves the ordinary capacity and permits manual retry',
  {skip: fixture !== 'capacity'}, () => {
    const app = new cui.App();
    try {
      const digest = cui.checkbox('digest', 'Weekly digest').on_boolean_change(
        () => assert.fail('caller must retry manually'));
      app.mount(cui.column().children(digest)).step_only();
      assert.throws(() => app.step(), /capacity/i);
      assert.equal(app.poll_notification_v1().legacy.text.length, 8192);
    } finally {
      app.dispose();
    }
  });
