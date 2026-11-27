'use strict';
const assert = require('node:assert/strict');
const c = require('..');
function click(app,node) {const r=node.bounds(); app.pointer('down',r.x+r.width/2,r.y+r.height/2).pointer('up',r.x+r.width/2,r.y+r.height/2).step_only();}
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
      'combobox-change', 'menu-command', 'button-group-change',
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
if (process.env.CUI_EXPECT_PARTIAL_INTERACTIONS) {
  const app = new c.App();
  try {
    assert.deepEqual(app.interaction_notification_categories_v1(), ['scalar', 'text', 'selection']);
    const input = c.input('name', '');
    app.mount(c.column().children(input)).step_only();
    click(app, input);
    app.text_input('Older provider').step_only();
    const typed = app.poll_interaction_notification_v1();
    assert.equal(typed.kind, 'text-change');
    assert.equal(typed.text, 'Older provider');
    assert.equal(app.poll_notification_v1(), undefined);
  } finally {
    app.dispose();
  }
}
console.log('owning value and interaction notifications real queue PASS');
