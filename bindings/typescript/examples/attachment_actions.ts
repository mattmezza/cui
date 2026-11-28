import {App, attachment, column, label} from '../../node/index.cjs';
import type {AttachmentActionNotificationV1} from '../../node/index.cjs';

const app = new App({backend: 'headless', width: 420, height: 280});
try {
  if (!app.supports_attachment_action_callbacks()) {
    throw new Error('This addon or bridge lacks Attachment action callbacks');
  }
  const status = label('Select a file action');
  let lastAction: AttachmentActionNotificationV1['action'] | undefined;
  function showAction(action: AttachmentActionNotificationV1): void {
    lastAction = action.action;
    status.label(`Requested ${action.action} for Report.pdf`);
    console.log(`Received ${action.action} by ${action.source ?? 'unknown input'} at frame ${action.frame}`);
  }
  const report = attachment('report', 'Report.pdf').detail('Upload failed')
    .attachment_status('failed').attachment_actions({open: true, remove: true, retry: true})
    .on_attachment_action(showAction);
  app.mount(column().gap(12).children(label('Upload workspace'), report, status))
    .step_only().step_only();
  for (const expected of ['open', 'retry', 'remove']) {
    app.key('down', 'tab').key('up', 'tab').step_only();
    app.key('down', 'enter').key('up', 'enter');
    if (app.step() !== 1 || lastAction !== expected)
      throw new Error(`Expected the file to request ${expected}`);
  }
} finally {
  app.dispose();
}
