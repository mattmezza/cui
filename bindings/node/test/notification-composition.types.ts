import {button, column, notification, notification_slot} from '../index.cjs';

const card = notification('card');
const body = notification_slot('body', 'body').gap(6).textDefaults(14)
  .children(button('pin')).disabled(false);
const actions = notification_slot('actions', 'actions').children(button('review'), button('archive'));
card.children(body, [actions]);
// @ts-expect-error Ordinary Columns are not slots.
card.children(column());
// @ts-expect-error Only Body or Actions is supported.
notification_slot('footer', 'footer');
