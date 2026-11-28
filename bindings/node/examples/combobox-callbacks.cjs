'use strict';
const assert = require('node:assert/strict');
const {App, column, combobox, item, label} = require('..');

const fontPath = process.argv[2];
const app = new App({title: 'Deployment region', width: 520, height: 320,
  backend: fontPath ? 'sdl' : 'headless', fontPath});

function deploymentForm() {
  const europe = item('eu', 'Europe');
  const americas = item('us', 'Americas');
  const regions = new Map([[europe, 'Europe'], [americas, 'Americas']]);
  const queryStatus = label('Type to filter the regions');
  const selectionStatus = label('Deploying to Europe');
  const selections = [];
  const region = combobox('region').detail('Choose a region').children(europe, americas)
    .select(europe).on_combobox_change(event => {
      if (event.reason === 'query') {
        queryStatus.label(event.query ? `Filtering regions for ${event.query}` : 'Showing all regions');
        return;
      }
      const name = regions.get(event.selectedNode);
      if (name) {
        selectionStatus.label(`Deploying to ${name}`);
        selections[0] = name;
      }
    });
  app.mount(column().gap(8).children(label('Deployment region'), region, queryStatus, selectionStatus));
  return {region, selections};
}

function main() {
  if (!app.supports_combobox_callbacks()) throw new Error('Use a bridge and addon with ComboBox callbacks.');
  const {region, selections} = deploymentForm();
  if (fontPath) {
    app.run();
    return;
  }
  app.step_only();
  const {x, y, width, height} = region.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
  app.text_input('Am').key('down', 'enter');
  assert.equal(app.step(), 2);
  assert.deepEqual(selections, ['Americas']);
  console.log(`Deploying to ${selections[0]}`);
}

try {
  main();
} catch (error) {
  app.dispose();
  throw error;
} finally {
  if (!fontPath) app.dispose();
}
