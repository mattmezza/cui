import {App, attachment, button} from '../../typescript/index.js';
import type {Attachment, AttachmentActionNotificationV1, ComponentNotificationV1, ValueNotificationV1} from '../../typescript/index.js';
const app = new App();
attachment('file').attachment_actions({open: true, remove: false, retry: true}).attachment_actions();
const old: ValueNotificationV1 | undefined = app.poll_value_notification_v1();
const event: ComponentNotificationV1 | undefined = app.poll_component_notification_v1();
if (event?.kind === 'attachment-action') {
 const action: AttachmentActionNotificationV1 = event;
 const source: 'pointer'|'keyboard'|'accessibility'|undefined = action.source;
 const frame: bigint = action.frame;
 void source; void frame;
}
// @ts-expect-error independent choices must be booleans
attachment().attachment_actions({open: 1});
if (app.supports_attachment_action_callbacks()) {
 attachment().on_attachment_action(action => {
   const node: Attachment = action.node;
   const name: 'open' | 'remove' | 'retry' = action.action;
   const frame: bigint = action.frame;
   // @ts-expect-error snapshots are immutable
   action.action = 'remove';
   void node; void name; void frame;
 }).on_attachment_action(null);
}
// @ts-expect-error only Attachments expose this handler
button().on_attachment_action(() => {});
// @ts-expect-error a handler is a function or null
attachment().on_attachment_action(true);
void old;
