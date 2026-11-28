'use strict';
const assert=require('node:assert/strict');
const c=require('../index.cjs');
function press(app,node) { const {x,y,width,height}=node.bounds();app.pointer('down',x+width/2,y+height/2).pointer('up',x+width/2,y+height/2).step(); }

function checkOlderEditShortcutProvider() {
  const app = new c.App();
  try {
    assert.equal(app.supports_edit_shortcuts(), false);
    const field = c.input('legacy').suppress_edit_keys([['a', 2]]);
    const root = c.column().children(field);
    assert.throws(() => app.mount(root), /cui_bridge_set_suppressed_edit_keys_v1/);
    assert.equal(field.owner, null);
    field.suppress_edit_keys();
    app.mount(root).step();
    assert.equal(field.suppress_edit_keys(), field);
    assert.throws(() => field.suppress_edit_keys([['a', 2]]), /cui_bridge_set_suppressed_edit_keys_v1/);
    assert.throws(() => app.key('down', 'end'), /cui_bridge_set_suppressed_edit_keys_v1/);
    press(app, field);
    app.text_input('Legacy').key('down', 'left').text_input('!').step();
    assert.equal(field.current_text(), 'Legac!y');
  } finally {
    app.dispose();
  }
}

if (process.env.CUI_EXPECT_LEGACY_EDIT_SHORTCUTS === '1') {
  checkOlderEditShortcutProvider();
  console.log('PASS legacy provider keeps ordinary key input after edit override preflight');
  process.exit(0);
}

for(const name of ['checkbox','radio','switch_control','toggle']) {
  const app=new c.App({width:800,height:800}), events=[];
  const first=c[name]('first','First').on_change(e=>events.push(e));
  const second=c[name]('second','Disabled').disabled();
  app.mount(c.column().children(first,second)).step();press(app,first);
  assert.equal(first.is_checked(),true);assert.equal(events[0].checked,true);
  press(app,second);assert.equal(second.is_checked(),false);assert.equal(events.length,1);app.dispose();
}
{
  const app=new c.App(),s=c.slider('slider').range(10,100,5).value(30),n=c.number_input('num').range(-100,100,1).value(-20),p=c.progress('progress').value(.5),b=c.badge('badge','Ready');
  app.mount(c.column().children(s,n,p,b)).step();assert.equal(s.current_value(),30);assert.equal(n.current_value(),-20);assert.equal(p.current_value(),.5);assert.ok(b.bounds().width>0);assert.throws(()=>s.value(NaN));app.dispose();
}
for(const name of ['input','textarea']) {
  const app=new c.App(),events=[],f=c[name]('field').on_change(e=>events.push(e.text));
  app.mount(c.column().children(f)).step();press(app,f);app.text_input('é').step();app.text_input('✓').step();
  assert.equal(f.current_text(),'é✓');assert.deepEqual(events,['é','é✓']);assert.throws(()=>app.text_input('bad\0text'));app.dispose();assert.throws(()=>f.current_text());
}

for (const name of ['input', 'textarea', 'editor', 'input_group']) {
  const app = new c.App({height: 480}), changes = [];
  const ctrl = 2, shift = 1, meta = 8;
  try {
    assert.equal(app.supports_edit_shortcuts(), true);
    const provided = [['a', ctrl], ['left', ctrl]];
    const field = c[name]('title', 'Release notes').suppress_edit_keys(provided)
      .on_change(event => changes.push(event));
    const other = c.input('other', 'Unchanged');
    provided[0][1] = meta;
    provided.length = 0;
    app.mount(c.column().children(field, other)).step();
    press(app, field);
    assert.throws(() => field.suppress_edit_keys([['end', 0], ['a', 0]]), /Ctrl or Meta/);
    app.key('down', 'end').key('down', 'left', ctrl).key('down', 'a', ctrl, true)
      .text_input(' updated').step();
    assert.equal(field.current_text(), 'Release notes updated');
    assert.equal(changes.length, 1);
    assert.equal(changes[0].node, field);
    assert.equal(changes[0].text, 'Release notes updated');

    press(app, other);
    app.key('down', 'a', ctrl).text_input('Other').step();
    assert.equal(other.current_text(), 'Other');
    press(app, field);
    app.key('down', 'a', ctrl | shift).text_input('Shift works').step();
    assert.equal(field.current_text(), 'Shift works');
    assert.equal(field.suppress_edit_keys(), field);
    app.key('down', 'a', ctrl).text_input('Restored').step();
    assert.equal(field.current_text(), 'Restored');
    assert.equal(changes.length, 3);
  } finally {
    app.dispose();
  }
}

