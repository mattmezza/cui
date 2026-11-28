import {App, item, tree} from '../index.cjs';
import type {Item, Tree, TreeActivationNotificationV1, TreeChangeNotificationV1} from '../index.cjs';

tree('documents').on_tree_change(function (event) {
  const owner: Tree = this;
  const notice: TreeChangeNotificationV1 = event;
  if (event.reason === 'selection') {
    const origin: Tree = event.node;
    const selected: Item | undefined = event.selectedNode;
    // @ts-expect-error A related Item may have been removed before delivery.
    const requiredItem: Item = event.selectedNode;
    void [origin, selected, requiredItem];
  } else {
    const origin: Item = event.node;
    const related: Tree = event.treeNode;
    const expanded: boolean = event.expanded;
    void [origin, related, expanded];
  }
  void [owner, notice];
}).on_tree_activate(function (event) {
  const owner: Tree = this;
  const related: Tree = event.treeNode;
  const origin: Item = event.node;
  const frame: bigint = event.frame;
  const notice: TreeActivationNotificationV1 = event;
  // @ts-expect-error Identity in a copied snapshot is readonly.
  event.treeHandle.slot = 0;
  void [owner, related, origin, frame, notice];
}).on_tree_change(null).on_tree_activate(null).row_activation(false);

// @ts-expect-error Register Tree change handlers on the owning Tree.
item('release-notes').on_tree_change(null);

declare const app: App;
if (app.supports_tree_change_notifications() && app.supports_tree_row_activation()) {
  const notice = app.poll_interaction_notification_v1();
  if (notice?.kind === 'tree-activation') {
    const origin: Item | undefined = notice.node;
    const owner: Tree | undefined = notice.treeNode;
    void [origin, owner];
  }
}
