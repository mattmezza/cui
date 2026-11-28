import {App, column, item, label, radio_group, select, stepper} from '../../node/index.cjs';
import type {Bounds, Node, SelectionChangeControl} from '../../node/index.cjs';

declare const process: {argv: string[]};

function deploymentReview(app: App) {
  if (!app.supports_selection_change_callbacks())
    throw new Error('Deployment review needs V1 selection notifications.');

  const staging = item('staging', 'Staging');
  const production = item('production', 'Production');
  const canary = item('canary', 'Canary');
  const full = item('full', 'Full rollout');
  const prepare = item('prepare', 'Prepare');
  const review = item('review', 'Review');
  const environment = radio_group('environment').children(staging, production).select(staging);
  const rollout = select('rollout').children(canary, full).select(canary);
  const stages = stepper('stages').children(prepare, review).select(prepare);
  const summary = label('Staging · Canary · Prepare');
  const names = new Map<Node, string>([
    [staging, 'Staging'], [production, 'Production'], [canary, 'Canary'],
    [full, 'Full rollout'], [prepare, 'Prepare'], [review, 'Review'],
  ]);
  const values = new Map<SelectionChangeControl, string>([
    [environment, 'Staging'], [rollout, 'Canary'], [stages, 'Prepare'],
  ]);
  for (const field of [environment, rollout, stages]) {
    field.on_selection_change(({node, selectedNode}) => {
      values.set(node, (selectedNode && names.get(selectedNode)) ?? 'No selection');
      summary.label([environment, rollout, stages].map(control => values.get(control)).join(' · '));
    });
  }
  app.mount(column().gap(8).children(
    label('Deployment review'), label('Environment'), environment, label('Rollout'),
    rollout, label('Stage'), stages, summary,
  ));
  return {environment, production, rollout, full, stages, values, summary};
}

function click(app: App, {x, y, width, height}: Bounds) {
  const cx = x + width / 2;
  const cy = y + height / 2;
  app.pointer('down', cx, cy).pointer('up', cx, cy).step_only();
}

const fontPath = process.argv[2];
const app = new App({
  backend: fontPath ? 'sdl' : 'headless', fontPath,
  title: 'Deployment review', width: 560, height: 480,
});
try {
  const {environment, production, rollout, full, stages, values, summary} = deploymentReview(app);
  if (fontPath) {
    app.run();
  } else {
    app.step_only();
    click(app, production.bounds());
    click(app, rollout.bounds());
    click(app, full.bounds());
    click(app, stages.numeric_part_bounds(2));
    if (app.step() !== 3 || values.get(environment) !== 'Production' ||
        values.get(rollout) !== 'Full rollout' || values.get(stages) !== 'Review' ||
        summary.bounds().width <= 0)
      throw new Error('Expected three applied selections and a rendered summary');
    console.log('Production · Full rollout · Review');
  }
} finally {
  app.dispose();
}
