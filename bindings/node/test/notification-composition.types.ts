import {App, CornerRadii, button, column, notification, notification_slot, type NotificationCardStyle} from '../index.cjs';

declare const app: App;
const style: NotificationCardStyle = {fillRgba: 0, borderWidth: 2, corners: new CornerRadii(12)};
const card = notification('card');
if (app.supports_notification_card_style()) card.set_card_style(style).set_card_style(null);
// @ts-expect-error Color is numeric RGBA.
card.set_card_style({borderRgba: '#fff'});
// @ts-expect-error Card styling belongs to the Notification.
column().set_card_style(style);
const body = notification_slot('body', 'body').gap(6).textDefaults(14)
  .children(button('pin')).disabled(false);
const actions = notification_slot('actions', 'actions').children(button('review'), button('archive'));
card.children(body, [actions]);
// @ts-expect-error Ordinary Columns are not slots.
card.children(column());
// @ts-expect-error Only Body or Actions is supported.
notification_slot('footer', 'footer');
