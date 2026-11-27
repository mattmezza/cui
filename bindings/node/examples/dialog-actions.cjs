'use strict';

const {App, alert_dialog, button, column, dialog_slot, label} = require('..');

const app = new App({width: 560, height: 360});
try {
  if (!app.supports_dialog_action_notifications()) {
    throw new Error('This example requires typed Dialog action notifications');
  }

  const status = label('Draft report');
  const publish = button('Publish report').dialog_action('confirm');
  const keep = button('Keep editing').outline().dialog_action('cancel');
  const confirmation = alert_dialog('publish', 'Publish this report?')
    .detail('Readers will see the new version.').dialog_options({centered: true})
    .children(dialog_slot('actions', 'footer').children(keep, publish));
  app.mount(column().gap(12).children(label('Quarterly report'), status, confirmation));
  confirmation.open();
  app.step_only();

  const {x, y, width, height} = publish.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
  const action = app.poll_dialog_action_notification_v1();
  const close = app.poll_dialog_action_notification_v1();
  if (action?.kind !== 'dialog-action' || action.dialog !== confirmation || action.role !== 'confirm' ||
      close?.kind !== 'surface-close' || close.node !== confirmation || close.result !== 1) {
    throw new Error('The report confirmation was not accepted');
  }
  status.label('Report published');
  app.step_only();
  console.log(`${action.role} via ${action.source}. Report published.`);
} finally {
  app.dispose();
}
