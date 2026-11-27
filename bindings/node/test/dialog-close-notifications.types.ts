import {App} from '../../node/index.cjs';
import type {
  AlertDialog, Dialog, DialogActionNotificationV1, DialogCloseCause, DialogCloseNotificationV1,
  NotificationHandleV1, ValueNotificationV1,
} from '../../node/index.cjs';

const app = new App();
const supported: boolean = app.supports_dialog_close_notifications();
const event = app.poll_dialog_notification_v1();
if (supported && event?.kind === 'dialog-close') {
  const notice: DialogCloseNotificationV1 = event;
  const node: Dialog | AlertDialog | undefined = notice.node;
  const handle: NotificationHandleV1 = notice.handle;
  const frame: bigint = notice.frame;
  const result: 1 | 2 | 3 = notice.result;
  const cause: DialogCloseCause = notice.cause;
  const index: number | undefined = notice.eventIndex;
  // @ts-expect-error Captured evidence is readonly.
  notice.eventIndex = 7;
  // @ts-expect-error The earlier typed action poll excludes the new close tag.
  const previous: ValueNotificationV1 | DialogActionNotificationV1 = notice;
  void [node, handle, frame, result, cause, index, previous];
}
