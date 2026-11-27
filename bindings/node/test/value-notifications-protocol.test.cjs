'use strict';
// Synthetic native provider; does not claim these values arose from UI input.
const assert=require('node:assert/strict');const c=require('..');const app=new c.App();
try {
 const mode=process.env.CUI_VALUE_FIXTURE || 'edges';
 const unified=process.env.CUI_TEST_INTERACTION==='1';
 const poll=()=>unified?app.poll_interaction_notification_v1():app.poll_value_notification_v1();
 if (mode === 'command-bad-index') {
  assert.deepEqual(app.interaction_notification_categories_v1(), ['command']);
  assert.throws(poll, /invalid Command notification/);
 } else if (mode === 'tree-bad-expansion') {
  assert.deepEqual(app.interaction_notification_categories_v1(), ['tree-change']);
  assert.throws(poll, /invalid Tree expansion notification/);
 } else if (mode === 'tree-activation-bad-owner') {
  assert.deepEqual(app.interaction_notification_categories_v1(), ['tree-activation']);
  assert.throws(poll, /invalid Tree activation notification/);
 } else if (mode.startsWith('picker-')) {
  const category = {'picker-bad-date': 'date-change', 'picker-bad-color': 'color-change'}[mode] ||
    'time-change';
  assert.deepEqual(app.interaction_notification_categories_v1(), [category]);
  if (mode === 'picker-subset') {
   const typed = poll(), legacy = poll();
   assert.equal(typed.kind, 'time-change');
   assert.deepEqual(typed.time, [23, 59, 59]);
   assert.equal(legacy.kind, 'legacy');
   assert.equal(legacy.legacy.value, 0xffabcd80);
   assert(typed.frame < legacy.frame);
   assert.equal(poll(), undefined);
  } else {
   assert.throws(poll, /invalid (Date change|Time change|Color change|V1 notification)/);
  }
 } else {
  if(unified) assert.deepEqual(app.interaction_notification_categories_v1(),
  mode==='size'?undefined:mode==='base-only'?[]:['scalar','text','selection']);
 if(unified && mode==='base-only') {
  assert.equal(poll().kind,'legacy');
 } else if(unified && mode==='size') {
  let activations=0;
  const button=c.button('save').label('Save').on_click(()=>activations++);
  app.mount(c.column().children(button)).step_only();
  const {x,y,width,height}=button.bounds();
  app.pointer('down',x+width/2,y+height/2).pointer('up',x+width/2,y+height/2).step_only();
  assert.throws(poll,/layout/);
  assert.equal(app._dispatch(),1);
  assert.equal(activations,1);
 } else if(['size','unavailable','missing','limit','zero','repeat','tag','kind','utf8','nul','flags'].includes(mode)) {
  assert.throws(poll,/unavailable|layout|limit|capacity|invalid/);
 } else {
  const events=[];let e;while((e=poll())!==undefined)events.push(e);
  assert.deepEqual(events.map(x=>x.frame),[(1n<<53n)-1n,1n<<53n,(1n<<53n)+1n,(1n<<64n)-1n]);
  assert.deepEqual(events.map(x=>x.kind),['scalar-change','text-change','selection-change','selection-change']);
  assert.equal(events[0].value,16777216.5);assert.equal(events[1].text.length,mode==='capacity'?8192:3);
  assert.deepEqual(events[2].selectedHandle,{slot:0xffffffff,generation:0xffffffff});assert.equal(events[2].selectedNode,undefined);
 }
 }
}finally{app.dispose();}
