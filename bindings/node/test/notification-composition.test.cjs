// SPDX-License-Identifier: MIT
'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const c = require('../index.cjs');
const native = require(process.env.CUI_NODE_ADDON);
const olderBridge = process.env.CUI_EXPECT_LEGACY_NOTIFICATION_SLOTS === '1';
const originalBridge = process.env.CUI_EXPECT_ORIGINAL_NOTIFICATION_SLOTS === '1';
const littleEndian = require('node:os').endianness() === 'LE';

function queueClick(app, node) {
  queueClickBounds(app, node.bounds());
}

function queueClickBounds(app, {x, y, width, height}) {
  assert.ok(width > 0 && height > 0);
  app.pointer('down', x + width / 2, y + height / 2)
     .pointer('up', x + width / 2, y + height / 2);
}

test('named slots require their direct owner and reserve one action position', () => {
  const card = c.notification('card');
  const body = c.notification_slot('body', 'body');
  const actions = c.notification_slot('actions', 'actions');
  assert.throws(() => c.notification_slot('', 'body'), /slot key/);
  assert.throws(() => c.notification_slot('slot\0key', 'body'), /slot key/);
  assert.throws(() => c.notification_slot('footer', 'footer'), /slot role/);
  assert.throws(() => c.column().children(body), /direct Notification parent/);
  assert.throws(() => card.children(body, c.row()), /named slot/);
  assert.throws(() => card.children(body, body), /one Body/);
  assert.equal(body.parent, null);
  assert.deepEqual(card.childrenValue, []);
  card.action(c.button('legacy')).children(body);
  assert.throws(() => card.children(actions), /one action position/);
  assert.equal(actions.parent, null);
  const other = c.notification('other').children(actions);
  assert.throws(() => other.action(c.button('conflicting')), /one action/);
});

test('mount preflights forbidden descendants before allocating nodes', {skip: olderBridge}, () => {
  const app = new c.App();
  try {
    const nested = c.popover('nested', 'Details');
    const body = c.notification_slot('b', 'body').children(c.row().children(nested));
    assert.throws(() => app.mount(c.column().children(c.notification('card').children(body))),
      /Unsupported child inside a Notification slot/);
    assert.equal(app.nodes.size, 0);
    assert.equal(body.owner, null);
    app.mount(c.column().children(c.label('App is reusable'))).step_only();
  } finally {
    app.dispose();
  }
});

test('slot layout, ordinary queued events, inert children and stale removal', {skip: olderBridge}, () => {
  const app = new c.App({width: 300, height: 450});
  try {
    assert.equal(app.supports_notification_slots(), true);
    const events = [];
    const pin = c.checkbox('pin', 'Pin').on_change(event => events.push([event.node, event.checked]));
    const review = c.button('review').label('Review').on_click(event => events.push(event.node));
    const archive = c.button('archive').label('Archive').on_click(event => events.push(event.node));
    const body = c.notification_slot('body', 'body').children(c.label('Private'), pin);
    const actions = c.notification_slot('actions', 'actions').gap(6).children(review, archive);
    const card = c.notification('notice', 'Draft ready')
      .on_click(event => events.push(event.node)).on_close(event => events.push(event.node))
      .children(actions, body).open();
    app.mount(c.column().children(card)).step_only(.4).step_only();

    const [pinBounds, reviewBounds, archiveBounds] = [pin, review, archive].map(node => node.bounds());
    assert.ok(pinBounds.y + pinBounds.height <= reviewBounds.y);
    assert.ok(reviewBounds.y + reviewBounds.height + 6 <= archiveBounds.y);
    queueClick(app, pin);
    app.step_only();
    assert.deepEqual(events, []);
    assert.equal(app.step(), 1);
    assert.deepEqual(events, [[pin, true]]);
    queueClick(app, review);
    assert.equal(app.step(), 1);
    assert.equal(events.at(-1), review);
    assert.equal(card.is_open(), true);

    actions.disabled();
    app.step_only();
    queueClick(app, archive);
    // The inert slot has no child target. The card can still receive its own Click.
    assert.equal(app.step(), 1);
    assert.equal(events.at(-1), card);
    assert.equal(card.is_open(), false);
    assert.equal(app.step(.4), 1);
    assert.deepEqual(events.slice(-2), [card, card]);
    actions.disabled(false);
    card.open();
    app.step_only(.4).step_only();

    queueClick(app, archive);
    app.step_only();
    actions.remove();
    assert.throws(() => archive.bounds(), /mounted/);
    assert.equal(app.step(), 0);
    assert.equal(card.is_open(), true);
    assert.ok(pin.bounds().height > 0);
    card.remove();
    assert.throws(() => pin.bounds(), /mounted/);
  } finally {
    app.dispose();
  }
});

