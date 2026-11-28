import {App, column, combobox, item, label} from '../../node/index.cjs';
import type {Item} from '../../node/index.cjs';

const app = new App({title: 'Deployment region', width: 520, height: 320, backend: 'headless'});

try {
  if (!app.supports_combobox_callbacks()) throw new Error('Use a bridge and addon with ComboBox callbacks.');
  const europe = item('eu', 'Europe');
  const americas = item('us', 'Americas');
  const filter = label('Type to filter the regions');
  const destination = label('Deploying to Europe');
  let selected: Item | undefined;

  const region = combobox('region').detail('Choose a region').children(europe, americas)
    .select(europe).on_combobox_change(event => {
      if (event.reason === 'query') {
        filter.label(event.query ? `Filtering regions for ${event.query}` : 'Showing all regions');
      } else if (event.selectedNode) {
        selected = event.selectedNode;
        destination.label(selected === americas ? 'Deploying to Americas' : 'Deploying to Europe');
      }
    });
  app.mount(column().gap(8).children(label('Deployment region'), region, filter, destination));
  app.step_only();
  const {x, y, width, height} = region.bounds();
  app.pointer('down', x + width / 2, y + height / 2)
    .pointer('up', x + width / 2, y + height / 2).step_only();
  app.text_input('Am').key('down', 'enter');
  if (app.step() !== 2 || selected !== americas) throw new Error('Expected query followed by Americas selection');
  console.log('Deploying to Americas');
} finally {
  app.dispose();
}
