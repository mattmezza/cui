'use strict';
const assert = require('node:assert/strict');
const {App, button, button_group, column, label} = require('..');

const fontPath = process.argv[2];
const app = new App({title: 'Reporting range', width: 520, height: 260,
  backend: fontPath ? 'sdl' : 'headless', fontPath});
try {
  if (!app.supports_button_group_selection()) throw new Error('ButtonGroup selection requires a compatible bridge');
  const day = button('day').label('Day');
  const week = button('week').label('Week');
  const month = button('month').label('Month');
  const summary = label('Showing the last day.');
  const summaries = new Map([[day, 'day'], [week, 'week'], [month, 'month']]);
  let shown = day;
  const ranges = button_group('report-range').children(day, week, month)
    .focus_treatment('outer-ring').selection('single', day).on_change(event => {
      const selected = event.selectedButtons[0];
      if (summaries.has(selected)) {
        shown = selected;
        summary.label(`Showing the last ${summaries.get(selected)}.`);
      }
    });
  app.mount(column().gap(12).children(label('Reporting range'), ranges, summary));
  if (fontPath) {
    app.run();
  } else {
    app.step();
    const {x, y, width, height} = week.bounds();
    app.pointer('down', x + width / 2, y + height / 2)
       .pointer('up', x + width / 2, y + height / 2).step();
    assert.equal(shown, week);
    console.log('Showing the last week.');
  }
} finally { app.dispose(); }
