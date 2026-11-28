import {App, checkbox, column, label, switch_control, toggle} from '../../node/index.cjs';
import type {BooleanChangeControl} from '../../node/index.cjs';

declare const process: {argv: string[]};

function workspacePreferences(app: App) {
  if (!app.supports_boolean_change_callbacks())
    throw new Error('Workspace preferences requires V1 bridge notifications.');

  const controls = [
    checkbox('digest', 'Weekly digest'),
    switch_control('sync', 'Sync preferences'),
    toggle('compact', 'Compact layout'),
  ];
  const enabled = new Set<BooleanChangeControl>();
  const status = label('No preferences enabled');
  for (const control of controls) {
    control.on_boolean_change(event => {
      if (event.value) enabled.add(event.node);
      else enabled.delete(event.node);
      status.label(`Preferences enabled: ${enabled.size} of ${controls.length}`);
    });
  }
  app.mount(column().gap(10).children(label('Workspace preferences'), ...controls, status));
  return {controls, enabled};
}

const fontPath = process.argv[2];
const app = new App({
  title: 'Workspace preferences', backend: fontPath ? 'sdl' : 'headless', fontPath,
  width: 440, height: 240,
});
try {
  const {controls, enabled} = workspacePreferences(app);
  if (fontPath) {
    app.run();
  } else {
    app.step_only();
    for (const control of controls) {
      const {x, y, width, height} = control.bounds();
      app.pointer('down', x + width / 2, y + height / 2)
        .pointer('up', x + width / 2, y + height / 2).step_only();
    }
    if (app.step() !== 3 || enabled.size !== controls.length)
      throw new Error('Expected three applied preferences');
    console.log('All workspace preferences enabled');
  }
} finally {
  app.dispose();
}
