import {App,accordion,collapsible,item} from '../index.cjs';
import type {
  Accordion, Collapsible, DisclosureChangeNotificationV1, DisclosureConfig,
  DisclosureTriggerStyle, Item,
} from '../index.cjs';
const config:DisclosureConfig={joined:true,width:-1,cardBackgroundRgba:0,collapsedIcon:'chevron-right'};
const style:DisclosureTriggerStyle={hoverRgba:0,cursor:'zoom_out'};
accordion('workspace').disclosure_configure(config).disclosure_configure(null);
collapsible('advanced').disclosure_configure({borderless:true}).set_trigger_style(style).set_trigger_style(null);
item('editor').set_trigger_style(style);
// @ts-expect-error invalid cursor
item().set_trigger_style({cursor:'invalid'});
// @ts-expect-error flags are boolean
accordion().disclosure_configure({joined:1});
import type {DisclosureHeading,DisclosureDivider,DisclosureHeadingLayer} from '../index.cjs';
const heading:DisclosureHeading={box:{width:-1,height:44},typography:{fontSize:16,weight:2,wrap:true},titleRgba:0};
const divider:DisclosureDivider={thickness:0,colorRgba:0};
const layer:DisclosureHeadingLayer='expanded';
accordion().set_disclosure_heading(layer,heading).set_disclosure_divider(divider).set_disclosure_divider(null);
collapsible().set_disclosure_heading('normal',null);
item().set_disclosure_heading('disabled',heading);
// @ts-expect-error invalid heading layer
item().set_disclosure_heading('hover',heading);
// @ts-expect-error invalid typography weight
item().set_disclosure_heading('normal',{typography:{weight:4}});
// @ts-expect-error divider requires Accordion, not Item
item().set_disclosure_divider(divider);

// @ts-expect-error fontSize is required when typography is supplied
item().set_disclosure_heading('normal', {typography: {weight: 2}});

import type {DisclosureTitleState, DisclosureTitleStyle} from '../index.cjs';
const titleState: DisclosureTitleState = 'focus-visible';
const titleStyle: DisclosureTitleStyle = {typography: {fontSize: 17}, titleRgba: 0};
accordion().set_disclosure_title_state(titleState, titleStyle);
item().set_disclosure_title_state('pressed', null);
// @ts-expect-error title state has no box
collapsible().set_disclosure_title_state('hovered', {box: {height: 20}});
// @ts-expect-error invalid title state
accordion().set_disclosure_title_state('normal', titleStyle);

accordion().on_disclosure_change(function (event) {
  const owner: Accordion = event.ownerNode;
  const origin: Item = event.node;
  const source: DisclosureChangeNotificationV1['source'] = event.source;
  const previous: boolean = event.previous;
  if (owner === this && previous && source) origin.open(false);
}).on_disclosure_change(null);
collapsible().on_disclosure_change(function (event) {
  const owner: Collapsible = this;
  const origin: Collapsible = event.node;
  if (event.expanded && owner === origin) origin.open(false);
});
// @ts-expect-error Item keeps ordinary Change.
item().on_disclosure_change(() => {});
// @ts-expect-error null is the explicit handler reset.
accordion().on_disclosure_change(undefined);

declare const app: App;
const event = app.poll_interaction_notification_v1();
if (event?.kind === 'disclosure-change') {
  const snapshot: DisclosureChangeNotificationV1 = event;
  const generation: number = snapshot.ownerHandle.generation;
  const frame: bigint = snapshot.frame;
  // @ts-expect-error a copied historical handle is immutable.
  snapshot.ownerHandle.generation = 0;
}
