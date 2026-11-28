import {App, command, item} from '../index.cjs';
import type {
  Command, CommandActivationNotificationV1, CommandChangeNotificationV1, Item,
} from '../index.cjs';

command('reports').on_command_change(function (event) {
  const owner: Command = this;
  const origin: Command = event.node;
  const selected: Item | undefined = event.relatedNode;
  const query: string = event.query;
  const notice: CommandChangeNotificationV1 = event;
  // @ts-expect-error Related nodes can be absent from change snapshots.
  const requiredItem: Item = event.relatedNode;
  void [owner, origin, selected, query, notice, requiredItem];
}).on_command_activate(function (event) {
  const owner: Command = this;
  const related: Command = event.relatedNode;
  const item: Item = event.node;
  const frame: bigint = event.frame;
  const notice: CommandActivationNotificationV1 = event;
  // @ts-expect-error Confirmations carry no query.
  const query: string = event.query;
  // @ts-expect-error Copied identities are readonly.
  event.handle.slot = 0;
  void [owner, related, item, frame, notice, query];
}).on_command_change(null).on_command_activate(null).on_change(event => {
  const frame: number = event.frame;
  void frame;
});

// @ts-expect-error Item still offers Click, with no Command owner handler.
item('export').on_command_activate(null);

declare const app: App;
if (app.supports_command_notifications()) {
  const snapshot = app.poll_interaction_notification_v1();
  if (snapshot?.kind === 'command' && snapshot.reason === 'activate') {
    const origin: Item | undefined = snapshot.node;
    const owner: Command | undefined = snapshot.relatedNode;
    void [origin, owner];
  }
}