{
  const app = new c.App();
  const field = c.number_input('quantity').range(0, 99, 1).value(12);
  try {
    app.mount(c.column().children(field)).step();
    press(app, field);
    field.suppress_edit_keys([['up', 0]]);
    assert.equal(app.key('down', 'up').step(), 0);
    assert.equal(field.current_value(), 12);
    field.suppress_edit_keys([]);
    app.key('down', 'up').step();
    assert.equal(field.current_value(), 13);
  } finally {
    app.dispose();
  }
  assert.throws(() => field.suppress_edit_keys(), /disposed/);
}

{
  const app = new c.App();
  try {
    const field = c.input('setting').suppress_edit_keys([['a', 2]]);
    const settings = c.settings('settings').children(
      c.item('page').children(c.item('group').children(field)));
    assert.throws(() => app.mount(c.column().children(settings)), /Settings fields/);
    assert.equal(field.owner, null);
    for (const invalid of [[['tab', 0]], [['end', 16]], [['left', true]], [['a']],
                           Array(33).fill(['home', 0]), Array(1), null])
      assert.throws(() => c.input('invalid').suppress_edit_keys(invalid));
    assert.throws(() => c.button('not-a-field').suppress_edit_keys(), /requires Input/);
  } finally {
    app.dispose();
  }
}

{
  const supports = c.App.prototype.supports_edit_shortcuts;
  try {
    c.App.prototype.supports_edit_shortcuts = () => false;
    checkOlderEditShortcutProvider();
  } finally {
    c.App.prototype.supports_edit_shortcuts = supports;
  }
}

function checkOlderInputProvider() {
  const app = new c.App();
  try {
    assert.equal(app.supports_input_layout(), false);
    const field = c.input('city').placeholder('Enter a city').input_layout({width: -1});
    const root = c.column().children(field);
    assert.throws(() => app.mount(root), /cui_bridge_input_set_placeholder_v1/);
    field.placeholder('');
    assert.throws(() => app.mount(root), /cui_bridge_input_configure_layout_v1/);
    field.input_layout(null);
    app.mount(root).step();
    assert.throws(() => field.placeholder('Enter a city'), /cui_bridge_input_set_placeholder_v1/);
    assert.throws(() => field.input_layout({readonly: true}), /cui_bridge_input_configure_layout_v1/);
    press(app, field);
    app.text_input('Legacy').step();
    assert.equal(field.current_text(), 'Legacy');
  } finally {
    app.dispose();
  }
}

if (process.env.CUI_EXPECT_LEGACY_INPUT === '1') {
  checkOlderInputProvider();
  console.log('PASS legacy provider keeps Input editing');
  process.exit(0);
}

