'use strict';
const assert = require('node:assert/strict');
const {App, column, item, label, tree} = require('..');

const fontPath = process.argv[2];
const app = new App({title: 'Project documents', width: 600, height: 420,
  backend: fontPath ? 'sdl' : 'headless', fontPath});

try {
  if (!app.supports_tree_change_notifications() || !app.supports_tree_row_activation())
    throw new Error('This example requires typed Tree changes and invocations');

  const folder = item('documents', 'Documents').checked(true);
  const notes = item('notes', 'Release notes').step_status(1);
  const roadmap = item('roadmap', 'Roadmap').step_status(1);
  const documents = new Map([
    [notes, {title: 'Release notes', body: 'The latest build adds responsive navigation.'}],
    [roadmap, {title: 'Roadmap', body: 'Next up are keyboard and accessibility checks.'}],
  ]);
  const selection = label('Selected: Documents');
  const title = label('Document preview');
  const body = label('Choose a file and press Enter or click to open it.');
  let opened;

  const listing = tree('files').children(folder, notes, roadmap).select(folder)
    .on_tree_change(event => {
      if (event.reason === 'expansion') {
        selection.label(event.expanded ? 'Documents expanded' : 'Documents collapsed');
      } else {
        selection.label('Selected: ' + (documents.get(event.selectedNode)?.title ?? 'Documents'));
      }
    })
    .on_tree_activate(event => {
      const document = documents.get(event.node);
      if (!document) return;
      title.label(document.title);
      body.label(document.body);
      opened = event.node;
      console.log('Opened ' + document.title);
    });
  app.mount(column().gap(12).children(label('Project documents'), listing, selection, title, body));

  if (fontPath) app.run();
  else {
    app.step_only().key('down', 'tab').key('up', 'tab').step_only();
    app.key('down', 'down').key('up', 'down');
    assert.equal(app.step(), 1);
    assert.equal(opened, undefined);
    app.key('down', 'enter').key('up', 'enter');
    assert.equal(app.step(), 1);
    assert.equal(opened, notes);
  }
} finally {
  app.dispose();
}
