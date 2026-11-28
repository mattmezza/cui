'use strict';

const assert = require('node:assert/strict');
const {App, column, command, item, label} = require('..');

const fontPath = process.argv[2];
const app = new App({title: 'Reports workspace', width: 640, height: 420,
  backend: fontPath ? 'sdl' : 'headless', fontPath});

try {
  if (!app.supports_command_notifications()) throw new Error('This example requires typed Command notifications');
  const open = item('open', 'Open quarterly report');
  const exportReport = item('export', 'Export report as CSV');
  const status = label('Choose a report action');
  const search = label('Type to filter actions');
  let confirmed;

  const palette = command('Report actions').children(open, exportReport)
    .on_command_change(event => {
      if (event.reason === 'query')
        search.label(event.query ? 'Searching for ' + event.query : 'Type to filter actions');
      else if (event.relatedNode === exportReport) status.label('Export report as CSV selected');
      else if (event.relatedNode === open) status.label('Open quarterly report selected');
    })
    .on_command_activate(event => {
      const message = event.node === exportReport ? 'Quarterly report exported as CSV' : 'Quarterly report opened';
      confirmed = event.node;
      status.label(message);
      console.log(message);
    });
  app.mount(column().gap(12).children(label('Reports workspace'), palette, search, status));

  if (fontPath) app.run();
  else {
    app.step_only();
    app.key('down', 'tab').key('up', 'tab').step_only();
    app.text_input('export');
    assert.equal(app.step(), 2); // Selection, then query.
    assert.equal(confirmed, undefined);
    app.key('down', 'enter').key('up', 'enter');
    assert.equal(app.step(), 1);
    assert.equal(confirmed, exportReport);
  }
} finally {
  app.dispose();
}
