import {App, Item, Tree, ValueNotificationV1, NotificationV1, tree, item} from '../../typescript/index.js';
const app = new App();
if (app.supports_tree_row_activation()) {
 tree('files').row_activation().row_activation(false);
 // @ts-expect-error configuration belongs to the Tree
 item('file').row_activation();
}
const old: NotificationV1 | undefined = app.poll_notification_v1();
const value: ValueNotificationV1 | undefined = app.poll_value_notification_v1();
if (value) {
 const frame: bigint = value.frame; void frame;
 if (value.kind === 'scalar-change') {const n: number = value.value; void n;}
 if (value.kind === 'text-change') {const s: string = value.text; void s;}
 if (value.kind === 'selection-change') {
  const slot: number = value.selectedHandle.slot; void slot;
  const node = value.selectedNode; void node;
  // @ts-expect-error copied handles are readonly
  value.selectedHandle.slot = 1;
 }
 // @ts-expect-error each discriminated alternative has its own payload
 const guessed: string = value.text; void guessed;
}
if (old) {
 // @ts-expect-error the existing union does not acquire new value kinds
 const scalar: 'scalar-change' = old.kind; void scalar;
}
const interaction = app.poll_interaction_notification_v1();
switch (interaction?.kind) {
 case 'tree-activation': {
  const origin: Item | undefined = interaction.node; void origin;
  const owner: Tree | undefined = interaction.treeNode; void owner;
  const sequence: number | undefined = interaction.eventIndex; void sequence;
  // @ts-expect-error historical identity stays readonly
  interaction.treeHandle.generation = 0;
  // @ts-expect-error only an expansion reports the new branch state
  void interaction.expanded;
  break;
 }
 case 'tree-change': {
  if (interaction.reason === 'selection') {
   const tree: Tree | undefined = interaction.node; void tree;
   const previous: Item | undefined = interaction.previousNode; void previous;
   const selected: Item | undefined = interaction.selectedNode; void selected;
   // @ts-expect-error handles stay readonly
   interaction.previousHandle.slot = 0;
   // @ts-expect-error selection carries Item handles
   void interaction.expanded;
  } else {
   const branch: Item | undefined = interaction.node; void branch;
   const tree: Tree | undefined = interaction.treeNode; void tree;
   const expanded: boolean = interaction.expanded; void expanded;
   // @ts-expect-error expansion carries Tree ownership
   void interaction.selectedHandle;
  }
  break;
 }
 case 'command': {
  const source = interaction.source; void source;
  if (interaction.reason === 'activate') {
   const absent: undefined = interaction.query; void absent;
   const palette_query: string | undefined = interaction.relatedNode?.current_text(); void palette_query;
  } else {
   const query: string = interaction.query; void query;
  }
  // @ts-expect-error the related handle is immutable
  interaction.relatedHandle.slot = 0;
  break;
 }
 case 'date-change': {
  const day: number = interaction.date[2]; void day;
  const current: [number, number, number] | undefined = interaction.node?.current_date();
  void current;
  // @ts-expect-error a copied date tuple is readonly
  interaction.date[0] = 2000;
  break;
 }
 case 'time-change': {
  const minute: number = interaction.time[1]; void minute;
  // @ts-expect-error a copied time tuple is readonly
  interaction.time[1] = 0;
  break;
 }
 case 'color-change': {
  const rgba: number = interaction.rgba; void rgba;
  break;
 }
}
app.dispose();
