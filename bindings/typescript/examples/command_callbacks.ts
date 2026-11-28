import {App, column, command, item, label} from '../../node/index.cjs';
import type {Item} from '../../node/index.cjs';

const app = new App({title: 'Reports workspace', width: 640, height: 420, backend: 'headless'});

try {
  if (!app.supports_command_notifications()) throw new Error('This example requires typed Command notifications');
  const open = item('open', 'Open quarterly report');
  const exportReport = item('export', 'Export report as CSV');
  const status = label('Choose a report action');
  const search = label('Type to filter actions');
  let confirmed: Item | undefined;

  const palette = command('Report actions').children(open, exportReport)
    .on_command_change(event => {
      if (event.reason === 'query')
        search.label(event.query ? 'Searching for ' + event.query : 'Type to filter actions');
      else if (event.relatedNode === exportReport) status.label('Export report as CSV selected');
      else if (event.relatedNode === open) status.label('Open quarterly report selected');
    })
    .on_command_activate(event => {
      const message = event.node === exportReport ? 'Quarterly report exported as CSV' : 'Quarterly report opened';
      confirmed = event.node;
      status.label(message);
      console.log(message);
    });
  app.mount(column().gap(12).children(label('Reports workspace'), palette, search, status));

  app.step_only();
  app.key('down', 'tab').key('up', 'tab').step_only();
  app.text_input('export');
  if (app.step() !== 2 || confirmed) throw new Error('Expected selection and query without confirmation');
  app.key('down', 'enter').key('up', 'enter');
  if (app.step() !== 1 || confirmed !== exportReport) throw new Error('Expected the export confirmation');
} finally {
  app.dispose();
}