test('Body can share the card with one legacy Button', {skip: olderBridge}, () => {
  const app = new c.App();
  try {
    const description = c.label('Private report');
    const calls = [];
    const review = c.button('review').label('Review').on_click(event => calls.push(event.node));
    const card = c.notification('notice', 'Draft')
      .children(c.notification_slot('body', 'body').children(description)).action(review).open();
    app.mount(c.column().children(card)).step_only(.4).step_only();
    assert.ok(description.bounds().height > 0);
    queueClick(app, review);
    assert.equal(app.step(), 1);
    assert.deepEqual(calls, [review]);
    assert.equal(card.is_open(), true);
  } finally {
    app.dispose();
  }
});

test('expanded content reports typed Rating changes after step',
  {skip: olderBridge || originalBridge}, () => {
    const app = new c.App({width: 260, height: 440});
    try {
      const changes = [];
      const rating = c.rating('rating', 'Rate this build').total(3)
        .on_scalar_change(event => changes.push(event));
      const alert = c.alert('result', 'Checks passed').detail('Ready to publish.');
      const group = c.group_box('checks', 'Checks').children(alert, rating);
      const details = c.collapsible('details', 'Details').children(group)
        .on_change(event => changes.push(event));
      const body = c.notification_slot('body', 'body').children(details);
      const card = c.notification('card', 'Build ready').children(body).open();
      for (const widget of [rating, alert, group, details])
        assert.equal(app.supports_notification_slot_kind(widget.kind), true);
      for (const kind of [c.dialog().kind, 0xffffffff, -1, 2.5, 'rating'])
        assert.equal(app.supports_notification_slot_kind(kind), false);
      app.mount(c.column().children(card)).step_only(.4).step_only();
      assert.equal(details.is_open(), false);
      queueClick(app, details);
      app.step_only();
      assert.equal(details.is_open(), true);
      assert.ok(alert.bounds().height > 0);
      queueClickBounds(app, rating.numeric_part_bounds(11));
      app.step_only();
      assert.deepEqual(changes, []);
      assert.equal(app.step(), 2);
      assert.deepEqual(changes.map(event => event.node), [details, rating]);
      assert.equal(changes[1].value, 2);
      assert.equal(card.is_open(), true);
      assert.equal(app.step(), 0);
    } finally {
      app.dispose();
    }
  });

function checkOriginalSlotKinds() {
  const app = new c.App();
  try {
    assert.equal(app.supports_notification_slots(), true);
    const pin = c.checkbox('pin', 'Pin');
    const rating = c.rating('rating');
    assert.equal(app.supports_notification_slot_kind(pin.kind), true);
    assert.equal(app.supports_notification_slot_kind(rating.kind), false);
    const body = c.notification_slot('body', 'body').children(rating);
    const root = c.column().children(c.notification('card').children(body));
    assert.throws(() => app.mount(root), /Unsupported child inside a Notification slot/);
    assert.equal(app.nodes.size, 0);
    assert.equal(rating.owner, null);
    const originalBody = c.notification_slot('compatible-body', 'body').children(pin);
    const card = c.notification('compatible-card', 'Ready').children(originalBody).open();
    app.mount(c.column().children(card)).step_only(.4).step_only();
    assert.ok(pin.bounds().height > 0);
  } finally {
    app.dispose();
  }
}

test('older addons keep the original set of slot kinds', {skip: olderBridge || originalBridge}, () => {
  const saved = native.notificationSlotKind;
  try {
    native.notificationSlotKind = undefined;
    checkOriginalSlotKinds();
  } finally {
    native.notificationSlotKind = saved;
  }
});

test('a real original slot provider keeps the original set of kinds', {skip: !originalBridge}, () => {
  const app = new c.App();
  try {
    assert.equal(native.notificationSlotKind(app.handle, c.rating('rating').kind), null);
  } finally {
    app.dispose();
  }
  checkOriginalSlotKinds();
});

