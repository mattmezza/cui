import {
  App, CornerRadii, ShadowPart, ShadowPreset, button, checkbox, column, label,
  notification, notification_slot,
  type NotificationCardStyle, type NotificationCloseStyle, type NotificationSlot, type Node,
} from '../../node/index.cjs';

const app = new App({title: 'Reports workspace', width: 360, height: 480});
try {
  if (!app.supports_notification_slots()) {
    throw new Error('This example requires a bridge with Notification slots');
  }
  const status = label('No report selected');
  let message = '';
  const update = (value: string) => {
    message = value;
    status.label(value);
  };
  const card = notification('draft', 'Weekly report ready');
  const pin = checkbox('pin', 'Pin this draft')
    .on_change(event => update(event.checked ? 'Draft pinned' : 'Draft unpinned'));
  const review = button('review').label('Review').on_click(() => update('Reviewing the weekly report'));
  const archive = button('archive').label('Archive').on_click(() => {
    update('Archived the weekly report');
    card.open(false);
  });
  const body: NotificationSlot = notification_slot('draft-content', 'body')
    .children(label('Visibility · Private'), pin);
  const actions = notification_slot('draft-actions', 'actions').gap(6).children(review, archive);
  card.children(body, actions).open();
  if (app.supports_notification_card_style()) {
    const surface: NotificationCardStyle = {
      borderRgba: 0x8a9cb4ff, borderWidth: 2, corners: new CornerRadii(10, 10, 10, 10),
    };
    card.set_card_style(surface);
  }
  if (app.supports_notification_close_style()) {
    const close: NotificationCloseStyle = {
      hoverRgba: 0x8a9cb433, pressedRgba: 0x8a9cb455,
      cursor: 'pointer', focusMode: 'outer-ring', corners: new CornerRadii(5, 5, 5, 5),
    };
    card.set_close_style(close);
  }
  app.mount(column().gap(12).children(label('Reports workspace'), status, card));
  if (card.shadow_target(ShadowPart.MAIN).supported) {
    card.part_shadow_preset(ShadowPart.CARD, ShadowPreset.MD, new CornerRadii(10, 10, 10, 10));
  }
  app.step_only(.4).step_only();

  function tap(widget: Node) {
    const {x, y, width, height} = widget.bounds();
    if (width <= 0 || height <= 0) throw new Error('Missing slot geometry');
    app.pointer('down', x + width / 2, y + height / 2)
       .pointer('up', x + width / 2, y + height / 2).step();
    return message;
  }
  if (tap(pin) !== 'Draft pinned' ||
      tap(review) !== 'Reviewing the weekly report' ||
      !card.is_open() ||
      tap(archive) !== 'Archived the weekly report' || card.is_open()) {
    throw new Error('The report controls did not update the workspace');
  }
  app.step(.4);
  console.log(message);
} finally {
  app.dispose();
}
