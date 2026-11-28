'use strict';
const test=require('node:test'),assert=require('node:assert/strict');
const c=require('..'),native=require(process.env.CUI_NODE_ADDON);
function enter(app){app.key('down','enter').key('up','enter').step_only();}
function tab(app){app.key('down','tab').key('up','tab').step_only();}
function click(app, node) {
  const {x, y, width, height} = node.bounds();
  assert.ok(width > 0 && height > 0);
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
}
const current = {skip: process.env.CUI_TEST_LEGACY_ATTACHMENT_ACTIONS === '1'};
test('owned Attachment actions use real keyboard input and shared FIFO',{skip:process.env.CUI_TEST_LEGACY_ATTACHMENT_ACTIONS==='1'},()=>{
 const app=new c.App();let saved;
 try {
  const card=c.attachment('file','Plan.pdf').detail('Failed').attachment_status('failed').attachment_actions({open:true,remove:true,retry:true});
  app.mount(c.column().children(card)).step_only().step_only();tab(app);enter(app);
  saved=app.poll_component_notification_v1();
  assert.equal(saved.kind,'attachment-action');assert.equal(saved.action,'open');assert.equal(saved.part,'card');assert.equal(saved.source,'keyboard');assert.equal(saved.eventIndex,0);assert.equal(typeof saved.frame,'bigint');assert.equal(saved.node,card);assert.ok(Object.isFrozen(saved));
  enter(app);assert.equal(app.poll_value_notification_v1().kind,'legacy');
  tab(app);enter(app);assert.equal(app.poll_component_notification_v1().action,'retry');
  tab(app);enter(app);assert.equal(app.poll_component_notification_v1().action,'remove');
  card.attachment_actions();enter(app);assert.equal(app.poll_component_notification_v1(),undefined);
 } finally {app.dispose();}
 assert.equal(saved.action,'open');
});
test('unavailable action capability preflights mount and never drains pending input',{skip:process.env.CUI_TEST_LEGACY_ATTACHMENT_ACTIONS==='1'},()=>{
 const app=new c.App();const original=native.attachmentActions;
 try {
  for(const options of [{open:1},{remove:null},{retry:'yes'},{bogus:true},null]) {
   assert.throws(()=>c.attachment().attachment_actions(options));
  }
  const card=c.attachment('file','Plan.pdf').attachment_actions({open:true});
  app.mount(c.column().children(card)).step_only().step_only();tab(app);enter(app);
  native.attachmentActions=undefined;
  assert.equal(app.supports_attachment_actions(),false);
  assert.throws(()=>app.poll_component_notification_v1(),/unavailable/);
  assert.throws(()=>card.attachment_actions(),/unavailable/);
  const other=c.attachment('other','Other').attachment_actions({open:true});
  const empty=new c.App();try{assert.throws(()=>empty.mount(c.column().children(other)),/unavailable/);assert.equal(empty.root,null);}finally{empty.dispose();}
  assert.equal(app.root.childrenValue[0],card);
  native.attachmentActions=original;
  assert.equal(app.poll_component_notification_v1().action,'open');
 }finally{native.attachmentActions=original;app.dispose();}
});

test('Attachment callbacks receive immutable snapshots in the shared dispatch order', current, () => {
  const calls = [];
  const card = c.attachment('file', 'Plan.pdf').attachment_actions({open: true})
    .on_attachment_action(function (event) {
      assert.equal(this, card);
      calls.push(event);
    });
  const grid = c.button('Grid').on_click(event => calls.push(event));
  const layout = c.button_group('layout').selection('single').children(grid)
    .on_change(event => calls.push(event));
  const app = new c.App();
  try {
    assert.equal(app.supports_attachment_action_callbacks(), true);
    app.mount(c.column().children(card, layout)).step_only().step_only();
    tab(app);
    enter(app);
    click(app, grid);
    click(app, card);
    assert.deepEqual(calls, []);
    assert.equal(app.step(), 4);
    const [keyboard, clicked, changed, pointer] = calls;
    assert.equal(clicked.node, grid);
    assert.equal(changed.node, layout);
    assert.ok(keyboard.frame < BigInt(clicked.frame) && BigInt(changed.frame) < pointer.frame);
    for (const [notification, source, index] of [[keyboard, 'keyboard', 0], [pointer, 'pointer', 1]]) {
      assert.equal(notification.node, card);
      assert.deepEqual([notification.kind, notification.action, notification.part],
        ['attachment-action', 'open', 'card']);
      assert.deepEqual([notification.source, notification.eventIndex], [source, index]);
      assert.equal(notification.legacy.value, 1);
      assert.ok(Object.isFrozen(notification) && Object.isFrozen(notification.handle));
    }

    enter(app);
    assert.equal(app.poll_component_notification_v1().action, 'open');
    enter(app);
    assert.equal(app.poll_value_notification_v1().kind, 'legacy');
    assert.equal(app.step(), 0);
    assert.equal(calls.length, 4);

    click(app, card);
    card.attachment_actions();
    assert.equal(app.step(), 1);
    click(app, card);
    assert.equal(app.step(), 0);
    assert.equal(calls.length, 5);
  } finally {
    app.dispose();
  }
  assert.equal(calls[0].frame > 0n, true);
  assert.throws(() => card.on_attachment_action(() => {}), /disposed/);
});

