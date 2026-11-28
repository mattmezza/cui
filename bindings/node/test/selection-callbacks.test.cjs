'use strict';
const assert = require('node:assert/strict');
const test = require('node:test');
const cui = require('..');

const fixture = process.env.CUI_VALUE_FIXTURE;
const oldAddon = process.env.CUI_EXPECT_NO_SELECTION_CALLBACKS;
const current = {skip: Boolean(fixture || oldAddon)};
const unexpected = () => assert.fail('unexpected change');

function choices(factory) {
  const first = cui.item('first', 'First');
  const second = cui.item('second', 'Second');
  return {first, second, owner: factory('choices').children(first, second).select(first)};
}

function queueClick(app, {x, y, width, height}) {
  const cx = x + width / 2;
  const cy = y + height / 2;
  return app.pointer('down', cx, cy).pointer('up', cx, cy);
}

function click(app, node) {
  queueClick(app, node.bounds()).step_only();
}

for (const factory of [cui.radio_group, cui.tabs, cui.select, cui.list_view, cui.stepper]) {
  test(factory.name + ' snapshots applied selection and preserves ordinary Change', current, () => {
    const app = new cui.App({width: 640, height: 540});
    const {owner, first, second} = choices(factory);
    const seen = [];
    function chooseSecond() {
      if (factory === cui.select) click(app, owner);
      if (factory === cui.stepper) queueClick(app, owner.numeric_part_bounds(2)).step_only();
      else click(app, second);
    }
    try {
      assert(app.supports_selection_change_callbacks());
      owner.on_change(unexpected).on_selection_change(function (event) {
        assert.equal(this, owner);
        seen.push(event);
      });
      app.mount(cui.column().children(owner)).step_only();
      assert.equal(app.step(), 0);
      chooseSecond();
      assert.equal(owner.selected(), second);
      owner.select(first); // The queued snapshot must survive a later write.
      assert.deepEqual(seen, []);
      assert.equal(app.step(), 1);
      assert.equal(app.step(), 0);
      const [notice] = seen;
      assert.equal(notice.kind, 'selection-change');
      assert.equal(notice.node, owner);
      assert.equal(notice.selectedNode, second);
      assert.equal(notice.legacy.value, notice.selectedHandle.slot);
      assert.deepEqual(notice.selectedHandle, notice.legacy.selectedHandle);
      assert(notice.hasFrame && typeof notice.frame === 'bigint');
      assert(Object.isFrozen(notice) && Object.isFrozen(notice.selectedHandle));

      owner.disabled().on_selection_change(unexpected);
      app.step_only();
      if (factory === cui.select) click(app, owner);
      else chooseSecond();
      assert.equal(app.step(), 0);
      owner.disabled(false).on_selection_change(null).on_change(event => seen.push(event));
      app.step_only();
      chooseSecond();
      assert.equal(app.step(), 1);
      assert.equal(seen[1].kind, undefined);
      assert.deepEqual(seen[1].selectedHandle, notice.selectedHandle);
    } finally {
      app.dispose();
    }
    assert.equal(seen[0].selectedHandle.slot, seen[1].value);
  });
}

test('keyboard selection keeps the old Item generation after removal and reuse', current, () => {
  const app = new cui.App();
  const {owner, first, second} = choices(cui.radio_group);
  const seen = [];
  try {
    owner.on_selection_change(event => seen.push(event));
    app.mount(cui.column().children(owner)).step_only();
    click(app, second);
    const original = app.poll_value_notification_v1().selectedHandle;
    click(app, first);
    assert.equal(app.poll_value_notification_v1().selectedNode, first);
    app.key('down', 'down').step_only();
    assert.equal(owner.selected(), second);
    second.remove();
    const native = require(process.env.CUI_NODE_ADDON);
    const nodeHandle = Object.getOwnPropertySymbols(owner)[0];
    const replacement = native.makeNode(app.handle, owner[nodeHandle], first.kind, 'replacement');
    const reused = native.nodeId(replacement);
    assert.equal(reused.slot, original.slot);
    assert.notEqual(reused.generation, original.generation);
    app.nodes.set(reused.slot + ':' + reused.generation, cui.item('replacement', 'Replacement'));
    assert.equal(app.step(), 1);
    assert.deepEqual(seen[0].selectedHandle, original);
    assert.equal(seen[0].selectedNode, undefined);
  } finally {
    app.dispose();
  }
});

test('Select keeps a net-zero frame silent', current, () => {
  const app = new cui.App();
  const {owner, first, second} = choices(cui.select);
  try {
    owner.on_selection_change(unexpected).on_change(unexpected);
    app.mount(cui.column().children(owner)).step_only();
    click(app, owner);
    queueClick(app, second.bounds());
    queueClick(app, first.bounds());
    assert.equal(app.step(), 0);
    assert.equal(owner.selected(), first);
  } finally {
    app.dispose();
  }
});

