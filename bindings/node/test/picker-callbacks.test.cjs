'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');
const native = require(process.env.CUI_NODE_ADDON || '../../../build-node/cui.node');

const olderProvider = Boolean(process.env.CUI_EXPECT_OLD_PICKER_CALLBACKS);
const capacityFixture = process.env.CUI_VALUE_FIXTURE === 'picker-callback-capacity';
const subsetFixture = process.env.CUI_VALUE_FIXTURE === 'picker-subset';
const current = {skip: olderProvider || capacityFixture || subsetFixture};
const pickerCategories = ['date-change', 'time-change', 'color-change'];

function click(app, {x, y, width, height}, fraction = .5) {
  const px = x + width * fraction;
  const py = y + height / 2;
  return app.pointer('down', px, py).pointer('up', px, py).step_only();
}

function choose(app, calendar, day) {
  click(app, calendar.calendar_day_bounds(2024, 2, day));
}

function key(app, name) {
  return app.key('down', name).key('up', name);
}

test('picker callbacks copy ordered applied values and keep ordinary activation in the same FIFO', current, () => {
  const seen = [];
  function record(notice) {
    assert.equal(this, notice.node);
    seen.push(notice);
  }
  const calendar = cui.calendar('calendar').date_value(2024, 2, 27).on_date_change(record);
  const clock = cui.time_field('opens').time_value(9, 45, 30).on_time_value_change(record);
  const accent = cui.color_picker('accent').color_rgba(0xff0000ff).on_color_change(record);
  const date = cui.date_picker('launch').date_value(2024, 2, 27).on_date_change(record);
  const save = cui.button('save', 'Save').on_click(event => seen.push(event));
  for (const picker of [calendar, clock, accent, date]) {
    picker.on_change(() => assert.fail('duplicate ordinary change'));
  }
  const app = new cui.App({width: 800, height: 800});
  try {
    const categories = app.picker_callback_categories_v1();
    assert.deepEqual(categories, pickerCategories);
    assert(Object.isFrozen(categories));
    app.mount(cui.column().children(calendar, clock, accent, date, save)).step_only();
    choose(app, calendar, 29);
    click(app, save.bounds());
    click(app, clock.bounds(), .22);
    key(app, 'up');
    key(app, 'up').step_only();
    click(app, accent.color_part_bounds(3));
    click(app, date.bounds());
    key(app, 'right').step_only();
    key(app, 'enter').step_only();
    calendar.date_value(2024, 1, 1);
    clock.time_value(18, 0);
    accent.color_rgba(0x12345678);
    date.date_value(2024, 1, 1);
    assert.deepEqual(seen, []);
    assert.equal(app.step(), 5);
    assert.deepEqual(seen.map(event => event.node), [calendar, save, clock, accent, date]);
    assert.deepEqual(seen.map(event => event.kind),
      ['date-change', undefined, 'time-change', 'color-change', 'date-change']);
    const typed = [seen[0], ...seen.slice(2)];
    for (let i = 1; i < typed.length; i++) assert(typed[i - 1].frame < typed[i].frame);
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
  const [leapDay, , opens, color, chosen] = seen;
  assert.deepEqual(leapDay.date, [2024, 2, 29]);
  assert.deepEqual(opens.time, [11, 45, 30]);
  assert.equal(color.rgba, 0xff000080);
  assert.deepEqual(chosen.date, [2024, 2, 28]);
  assert(Object.isFrozen(leapDay.date) && Object.isFrozen(opens.time) && Object.isFrozen(color));
});

test('clearing a handler restores Change and polling a pending record prevents replay', current, () => {
  const seen = [];
  const status = cui.label('Ready');
  const record = notice => seen.push(notice);
  const calendar = cui.calendar('calendar').date_value(2024, 2, 27).on_change(record);
  calendar.on_date_change(notice => {
    record(notice);
    status.label(notice.legacy.text);
    calendar.on_date_change(null);
  });
  const app = new cui.App({width: 640, height: 620});
  try {
    app.mount(cui.column().children(calendar, status)).step_only();
    choose(app, calendar, 28);
    choose(app, calendar, 29);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual([seen[0].date, seen[1].kind, seen[1].text],
      [[2024, 2, 28], undefined, '2024-02-29']);

    calendar.on_date_change(record);
    choose(app, calendar, 27);
    assert.deepEqual(app.poll_interaction_notification_v1().date, [2024, 2, 27]);
    assert.equal(app._dispatch(), 0);
    calendar.disabled();
    app.step_only();
    choose(app, calendar, 28);
    assert.equal(app._dispatch(), 0);

    calendar.disabled(false);
    app.step_only();
    choose(app, calendar, 28);
    calendar.remove();
    assert.equal(app._dispatch(), 0);
    assert.equal(seen.length, 2);
  } finally {
    app.dispose();
  }
});

test('current bindings keep default and localized TimeField callback routes separate', current, () => {
  const seen = [];
  const clock = cui.time_field('default').time_value(9, 45).on_time_value_change(notice => seen.push(notice.time));
  const translated = cui.localized_time_field('translated', {precision: 'second'}).time_value(9, 45, 30);
  translated.on_localized_change(notice => seen.push(notice.value));
  assert.throws(() => translated.on_time_value_change(() => {}), /default TimeField/);
  assert.throws(() => clock.on_date_change(() => {}), /Calendar or DatePicker/);
  const app = new cui.App({width: 640, height: 480});
  try {
    app.mount(cui.column().children(clock, translated)).step_only();
    click(app, clock.bounds(), .22);
    key(app, 'up').step_only();
    click(app, translated.bounds(), .22);
    app.text_input('12:34:56').step_only();
    assert.deepEqual(translated.current_time(), [12, 34, 56]);
    assert.equal(app._dispatch(), 2);
    assert.deepEqual(seen, [[10, 45, 0], [12, 34, 56]]);
    assert.equal(app._dispatch(), 0);
  } finally {
    app.dispose();
  }
});

test('a picker callback can dispose its app while a later event is pending', current, () => {
  const app = new cui.App({width: 640, height: 620});
  const seen = [];
  const calendar = cui.calendar('calendar').date_value(2024, 2, 27).on_date_change(event => {
    seen.push(event.date);
    app.dispose();
  });
  try {
    app.mount(cui.column().children(calendar)).step_only();
    choose(app, calendar, 28);
    choose(app, calendar, 29);
    assert.equal(app._dispatch(), 1);
    assert.throws(() => calendar.on_date_change(null), /disposed/);
  } finally {
    app.dispose();
  }
  assert.deepEqual(seen, [[2024, 2, 28]]);
});

test('an addon missing callback support can still offer typed polling', current, () => {
  const app = new cui.App({width: 640, height: 620});
  const calendar = cui.calendar('calendar').date_value(2024, 2, 27).on_date_change(assert.fail);
  const root = cui.column().children(calendar);
  const probe = native.typedDispatchCategories;
  try {
    native.typedDispatchCategories = undefined;
    assert(app.interaction_notification_categories_v1().includes('date-change'));
    assert.deepEqual(app.picker_callback_categories_v1(), []);
    assert.throws(() => app.mount(root), /date-change notifications unavailable/);
    assert.equal(calendar.owner, null);
    calendar.on_date_change(null);
    app.mount(root).step_only();
    choose(app, calendar, 29);
    assert.deepEqual(app.poll_interaction_notification_v1().date, [2024, 2, 29]);
  } finally {
    native.typedDispatchCategories = probe;
    app.dispose();
  }
});

test('the older provider still delivers ordinary picker Change', {skip: !olderProvider}, () => {
  const app = new cui.App({width: 640, height: 620});
  const seen = [];
  const calendar = cui.calendar('calendar').date_value(2024, 2, 27)
    .on_change(notice => seen.push(notice)).on_date_change(assert.fail);
  const root = cui.column().children(calendar);
  try {
    assert.deepEqual(app.picker_callback_categories_v1(), []);
    assert.throws(() => app.mount(root), /date-change notifications unavailable/);
    calendar.on_date_change(null);
    app.mount(root).step_only();
    assert.throws(() => calendar.on_date_change(assert.fail), /date-change notifications unavailable/);
    choose(app, calendar, 29);
    assert.equal(app._dispatch(), 1);
    assert.equal(seen[0].text, '2024-02-29');
  } finally {
    app.dispose();
  }
});

test('partial provider admits the available category independently', {skip: !subsetFixture}, () => {
  const app = new cui.App();
  const clock = cui.time_field('opens').on_time_value_change(assert.fail);
  const date = cui.date_picker('launch').on_date_change(assert.fail);
  const accent = cui.color_picker('accent');
  const root = cui.column().children(clock, date, accent);
  try {
    assert.deepEqual(app.picker_callback_categories_v1(), ['time-change']);
    assert.throws(() => app.mount(root), /date-change notifications unavailable/);
    assert.equal(clock.owner, null);
    date.on_date_change(null);
    app.mount(root).step_only();
    assert.throws(() => accent.on_color_change(assert.fail), /color-change notifications unavailable/);
    assert.equal(clock.owner, app);
  } finally {
    app.dispose();
  }
});

test('native dispatch requests exact picker categories with ordinary text capacity', {skip: !capacityFixture}, () => {
  const app = new cui.App();
  try {
    assert.deepEqual(app.picker_callback_categories_v1(), pickerCategories);
    const date = cui.date_picker('launch').on_date_change(assert.fail);
    const accent = cui.color_picker('accent').on_color_change(assert.fail);
    app.mount(cui.column().children(date, accent, cui.time_field('open')));
    assert.throws(() => app._dispatch(), {message: 'capacity'});
  } finally {
    app.dispose();
  }
});
