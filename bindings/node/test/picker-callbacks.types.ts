import {App, calendar, color_picker, date_picker, localized_time_field, time_field} from '../index.cjs';
import type {Calendar, ColorPicker, DatePicker, TimeField} from '../index.cjs';

calendar('calendar').on_date_change(function (change) {
  const origin: Calendar = change.node;
  const owner: Calendar = this;
  const [year, month, day] = change.date;
  void [origin, owner, year, month, day];
  // @ts-expect-error Date snapshots are read-only.
  change.date[2] = 1;
});
date_picker('date').on_date_change(function (change) {
  const nodes: DatePicker[] = [this, change.node];
  void nodes;
}).on_date_change(null);
time_field('time').on_time_value_change(function (change) {
  const nodes: TimeField[] = [this, change.node];
  const time: readonly [number, number, number] = change.time;
  void [nodes, time];
});
color_picker('accent').on_color_change(function (change) {
  const nodes: ColorPicker[] = [this, change.node];
  const rgba: number = change.rgba;
  void [nodes, rgba];
});

const app = new App();
const change = app.poll_interaction_notification_v1();
if (change?.kind === 'date-change') {
  // @ts-expect-error A manually polled origin may already be gone.
  const node: Calendar | DatePicker = change.node;
  void node;
}
const category: 'date-change' | 'time-change' | 'color-change' = app.picker_callback_categories_v1()[0];
void category;
// @ts-expect-error Localized fields retain their separate callback contract.
localized_time_field('localized').on_time_value_change(() => {});