test('card surface copies each field, replaces the mask and resets', {skip: olderBridge}, () => {
  const app = new c.App();
  const set = native.setNotificationCardStyle;
  const calls = [];
  native.setNotificationCardStyle = (handle, node, wire) => {
    calls.push(wire === null ? null : Buffer.from(wire));
    return set(handle, node, wire);
  };
  try {
    assert.equal(app.supports_notification_card_style(), true);
    assert.throws(() => c.column().set_card_style({}), TypeError);
    for (const bad of [{borderWidth: 4097}, {fillRgba: true}, {borderRgba: -1}])
      assert.throws(() => c.notification('bad').set_card_style(bad), RangeError);
    for (const bad of [{corners: [1, 2, 3, 4]}, {customCursor: 'pointer'}, []])
      assert.throws(() => c.notification('bad').set_card_style(bad), TypeError);

    const style = {fillRgba: 0, borderRgba: 0x8a9cb4ff, borderWidth: 2,
      corners: new c.CornerRadii(9.5, 0, 7, 3)};
    const card = c.notification('card', 'Report ready').set_card_style(style);
    style.borderWidth = 9;
    app.mount(c.column().children(card));
    assert.equal(card.is_open(), false);
    card.open();
    app.step_only(.4);
    card.set_card_style({borderWidth: 0});
    assert.equal(app.step(), 0);
    card.set_card_style(null);
    assert.equal(app.step(), 0);
    assert.equal(card.is_open(), true);

    const view = bytes => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const first = view(calls[0]);
    const word = (data, offset) => data.getUint32(offset, littleEndian);
    assert.deepEqual([0, 4, 8, 16, 20, 24].map(offset => word(first, offset)),
      [48, 1, 15, 0, 0x8a9cb4ff, 2]);
    assert.deepEqual([32, 36, 40, 44].map(offset => first.getFloat32(offset, littleEndian)),
      [9.5, 0, 7, 3]);
    const replacement = view(calls[1]);
    assert.deepEqual([word(replacement, 8), word(replacement, 24)], [4, 0]);
    assert.deepEqual(calls.slice(2), [null]);
    app.dispose();
    assert.throws(() => card.set_card_style(null), /disposed/);
  } finally {
    native.setNotificationCardStyle = set;
    app.dispose();
  }
});

function checkCardStyleFallback() {
  const app = new c.App();
  try {
    assert.equal(app.supports_notification_card_style(), false);
    const card = c.notification('notice', 'Draft')
      .set_card_style({fillRgba: 0}).open();
    const root = c.column().children(card);
    assert.throws(() => app.mount(root), /card style unavailable/);
    assert.equal(app.nodes.size, 0);
    assert.equal(card.owner, null);
    card.set_card_style({});
    app.mount(root).step_only(.4);
    assert.equal(card.is_open(), true);
    assert.throws(() => card.set_card_style({borderWidth: 0}), /card style unavailable/);
  } finally {
    app.dispose();
  }
}

test('missing addon methods leave the unstyled path available', {skip: olderBridge}, () => {
  const saved = native.supportsNotificationCardStyle;
  try {
    native.supportsNotificationCardStyle = undefined;
    checkCardStyleFallback();
  } finally {
    native.supportsNotificationCardStyle = saved;
  }
});
test('a real older bridge can still use unstyled cards', {skip: !olderBridge}, checkCardStyleFallback);

