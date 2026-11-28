'use strict';

const assert = require('node:assert/strict');
const {App, attachment, column, label} = require('..');
const fontPath = process.argv[2];
const app = new App({title: 'Upload workspace', width: 480, height: 300,
  backend: fontPath ? 'sdl' : 'headless', fontPath});
try {
  const card = attachment('report', 'Quarterly report.pdf')
    .detail('Upload failed').attachment_status('failed');
  const supported = app.supports_attachment_action_callbacks();
  const status = label(supported ? 'Select a file action' : 'File action callbacks require a newer addon or bridge');
  let lastAction;
  if (supported) {
    card.attachment_actions({open: true, remove: true, retry: true}).on_attachment_action(event => {
      lastAction = event.action;
      status.label(`Requested ${event.action} for Quarterly report.pdf`);
      console.log(event.action, event.part, event.source, event.frame);
    });
  }
  app.mount(column().gap(12).children(label('Upload workspace'), card, status));
  if (fontPath) {
    app.run();
  } else {
    app.step_only().step_only();
    if (supported) {
      for (const expected of ['open', 'retry', 'remove']) {
        app.key('down', 'tab').key('up', 'tab').step_only();
        app.key('down', 'enter').key('up', 'enter');
        assert.equal(app.step(), 1);
        assert.equal(lastAction, expected);
      }
    }
  }
} finally {
  app.dispose();
}
