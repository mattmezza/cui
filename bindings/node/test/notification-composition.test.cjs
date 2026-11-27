// SPDX-License-Identifier: MIT
'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const c = require('../index.cjs');
const native = require(process.env.CUI_NODE_ADDON);
const olderBridge = process.env.CUI_EXPECT_LEGACY_NOTIFICATION_SLOTS === '1';

function queueClick(app, node) {
  const {x, y, width, height} = node.bounds();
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

function checkFallback() {
  const app = new c.App();
  try {
    assert.equal(app.supports_notification_slots(), false);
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