test('selection shares FIFO ordering with Submit, Text, Boolean and ButtonGroup', current, () => {
  const app = new cui.App({width: 640, height: 520});
  const {owner, first, second} = choices(cui.list_view);
  const seen = [];
  const capture = event => seen.push(event);
  owner.on_selection_change(capture).on_change(unexpected);
  const title = cui.input('title').on_submit(capture).on_text_change(capture);
  const flag = cui.checkbox('flag', 'Flag').on_boolean_change(capture);
  const button = cui.button('grid', 'Grid').on_click(capture);
  const group = cui.button_group('layout').children(button).selection('single').on_change(capture);
  try {
    app.mount(cui.column().children(owner, title, flag, group)).step_only();
    click(app, first);
    click(app, title);
    app.text_input('Draft').key('down', 'enter').step_only();
    click(app, second);
    click(app, second);
    click(app, flag);
    click(app, button);
    assert.deepEqual(seen, []);
    assert.equal(app.step(), 8);
    assert.equal(app.step(), 0);
    assert.deepEqual(seen.map(event => event.kind), [
      'selection-change', 'input-submit', 'text-change', 'selection-change',
      'selection-change', 'boolean-change', undefined, 'button-group-change',
    ]);
    assert.deepEqual([seen[0].selectedNode, seen[3].selectedNode, seen[4].selectedNode],
      [first, second, second]);
    assert.equal(seen[1].text, 'Draft');
    assert.equal(seen[2].text, 'Draft');
    assert(seen[3].frame < seen[4].frame);
  } finally {
    app.dispose();
  }
});

test('handler mutations take effect within a drain for already active categories', current, () => {
  const app = new cui.App();
  const {owner, first, second} = choices(cui.list_view);
  const seen = [];
  const capture = event => seen.push(event);
  const enable = cui.button('enable', 'Enable').on_click(() => owner.on_selection_change(capture));
  owner.on_change(capture).on_selection_change(event => {
    capture(event);
    owner.select(first).on_selection_change(null);
  });
  try {
    app.mount(cui.column().children(owner, enable)).step_only();
    click(app, second);
    click(app, second);
    assert.equal(app.step(), 2);
    assert.equal(owner.selected(), first);
    assert.deepEqual(seen.map(event => event.kind), ['selection-change', undefined]);
    click(app, enable);
    click(app, first);
    assert.equal(app.step(), 2);
    assert.equal(seen[2].kind, undefined);
    click(app, second);
    assert.equal(app.poll_value_notification_v1().selectedNode, second);
    assert.equal(app.step(), 0);
    click(app, first);
    assert.equal(app.step(), 1);
    assert.equal(seen[3].kind, 'selection-change');
    click(app, second);
    owner.remove();
    assert.equal(app.step(), 0);
    assert.throws(() => owner.on_selection_change(capture), /removed/);
  } finally {
    app.dispose();
  }
});

test('can close the app from a selection callback with another record pending', current, () => {
  const app = new cui.App();
  const {owner, second} = choices(cui.list_view);
  const seen = [];
  owner.on_selection_change(event => {
    seen.push(event);
    app.close();
  });
  try {
    app.mount(cui.column().children(owner)).step_only();
    click(app, second);
    click(app, second);
    assert.equal(app.step(), 1);
    assert.equal(seen[0].selectedNode, second);
    assert.throws(() => owner.on_selection_change(null), /closed/);
  } finally {
    app.dispose();
  }
  assert.equal(seen.length, 1);
});

test('validates the callback argument and restricts it to supported owners', current, () => {
  assert.throws(() => cui.tabs().on_selection_change('handler'), /callback or null/);
  for (const owner of [cui.combobox(), cui.radio(), cui.tree(), cui.carousel(), cui.dropdown_button()])
    assert.throws(() => owner.on_selection_change(unexpected), /requires RadioGroup/);
});

test('an unsupported provider or old addon keeps ordinary Change available',
  {skip: fixture !== 'base-only' && !oldAddon}, () => {
    const app = new cui.App();
    const {owner, first, second} = choices(cui.radio_group);
    const seen = [];
    const root = cui.column().children(owner.on_change(event => seen.push(event))
      .on_selection_change(unexpected));
    try {
      assert.equal(app.supports_selection_change_callbacks(), false);
      assert.throws(() => app.mount(root), /V1 selection change notifications unavailable/);
      assert.throws(() => owner.bounds(), /not mounted/);
      owner.on_selection_change(null);
      app.mount(root).step_only();
      assert.throws(() => owner.on_selection_change(unexpected), /V1 selection change notifications unavailable/);
      click(app, second);
      assert.equal(app.step(), 1);
      assert.equal(seen[0].node, owner);
      if (oldAddon) {
        click(app, first);
        assert.equal(app.poll_value_notification_v1().selectedNode, first);
      }
    } finally {
      app.dispose();
    }
  });

test('a capacity failure leaves the pending record for a manual retry',
  {skip: fixture !== 'selection-callback-capacity'}, () => {
    const app = new cui.App();
    const {owner, second} = choices(cui.radio_group);
    try {
      assert(app.supports_selection_change_callbacks());
      app.mount(cui.column().children(owner.on_selection_change(unexpected))).step_only();
      assert.throws(() => app.step(), /capacity/i);
      const manual = app.poll_value_notification_v1();
      assert.equal(manual.kind, 'selection-change');
      assert.equal(manual.selectedNode, second);
      assert.equal(manual.legacy.text.length, 8192);
      assert.equal(app.step(), 0);
    } finally {
      app.dispose();
    }
  });

test('rejects an incompatible owner kind or numeric slot after consuming the record',
  {skip: !['selection-callback-bad-owner', 'selection-callback-bad-slot'].includes(fixture)}, () => {
    const app = new cui.App();
    const {owner} = choices(cui.radio_group);
    try {
      app.mount(cui.column().children(owner.on_selection_change(unexpected))).step_only();
      assert.throws(() => app.step(), /invalid V1 selection payload/);
      assert.equal(app.step(), 0);
    } finally {
      app.dispose();
    }
  });
