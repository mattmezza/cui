import {App, column, dropdown_button, item, label} from '../../node/index.cjs';
import type {Bounds} from '../../node/index.cjs';

const app = new App({title: 'Reports workspace', width: 640, height: 420, backend: 'headless'});

try {
  if (!app.supports_menu_command_notifications()) throw new Error('This example requires typed Menu commands');
  const status = label('Quarterly report is ready');
  const csv = item('csv', 'CSV');
  const json = item('json', 'JSON');
  type Format = 'CSV' | 'JSON';
  let preferredFormat: Format = 'CSV';
  let lastExport: Format | undefined;

  function saveReport() {
    lastExport = preferredFormat;
    const message = `Exported Quarterly report as ${preferredFormat}`;
    status.label(message);
    console.log(message);
  }

  const exportButton = dropdown_button('export', 'Export CSV').children(csv, json)
    .on_click(saveReport)
    .on_menu_command(event => {
      if (event.commandNode === csv) preferredFormat = 'CSV';
      else if (event.commandNode === json) preferredFormat = 'JSON';
      else return;
      event.node.label(`Export ${preferredFormat}`);
      saveReport();
    });
  app.mount(column().gap(12).children(label('Reports workspace'), exportButton, status));

  function click({x, y, width, height}: Bounds) {
    const centerX = x + width / 2;
    const centerY = y + height / 2;
    app.pointer('down', centerX, centerY).pointer('up', centerX, centerY);
    app.step();
  }

  function expectExport(format: Format) {
    if (lastExport !== format) throw new Error(`Expected an export in ${format} format`);
  }

  app.step_only();
  click(exportButton.part_bounds('action'));
  expectExport('CSV');
  click(exportButton.part_bounds('menu'));
  click(json.bounds());
  expectExport('JSON');
} finally {
  app.dispose();
}
