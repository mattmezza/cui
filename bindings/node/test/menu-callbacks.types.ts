import {dropdown_button, menu, select} from '../index.cjs';
import type {DropdownButton, Item, Menu, MenuCommandNotificationV1} from '../index.cjs';

menu('export').on_menu_command(event => {
  const owner: Menu = event.node;
  const command: Item | undefined = event.commandNode;
  const frame: bigint = event.frame;
  const kind: 'menu-command' = event.kind;
  // @ts-expect-error The command identity belongs to the snapshot.
  event.commandHandle.slot = 0;
  // @ts-expect-error Source evidence can be absent.
  const source: 'keyboard' = event.source;
  void [owner, command, frame, kind, source];
}).on_menu_command(null).on_change(event => {
  const frame: number = event.frame;
  void frame;
});

dropdown_button('archive').on_menu_command(event => {
  const owner: DropdownButton = event.node;
  const notice: MenuCommandNotificationV1 = event;
  void [owner, notice];
}).on_click(event => {
  const frame: number = event.frame;
  void frame;
});

// @ts-expect-error Select exposes selection change, with no Item command handler.
select('mode').on_menu_command(null);
