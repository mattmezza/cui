'use strict';
const assert = require('node:assert/strict');
const c = require('..');
function clickBounds(app, {x, y, width, height}, fraction = .5) {
  app.pointer('down', x + width * fraction, y + height / 2)
    .pointer('up', x + width * fraction, y + height / 2).step_only();
}
function click(app, node) { clickBounds(app, node.bounds()); }
let saved;
if (!process.env.CUI_EXPECT_OLD) {
 const app=new c.App({width:800,height:800});
 try {
  const number=c.number_input('number').range(0,100000000,.25).value(16777216.25);
  let calls=0; number.on_change(()=>calls++);
  app.mount(c.column().children(number)); app.step_only(); click(app,number);
  app.key('down','up').step_only();
  saved=app.poll_value_notification_v1();
  assert.equal(saved.kind,'scalar-change'); assert.equal(saved.value,16777216.5);
  assert.equal(typeof saved.frame,'bigint'); assert.equal(calls,0); assert(Object.isFrozen(saved));
  assert.equal(app.poll_value_notification_v1(),undefined);
 } finally {app.dispose();}
}
if (saved) assert.equal(saved.value,16777216.5);
{
 const app=new c.App();
 try {
  const field=c.input('text',''); app.mount(c.column().children(field)); app.step_only(); click(app,field);
  app.text_input('héllo ✓').step_only();
  if(process.env.CUI_EXPECT_OLD) {
   assert.throws(()=>app.poll_value_notification_v1(),/unavailable/);
   assert.equal(app.interaction_notification_categories_v1(), undefined);
   assert.throws(()=>app.poll_interaction_notification_v1(),/unavailable/);
   assert.equal(app.poll_notification_v1().legacy.text,'héllo ✓');
  } else {
   assert.equal(app.poll_notification_v1().kind,'legacy');
   app.text_input('!').step_only(); app.text_input('?').step_only(); saved=app.poll_value_notification_v1();
   assert.equal(saved.kind,'text-change'); assert.equal(saved.text,'héllo ✓!');
   assert.equal(app.poll_notification_v1().legacy.text,'héllo ✓!?');
   field.label('programmatic');app.step_only();assert.equal(app.poll_value_notification_v1(),undefined);
   app.text_input('later').step_only(); assert.equal(app._dispatch(),0);
   assert.equal(saved.text,'héllo ✓!');
  }
 } finally {app.dispose();}
}
if (!process.env.CUI_EXPECT_OLD) {
 const app=new c.App();
 try {
  const first=c.item('first','First'),second=c.item('second','Second');
  const group=c.radio_group('group').children(first,second).select(first);
  app.mount(c.column().children(group));app.step_only();click(app,second);
  saved=app.poll_value_notification_v1();assert.equal(saved.kind,'selection-change');assert.equal(saved.selectedNode,second);
  click(app,first);assert.equal(app.poll_notification_v1().kind,'legacy');
  click(app,second);const handle={...saved.selectedHandle};second.remove();
  const native=require(process.env.CUI_NODE_ADDON);
  const symbol=Object.getOwnPropertySymbols(group)[0];
  const replacement=native.makeNode(app.handle,group[symbol],20,'replacement');
  const id=native.nodeId(replacement);assert.equal(id.slot,handle.slot);assert.notEqual(id.generation,handle.generation);
  const historical=app.poll_value_notification_v1();assert.deepEqual(historical.selectedHandle,handle);assert.equal(historical.selectedNode,undefined);
  assert(Object.isFrozen(historical.selectedHandle));
 } finally {app.dispose();}
}
if (!process.env.CUI_EXPECT_OLD) {
  const app = new c.App({width: 800, height: 800});
  let query, selection;
  try {
    const first = c.item('first', 'First'), second = c.item('second', 'Second');
    const group = c.combobox('group').children(first, second).select(first);
    const callbacks = [];
    group.on_change(event => callbacks.push(event));
    app.mount(c.column().children(group)).step_only();
    click(app, group);
    app.text_input('S').text_input('ec').key('down', 'enter').step_only();
    if (process.env.CUI_EXPECT_OLD_COMBOBOX) {
      assert.equal(app.supports_combobox_notifications(), false);
      assert.throws(() => app.poll_combobox_notification_v1(), /ComboBox notifications unavailable/);
      query = app.poll_value_notification_v1();
      assert.equal(query.kind, 'legacy');
      assert.equal(query.selectedNode, first);
      assert.equal(query.legacy.text, 'Sec');
      assert.equal(app._dispatch(), 1);
      assert.notDeepEqual(callbacks[0].selectedHandle, query.legacy.selectedHandle);
      assert.equal(callbacks[0].text, 'Sec');
    } else {
      assert.equal(app.supports_combobox_notifications(), true);
      second.remove();
      query = app.poll_combobox_notification_v1();
      selection = app.poll_combobox_notification_v1();
      assert.equal(query.kind, 'combobox-change');
      assert.equal(selection.kind, 'combobox-change');
      assert.equal(query.reason, 'query');
      assert.equal(selection.reason, 'selection');
      assert.equal(query.node, group);
      assert.equal(query.selectedNode, first);
      assert.equal(selection.selectedNode, undefined);
      assert.notEqual(selection.selectedHandle.slot, query.selectedHandle.slot);
      assert.deepEqual(selection.selectedHandle, selection.legacy.selectedHandle);
      assert.equal(query.frame, selection.frame);
      assert(Object.isFrozen(selection.selectedHandle));
      assert.equal(app.poll_combobox_notification_v1(), undefined);
      assert.equal(app._dispatch(), 0);
      assert.deepEqual(callbacks, []);
    }
  } finally {
    app.dispose();
  }
  if (selection) {
    assert.equal(query.query, 'Sec');
    assert.equal(selection.query, 'Sec');
  }
}
if (!process.env.CUI_EXPECT_OLD && !process.env.CUI_EXPECT_OLD_COMBOBOX) {
  const app = new c.App({width: 800, height: 800});
  const callbacks = [];
  let historic;
  try {
    const first = c.item('first', 'First');
    const menu = c.menu('menu', 'Commands').children(first).select(first)
      .on_change(event => callbacks.push(event));
    app.mount(c.column().children(menu)).step_only();
    click(app, menu);
    app.key('down', 'enter').step_only();
    if (process.env.CUI_EXPECT_OLD_MENU_COMMAND) {
      assert.equal(app.supports_menu_command_notifications(), false);
      assert.throws(() => app.poll_menu_command_notification_v1(), /Menu command notifications unavailable/);
      assert.equal(app._dispatch(), 1);
      assert.equal(callbacks.length, 1);
      assert(callbacks[0].selectedHandle.slot > 0);
    } else {
      assert.equal(app.supports_menu_command_notifications(), true);
      const command = app.poll_menu_command_notification_v1();
      assert.equal(command.kind, 'menu-command');
      assert.equal(command.node, menu);
      assert.equal(command.commandNode, first);
      assert.equal(command.legacy.type, 2);
      assert.equal(command.source, 'keyboard');
      assert.equal(command.eventIndex, 0);
      click(app, menu);
      click(app, first);
      first.remove();
      historic = app.poll_menu_command_notification_v1();
      assert.equal(historic.kind, 'menu-command');
      assert.equal(historic.source, 'pointer');
      assert.equal(historic.eventIndex, 1);
      assert.equal(historic.commandNode, undefined);
      assert.deepEqual(historic.commandHandle, command.commandHandle);
      assert.deepEqual(historic.commandHandle, historic.legacy.selectedHandle);
      assert(historic.frame > command.frame);
      assert.equal(app.poll_menu_command_notification_v1(), undefined);
      assert.equal(app._dispatch(), 0);
      assert.deepEqual(callbacks, []);
    }
  } finally {
    app.dispose();
  }
  if (historic) assert(Object.isFrozen(historic.commandHandle));
}
if (!process.env.CUI_EXPECT_OLD && !process.env.CUI_EXPECT_OLD_COMBOBOX &&
    !process.env.CUI_EXPECT_OLD_MENU_COMMAND) {
  const app = new c.App({width: 800, height: 600});
  const callbacks = [];
  try {
    const csv = c.item('csv', 'CSV');
    const menu = c.menu('export', 'Export').children(csv).on_change(event => callbacks.push(event));
    const input = c.input('name', '').on_change(event => callbacks.push(event));
    const grid = c.button('grid').label('Grid').on_click(event => callbacks.push(event));
    const layout = c.button_group('layout').children(grid).selection('multiple')
      .on_change(event => callbacks.push(event));
    app.mount(c.column().children(menu, input, layout)).step_only();
    click(app, menu);
    click(app, csv);
    click(app, input);
    app.text_input('Report').step_only();
    click(app, grid);

    const categories = app.interaction_notification_categories_v1();
    assert.deepEqual(categories, [
      'scalar', 'text', 'selection', 'attachment-action', 'dialog-action', 'dialog-close',
      'combobox-change', 'menu-command', 'date-change', 'time-change', 'color-change',
      'command', 'tree-change', 'tree-activation', 'input-submit', 'disclosure-change',
      'data-table-interaction', 'data-table-geometry', 'data-table-selection-set',
      'data-table-row-header', 'button-group-change',
    ]);
    assert(Object.isFrozen(categories));
    const next = () => app.poll_interaction_notification_v1();
    const command = next(), typedText = next(), activation = next();
    assert.equal(command.kind, 'menu-command');
    assert.equal(command.commandNode, csv);
    assert.equal(typedText.kind, 'text-change');
    assert.equal(typedText.text, 'Report');
    assert.equal(activation.kind, 'activation');
    assert.equal(activation.node, grid);
    assert(command.frame < typedText.frame && typedText.frame < activation.frame);
    grid.remove();
    const change = next();
    assert.equal(change.kind, 'button-group-change');
    assert.equal(change.node, layout);
    assert.equal(change.frame, activation.frame);
    assert.equal(change.source, 'pointer');
    assert.equal(change.activatedButton, undefined);
    assert.deepEqual(change.activatedHandle, activation.handle);
    assert.deepEqual(change.selectedHandles, [activation.handle]);
    assert.deepEqual(change.selectedButtons, [undefined]);
    assert(Object.isFrozen(change.selectedHandles));
    assert.equal(next(), undefined);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(callbacks, []);
  } finally {
    app.dispose();
  }
}
if (!process.env.CUI_EXPECT_OLD) {
  const app = new c.App({width: 800, height: 800});
  const callbacks = [];
  let day, clock, accent, chosen;
  const partial = process.env.CUI_EXPECT_PARTIAL_INTERACTIONS || process.env.CUI_EXPECT_OLD_COMBOBOX ||
    process.env.CUI_EXPECT_OLD_MENU_COMMAND;
  try {
    const calendar = c.calendar('calendar').date_value(2024, 2, 27);
    const time = c.time_field('opens').time_value(9, 45, 30);
    const color = c.color_picker('accent').color_rgba(0xff0000ff);
    const date = c.date_picker('launch').date_value(2024, 2, 27);
    const save = c.button('save').label('Save').on_click(event => callbacks.push(event));
    for (const picker of [calendar, time, color, date]) {
      picker.on_change(event => callbacks.push(event));
    }
    app.mount(c.column().children(calendar, time, color, date, save)).step_only();
    clickBounds(app, calendar.calendar_day_bounds(2024, 2, 29));
    click(app, save);
    clickBounds(app, time.bounds(), .22);
    for (let i = 0; i < 2; i++) app.key('down', 'up').key('up', 'up');
    app.step_only();
    clickBounds(app, color.color_part_bounds(3));
    click(app, date);
    for (const key of ['right', 'enter']) app.key('down', key).key('up', key).step_only();
    calendar.date_value(2024, 1, 1);
    time.time_value(18, 0);
    color.color_rgba(0x12345678);
    date.date_value(2024, 1, 1);
    app.step_only();

    const records = Array.from({length: 5}, () => app.poll_interaction_notification_v1());
    let activation;
    [day, activation, clock, accent, chosen] = records;
    assert.deepEqual(records.map(record => record.kind), partial ?
      ['legacy', 'activation', 'legacy', 'legacy', 'legacy'] :
      ['date-change', 'activation', 'time-change', 'color-change', 'date-change']);
    assert.deepEqual(records.map(record => record.node), [calendar, save, time, color, date]);
    for (let i = 1; i < records.length; i++) assert(records[i-1].frame < records[i].frame);
    assert.equal(activation.kind, 'activation');
    assert.deepEqual([day, clock, accent, chosen].map(event => event.legacy.text),
      ['2024-02-29', '11:45:30', '#FF000080', '2024-02-28']);
    assert.equal(app.poll_interaction_notification_v1(), undefined);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(callbacks, []);
  } finally {
    app.dispose();
  }
  if (!partial) {
    assert.deepEqual(day.date, [2024, 2, 29]);
    assert.deepEqual(clock.time, [11, 45, 30]);
    assert.equal(accent.rgba, 0xff000080);
    assert.deepEqual(chosen.date, [2024, 2, 28]);
    assert(Object.isFrozen(day.date) && Object.isFrozen(clock.time) && Object.isFrozen(accent));
  }
}
if (process.env.CUI_EXPECT_PARTIAL_INTERACTIONS) {
  const app = new c.App();
  try {
    assert.deepEqual(app.interaction_notification_categories_v1(), ['scalar', 'text', 'selection']);
    const input = c.input('name', '');
    const target = c.item('export', 'Export');
    const palette = c.command('actions').children(c.item('open', 'Open'), target);
    app.mount(c.column().children(input, palette)).step_only();
    click(app, input);
    app.text_input('Older provider').step_only();
    const typed = app.poll_interaction_notification_v1();
    assert.equal(typed.kind, 'text-change');
    assert.equal(typed.text, 'Older provider');
    palette.label('export');
    app.step_only();
    clickBounds(app, palette.item_bounds(target));
    const next = () => app.poll_interaction_notification_v1();
    const selection = next(), query = next(), clickEvent = next();
    assert.deepEqual([selection.kind, query.kind, clickEvent.kind], ['legacy', 'legacy', 'activation']);
    assert.equal(selection.legacy.text, 'export');
    assert.equal(query.legacy.text, 'export');
    assert.equal(clickEvent.node, target);
    assert.equal(app.poll_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
}
if (!process.env.CUI_EXPECT_OLD && !process.env.CUI_EXPECT_OLD_COMBOBOX &&
    !process.env.CUI_EXPECT_OLD_MENU_COMMAND && !process.env.CUI_EXPECT_PARTIAL_INTERACTIONS) {
  const app = new c.App({width: 640, height: 480});
  const calls = [];
  let query, selection, action;
  try {
    const first = c.item('open', 'Open');
    const second = c.item('resume', 'Résumé').on_click(event => calls.push(event));
    const palette = c.command('actions').children(first, second).on_change(event => calls.push(event));
    const save = c.button('save').label('Save');
    app.mount(c.column().children(palette, save)).step_only();
    palette.label('  résumé ');
    app.step_only();
    clickBounds(app, palette.item_bounds(second));
    click(app, save);

    const next = () => app.poll_interaction_notification_v1();
    selection = next();
    query = next();
    action = next();
    const other = next();
    assert.deepEqual([selection.kind, selection.reason, selection.query, selection.source],
      ['command', 'selection', '  résumé ', 'programmatic']);
    assert.equal(selection.node, palette);
    assert.equal(selection.relatedNode, second);
    assert.equal(selection.eventIndex, undefined);
    assert.equal(query.reason, 'query');
    assert.equal(query.frame, selection.frame);
    assert.deepEqual(query.relatedHandle, selection.relatedHandle);
    assert.deepEqual([action.reason, action.source, action.eventIndex], ['activate', 'pointer', 1]);
    assert.equal(action.node, second);
    assert.equal(action.relatedNode, palette);
    assert.equal(action.query, undefined);
    assert.equal(other.node, save);
    assert.equal(app._dispatch(), 0);
    assert.deepEqual(calls, []);

    clickBounds(app, palette.item_bounds(second));
    assert.equal(app._dispatch(), 1);
    assert.equal(calls[0].node, second);
  } finally {
    app.dispose();
  }
  assert.equal(query.query, '  résumé ');
  assert.deepEqual(action.handle, selection.relatedHandle);
  assert(Object.isFrozen(query) && Object.isFrozen(action.relatedHandle));
}
console.log('owning value and interaction notifications real queue PASS');