{
  const app = new c.App({width: 640, height: 400}), changes = [];
  try {
    assert.equal(app.supports_input_layout(), true);
    const options = {width: 180, design_size: 'xs', readonly: true, text_align: 'center'};
    const field = c.input('city').placeholder('Enter a city').input_layout(options)
      .on_change(event => changes.push(event));
    options.width = 200;
    app.mount(c.column().children(field)).step();
    const laidOut = field.bounds();
    assert.equal(laidOut.width, 180);
    assert.equal(laidOut.height, 20);
    press(app, field);
    assert.equal(app.text_input('ignored').step(), 0);
    assert.equal(field.current_text(), '');
    for (const invalid of [{width: NaN}, {height: -1}, {width: 1e-60}, {design_size: 'medium'},
                            {text_align: 'middle'}, {readonly: 1}, {unexpected: 1}])
      assert.throws(() => field.input_layout(invalid));
    for (const invalid of ['bad\0hint', 'é'.repeat(2049)])
      assert.throws(() => field.placeholder(invalid));
    assert.equal(app.step(), 0);
    assert.deepEqual(field.bounds(), laidOut);

    field.input_layout({width: -1, height: 56, design_size: 'xl', text_align: 'end'});
    assert.equal(app.text_input('Z').text_input('ürich').step(), 1);
    assert.equal(field.bounds().width, 608);
    assert.equal(field.bounds().height, 56);
    field.input_layout(null);
    assert.equal(app.step(), 0);
    assert.equal(field.bounds().width, 280);
    assert.equal(field.bounds().height, 32);
    assert.equal(changes.length, 1);
    assert.equal(changes[0].node, field);
    assert.equal(changes[0].text, 'Zürich');
    assert.equal(field.current_text(), 'Zürich');
    field.placeholder('');
    assert.equal(app.step(), 0);
    assert.throws(() => c.textarea('note').placeholder('Use detail'));
  } finally {
    app.dispose();
  }
}
{
  const supports = c.App.prototype.supports_input_layout;
  try {
    c.App.prototype.supports_input_layout = () => false;
    checkOlderInputProvider();
  } finally {
    c.App.prototype.supports_input_layout = supports;
  }
}

function checkOlderTextareaProvider() {
  const app = new c.App();
  try {
    assert.equal(app.supports_textarea_layout(), false);
    const notes = c.textarea('notes').detail('Write a note');
    const root = c.column().children(notes);
    assert.throws(() => app.mount(root), /cui_bridge_textarea_configure_layout_v1/);
    notes.detail('').textarea_layout({rows: 4});
    assert.throws(() => app.mount(root), /cui_bridge_textarea_configure_layout_v1/);
    notes.textarea_layout(null);
    app.mount(root).step();
    press(app, notes);
    app.text_input('Legacy').step();
    assert.equal(notes.current_text(), 'Legacy');
    assert.throws(() => notes.textarea_layout({readonly: true}), /cui_bridge_textarea_configure_layout_v1/);
    assert.throws(() => notes.detail('Write a note'), /cui_bridge_textarea_configure_layout_v1/);
    app.text_input('!').step();
    assert.equal(notes.current_text(), 'Legacy!');
  } finally {
    app.dispose();
  }
}

if (process.env.CUI_EXPECT_LEGACY_TEXTAREA === '1') {
  checkOlderTextareaProvider();
  console.log('PASS legacy provider keeps Textarea editing');
  process.exit(0);
}