test('Close style copies each field and errors preserve the previous style', {skip: olderBridge}, () => {
  const app = new c.App();
  const set = native.setNotificationCloseStyle;
  const calls = [];
  native.setNotificationCloseStyle = (handle, node, wire) => {
    calls.push(wire === null ? null : Buffer.from(wire));
    return set(handle, node, wire);
  };
  try {
    assert.equal(app.supports_notification_close_style(), true);
    assert.throws(() => c.column().set_close_style({}), TypeError);
    const card = c.notification('card', 'Report ready').open();
    for (const bad of [{fillRgba: true}, {hoverRgba: -1}, {cursor: 'invalid'},
      {focusMode: 'outline'}, {icon: ''}, {icon: 'a\0b'}, {icon: 'é'.repeat(32)}])
      assert.throws(() => card.set_close_style(bad), RangeError);
    assert.throws(() => card.set_close_style({corners: [1, 2, 3, 4]}), TypeError);
    assert.throws(() => card.set_close_style({[Symbol()]: 1}), TypeError);
    const style = {fillRgba: 0, hoverRgba: 0x11223344, pressedRgba: 0x22334455, iconRgba: 0x33445566,
      focusRgba: 0x44556677, cursor: 'crosshair', focusMode: 'outer-ring',
      corners: new c.CornerRadii(9.5, 0, 7, 3), icon: 'check'};
    card.set_close_style(style);
    style.icon = 'invalid';
    app.mount(c.column().children(card)).step_only(.4);
    assert.throws(() => card.set_close_style({icon: 'unknown-notification-icon'}));
    assert.equal(card.notificationCloseStyleWire.subarray(64, 69).toString(), 'check');
    card.set_close_style({cursor: 'default', focusMode: 'legacy'});
    card.set_close_style({});
    assert.equal(app.step(), 0);
    assert.equal(card.is_open(), true);

    const view = bytes => new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const first = view(calls[0]);
    const word = (data, offset) => data.getUint32(offset, littleEndian);
    assert.deepEqual([0, 4, 8, 16, 20, 24, 28, 32, 36, 40].map(offset => word(first, offset)),
      [128, 1, 511, 0, 0x11223344, 0x22334455, 0x33445566, 0x44556677, 7, 2]);
    assert.deepEqual([48, 52, 56, 60].map(offset => first.getFloat32(offset, littleEndian)),
      [9.5, 0, 7, 3]);
    assert.equal(calls[0].subarray(64, 70).toString(), 'check\0');
    const replacement = view(calls[2]);
    assert.deepEqual([8, 36, 40].map(offset => word(replacement, offset)), [96, 0, 0]);
    assert.deepEqual(calls.slice(3), [null]);
    app.dispose();
    assert.throws(() => card.set_close_style(null), /disposed/);
  } finally {
    native.setNotificationCloseStyle = set;
    app.dispose();
  }
});

function checkCloseStyleFallback() {
  const app = new c.App();
  try {
    assert.equal(app.supports_notification_close_style(), false);
    const style = {cursor: 'pointer'};
    const card = c.notification('notice', 'Draft').set_close_style(style).open();
    const root = c.column().children(card);
    assert.throws(() => app.mount(root), /Close style unavailable/);
    assert.equal(app.nodes.size, 0);
    card.set_close_style(null);
    app.mount(root).step_only(.4);
    assert.throws(() => card.set_close_style(style), /Close style unavailable/);
    card.set_close_style(null);
    assert.equal(card.is_open(), true);
  } finally {
    app.dispose();
  }
}

test('missing Close style methods leave the unstyled path available', {skip: olderBridge}, () => {
  const saved = native.setNotificationCloseStyle;
  try {
    native.setNotificationCloseStyle = undefined;
    checkCloseStyleFallback();
  } finally {
    native.setNotificationCloseStyle = saved;
  }
});
test('a real older bridge can still use the default Close style', {skip: !olderBridge}, checkCloseStyleFallback);

function checkFallback() {
  const app = new c.App();
  try {
    assert.equal(app.supports_notification_slots(), false);
    assert.equal(app.supports_notification_slot_kind(c.checkbox('pin').kind), false);
    assert.equal(app.supports_notification_action(), true);
    const body = c.notification_slot('body', 'body');
    assert.throws(() => app.mount(c.column().children(c.notification('card').children(body))),
      /Notification slots unavailable/);
    assert.equal(app.nodes.size, 0);
    assert.equal(body.owner, null);
    const calls = [];
    const review = c.button('review').label('Review').on_click(event => calls.push(event.node));
    const card = c.notification('legacy-card', 'Report').action(review).open();
    app.mount(c.column().children(card)).step_only(.4).step_only();
    queueClick(app, review);
    assert.equal(app.step(), 1);
    assert.deepEqual(calls, [review]);
    assert.equal(card.is_open(), true);
  } finally {
    app.dispose();
  }
}

test('an older addon can still use the single Button path', {skip: olderBridge}, () => {
  const saved = native.notificationSlots;
  try {
    native.notificationSlots = undefined;
    checkFallback();
  } finally {
    native.notificationSlots = saved;
  }
});

test('a real older bridge can still use the single Button path', {skip: !olderBridge}, checkFallback);
