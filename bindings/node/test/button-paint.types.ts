import {App, BoxShadow, ButtonPaintPhase, CornerRadii, button, button_group, column,
  type ButtonPaint} from '../index.cjs';

export function viewMode(app: App) {
  const list = button('list').label('List');
  const selected: ButtonPaint = {
    backgroundRgba: 0x154467ff, foregroundRgba: 0xffffffff,
    corners: new CornerRadii(4, 8, 4, 8), shadows: [new BoxShadow(0, 1, 1)],
  };
  const grid = button('grid').label('Grid');
  if (app.supports_button_paint()) {
    grid.button_paint(ButtonPaintPhase.SELECTED, selected)
      .button_paint(ButtonPaintPhase.FOCUS, null);
  }
  return button_group('view').children(list, grid).selection('single', list);
}

// @ts-expect-error Button paint is a Button method
column().button_paint(ButtonPaintPhase.INSTANCE, {});
// @ts-expect-error a phase is one of the declared values
button().button_paint(9, {});
// @ts-expect-error shadow layers must use the BoxShadow type
button().button_paint(ButtonPaintPhase.HOVER, {shadows: [{sigma: 1}]});
