import {App, button, button_group, column, label, type ButtonGroupChangeEvent} from '../../node/index.cjs';

const app = new App({backend: 'headless', width: 520, height: 260});
try {
  if (!app.supports_button_group_selection()) throw new Error('ButtonGroup selection requires a compatible bridge');
  const day = button('day').label('Day');
  const week = button('week').label('Week');
  const month = button('month').label('Month');
  const summary = label('Showing the last day.');
  let shown = 'day';
  const updateRange = (event: ButtonGroupChangeEvent) => {
    const selected = event.selectedButtons[0];
    if (selected) {
      shown = selected === week ? 'week' : selected === month ? 'month' : 'day';
      summary.label(`Showing the last ${shown}.`);
    }
  };
  const ranges = button_group('report-range').children(day, week, month)
    .focus_treatment('outer-ring').selection('single', day).on_change(updateRange);
  app.mount(column().gap(12).children(label('Reporting range'), ranges, summary)).step();
  const {x, y, width, height} = week.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
     .pointer('up', x + width / 2, y + height / 2).step();
  if (shown !== 'week' || ranges.current_selection().selectedButtons[0] !== week)
    throw new Error('Week selection was not applied');
  console.log('Showing the last week.');
} finally { app.dispose(); }
