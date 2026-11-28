import {alert_dialog, button, dialog, sheet} from '../index.cjs';
import type {AlertDialog, Button, Dialog, DialogCompletedCloseNotificationV1} from '../index.cjs';

button('Confirm').dialog_action('confirm').on_dialog_action(event => {
  const origin: Button = event.node;
  const frame: bigint = event.frame;
  // @ts-expect-error The captured role is immutable.
  event.role = 'cancel';
  void origin;
  void frame;
}).on_dialog_action(null).on_click(event => {
  const frame: number = event.frame;
  void frame;
});

dialog('confirm').on_close_notification(event => {
  const owner: Dialog = event.node;
  const result: 1 | 2 | 3 = event.result;
  if (event.kind === 'dialog-close') {
    console.log(event.cause, event.source, event.eventIndex);
  } else {
    // @ts-expect-error A generic surface outcome carries no cause.
    console.log(event.cause);
  }
  void owner;
  void result;
}).on_close_notification(null);

alert_dialog('info').on_close_notification((event: DialogCompletedCloseNotificationV1<AlertDialog>) => {
  const owner: AlertDialog = event.node;
  void owner;
});

// @ts-expect-error Only Dialog and AlertDialog expose this handler.
sheet('settings').on_close_notification(null);
