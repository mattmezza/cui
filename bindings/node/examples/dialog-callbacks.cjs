'use strict';

const {App, button, column, dialog, dialog_slot, input, label} = require('..');

const fontPath = process.argv[2];
const app = new App({title: 'Reports workspace', width: 640, height: 420,
  backend: fontPath ? 'sdl' : 'headless', fontPath});

try {
  if (!app.supports_dialog_action_notifications() || !app.supports_dialog_close_notifications()) {
    throw new Error('This example requires typed Dialog actions and close causes');
  }
  const name = input('report-name', 'Quarterly report');
  const status = label('Draft ready to edit');
  const confirm = button('Confirm').primary().dialog_action('confirm').on_dialog_action(event => {
    console.log(`Footer action ${event.role} via ${event.source ?? 'unknown source'}`);
  });
  const cancel = button('Cancel').dialog_action('cancel');
  const confirmation = dialog('publish', 'Publish this report?').dialog_options({centered: true})
    .detail('The report title will be published as shown in the workspace.')
    .children(dialog_slot('actions', 'footer').children(cancel, confirm))
    .on_close_notification(event => {
      let message = 'Draft kept';
      if (event.result === 1) message = `Published ${name.current_text()}`;
      else if (event.kind === 'dialog-close' && event.cause === 'escape') message = 'Draft kept after Escape';
      status.label(message);
      console.log(message);
    });

  const publish = button('Publish report').on_click(() => confirmation.open());
  app.mount(column().gap(12).children(label('Reports workspace'), name, publish, status, confirmation));

  function click(node) {
    const {x, y, width, height} = node.bounds();
    app.pointer('down', x + width / 2, y + height / 2).pointer('up', x + width / 2, y + height / 2);
    app.step();
  }

  if (fontPath) app.run();
  else {
    app.step_only();
    click(publish);
    app.step_only();
    click(confirm);
    click(publish);
    app.step_only();
    app.key('down', 'escape').key('up', 'escape');
    app.step();
  }
} finally {
  app.dispose();
}
