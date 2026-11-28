// SPDX-License-Identifier: MIT
'use strict';
const assert = require('node:assert/strict');
const {parseArgs} = require('node:util');
const c = require('../index.cjs');

const {values: {font}} = parseArgs({options: {font: {type: 'string'}}});
const app = new c.App({title: 'Reports workspace', width: 360, height: 480,
  backend: font ? 'sdl' : 'headless', fontPath: font});

function tap(widget) {
  tapBounds(widget.bounds());
}

function tapBounds({x, y, width, height}) {
  assert.ok(width > 0 && height > 0);
  app.pointer('down', x + width / 2, y + height / 2)
     .pointer('up', x + width / 2, y + height / 2).step();
}

try {
  if (!app.supports_notification_slots()) {
    throw new Error('This example requires a bridge with Notification slots');
  }
  const history = [];
  const status = c.label('No report selected');
  function update(message) {
    if (!font) history.push(message);
    status.label(message);
  }

  const card = c.notification('draft', 'Weekly report ready')
    .detail("Your team's draft is ready for feedback.");
  const pin = c.checkbox('pin', 'Pin this draft').on_change(event =>
    update(event.checked ? 'Draft pinned' : 'Draft unpinned'));
  const review = c.button('review').primary().label('Review').on_click(() =>
    update('Reviewing the weekly report'));
  const archive = c.button('archive').outline().label('Archive').on_click(() => {
    update('Archived the weekly report');
    card.open(false);
  });

  const body = c.notification_slot('draft-content', 'body').gap(6)
    .children(c.label('Visibility · Private'), pin);
  const score = c.rating('draft-rating', 'Rate this draft').total(3)
    .on_scalar_change(event => update(`Draft rated ${event.value} of 3`));
  const summary = c.alert('checks-summary', 'Checks passed').detail('Ready to publish.');
  const checks = c.group_box('checks', 'Checks').children(summary, score);
  const details = c.collapsible('review-details', 'Review details').children(checks);
  const expanded = [score, summary, checks, details]
    .every(widget => app.supports_notification_slot_kind(widget.kind));
  if (expanded) body.children(details);
  card.children(
    body,
    c.notification_slot('draft-actions', 'actions').gap(6).children(review, archive),
  ).open();
  if (app.supports_notification_card_style()) {
    card.set_card_style({borderRgba: 0x8a9cb4ff, borderWidth: 2,
      corners: new c.CornerRadii(10, 10, 10, 10)});
  }
  if (app.supports_notification_close_style()) {
    card.set_close_style({hoverRgba: 0x8a9cb433, pressedRgba: 0x8a9cb455,
      cursor: 'pointer', focusMode: 'outer-ring', corners: new c.CornerRadii(5, 5, 5, 5)});
  }
  app.mount(c.column().gap(12).children(
    c.label('Reports workspace'), status,
    c.button('show-draft').label('Show draft').on_click(() => card.open()),
    card,
  ));
  if (card.shadow_target(c.ShadowPart.MAIN).supported) {
    card.part_shadow_preset(c.ShadowPart.CARD, c.ShadowPreset.MD, new c.CornerRadii(10, 10, 10, 10));
  }

  if (font) {
    app.run();
  } else {
    app.step_only(.4).step_only();
    tap(pin);
    tap(review);
    const expected = ['Draft pinned', 'Reviewing the weekly report'];
    if (expanded) {
      tap(details);
      // Rating star part indices start at 10.
      tapBounds(score.numeric_part_bounds(11));
      expected.push('Draft rated 2 of 3');
    }
    assert.equal(card.is_open(), true);
    tap(archive);
    app.step(.4);
    assert.equal(card.is_open(), false);
    assert.deepEqual(history, [...expected, 'Archived the weekly report']);
    console.log(history.at(-1));
  }
} finally {
  app.dispose();
}