test('a registered handler leaves the action mask unchanged', current, () => {
  const card = c.attachment('file', 'Plan.pdf').on_attachment_action(() => {
    assert.fail('a passive Attachment dispatched an action');
  });
  const app = new c.App();
  try {
    app.mount(c.column().children(card)).step_only().step_only();
    click(app, card);
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
});

test('registration and clearing respect the active drain', current, () => {
  const calls = [];
  const card = c.attachment('file', 'Plan.pdf').attachment_actions({open: true});
  const status = c.input('status', 'Ready');
  const enable = c.button('Handle file actions').on_click(() => card.on_attachment_action(event => {
    calls.push(event.action);
    status.label('Opened');
    card.on_attachment_action(null);
  }));
  const app = new c.App();
  try {
    assert.throws(() => enable.on_attachment_action(() => {}), /requires Attachment/);
    assert.throws(() => card.on_attachment_action('open'), /requires a callback/);
    app.mount(c.column().children(enable, card, status)).step_only().step_only();
    click(app, enable);
    click(app, card);
    assert.equal(app.step(), 1);
    assert.deepEqual(calls, []);
    click(app, card);
    click(app, card);
    assert.equal(app.step(), 1);
    assert.deepEqual(calls, ['open']);
    assert.equal(status.current_text(), 'Opened');
    assert.equal(app.step(), 0);
  } finally {
    app.dispose();
  }
});

test('an older addon can poll Attachment actions without callback support', current, () => {
  const app = new c.App();
  const original = native.typedDispatchCategories;
  try {
    const card = c.attachment('file', 'Plan.pdf').attachment_actions({open: true})
      .on_attachment_action(() => assert.fail('unsupported callback ran'));
    const root = c.column().children(card);
    native.typedDispatchCategories = handle => original(handle) & ~(1 << 8);
    assert.equal(app.supports_attachment_actions(), true);
    assert.equal(app.supports_attachment_action_callbacks(), false);
    assert.throws(() => app.mount(root), /unavailable for callbacks/);
    assert.equal(app.root, null);
    card.on_attachment_action(null);
    app.mount(root).step_only().step_only();
    tab(app);
    enter(app);
    assert.throws(() => card.on_attachment_action(() => {}), /unavailable for callbacks/);
    assert.equal(app.poll_component_notification_v1().action, 'open');
    assert.equal(app.step(), 0);
  } finally {
    native.typedDispatchCategories = original;
    app.dispose();
  }
});

test('legacy runtime retains ordinary Attachment and old poll', {skip:process.env.CUI_TEST_LEGACY_ATTACHMENT_ACTIONS!=='1'},()=>{
 const app=new c.App();try{
  assert.equal(app.supports_attachment_actions(),false);
  assert.equal(app.supports_attachment_action_callbacks(),false);
  const card=c.attachment('legacy','Legacy').attachment_actions({open:true}).attachment_actions()
    .on_attachment_action(() => assert.fail('legacy callback ran'));
  const root=c.column().children(card);
  assert.throws(()=>app.mount(root),/unavailable for callbacks/);
  assert.equal(app.root,null);
  card.on_attachment_action(null);
  app.mount(root).step_only();
  assert.throws(()=>card.on_attachment_action(()=>{}),/unavailable for callbacks/);
  assert.throws(()=>card.attachment_actions({open:true}),/unavailable/);
  assert.throws(()=>app.poll_component_notification_v1(),/unavailable/);
  assert.equal(app.poll_value_notification_v1(),undefined);
 }finally{app.dispose();}
});
