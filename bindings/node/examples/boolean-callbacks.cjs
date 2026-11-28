'use strict';
const assert = require('node:assert/strict');
const cui = require('..');

function workspacePreferences(app) {
  if (!app.supports_boolean_change_callbacks())
    throw new Error('Workspace preferences requires V1 bridge notifications.');

  const controls = [
    cui.checkbox('digest', 'Weekly digest'),
    cui.switch_control('sync', 'Sync preferences'),
    cui.toggle('compact', 'Compact layout'),
  ];
  const enabled = new Set();
  const status = cui.label('No preferences enabled');
  for (const control of controls) {
    control.on_boolean_change(event => {
      if (event.value) enabled.add(event.node);
      else enabled.delete(event.node);
      status.label(`Preferences enabled: ${enabled.size} of ${controls.length}`);
    });
  }
  app.mount(cui.column().gap(10).children(cui.label('Workspace preferences'), ...controls, status));
  return {controls, enabled};
}

function main() {
  const fontPath = process.argv[2];
  const app = new cui.App({
    title: 'Workspace preferences', backend: fontPath ? 'sdl' : 'headless', fontPath,
    width: 440, height: 240,
  });
  try {
    const {controls, enabled} = workspacePreferences(app);
    if (fontPath) {
      app.run();
      return;
    }
    app.step_only();
    for (const control of controls) {
      const {x, y, width, height} = control.bounds();
      app.pointer('down', x + width / 2, y + height / 2)
        .pointer('up', x + width / 2, y + height / 2).step_only();
    }
    assert.equal(app.step(), 3);
    assert.equal(enabled.size, controls.length);
    console.log('All workspace preferences enabled');
  } finally {
    app.dispose();
  }
}

if (require.main === module) main();
