import {App, column, dialog, label} from '../../node/index.cjs';
import type {DialogCloseCause} from '../../node/index.cjs';

const app = new App({title: 'Reports', width: 560, height: 360});
try {
  if (!app.supports_dialog_close_notifications()) {
    throw new Error('This example requires typed Dialog close notifications');
  }

  const status = label('Editing quarterly report');
  const settings = dialog('settings', 'Report settings')
    .detail('Changes here apply to the current draft.').dialog_options({centered: true})
    .children(label('Visibility: private'));
  app.mount(column().gap(12).children(label('Reports workspace'), status, settings));

  function updateStatus(messages: Partial<Record<DialogCloseCause, string>>) {
    const close = app.poll_dialog_notification_v1();
    if (close?.kind !== 'dialog-close' || close.node !== settings || settings.is_open()) {
      throw new Error('Report settings did not close');
    }
    status.label(messages[close.cause] ?? 'Settings closed.');
    console.log(close.cause, messages[close.cause]);
  }

  settings.open();
  app.step_only();
  app.key('down', 'escape').key('up', 'escape').step_only();
  updateStatus({escape: 'Settings dismissed. Continue editing.'});

  settings.open();
  app.step_only();
  settings.open(false);
  app.step_only();
  updateStatus({request: 'Settings closed by the workspace.'});
  app.step_only();
} finally {
  app.dispose();
}
