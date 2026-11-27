import {App} from '../../node/index.cjs';
import type {
  AlertDialog, Button, ComponentNotificationV1, Dialog, DialogActionNotificationV1,
  NotificationHandleV1, ValueNotificationV1,
} from '../../node/index.cjs';

const app = new App();
const supported: boolean = app.supports_dialog_action_notifications();
const event = app.poll_dialog_action_notification_v1();
if (supported && event?.kind === 'dialog-action') {
  const notice: DialogActionNotificationV1 = event;
  const owner: Dialog | AlertDialog | undefined = notice.dialog;
  const button: Button | undefined = notice.node;
  const handle: NotificationHandleV1 = notice.dialogHandle;
  const frame: bigint = notice.frame;
  const role: 'confirm' | 'cancel' | 'close' = notice.role;
  const index: number | undefined = notice.eventIndex;
  // @ts-expect-error Captured evidence is readonly.
  notice.eventIndex = 7;
  // @ts-expect-error The legacy value view excludes the new action tag.
  const value: ValueNotificationV1 = notice;
  // @ts-expect-error The prior component view excludes the new action tag.
  const attachment: ComponentNotificationV1 = notice;
  void [owner, button, handle, frame, role, index, value, attachment];
}
