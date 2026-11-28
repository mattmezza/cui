'use strict';
const assert = require('node:assert/strict');
const cui = require('..');

function launchSettings(app) {
  const available = app.picker_callback_categories_v1();
  if (!['date-change', 'time-change', 'color-change'].every(name => available.includes(name))) {
    throw new Error('Use a bridge and addon with date, time and color callbacks.');
  }
  const values = {};
  const dateLabel = cui.label('Date: 2024-02-27');
  const timeLabel = cui.label('Opens at: 09:45:30');
  const colorLabel = cui.label('Accent: #FF0000FF');
  const date = cui.calendar('launch-date').date_value(2024, 2, 27).on_date_change(event => {
    values.date = event.date;
    const [year, month, day] = event.date;
    dateLabel.label(`Date: ${String(year).padStart(4, '0')}-${two(month)}-${two(day)}`);
  });
  const time = cui.time_field('opens-at').time_value(9, 45, 30).on_time_value_change(event => {
    values.time = event.time;
    timeLabel.label(`Opens at: ${event.time.map(two).join(':')}`);
  });
  const color = cui.color_picker('accent').color_rgba(0xff0000ff).on_color_change(event => {
    values.accent = event.rgba;
    colorLabel.label(`Accent: #${event.rgba.toString(16).toUpperCase().padStart(8, '0')}`);
  });
  app.mount(cui.column().gap(8).children(
    cui.label('Launch settings'), date, dateLabel, time, timeLabel, color, colorLabel,
  ));
  return {date, time, color, values};
}

function two(value) {
  return String(value).padStart(2, '0');
}

function click(app, {x, y, width, height}, fraction = .5) {
  const px = x + width * fraction;
  const py = y + height / 2;
  app.pointer('down', px, py).pointer('up', px, py).step_only();
}

function main() {
  const fontPath = process.argv[2];
  const app = new cui.App({
    title: 'Launch settings', backend: fontPath ? 'sdl' : 'headless', fontPath,
    width: 560, height: 680,
  });
  try {
    const {date, time, color, values} = launchSettings(app);
    if (fontPath) {
      app.run();
      return;
    }
    app.step_only();
    click(app, date.calendar_day_bounds(2024, 2, 29));
    click(app, time.bounds(), .22);
    app.key('down', 'up').key('up', 'up').step_only();
    click(app, color.color_part_bounds(3));
    assert.equal(app.step(), 3);
    assert.deepEqual(values, {date: [2024, 2, 29], time: [10, 45, 30], accent: 0xff000080});
    console.log('Launch settings updated');
  } finally {
    app.dispose();
  }
}

if (require.main === module) main();
