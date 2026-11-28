import {App, CornerRadii, button, column, notification, notification_slot, rating,
  type NotificationCardStyle, type NotificationCloseStyle} from '../index.cjs';

declare const app: App;
const style: NotificationCardStyle = {fillRgba: 0, borderWidth: 2, corners: new CornerRadii(12)};
const card = notification('card');
if (app.supports_notification_card_style()) card.set_card_style(style).set_card_style(null);
const close: NotificationCloseStyle = {cursor: 'pointer', focusMode: 'outer-ring', icon: 'close'};
if (app.supports_notification_close_style()) card.set_close_style(close).set_close_style(null);
// @ts-expect-error Close styling requires a Notification.
column().set_close_style(close);
// @ts-expect-error focus treatment must follow Button conventions.
card.set_close_style({focusMode: 'outline'});
// @ts-expect-error Color is numeric RGBA.
card.set_card_style({borderRgba: '#fff'});
// @ts-expect-error Card styling belongs to the Notification.
column().set_card_style(style);
const body = notification_slot('body', 'body').gap(6).textDefaults(14)
  .children(button('pin')).disabled(false);
const actions = notification_slot('actions', 'actions').children(button('review'), button('archive'));
card.children(body, [actions]);
const score = rating('score').on_scalar_change(event => {
  const value: number = event.value;
  void value;
});
if (app.supports_notification_slot_kind(score.kind)) body.children(score);
// @ts-expect-error The capability query takes a numeric Node.kind.
app.supports_notification_slot_kind('rating');
// @ts-expect-error Ordinary Columns are not slots.
card.children(column());
// @ts-expect-error Only Body or Actions is supported.
notification_slot('footer', 'footer');
