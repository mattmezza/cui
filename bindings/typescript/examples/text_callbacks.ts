import {App, column, editor, input, input_group, label, textarea} from '../../node/index.cjs';
import type {TextChangeControl} from '../../node/index.cjs';

declare const process: {argv: string[]};

function releaseDraft(app: App) {
  if (!app.supports_text_change_callbacks())
    throw new Error('The release draft needs V1 text notifications.');

  const title = input('title').placeholder('Release title');
  const audience = input_group('audience').detail('Audience');
  const notes = textarea('notes').textarea_layout({width: 420, rows: 3});
  const snippet = editor('snippet').visual_size(420, 112);
  const summary = label('Draft is empty');
  const fields = [title, audience, notes, snippet];
  const preview = new Map<TextChangeControl, string>();

  for (const field of fields) {
    field.on_text_change(event => {
      preview.set(event.node, event.text);
      const heading = preview.get(title) || 'Untitled release';
      const recipient = preview.get(audience) || 'Everyone';
      const words = (preview.get(notes) || '').match(/\S+/gu)?.length ?? 0;
      const example = preview.get(snippet) ? ' · Example included' : '';
      summary.label(`${heading} · ${recipient} · ${words} note words${example}`);
    });
  }
  app.mount(column().gap(8).children(
    label('Release draft'), label('Title'), title, label('Audience'), audience,
    label('Notes'), notes, label('Code example'), snippet, summary,
  ));
  return {fields, preview, summary};
}

const fontPath = process.argv[2];
const app = new App({
  backend: fontPath ? 'sdl' : 'headless', fontPath,
  title: 'Release draft', width: 560, height: 580,
});
try {
  const {fields, preview, summary} = releaseDraft(app);
  if (fontPath) {
    app.run();
  } else {
    app.step_only();
    const drafts = ['Café update', 'Maintainers', 'New release notes', 'make build'];
    for (const [index, field] of fields.entries()) {
      const {x, y} = field.bounds();
      app.pointer('down', x + 6, y + 6).pointer('up', x + 6, y + 6).step_only();
      app.text_input(drafts[index]).step_only();
    }
    if (app.step() !== 4 || !fields.every((field, index) => preview.get(field) === drafts[index]) ||
        summary.bounds().width <= 0)
      throw new Error('Expected four applied draft updates and a rendered summary');
    console.log('Release draft preview updated');
  }
} finally {
  app.dispose();
}
