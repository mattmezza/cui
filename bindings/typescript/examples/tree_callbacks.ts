import {App, column, item, label, tree} from '../../node/index.cjs';
import type {Item} from '../../node/index.cjs';

const app = new App({title: 'Project documents', width: 600, height: 420, backend: 'headless'});

try {
  if (!app.supports_tree_change_notifications() || !app.supports_tree_row_activation())
    throw new Error('This example requires typed Tree changes and invocations');

  const folder = item('documents', 'Documents').checked(true);
  const notes = item('notes', 'Release notes').step_status(1);
  const roadmap = item('roadmap', 'Roadmap').step_status(1);
  const documents = new Map([
    [notes, {title: 'Release notes', body: 'The latest build adds responsive navigation.'}],
    [roadmap, {title: 'Roadmap', body: 'Next up are keyboard and accessibility checks.'}],
  ]);
  const selection = label('Selected: Documents');
  const title = label('Document preview');
  const body = label('Choose a file and press Enter or click to open it.');
  let opened: Item | undefined;

  const listing = tree('files').children(folder, notes, roadmap).select(folder)
    .on_tree_change(event => {
      if (event.reason === 'expansion') {
        selection.label(event.expanded ? 'Documents expanded' : 'Documents collapsed');
      } else {
        const document = event.selectedNode && documents.get(event.selectedNode);
        selection.label('Selected: ' + (document?.title ?? 'Documents'));
      }
    })
    .on_tree_activate(event => {
      const document = documents.get(event.node);
      if (!document) return;
      title.label(document.title);
      body.label(document.body);
      opened = event.node;
      console.log('Opened ' + document.title);
    });
  app.mount(column().gap(12).children(label('Project documents'), listing, selection, title, body));

  app.step_only().key('down', 'tab').key('up', 'tab').step_only();
  app.key('down', 'down').key('up', 'down');
  if (app.step() !== 1 || opened) throw new Error('Expected selection without opening the document');
  app.key('down', 'enter').key('up', 'enter');
  if (app.step() !== 1 || opened !== notes) throw new Error('Expected Release notes to open');
} finally {
  app.dispose();
}