{
  const app = new c.App({width: 640, height: 400});
  try {
    assert.equal(app.supports_textarea_layout(), true);
    const text = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';
    const events = [];
    const config = {width: 90, auto_grow: true, max_rows: 5, readonly: true};
    const notes = c.textarea('notes', text).detail('Write a note').textarea_layout(config)
      .on_change(event => events.push(event));
    const next = c.input('next').on_change(event => events.push(event));
    config.width = 120;
    app.mount(c.column().children(notes, next)).step();
    const wrapped = notes.bounds();
    assert.equal(wrapped.width, 90);
    press(app, notes);
    assert.equal(app.text_input('ignored').step(), 0);
    assert.equal(notes.current_text(), text);
    for (const invalid of [{width: NaN}, {rows: true}, {height: -1}, {min_rows: 8, max_rows: 2},
                            {readonly: 1}, {unexpected: 1}]) {
      assert.throws(() => notes.textarea_layout(invalid));
    }
    assert.throws(() => notes.detail('bad\0text'));
    assert.equal(app.step(), 0);
    assert.deepEqual(notes.bounds(), wrapped);

    notes.textarea_layout({width: 90, auto_grow: true, no_wrap: true, no_indent: true});
    assert.equal(app.step(), 0);
    assert.ok(notes.bounds().height < wrapped.height);
    assert.equal(app.text_input('é').step(), 1);
    assert.equal(events[0].node, notes);
    assert.match(events[0].text, /é/);
    assert.equal(app.key('down', 'tab').step(), 0);
    assert.equal(app.text_input('Next').step(), 1);
    assert.equal(events[1].node, next);
    assert.equal(events[1].text, 'Next');

    notes.textarea_layout({width: -1, height: 105});
    assert.equal(app.step(), 0);
    assert.equal(notes.bounds().width, 608);
    assert.equal(notes.bounds().height, 105);
    notes.textarea_layout(null).detail('');
    assert.equal(app.step(), 0);
    assert.equal(notes.bounds().width, 280);
    assert.equal(notes.current_text(), events[0].text);
  } finally {
    app.dispose();
  }
}
{
  const supports = c.App.prototype.supports_textarea_layout;
  try {
    c.App.prototype.supports_textarea_layout = () => false;
    checkOlderTextareaProvider();
  } finally {
    c.App.prototype.supports_textarea_layout = supports;
  }
}
console.log('PASS real component state, disabled, ranges and UTF-8 callbacks');

{
 const app=new c.App({width:800,height:800}),events=[];
 const a=c.item('a','First'),b=c.item('b','Second');
 const group=c.radio_group('group').children(a,b).select(a).on_change(e=>events.push(e));
 const content=c.label('Expanded'),fold=c.item('fold','Details').children(content);
 app.mount(c.column().children(group,c.accordion('accordion').children(fold))).step();
 assert.equal(group.selected(),a);press(app,b);assert.equal(group.selected(),b);assert.ok(events[0].selectedHandle.generation>0);
 assert.throws(()=>content.bounds());press(app,fold);assert.ok(content.bounds().width>0);assert.throws(()=>group.select(c.item('foreign')));app.dispose();
}
for(const name of ['collapsible','tabs']) {
 const app=new c.App(),content=c.label('Panel');
 const node=name==='tabs'?c.tabs('tabs').children(c.item('tab','Tab').children(content)):c.collapsible('fold','Details').children(content).open();
 if(name==='tabs')node.select(node.childrenValue[0]);
 app.mount(c.column().children(node,c.alert('alert','Notice').detail('More detail'))).step();assert.ok(content.bounds().width>0);app.dispose();
}

{
 const app=new c.App(),events=[],a=c.item('apple','Apple'),b=c.item('banana','Banana');
 const field=c.select('fruit','Fruit').detail('Choose').children(a,b).on_change(e=>events.push(e));
 const combo=c.combobox('search','Ch').detail('Search').children(c.item('cherry','Cherry'));
 app.mount(c.column().children(field,combo)).step();press(app,field);press(app,b);assert.equal(field.selected(),b);assert.ok(events[0].selectedHandle.generation>0);
 press(app,combo);app.text_input('e').step();assert.equal(combo.current_text(),'Che');app.dispose();
}

{
 const app=new c.App(),events=[],option=c.item('csv','Export CSV');
 const node=c.dropdown_button('export','Export').children(option).on_click(e=>events.push(e)).on_change(e=>events.push(e));
 app.mount(c.column().children(node)).step();
 for(const part of ['action','menu']) {const {x,y,width,height}=node.part_bounds(part);app.pointer('down',x+width/2,y+height/2).pointer('up',x+width/2,y+height/2).step();}
 assert.equal(events.length,1);press(app,option);assert.equal(events.length,2);assert.ok(events[1].selectedHandle.generation>0);app.dispose();
}
