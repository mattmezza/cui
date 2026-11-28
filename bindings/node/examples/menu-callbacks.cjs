'use strict';

const assert = require('node:assert/strict');
const {App, column, dropdown_button, item, label} = require('..');

const fontPath = process.argv[2];
const app = new App({title: 'Reports workspace', width: 640, height: 420,
  backend: fontPath ? 'sdl' : 'headless', fontPath});

try {
  if (!app.supports_menu_command_notifications()) throw new Error('This example requires typed Menu commands');
  const status = label('Quarterly report is ready');
  const csv = item('csv', 'CSV');
  const json = item('json', 'JSON');
  let preferredFormat = 'CSV';
  let lastExport;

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
      exportButton.label(`Export ${preferredFormat}`);
      saveReport();
    });
  app.mount(column().gap(12).children(label('Reports workspace'), exportButton, status));

  function click({x, y, width, height}) {
    const centerX = x + width / 2;
    const centerY = y + height / 2;
    app.pointer('down', centerX, centerY).pointer('up', centerX, centerY);
    app.step();
  }

  if (fontPath) app.run();
  else {
    app.step_only();
    click(exportButton.part_bounds('action'));
    assert.equal(lastExport, 'CSV');
    click(exportButton.part_bounds('menu'));
    click(json.bounds());
    assert.equal(lastExport, 'JSON');
  }
} finally {
  app.dispose();
}
