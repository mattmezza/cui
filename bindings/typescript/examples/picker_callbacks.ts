import {App, calendar, color_picker, column, label, time_field} from '../../node/index.cjs';
import type {Bounds, DateChangeNotificationV1, TimeChangeNotificationV1} from '../../node/index.cjs';

const app = new App({title: 'Launch settings', backend: 'headless', width: 560, height: 680});

function two(value: number): string {
  return String(value).padStart(2, '0');
}

function click({x, y, width, height}: Bounds, fraction = .5): void {
  const px = x + width * fraction;
  const py = y + height / 2;
  app.pointer('down', px, py).pointer('up', px, py).step_only();
}

try {
  const available = app.picker_callback_categories_v1();
  if (!available.includes('date-change') || !available.includes('time-change') ||
      !available.includes('color-change')) {
    throw new Error('Use a bridge and addon with date, time and color callbacks.');
  }
  const dateLabel = label('Date: 2024-02-27');
  const timeLabel = label('Opens at: 09:45:30');
  const accentLabel = label('Accent: #FF0000FF');
  const values: {
    date?: DateChangeNotificationV1['date'];
    time?: TimeChangeNotificationV1['time'];
    accent?: number;
  } = {};

  const date = calendar('launch-date').date_value(2024, 2, 27).on_date_change(event => {
    values.date = event.date;
    const [year, month, day] = event.date;
    dateLabel.label(`Date: ${String(year).padStart(4, '0')}-${two(month)}-${two(day)}`);
  });
  const time = time_field('opens-at').time_value(9, 45, 30).on_time_value_change(event => {
    values.time = event.time;
    timeLabel.label(`Opens at: ${event.time.map(two).join(':')}`);
  });
  const accent = color_picker('accent').color_rgba(0xff0000ff).on_color_change(event => {
    values.accent = event.rgba;
    accentLabel.label(`Accent: #${event.rgba.toString(16).toUpperCase().padStart(8, '0')}`);
  });

  app.mount(column().gap(8).children(label('Launch settings'), date, dateLabel, time, timeLabel,
    accent, accentLabel)).step_only();
  click(date.calendar_day_bounds(2024, 2, 29));
  click(time.bounds(), .22);
  app.key('down', 'up').key('up', 'up').step_only();
  click(accent.color_part_bounds(3));
  if (app.step() !== 3 || values.date?.join('-') !== '2024-2-29' ||
      values.time?.join(':') !== '10:45:30' || values.accent !== 0xff000080) {
    throw new Error('Expected three applied picker changes');
  }
  console.log('Launch settings updated');
} finally {
  app.dispose();
}
