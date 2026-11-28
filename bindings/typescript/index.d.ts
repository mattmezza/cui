/** Native CUI bindings. Build bindings/node first; no npm dependencies. */
export type Backend = 'headless' | 'sdl';
export interface AppOptions { initiallyHidden?: boolean; width?: number; height?: number; backend?: Backend; title?: string; fontPath?: string; maxNodes?: number; maxEvents?: number }
export interface Bounds { x: number; y: number; width: number; height: number }
export type Key = 'tab' | 'enter' | 'space' | 'escape' | EditShortcutKey;
export type EditShortcutKey = 'left' | 'right' | 'up' | 'down' | 'home' | 'end' | 'backspace'
  | 'delete' | 'a' | 'z' | 'y' | 'c' | 'x' | 'v' | 'page_up' | 'page_down';
/** Modifier bits are Shift 1, Ctrl 2, Alt 4, Meta 8. */
export type EditKeyChord = readonly [key: EditShortcutKey, modifiers: number];
export interface EditShortcutField {
  /** Replace up to 32 exact editing key chords. Omit the list or pass [] to restore defaults. */
  suppress_edit_keys(chords?: readonly EditKeyChord[]): this;
}
export interface SubmitField<T extends Node> {
  /** Enable or disable Submit capture. Disabling preserves previously queued events. */
  capture_submit(enabled?: boolean): this;
  /** Enable capture and handle each Submit after step. */
  on_submit(callback: (event: InputSubmitNotificationV1 & {readonly node: T}) => void): this;
}
export type KeyPhase = 'down' | 'up';
export type PointerPhase = 'move' | 'down' | 'up';
export type PointerButton = 'primary' | 'secondary' | 'middle';
export interface ClickEvent<T extends Node = Button> { node: T; frame: number }
export interface Node { readonly kind: number; key(value: string): this; bounds(): Bounds; remove(): this }
export interface Container extends Node { children(...items: (Node | Node[])[]): this; gap(value: number): this; gap_px(value: number): this; gap_units(value: number): this }
export interface Row extends Container { textDefaults(size?: number | null, tint?: number | null): this }
export interface Column extends Container { textDefaults(size?: number | null, tint?: number | null): this }
export interface Label extends Node { label(value: string): this }
export type DesignSize = 'inherit' | 'xs' | 'sm' | 'base' | 'md' | 'lg' | 'xl' | '2xl' | '3xl' | '4xl' | '5xl' | '6xl' | '7xl' | '8xl' | '9xl';
/** Shared scale is currently supported by Button, Avatar and Stepper. */
export interface DesignSized {design_size(value: DesignSize): this}
export type ButtonFocus = 'legacy' | 'variant' | 'outer-ring';
export const ButtonPaintPhase: Readonly<{INSTANCE: 0; HOVER: 1; ACTIVE: 2; SELECTED: 3; DISABLED: 4; FOCUS: 5}>;
export type ButtonPaintPhase = typeof ButtonPaintPhase[keyof typeof ButtonPaintPhase];
export interface ButtonPaint {
  backgroundRgba?: number;
  borderRgba?: number;
  foregroundRgba?: number;
  radius?: number;
  corners?: CornerRadii;
  opacity?: number;
  /** Omit to inherit, or pass an empty array to clear inherited shadows. */
  shadows?: readonly BoxShadow[];
}
export interface Button extends Node, DesignSized {
  focus_treatment(mode: ButtonFocus): this;
  /** Replace copied paint for one phase. Pass null or an empty object to clear. */
  button_paint(phase: ButtonPaintPhase, paint: ButtonPaint | null): this;
  dialog_action(action: DialogAction): this;
  /** Handle a named Footer activation after step. Null restores on_click. */
  on_dialog_action(callback: ((event: DialogActionNotificationV1 & {readonly node: Button}) => void) | null): this;
  label(value: string): this; primary(): this; secondary(): this; outline(): this; ghost(): this;
  inherit(): this; xs(): this; sm(): this; small(): this; base(): this; md(): this; medium(): this; lg(): this; large(): this; xl(): this; size(value: "inherit" | "xs" | "sm" | "base" | "md" | "lg" | "xl" | "2xl" | "3xl" | "4xl" | "5xl" | "6xl" | "7xl" | "8xl" | "9xl"): this;
  rounded_theme(): this; rounded_none(): this; rounded_sm(): this; rounded_md(): this; rounded_px(radius: number): this;
  disabled(value?: boolean): this; hover_color(value: string | [number, number, number, number]): this;
  on_click(callback: (event: ClickEvent) => void): this;
}
export function row(): Row & ShadowStyled & PartShadowStyled<0|1>;
export function column(): Column & ShadowStyled & PartShadowStyled<0|1>;
export function label(text?: string): Label & ShadowStyled & PartShadowStyled<0|1>;
export function button(key?: string): Button & ShadowStyled & PartShadowStyled<0|1>;
export type ButtonGroupMode = 'action' | 'single' | 'multiple';
export interface ButtonGroupSelection {
  readonly mode: ButtonGroupMode;
  readonly selectedButtons: readonly Button[];
}
export interface ButtonGroupChange {
  readonly kind: 'button-group-change';
  readonly mode: 'single' | 'multiple';
  readonly selectedHandles: readonly NotificationHandleV1[];
  readonly selectedButtons: readonly (Button | undefined)[];
  readonly activatedHandle: NotificationHandleV1;
  readonly activatedButton: Button | undefined;
  readonly source: 'pointer' | 'keyboard' | 'accessibility' | undefined;
  readonly eventIndex: number | undefined;
}
export interface ButtonGroupChangeEvent extends ChangeEvent, ButtonGroupChange {
  readonly node: ButtonGroup;
}
export interface ButtonGroupNotificationV1 extends NotificationBaseV1, ButtonGroupChange {
  readonly node?: ButtonGroup;
}
export interface ButtonGroup extends Node {
  label(value: string): this;
  disabled(value?: boolean): this;
  children(...buttons: (Button | Button[])[]): this;
  orientation(value: 'horizontal' | 'vertical'): this;
  focus_treatment(mode: ButtonFocus): this;
  /** Replace the mode and selected direct children silently. */
  selection(mode: ButtonGroupMode, ...buttons: Button[]): this;
  current_selection(): ButtonGroupSelection;
  on_change(callback: (event: ButtonGroupChangeEvent) => void): this;
}
export function button_group(key?: string): ButtonGroup;
export class App {
  supports_button_focus(): boolean;
  supports_button_paint(): boolean;
  supports_button_groups(): boolean;
  supports_button_group_selection(): boolean;
  supportsVirtualListAxis(): boolean;
  supportsVirtualListRows(): boolean;
  /** Submit without dispatch. Caller owns draining the shared queue. */
  step_only(dt?: number): this;
  poll_notification_v1(): NotificationV1 | undefined;
  /** Drain the same FIFO as step() and the other notification pollers. */
  poll_button_group_notification_v1(): NotificationV1 | ButtonGroupNotificationV1 | undefined;
  poll_value_notification_v1(): ValueNotificationV1 | undefined;
  poll_component_notification_v1(): ComponentNotificationV1 | undefined;
  supports_attachment_actions(): boolean;
  supports_attachment_action_callbacks(): boolean;
  supports_tree_change_notifications(): boolean;
  supports_tree_row_activation(): boolean;
  supports_dialog_action_notifications(): boolean;
  /** Consume the shared FIFO with named Footer action snapshots enabled. */
  poll_dialog_action_notification_v1(): ValueNotificationV1 | DialogActionNotificationV1 | undefined;
  supports_dialog_close_notifications(): boolean;
  /** Consume the shared FIFO with built-in close causes and supported named Footer activations. */
  poll_dialog_notification_v1(): ValueNotificationV1 | DialogActionNotificationV1 | DialogCloseNotificationV1 | undefined;
  supports_combobox_notifications(): boolean;
  supports_combobox_callbacks(): boolean;
  supports_boolean_change_callbacks(): boolean;
  supports_scalar_change_callbacks(): boolean;
  supports_text_change_callbacks(): boolean;
  supports_selection_change_callbacks(): boolean;
  picker_callback_categories_v1(): readonly ('date-change' | 'time-change' | 'color-change')[];
  /** Consume the shared FIFO with ComboBox query and selection reasons enabled. */
  poll_combobox_notification_v1(): ValueNotificationV1 | ComboBoxChangeNotificationV1 | undefined;
  supports_menu_command_notifications(): boolean;
  /** Consume the shared FIFO with Menu and DropdownButton Item activations enabled. */
  poll_menu_command_notification_v1(): ValueNotificationV1 | MenuCommandNotificationV1 | undefined;
  supports_command_notifications(): boolean;
  /** Optional typed categories. Undefined means the value-poll protocol is unavailable. */
  interaction_notification_categories_v1(): readonly InteractionNotificationCategoryV1[] | undefined;
  /** Read one record from the shared FIFO with all supported typed categories enabled. */
  poll_interaction_notification_v1(): InteractionNotificationV1 | undefined;

  constructor(options?: AppOptions);
  set_window_visible(visible: boolean): this;
  window_visible(): boolean;
  mount(root: Row | Column | RootView): this;
  /** Optional per-app responsive in-app stack; legacy behavior is the default. */
  supports_responsive_notifications(): boolean;
  /** Enables wrapping and independent Close controls. Call outside a step. */
  set_responsive_notifications(enabled: boolean): this;
  /** Whether this app's native bridge offers retained Stepper Fill. */
  supports_stepper_fill(): boolean;
  supports_stepper_wrapped_fill(): boolean;
  /** Whether this app's native bridge offers retained Stepper Centered Fill. */
  supports_stepper_centered_fill(): boolean;
  /** Whether this app's native bridge supports fractional Carousel slides. */
  supports_carousel_axis(): boolean;
  supports_carousel_looping(): boolean;
  supports_carousel_controls(): boolean;
  supports_carousel_control_sizes(): boolean;
  supports_carousel_fit(): boolean;
  supports_carousel_navigation(): boolean;
  supports_carousel_basis(): boolean;
  /** Whether this app's native bridge can animate retained Radio selection. */
  supports_radio_motion(): boolean;
  supports_radio_paint(): boolean;
  /** Whether this app's bridge supports signed Radio and RadioGroup Tab order. */
  supports_radio_tab_index(): boolean;
  /** Whether this app's native bridge can paint passive children inside RadioGroup Items. */
  supports_radio_item_content(): boolean;
  /** Whether this app's native bridge can attach hints to retained radio options. */
  supports_radio_tooltip(): boolean;
  pointer(phase: 'move', x: number, y: number, button?: 'primary'): this;
  pointer(phase: 'down' | 'up', x: number, y: number, button?: PointerButton): this;
  pointer(phase: PointerPhase, x: number, y: number, button?: 'primary'): this;
  key(phase: KeyPhase, key: Key, modifiers?: number, repeat?: boolean): this;
  text_input(text: string): this;
  step(dt?: number): number;
  /** Blocking native runner; calls the optional synchronous hook after dispatch. */
  run(afterFrame?: (app: App) => void): this;
  start(fps?: number): this;
  stop(): this;
  close(): this;
  dispose(): void;
}

export interface ChangeEvent {node: Node; frame: number; checked: boolean; value: number; text: string; selectedHandle: {slot: number; generation: number}}
export interface BooleanControl extends Label {checked(value?: boolean): this; is_checked(): boolean; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface BooleanChangeControl extends BooleanControl {
  /** Handle an applied boolean after step. null restores ordinary Change. */
  on_boolean_change(callback: ((this: BooleanChangeControl, event: BooleanChangeNotificationV1 & {
    readonly node: BooleanChangeControl;
  }) => void) | null): this;
}
export interface NumericControl extends Node {value(value: number): this; current_value(): number}
export interface ScalarChangeControl extends NumericControl {
  /** Handle an applied numeric value after step. null restores ordinary Change. */
  on_scalar_change(callback: ((this: ScalarChangeControl, event: ScalarChangeNotificationV1 & {
    readonly node: ScalarChangeControl;
  }) => void) | null): this;
}
export interface Slider extends ScalarChangeControl {range(minimum: number, maximum: number, step?: number): this; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface Input extends Label {current_text(): string; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface TextChangeControl extends Input {
  /** Handle an applied plain-text snapshot after step. null restores ordinary Change. */
  on_text_change(callback: ((this: TextChangeControl, event: TextChangeNotificationV1 & {
    readonly node: TextChangeControl;
  }) => void) | null): this;
}
export interface NumberInput extends Input, Slider, EditShortcutField {}
export function checkbox(key?: string, text?: string): BooleanChangeControl & PartShadowStyled<0|1|2>;
/** Packed colors are numeric 0xRRGGBBAA. Explicit zero remains present.
 * Geometry and text metrics are BASE-only; description fields require direct Items.
 * RadioGroup accepts root fields on BASE and DISABLED only. */
export interface RadioPaint {
  rootBackground?: number; rootBorder?: number; rootBorderWidth?: number;
  rootRadius?: number; rootPadding?: number; rootGap?: number;
  indicatorBackground?: number; indicatorBorder?: number; indicatorBorderWidth?: number;
  indicatorRadius?: number; indicatorExtent?: number; markColor?: number;
  labelColor?: number; descriptionColor?: number; labelSize?: number; descriptionSize?: number;
  labelWeight?: 0|1|2|3; descriptionWeight?: 0|1|2|3;
}
export const RadioPaintLayer: Readonly<{BASE:0; CHECKED:1; HOVERED:2; PRESSED:3; FOCUSED:4; DISABLED:5}>;
export interface RadioPaintStyled {
  /** Replaces a layer; null or an empty object clears it. Paint emits no notification. */
  radio_paint(layer: 0|1|2|3|4|5, paint: RadioPaint | null): this;
}
export interface RadioSelectionMotion { animate_selection(enabled?: boolean): this }
export interface RadioTabOrder {
  /** Lower signed indices come first. null restores default order. */
  tab_index(index: number | null): this;
}
export interface RadioTooltip {
  /** For standalone Radio or direct RadioGroup Items. null or empty clears the hint. */
  radio_tooltip(text: string | null, delayMs?: number): this;
}
export function radio(key?: string, text?: string): BooleanControl & RadioPaintStyled & RadioSelectionMotion & RadioTabOrder & RadioTooltip & PartShadowStyled<0|1|2>;
export function switch_control(key?: string, text?: string): BooleanChangeControl & PartShadowStyled<0|1|3|4>;
export function toggle(key?: string, text?: string): BooleanChangeControl;
export function slider(key?: string): Slider & PartShadowStyled<0|1|3>;
export function progress(key?: string): NumericControl;
export function badge(key?: string, text?: string): Label & ShadowStyled & PartShadowStyled<0|1>;
export interface InputLayout {
  /** Logical pixels. -1 fills the available width, 0 uses 280. */
  width?: number;
  /** Logical pixels. 0 follows design_size. */
  height?: number;
  design_size?: DesignSize;
  readonly?: boolean;
  text_align?: 'start' | 'center' | 'end';
}
export interface SingleLineInput extends TextChangeControl, EditShortcutField, SubmitField<SingleLineInput> {
  /** Replace options. Omit the argument or pass null to restore defaults. */
  input_layout(options?: Readonly<InputLayout> | null): this;
  /** Copy an empty-field hint. An empty string clears it. */
  placeholder(text: string): this;
}
export function input(key?: string, text?: string): SingleLineInput & ShadowStyled & PartShadowStyled<0|1>;
export interface TextareaLayout {
  /** Logical pixels. -1 fills the available width, 0 uses 280. */
  width?: number;
  /** Logical pixels. 0 uses row sizing. */
  height?: number;
  rows?: number;
  min_rows?: number;
  max_rows?: number;
  auto_grow?: boolean;
  no_wrap?: boolean;
  readonly?: boolean;
  no_indent?: boolean;
}
export interface Textarea extends TextChangeControl, EditShortcutField {
  /** Copy replacement options. Omit the argument or pass null to reset. */
  textarea_layout(options?: Readonly<TextareaLayout> | null): this;
}
export function textarea(key?: string, text?: string): Textarea;
export function number_input(key?: string): NumberInput;

export interface Composite extends Node {children(...items: (Node | Node[])[]): this}
export interface Disclosure extends Label, Composite, DisclosureTriggerStyled {open(value?: boolean): this; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface Group extends Composite {select(item: Item): this; selected(): Item | undefined; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface SelectionChangeControl extends Group {
  /** Observe applied selection after step. null restores on_change. */
  on_selection_change(callback: ((this: SelectionChangeControl, event: SelectionChangeNotificationV1 & {
    readonly node: SelectionChangeControl;
  }) => void) | null): this;
}
export interface Item extends Disclosure, RadioTooltip, RadioPaintStyled {
  /** Direct Carousel Item viewport fraction in [0, 1]; zero resets. */
  carousel_fit(enabled?: boolean): this;
  carousel_basis(fraction: number): this;
  /** Enable or hide passive children of a direct RadioGroup Item. */
  decorate_content(enabled?: boolean): this;
}
export interface Alert extends Label {detail(text: string): this}
export interface Collapsible extends Disclosure, DisclosureConfigured {
  /** Observe applied expansion after step. Pass null to restore ordinary Change. */
  on_disclosure_change(callback: ((this: Collapsible, event: DisclosureChangeNotificationV1 & {
    readonly node: Collapsible; readonly ownerNode: Collapsible;
  }) => void) | null): this;
}
export interface Accordion extends Composite, DisclosureConfigured, DisclosureDividerStyled {
  /** Observe applied Item expansion after step. Pass null to restore Item Change. */
  on_disclosure_change(callback: ((this: Accordion, event: DisclosureChangeNotificationV1 & {
    readonly node: Item; readonly ownerNode: Accordion;
  }) => void) | null): this;
}
export function collapsible(key?: string, text?: string): Collapsible;
export function alert(key?: string, text?: string): Alert;
export function radio_group(key?: string): SelectionChangeControl & RadioPaintStyled & RadioSelectionMotion & RadioTabOrder & PartShadowStyled<0>;
export function tabs(key?: string): SelectionChangeControl;
export function accordion(key?: string): Accordion;
export function item(key?: string, text?: string): Item;

export interface Select extends Group, Label {detail(text: string): this}
export interface ComboBox extends Select {
  current_text(): string;
  /** Observe applied query and selection changes after step. null restores on_change. */
  on_combobox_change(callback: ((this: ComboBox, event: ComboBoxChangeNotificationV1 & {
    readonly node: ComboBox;
  }) => void) | null): this;
}
export function select(key?: string, text?: string): Select & SelectionChangeControl;
export function combobox(key?: string, text?: string): ComboBox;
export interface ComboBoxChangeNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'combobox-change';
  readonly node?: ComboBox;
  readonly reason: 'query' | 'selection';
  readonly query: string;
  readonly selectedHandle: NotificationHandleV1;
  readonly selectedNode?: Item;
}

export interface Menu extends Group {
  /** Handles the copied Item activation after a step. null restores on_change. */
  on_menu_command(callback: ((event: MenuCommandNotificationV1 & {readonly node: Menu}) => void) | null): this;
}
export interface DropdownButton extends Group, Label {
  on_click(callback: (event: ClickEvent<DropdownButton>) => void): this;
  /** Handles the copied Item activation after a step. null restores on_change. */
  on_menu_command(callback: ((event: MenuCommandNotificationV1 & {readonly node: DropdownButton}) => void) | null): this;
  part_bounds(part: 'action' | 'menu'): Bounds;
}
export function dropdown_button(key?: string, text?: string): DropdownButton;
export interface MenuCommandNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'menu-command';
  readonly node?: Group | DropdownButton;
  readonly commandHandle: NotificationHandleV1;
  readonly commandNode?: Item;
  readonly source?: 'pointer' | 'keyboard' | 'accessibility';
  readonly eventIndex?: number;
}

/** Close result: 1 accepted, 2 cancelled, 3 closed. Callbacks run after the C frame. */
export interface CloseEvent { node: Node; frame: number; result: 1 | 2 | 3 }
export interface OpenState extends Node {open(value?: boolean): this; is_open(): boolean}
export interface Surface extends Label, OpenState {detail(text: string): this; on_close(callback: (event: CloseEvent) => void): this}
export type DialogAction = 'none' | 'confirm' | 'cancel' | 'close';
export interface DialogActionNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'dialog-action';
  readonly node?: Button;
  readonly dialogHandle: NotificationHandleV1;
  readonly dialog?: Dialog | AlertDialog;
  readonly role: Exclude<DialogAction, 'none'>;
  readonly source: 'pointer' | 'keyboard' | 'accessibility' | undefined;
  readonly eventIndex: number | undefined;
}
export type DialogCloseCause = 'confirm' | 'cancel' | 'close-icon' | 'escape' | 'outside-press' | 'request';
export interface DialogCloseNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'dialog-close';
  readonly node?: Dialog | AlertDialog;
  readonly result: 1 | 2 | 3;
  readonly cause: DialogCloseCause;
  readonly source: 'pointer' | 'keyboard' | 'accessibility' | undefined;
  readonly eventIndex: number | undefined;
}
export type DialogCompletedCloseNotificationV1<T extends Node = Dialog | AlertDialog> =
  (DialogCloseNotificationV1 | SurfaceCloseNotificationV1) & {readonly node: T};
export type DialogSlotRole = 'header' | 'title' | 'description' | 'content' | 'body' | 'footer';
/** Zero dimensions use default width, automatic height and default margin. */
export interface DialogOptions {
  width?: number; height?: number; margin?: number;
  centered?: boolean; no_escape_dismiss?: boolean; no_outside_dismiss?: boolean;
  hide_close?: boolean; show_close?: boolean; outside_dismiss?: boolean;
}
export interface DialogSlot extends Container {disabled(value?: boolean): this}
export function dialog_slot(key: string, role: DialogSlotRole): DialogSlot;
export interface Dialog extends Surface, Composite {
  dialog_options(options: DialogOptions | null): this;
  /** Handle a completed dismissal after step. Null restores on_close. */
  on_close_notification(callback: ((event: DialogCompletedCloseNotificationV1<Dialog>) => void) | null): this;
  disabled(value?: boolean): this;
}
export interface AlertDialog extends Surface {
  dialog_options(options: DialogOptions | null): this;
  /** Handle a completed dismissal after step. Null restores on_close. */
  on_close_notification(callback: ((event: DialogCompletedCloseNotificationV1<AlertDialog>) => void) | null): this;
  children(...items: (DialogSlot | DialogSlot[])[]): this;
  disabled(value?: boolean): this;
}
export interface Sheet extends Surface, Composite {}
/** Anchor: 0 top-left, 1 top-center, 2 top-right, 3 bottom-left,
 * 4 bottom-center, 5 bottom-right, 6 left-center, 7 right-center. Zero dimensions use defaults. */
export interface PopoverOptions {
  anchor?: 0|1|2|3|4|5|6|7;
  width?: number; height?: number; margin?: number; offset?: number; reference_rem?: number;
  arrow?: boolean; hide_close?: boolean; keep_pointer_focus?: boolean; focus_content?: boolean;
  no_escape_dismiss?: boolean; no_outside_dismiss?: boolean; secondary_trigger?: boolean;
}
export interface Popover extends Surface, Composite {anchor(node: Node): this; popover_options(options: PopoverOptions|null): this}
export interface HoverSurface extends Label {on_change(callback: (event: ChangeEvent) => void): this; anchor(node: Node): this; is_open(): boolean; disabled(value?: boolean): this}
export interface HoverCard extends HoverSurface, Composite {}
export function dialog(key?: string, text?: string): Dialog;
export function alert_dialog(key?: string, text?: string): AlertDialog;
export function sheet(key?: string, text?: string): Sheet;
export function popover(key?: string, text?: string): Popover;
export function tooltip(key?: string, text?: string): HoverSurface;
export function hover_card(key?: string, text?: string): HoverCard;

export interface Visual extends Label {visual_size(width: number, height: number): this}
export interface Avatar extends Visual, DesignSized {identity_colors(enabled?: boolean, hue?: number | null): this; anonymous_icon(enabled?: boolean, name?: string): this}
export interface EmptyView extends Visual {detail(text: string): this}
export interface GroupBox extends Visual, Composite {}
export interface Message extends Visual {detail(text: string): this}
export function avatar(key?: string, text?: string): Avatar;
export function bubble(key?: string, text?: string): Label;
export function empty_view(key?: string, text?: string): EmptyView;
export function group_box(key?: string, text?: string): GroupBox;
export function kbd(key?: string, text?: string): Kbd;
export function skeleton(key?: string, text?: string): Visual;
export function spinner(key?: string, text?: string): Visual;
export function tag(key?: string, text?: string): Label;
export function marker(key?: string, text?: string): Label;
export function shimmer(key?: string, text?: string): Label;
export function icon(key?: string, name?: string): Visual;
export function message(key?: string, text?: string): Message;

export interface Item extends Label {detail(text: string): this; step_status(value: number): this; checked(value?: boolean): this; is_checked(): boolean}
export interface PagedNumericControl extends ScalarChangeControl {total(value: number): this; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this; numeric_part_bounds(part: number): Bounds}
export interface PaginationConfig {
  counter?: boolean; iconOnly?: boolean; chevrons?: boolean; jumpMenu?: boolean;
  visiblePages?: number; availableWidth?: number;
  group?: string; first?: string; previous?: string; next?: string; last?: string;
  earlierPages?: string; laterPages?: string;
}
export interface Pagination extends PagedNumericControl, DesignSized {
  /** Logical pixel height: zero restores the named design size; otherwise 1..512. */
  custom_size(value: number): this;
  get_custom_size(): number;
  configure(options: PaginationConfig | null): this;
  reset_config(): this;
  get_config(): Readonly<Required<PaginationConfig>> | undefined;
}
export interface RatingConfig {
  halfSteps?: boolean; hoverPreview?: boolean; stepDownFilled?: boolean; clearable?: boolean; readonly?: boolean;
  designSize?: DesignSize | null; width?: number;
  fillRgba?: number | null; outlineRgba?: number | null; previewRgba?: number | null;
  outlineIcon?: IconResource | null; fillIcon?: IconResource | null;
}
export interface Rating extends PagedNumericControl {
  configure(options: RatingConfig | null): this;
  reset_config(): this;
  get_config(): Readonly<Required<RatingConfig>> | undefined;
}
export function list_view(key?: string, text?: string): SelectionChangeControl;
export function menu(key?: string, text?: string): Menu;
export interface Stepper extends Group, DesignSized {
  stepper_fill(vertical?: boolean, density?: "md" | "xs" | "sm" | "lg", width?: number, height?: number): this;
  /** Wrap Title/description in equal horizontal lanes or beside vertical indicators; zero width grows, zero height is intrinsic. */
  stepper_wrapped_fill(vertical?: boolean, density?: "md" | "xs" | "sm" | "lg", width?: number, height?: number): this;
  /** Center Title/description beneath horizontal indicators or beside vertical indicators; zero width grows, zero height is intrinsic. */
  stepper_centered_fill(vertical?: boolean, density?: "md" | "xs" | "sm" | "lg", width?: number, height?: number): this;
  stepper_visual(enabled?: boolean, vertical?: boolean, density?: "md" | "xs" | "sm" | "lg"): this;
  numeric_part_bounds(part: number): Bounds;
}
export function stepper(key?: string, text?: string): Stepper & SelectionChangeControl;
export function pagination(key?: string, text?: string): Pagination;
export function rating(key?: string, text?: string): Rating;
export function description_list(key?: string, text?: string): Composite;
export function status_bar(key?: string, text?: string): Composite;
export function title_bar(key?: string, text?: string): Composite;
export interface Toolbar extends Composite {disabled(value?: boolean): this}
export function toolbar(key?: string, text?: string): Toolbar;
export interface Scrollable extends Visual, Composite {scroll_extent(width: number, height: number): this; scroll_offset(): number; on_change(callback: (event: ChangeEvent) => void): this}
export function scrollable(key?: string, text?: string): Scrollable;
export interface App {scroll(x: number, y: number, dx: number, dy: number): this}

export type AttachmentStatus = 'pending' | 'uploading' | 'processing' | 'failed' | 'complete';
export interface Attachment extends Visual, NumericControl {detail(text: string): this; attachment_status(value: AttachmentStatus): this}
export interface Image extends Visual {image_rgba(pixels: Uint8Array, width: number, height: number, stride?: number): this}
export interface Tree extends Group {
  visual_size(width: number, height: number): this;
  /** Capture future Tree row invocations. Off by default. Pending records remain queued. */
  row_activation(enabled?: boolean): this;
  /** Observe net changes after step. Null restores the Tree's and branch Items' ordinary Change. */
  on_tree_change(callback: ((this: Tree, event:
    (TreeSelectionNotificationV1 & {readonly node: Tree}) |
    (TreeExpansionNotificationV1 & {readonly node: Item; readonly treeNode: Tree})
  ) => void) | null): this;
  /** Enable capture and observe row invocations. Null restores Item Click while preserving capture. */
  on_tree_activate(callback: ((this: Tree, event: TreeActivationNotificationV1 & {
    readonly node: Item; readonly treeNode: Tree;
  }) => void) | null): this;
}
export interface TimeField extends Label {
  time_value(hour: number, minute: number, second?: number): this;
  current_time(): [number, number, number];
  disabled(value?: boolean): this;
  on_change(callback: (event: ChangeEvent) => void): this;
  /** Handle a default TimeField's applied time after step. null restores on_change. */
  on_time_value_change(callback: ((this: TimeField, event: TimeChangeNotificationV1 & {
    readonly node: TimeField;
  }) => void) | null): this;
}
export interface ColorPicker extends Visual {
  color_rgba(value: number): this;
  current_color(): number;
  color_part_bounds(part: 1 | 2 | 3): Bounds;
  disabled(value?: boolean): this;
  on_change(callback: (event: ChangeEvent) => void): this;
  /** Handle an applied color after step. null restores on_change. */
  on_color_change(callback: ((this: ColorPicker, event: ColorChangeNotificationV1 & {
    readonly node: ColorPicker;
  }) => void) | null): this;
}
export interface Calendar extends Label {
  date_value(year: number, month: number, day: number): this;
  current_date(): [number, number, number];
  calendar_day_bounds(year: number, month: number, day: number): Bounds;
  disabled(value?: boolean): this;
  on_change(callback: (event: ChangeEvent) => void): this;
  /** Handle an applied single date after step. null restores on_change. */
  on_date_change(callback: ((this: Calendar, event: DateChangeNotificationV1 & {
    readonly node: Calendar;
  }) => void) | null): this;
}
export interface DatePicker extends Label, OpenState {
  date_value(year: number, month: number, day: number): this;
  current_date(): [number, number, number];
  visual_size(width: number, height: number): this;
  disabled(value?: boolean): this;
  on_change(callback: (event: ChangeEvent) => void): this;
  /** Handle an applied single date after step. null restores on_change. */
  on_date_change(callback: ((this: DatePicker, event: DateChangeNotificationV1 & {
    readonly node: DatePicker;
  }) => void) | null): this;
}
export interface OtpInput extends Input {total(cells: number): this}
export function attachment(key?: string, text?: string): Attachment;
export function image(key?: string, text?: string): Image;
export function tree(key?: string, text?: string): Tree;
export function time_field(key?: string, text?: string): TimeField;
export function color_picker(key?: string, text?: string): ColorPicker;
export function calendar(key?: string, text?: string): Calendar;
export function date_picker(key?: string, text?: string): DatePicker;
export function otp_input(key?: string, text?: string): OtpInput;

export interface Disclosure {is_open(): boolean}

/** Item click callbacks are supported for InputGroup addons. */
export interface Item {on_click(callback: (event: ClickEvent<Item>) => void): this}
export interface Form extends Visual, Composite {disabled(value?: boolean): this}
export interface InputGroup extends TextChangeControl, Composite, EditShortcutField, SubmitField<InputGroup> {detail(text: string): this; visual_size(width: number, height: number): this}
export type NotificationSlotRole = 'body' | 'actions';
declare const notificationSlotBrand: unique symbol;
export interface NotificationSlot extends Column, ShadowStyled, PartShadowStyled<0|1> {
  readonly [notificationSlotBrand]: true;
  disabled(value?: boolean): this;
}
/** Omitted fields use the theme. Colors are numeric 0xRRGGBBAA. */
export interface NotificationCardStyle {
  fillRgba?: number;
  borderRgba?: number;
  /** Whole logical pixels from 0 to 4096. */
  borderWidth?: number;
  corners?: CornerRadii;
}
/** Omitted fields use defaults. Colors are numeric 0xRRGGBBAA. */
export interface NotificationCloseStyle {
  fillRgba?: number;
  hoverRgba?: number;
  pressedRgba?: number;
  iconRgba?: number;
  focusRgba?: number;
  cursor?: Cursor;
  focusMode?: ButtonFocus;
  corners?: CornerRadii;
  /** Embedded icon catalog name or path, at most 63 UTF-8 bytes. */
  icon?: string;
}
export interface Notification extends Surface, PartShadowStyled<1 | 5> {
  /** Replace the card surface override. Null restores the theme. */
  set_card_style(style: NotificationCardStyle | null): this;
  /** Replace the independent Close button style. Null restores defaults. */
  set_close_style(style: NotificationCloseStyle | null): this;
  /** Configure before opening. Changes while visible apply on the next open. */
  auto_hide(enabled?: boolean): this;
  action(button: Button): this;
  children(...slots: (NotificationSlot | NotificationSlot[])[]): this;
  on_click(callback: (event: ClickEvent<Notification>) => void): this;
}
export function form(key?: string, text?: string): Form;
export function input_group(key?: string, text?: string): InputGroup;
export function notification(key?: string, text?: string): Notification;
export function notification_slot(key: string, role: NotificationSlotRole): NotificationSlot;

export interface FocusTrap extends Composite, OpenState {}
export function focus_trap(key?: string, text?: string): FocusTrap;

export interface App {
  font_fallbacks(paths: string[]): this;
  supports_font_placeholders(): boolean;
  font_placeholders(enabled: boolean): this;
}

export interface MessageScroller extends Label, Composite {visual_size(width: number,height: number): this; scroll_offset(): number; scroll_to(offset: number): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface Carousel extends Group {carousel_adjacent(next?: boolean): Item | undefined; carousel_step(next?: boolean): Item | undefined; carousel_control_sizes(options?: {arrows?: DesignSize; pagination?: DesignSize}): this; carousel_controls(options?: {arrows?: boolean; pagination?: boolean}): this; numeric_part_bounds(part: number): Bounds; carousel_axis(axis: "horizontal" | "vertical"): this; carousel_looping(enabled?: boolean): this; visual_size(width: number,height: number): this}
export interface Resizable extends Label, Composite {visual_size(width: number,height: number): this; disabled(value?: boolean): this; resizable_handle_bounds(preceding: Item): Bounds}
export interface Item {panel_size(size: number): this; current_panel_size(): number}
export interface TextView extends Label {current_text(): string; text_format(format: 'markdown'|'html'|'plain'): this; select_text(anchor: number,cursor: number): this; selection_text(): string; visual_size(width: number,height: number): this; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface Editor extends TextChangeControl, EditShortcutField {detail(language: string): this; visual_size(width: number,height: number): this}
export function message_scroller(key?: string,text?: string): MessageScroller;
export function carousel(key?: string,text?: string): Carousel;
export function resizable(key?: string,text?: string): Resizable;
export function text_view(key?: string,text?: string): TextView;
export function editor(key?: string,text?: string): Editor;

export interface Chart extends Label {chart_data(data: Array<[string,number]>): this; chart_kind(kind: 'line'|'area'|'bar'|'pie'): this; current_datum(index: number): [string,number]; visual_size(width: number,height: number): this; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export interface Table extends Label, Composite {visual_size(width: number,height: number): this}
export interface DataTableState {row: number; column: number; sortColumn: number; sortDirection: number}
export interface DataTablePagingOptions {
  /** Defaults to true when configuring. A new DataTable starts with paging off. */
  enabled?: boolean;
  /** Remaining rows beyond the visible window, an integer in 0..32. Defaults to 0. */
  threshold?: number;
}
export interface DataTableLoadMore {
  readonly frameSequence: bigint;
  readonly rowCount: number;
  /** The visible index range is half-open. */
  readonly visibleBegin: number;
  readonly visibleEnd: number;
  readonly lastRowKey: number;
  readonly capacity: number;
}
export interface DataTableCapacityOptions {
  /** Opt-in capacity in rows. Query the loaded provider before choosing a limit. */
  readonly rowCapacity: number;
}
declare const dataTableContentAddress: unique symbol;
export interface DataTableContent extends Row {
  readonly [dataTableContentAddress]: true;
}
export interface DataTable extends Label {
  /** Attach passive visual content for keyed cells and source column headings. */
  children(...slots: (DataTableContent | DataTableContent[])[]): this;
  /** Supply stable nonzero uint32 row keys to preserve the viewport on replacement. */
  table_data(headers: readonly string[], rows: readonly (readonly string[])[], rowKeys?: readonly number[]): this;
  table_data(headers: readonly string[], rows: readonly (readonly string[])[], rowKeys: readonly number[], options: DataTableCapacityOptions | undefined): this;
  /** Capture exact records for the shared manual poll. */
  capture_data_table_interactions(enabled?: boolean): this;
  /** Enable capture and dispatch an owning record after paint. Null removes the handler. */
  on_data_table_interaction(callback: ((this: DataTable, event: DataTableInteractionNotificationV1) => void) | null): this;
  /** Copy one layout per source column. Null restores defaults and source order. */
  configure_table_columns(columns: readonly DataTableColumnLayout[] | null): this;
  table_column_layout(sourceColumn: number): DataTableColumnState;
  /** Freeze the first count columns in display order. Zero clears pinning. */
  pin_table_columns(count: number): this;
  table_pinned_column_count(): number;
  /** Show a busy status in place of body rows and pause interaction and paging. */
  table_loading(loading?: boolean): this;
  capture_data_table_column_events(enabled?: boolean): this;
  on_data_table_column_event(callback: ((this: DataTable, event: DataTableGeometryNotificationV1) => void) | null): this;
  /** Show or hide the numbered leading band. Zero width uses the provider default. */
  configure_table_row_headers(enabled?: boolean, width?: number): this;
  /** Read the last completed mounted bounds by stable row key. */
  table_row_header_bounds(rowKey: number): Bounds;
  capture_data_table_row_header_events(enabled?: boolean): this;
  /** Enable capture and dispatch after step. Null removes the callback and keeps capture. */
  on_data_table_row_header_event(callback: ((this: DataTable, event: DataTableRowHeaderNotificationV1) => void) | null): this;
  /** Zero restores single selection. Positive capacities are bounded at 4096 pairs. */
  configure_table_multi_selection(capacity: number): this;
  /** Read an independent copy of the current set in unspecified order. */
  table_selection_set(): readonly DataTableSelectionPair[];
  /** Copy a set without queuing a change. The last pair becomes the range anchor. */
  replace_table_selection_set(pairs: readonly DataTableSelectionPair[]): this;
  capture_data_table_selection_sets(enabled?: boolean): this;
  /** Enable capture and dispatch after step. Null removes the callback and keeps capture. */
  on_data_table_selection_set(callback: ((this: DataTable, event: DataTableSelectionSetNotificationV1) => void) | null): this;
  configure_load_more(options?: DataTablePagingOptions): this;
  /** Consume one copied request from a mounted table after a successful frame. */
  poll_load_more(): DataTableLoadMore | undefined;
  selection_mode(mode: 'row' | 'column' | 'cell'): this;
  current_cell(row: number, column: number): string;
  table_state(): DataTableState;
  table_cell_bounds(row: number, column: number): Bounds;
  table_header_bounds(column: number): Bounds;
  visual_size(width: number, height: number): this;
  disabled(value?: boolean): this;
  on_change(callback: (event: ChangeEvent) => void): this;
}
export interface App {
  supports_keyed_data_table(): boolean;
  supports_data_table_interactions(): boolean;
  supports_data_table_columns(): boolean;
  supports_data_table_column_events(): boolean;
  supports_data_table_column_pinning(): boolean;
  supports_data_table_content(): boolean;
  supports_data_table_loading(): boolean;
  supports_data_table_row_headers(): boolean;
  supports_data_table_row_header_events(): boolean;
  supports_data_table_multi_selection(): boolean;
  supports_data_table_selection_set_events(): boolean;
  supports_data_table_paging(): boolean;
  /** Return the usable opt-in row limit, or undefined when the provider lacks it. */
  data_table_max_row_capacity(): number | undefined;
}
export interface Plot extends Label {plot_points(points: Array<[number,number]>): this; current_point(index: number): [number,number]; visual_size(width: number,height: number): this}
export function chart(key?: string,text?: string): Chart;
export function table(key?: string,text?: string): Table;
export function data_table(key?: string,text?: string): DataTable;
/** Use a stable row key or zero for a heading and a zero-based source column. */
export function data_table_content(key: string, rowKey: number, sourceColumn: number): DataTableContent;
export function plot(key?: string,text?: string): Plot;
export interface Command extends Label, Composite {
  current_text(): string;
  selected(): Item | undefined;
  item_bounds(item: Item): Bounds;
  visual_size(width: number, height: number): this;
  disabled(value?: boolean): this;
  on_change(callback: (event: ChangeEvent) => void): this;
  on_command_change(callback: ((this: Command, event: CommandChangeNotificationV1 & {readonly node: Command}) => void) | null): this;
  on_command_activate(callback: ((this: Command, event: CommandActivationNotificationV1 & {
    readonly node: Item; readonly relatedNode: Command;
  }) => void) | null): this;
}
/** Main-axis width or height in logical pixels; zero uses the default 32. */
export interface VirtualListRow {item: Item; extent: number}
export type VirtualListAxis = 'vertical' | 'horizontal';
export interface VirtualList extends Label, Composite {
  setVirtualListAxis(axis: VirtualListAxis): this;
  /** All current direct Items, each once; at most 64, extents zero or finite in [1,4096]. */
  setVirtualListRows(rows: readonly VirtualListRow[]): this;
  preserveVirtualListAnchor(enabled?: boolean): this;
  /** Mount one unattached leaf Item, then submit the complete projection. */
  appendVirtualListItem(item: Item): this;
  /** Remove a direct Item and retire its descendants. */
  removeVirtualListItem(item: Item): this;
  item_bounds(item: Item): Bounds;
  scroll_to(offset: number): this;
  scroll_offset(): number;
  visual_size(width: number, height: number): this;
  disabled(value?: boolean): this;
  on_change(callback: (event: ChangeEvent) => void): this;
}
export function command(key?: string,text?: string): Command;
export function virtual_list(key?: string,text?: string): VirtualList;
export interface DataTable {selection_mode(mode: 'row'|'column'|'cell'): this}
export interface Sidebar extends Group, OpenState {visual_size(width: number,height: number): this}
export function sidebar(key?: string,text?: string): Sidebar;
export interface App {theme_presets(): string[]; theme_preset(index: number): this; current_theme_preset(): number | undefined}
export interface RootView extends Composite {padding(pixels: number): this}
export function root_view(key?: string): RootView;
export interface App {clipboard_set(text: string): this; clipboard_get(): string}
export interface Speech {speech_start(): this; speech_finish(): this; speech_report(text: string,final?: boolean): this; speech_transcript(): string; speech_active(): boolean; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export function speech(key: string): Speech;
export interface Item {question(required?: boolean,multiple?: boolean): this; choice_selected(): boolean}
export interface Questionnaire extends Label, Composite {questionnaire_state(): {current: Item | undefined; complete: boolean}; questionnaire_next(): this; questionnaire_previous(): this; questionnaire_submit(): this; visual_size(width: number,height: number): this; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export function questionnaire(key: string,text?: string): Questionnaire;
export interface Dock extends Label, Composite {dock_activate(panel: Item): this; dock_move_split(panel: Item,reference: Item,axis?: 'horizontal'|'vertical',ratio?: number,before?: boolean): this; dock_active(): Item | undefined; dock_panel_bounds(panel: Item): Bounds; dock_serialize(): string; visual_size(width: number,height: number): this; disabled(value?: boolean): this; on_change(callback: (event: ChangeEvent) => void): this}
export function dock(key: string,text?: string): Dock;

export interface Settings extends Label, Composite {
  settings_query(query: string): this;
  settings_page(): Item | undefined;
  settings_select(page: Item): this;
  settings_reset(page: Item): this;
  settings_field_bounds(field: BooleanControl | Input | NumberInput): Bounds;
  visual_size(width: number, height: number): this;
  on_change(callback: (event: ChangeEvent) => void): this;
}
export function settings(key: string, text?: string): Settings;

export interface Input {detail(text: string): this}

/** Owning manual V1 views. No listeners, auto-dispatch or controlled requests. */
export interface NotificationHandleV1 {readonly slot: number; readonly generation: number}
export interface LegacySnapshotV1 {
  readonly type: number; readonly checkedRaw: number; readonly value: number;
  readonly text: string; readonly selectedHandle: NotificationHandleV1;
}
export interface NotificationBaseV1 {
  readonly schemaVersion: 1; readonly handle: NotificationHandleV1; readonly node?: Node;
  readonly frame: bigint; readonly hasFrame: boolean; readonly nodeKind: number;
  readonly legacy: LegacySnapshotV1;
}
export interface ActivationNotificationV1 extends NotificationBaseV1 {readonly kind: 'activation'}
export interface BooleanChangeNotificationV1 extends NotificationBaseV1 {readonly kind: 'boolean-change'; readonly value: boolean}
export interface TableChangeNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'table-change'; readonly reason: 'selection' | 'sort';
  readonly row: number; readonly column: number; readonly sortColumn: number; readonly sortDirection: number;
}
export interface SurfaceCloseNotificationV1 extends NotificationBaseV1 {readonly kind: 'surface-close'; readonly result: 1 | 2 | 3}
export interface LegacyNotificationV1 extends NotificationBaseV1 {readonly kind: 'legacy'; readonly selectedNode?: Node}
export type NotificationV1 = ActivationNotificationV1 | BooleanChangeNotificationV1 |
  TableChangeNotificationV1 | SurfaceCloseNotificationV1 | LegacyNotificationV1;

/** Opt-in owning value views; same queue as legacy/V1 polling. */
export interface ScalarChangeNotificationV1 extends NotificationBaseV1 {readonly kind: 'scalar-change'; readonly value: number}
export interface TextChangeNotificationV1 extends NotificationBaseV1 {readonly kind: 'text-change'; readonly text: string}
export interface SelectionChangeNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'selection-change'; readonly selectedHandle: NotificationHandleV1; readonly selectedNode?: Node;
}
export type ValueNotificationV1 = NotificationV1 | ScalarChangeNotificationV1 | TextChangeNotificationV1 | SelectionChangeNotificationV1;
export interface DateChangeNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'date-change';
  readonly node?: Calendar | DatePicker;
  readonly date: readonly [year: number, month: number, day: number];
}
export interface TimeChangeNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'time-change';
  readonly node?: TimeField;
  readonly time: readonly [hour: number, minute: number, second: number];
}
export interface ColorChangeNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'color-change';
  readonly node?: ColorPicker;
  /** Unsigned 32-bit color in RRGGBBAA byte order. */
  readonly rgba: number;
}
interface CommandNotificationBaseV1 extends NotificationBaseV1 {
  readonly kind: 'command';
  readonly relatedHandle: NotificationHandleV1;
  readonly source?: 'programmatic' | 'pointer' | 'keyboard' | 'accessibility';
  readonly eventIndex?: number;
}
export type CommandChangeNotificationV1 = CommandNotificationBaseV1 & {
  readonly reason: 'query' | 'selection';
  readonly node?: Command;
  readonly relatedNode?: Item;
  readonly query: string;
};
export type CommandActivationNotificationV1 = CommandNotificationBaseV1 & {
  readonly reason: 'activate';
  readonly node?: Item;
  readonly relatedNode?: Command;
  readonly query?: undefined;
};
export type CommandNotificationV1 = CommandChangeNotificationV1 | CommandActivationNotificationV1;
interface TreeChangeNotificationBaseV1 extends NotificationBaseV1 {
  readonly kind: 'tree-change';
  readonly source?: 'pointer' | 'keyboard' | 'accessibility';
  readonly eventIndex?: number;
}
export interface TreeSelectionNotificationV1 extends TreeChangeNotificationBaseV1 {
  readonly reason: 'selection';
  readonly node?: Tree;
  readonly previousHandle: NotificationHandleV1;
  readonly previousNode?: Item;
  readonly selectedHandle: NotificationHandleV1;
  readonly selectedNode?: Item;
}
export interface TreeExpansionNotificationV1 extends TreeChangeNotificationBaseV1 {
  readonly reason: 'expansion';
  readonly node?: Item;
  readonly treeHandle: NotificationHandleV1;
  readonly treeNode?: Tree;
  readonly expanded: boolean;
}
export type TreeChangeNotificationV1 = TreeSelectionNotificationV1 | TreeExpansionNotificationV1;
export interface TreeActivationNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'tree-activation';
  readonly node?: Item;
  readonly treeHandle: NotificationHandleV1;
  readonly treeNode?: Tree;
  readonly source?: 'pointer' | 'keyboard' | 'accessibility';
  readonly eventIndex?: number;
}
export interface InputSubmitNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'input-submit';
  readonly node?: SingleLineInput | InputGroup;
  readonly text?: string;
  readonly source?: 'keyboard';
  readonly eventIndex?: number;
  /** Modifier bits are Shift 1, Ctrl 2, Alt 4, Meta 8. */
  readonly modifiers?: number;
}
export interface DisclosureChangeNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'disclosure-change';
  readonly node?: Item | Collapsible;
  readonly ownerHandle: NotificationHandleV1;
  readonly ownerNode?: Accordion | Collapsible;
  readonly previous: boolean;
  readonly expanded: boolean;
  readonly source?: 'pointer' | 'keyboard' | 'accessibility';
  readonly eventIndex?: number;
}
interface DataTableInteractionBaseV1 extends NotificationBaseV1 {
  readonly kind: 'data-table-interaction';
  readonly node?: DataTable;
  /** One-based. Zero denotes no column. */
  readonly column: number;
  readonly source?: 'pointer' | 'keyboard' | 'accessibility';
  readonly eventIndex?: number;
}
export interface DataTableSelectionNotificationV1 extends DataTableInteractionBaseV1 {
  readonly reason: 'selection';
  readonly phase: 'change';
  readonly previousRowKey: number;
  readonly rowKey: number;
  readonly previousColumn: number;
  readonly mode: 'row' | 'column' | 'cell';
}
export type DataTableSortDirection = 'default' | 'ascending' | 'descending';
export interface DataTableSortNotificationV1 extends DataTableInteractionBaseV1 {
  readonly reason: 'sort';
  readonly phase: 'change';
  readonly previousColumn: number;
  readonly previousDirection: DataTableSortDirection;
  readonly direction: DataTableSortDirection;
}
export interface DataTableActivationNotificationV1 extends DataTableInteractionBaseV1 {
  readonly reason: 'activate';
  readonly phase: 'activate';
  readonly rowKey: number;
}
export interface DataTableContextRequestV1 extends DataTableInteractionBaseV1 {
  readonly reason: 'context';
  readonly phase: 'request';
  /** Zero for column headers. */
  readonly rowKey: number;
  readonly area: 'cell' | 'column-header';
}
export type DataTableInteractionNotificationV1 = DataTableSelectionNotificationV1 |
  DataTableSortNotificationV1 | DataTableActivationNotificationV1 | DataTableContextRequestV1;

export interface DataTableColumnLayout {
  readonly width: number;
  readonly minimum?: number;
  /** Zero or omitted leaves the maximum at 65536 logical pixels. */
  readonly maximum?: number;
  readonly resizable?: boolean;
  readonly movable?: boolean;
}
export interface DataTableColumnState {
  readonly layout: Required<DataTableColumnLayout>;
  /** Zero-based position in the current display order. */
  readonly displayIndex: number;
}
interface DataTableGeometryBaseV1 extends NotificationBaseV1 {
  readonly kind: 'data-table-geometry';
  readonly phase: 'change';
  readonly node?: DataTable;
  /** Stable one-based source column key. */
  readonly column: number;
  readonly source?: 'pointer' | 'keyboard';
  readonly eventIndex?: number;
}
export interface DataTableColumnWidthNotificationV1 extends DataTableGeometryBaseV1 {
  readonly reason: 'width';
  readonly previousWidth: number;
  readonly width: number;
}
export interface DataTableColumnMoveNotificationV1 extends DataTableGeometryBaseV1 {
  readonly reason: 'move';
  /** Zero-based display positions from the operation. */
  readonly previousIndex: number;
  readonly index: number;
}
export type DataTableGeometryNotificationV1 =
  DataTableColumnWidthNotificationV1 | DataTableColumnMoveNotificationV1;

interface DataTableRowHeaderBaseV1 extends NotificationBaseV1 {
  readonly kind: 'data-table-row-header';
  readonly node?: DataTable;
  readonly rowKey: number;
  readonly eventIndex?: number;
}
export interface DataTableRowHeaderActivationV1 extends DataTableRowHeaderBaseV1 {
  readonly reason: 'activate';
  readonly phase: 'activate';
  readonly source?: 'pointer' | 'keyboard' | 'accessibility';
}
export interface DataTableRowHeaderContextRequestV1 extends DataTableRowHeaderBaseV1 {
  readonly reason: 'context';
  readonly phase: 'request';
  readonly source?: 'pointer';
}
export type DataTableRowHeaderNotificationV1 =
  DataTableRowHeaderActivationV1 | DataTableRowHeaderContextRequestV1;

export interface DataTableSelectionPair {
  /** Stable row key. Zero when selecting source columns only. */
  readonly rowKey: number;
  /** One-based source column. Zero when selecting rows only. */
  readonly column: number;
}
export interface DataTableSelectionSetNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'data-table-selection-set';
  readonly phase: 'change';
  readonly node?: DataTable;
  readonly mode: 'row' | 'column' | 'cell';
  readonly previousPrimary: DataTableSelectionPair;
  readonly primary: DataTableSelectionPair;
  readonly previous: readonly DataTableSelectionPair[];
  readonly value: readonly DataTableSelectionPair[];
  readonly source?: 'pointer' | 'keyboard' | 'accessibility';
  readonly eventIndex?: number;
}

export type InteractionNotificationCategoryV1 = 'scalar' | 'text' | 'selection' | 'attachment-action' |
  'dialog-action' | 'dialog-close' | 'combobox-change' | 'menu-command' |
  'date-change' | 'time-change' | 'color-change' | 'command' | 'tree-change' | 'tree-activation' |
  'input-submit' | 'button-group-change' | 'disclosure-change' |
  'data-table-interaction' | 'data-table-geometry' | 'data-table-selection-set' | 'data-table-row-header';
export type InteractionNotificationV1 = ValueNotificationV1 | AttachmentActionNotificationV1 |
  DialogActionNotificationV1 | DialogCloseNotificationV1 | ComboBoxChangeNotificationV1 |
  MenuCommandNotificationV1 | DateChangeNotificationV1 | TimeChangeNotificationV1 |
  ColorChangeNotificationV1 | CommandNotificationV1 | TreeChangeNotificationV1 |
  TreeActivationNotificationV1 | InputSubmitNotificationV1 | ButtonGroupNotificationV1 |
  DisclosureChangeNotificationV1 | DataTableInteractionNotificationV1 | DataTableGeometryNotificationV1 |
  DataTableSelectionSetNotificationV1 | DataTableRowHeaderNotificationV1;

/** RGBA icons apply only to Item children of Stepper; bytes are copied. */
export interface Item {image_rgba(pixels: Uint8Array, width: number, height: number, stride?: number): this}

/** Six root kinds only: row/column/label/button/input/badge. No nested parts or portals. */
export const ShadowKind: Readonly<{DROP:0;INSET:1}>;
export const ShadowPreset: Readonly<{NONE:0;XXS:1;XS:2;SM:3;MD:4;LG:5;XL:6;XXL:7}>;
export class CornerRadii {constructor(topLeft?:number,topRight?:number,bottomLeft?:number,bottomRight?:number);readonly values:readonly number[]}
export class BoxShadow {
 constructor(offsetX?:number,offsetY?:number,sigma?:number,spread?:number,kind?:0|1,rgba?:number);
 readonly values:readonly number[];
 static css(offsetX?:number,offsetY?:number,blurRadius?:number,spread?:number,rgba?:number,kind?:0|1):BoxShadow;
}
export class ShadowStyle {
 constructor(layers?:readonly BoxShadow[],radii?:CornerRadii);
 readonly layers:readonly BoxShadow[];readonly radii:CornerRadii;
 static preset(preset:0|1|2|3|4|5|6|7,radii?:CornerRadii):ShadowStyle;
}
export interface ShadowStyled {
 box_shadows(layers:readonly BoxShadow[]|ShadowStyle,radii?:CornerRadii):this;
 shadow_preset(preset:0|1|2|3|4|5|6|7,radii?:CornerRadii):this;
 reset_box_shadows():this;
}

export const ShadowPart:Readonly<{ROOT:0;MAIN:1;INDICATOR:2;TRACK:3;THUMB:4;CARD:5}>;
export type ShadowPart=0|1|2|3|4|5;
export interface ShadowTargetInfo {
 readonly canonicalPart: ShadowPart | null;
 readonly flags: number;
 readonly supported: boolean;
 /** A supported part can be absent in a given frame. */
 readonly conditionalSubmission: boolean;
}
export interface PartShadowStyled<P extends ShadowPart> {
 part_shadows(part:P,layers:readonly BoxShadow[]|ShadowStyle,radii?:CornerRadii):this;
 part_shadow_preset(part:P,preset:0|1|2|3|4|5|6|7,radii?:CornerRadii):this;
 reset_part_shadows(part:P):this;
 shadow_target(part:ShadowPart):ShadowTargetInfo;
}
/** ITEM authoring helper requiring a RadioGroup owner at mount; ordinary ITEM remains generic. */
export function radio_item(key?:string,text?:string):Item&PartShadowStyled<0|1|2>;

/** Unreleased bridge-owned controlled Slider subset, separate from scalar slider(). */
export interface SliderSingle {readonly kind: 'single'; readonly end: number}
export interface SliderRange {readonly kind: 'range'; readonly start: number; readonly end: number}
export type SliderValue = SliderSingle | SliderRange;
export interface SliderDomain {readonly minimum: number; readonly maximum: number; readonly step: number; readonly scale: 'linear' | 'logarithmic'}
export interface SliderConfig {
  readonly domain: SliderDomain; readonly orientation: 'horizontal' | 'vertical';
  readonly layout: 'fixed' | 'parent'; readonly length: number; readonly rem: number;
  readonly sourceGeneration: bigint; readonly requests: boolean; readonly readonly: boolean;
  readonly reverseFill: boolean; readonly reducedMotion: boolean; readonly hideFocus: boolean;
}
export type SliderConfigInput = Partial<Omit<SliderConfig,'domain'>> & {domain?: Partial<SliderDomain>};
export interface SliderReceipt {
  readonly appEpoch: bigint; readonly node: Readonly<{slot:number;generation:number}>;
  readonly sourceGeneration: bigint; readonly configurationRevision: bigint;
  readonly submissionFrame: bigint; readonly requestSequence: bigint;
}
export interface SliderInput {
  readonly type: number; readonly flags: number; readonly key: number; readonly modifiers: number;
  readonly x: number; readonly y: number; readonly repeat: number; readonly pointerType: number;
  readonly pointerButton: number; readonly accessibilityAction: number; readonly pointerId: bigint;
  readonly pointerDevice: bigint; readonly accessibilityTarget: bigint; readonly accessibilityValue: number;
}
export interface SliderRequest {
  readonly phase: 0|1|2|3; readonly reason: number; readonly thumb: 0|1;
  readonly eventKind: 1|3|5; readonly eventSource: number; readonly eventFlags: number;
  readonly receipt: SliderReceipt; readonly eventTarget: bigint; readonly eventFrame: bigint;
  readonly eventIndex: bigint; readonly current: SliderValue; readonly requested: SliderValue;
  readonly domain: SliderDomain; readonly gestureDomain: SliderDomain; readonly input: SliderInput;
}
export interface SliderPresentation {readonly renderStatus:number;readonly coreTime:number;readonly nextWakeSeconds:number}
export class SliderModel implements Node {
  readonly kind: number;
  constructor(key:string,config:SliderConfigInput,confirmed:SliderValue,text?:string);
  key(value:string):this; bounds():Bounds; remove():this;
  label(text:string):this; disabled(value?:boolean):this;
  on_request(callback:((request:SliderRequest)=>void)|null):this;
  configure(config:SliderConfigInput,confirmed:SliderValue):this;
  set_value(confirmed:SliderValue):this; get_value():SliderValue; get_config():SliderConfig;
  /** Actual completed geometry; absent part returns undefined. */
  part_bounds(part:0|1|2|3|4):Readonly<Bounds>|undefined;
  presentation():SliderPresentation|undefined;
}
export function slider_single(end:number):SliderSingle;
export function slider_range(start:number,end:number):SliderRange;
export function slider_config(config?:SliderConfigInput):SliderConfig;
export function slider_model(key:string,config:SliderConfigInput,confirmed:SliderValue,text?:string):SliderModel;
export interface App {
  supports_slider_model():boolean;
  enable_slider_requests(capacity?:number):this;
  poll_slider_request():SliderRequest|undefined;
  /** Original returned receipt required; cloned numeric fields confer no authority. */
  accept_slider_request(receipt:SliderReceipt,value:SliderValue):void;
  dispatch_slider_requests():number;
}

/** Unreleased localized kind55 authoring; copied applied changes, never proposals.
 * Optional complete bridge group. Explicit locale tokens, no locale lookup/IME/AT promise. */
export type LocalizedTime = readonly [number, number, number];
export interface TimeFieldLocale {
  readonly digits: readonly string[];
  readonly separator: string; readonly periodSeparator: string;
  readonly am: string; readonly pm: string;
}
export interface LocalizedTimeConfigInput {
  locale?: TimeFieldLocale; cycle?: 'h23' | 'h12'; precision?: 'minute' | 'second';
  minimum?: LocalizedTime | null; maximum?: LocalizedTime | null; editGeneration?: bigint;
  disabled?: boolean; readonly?: boolean; ownerInvalid?: boolean; names?: readonly string[];
}
export interface LocalizedTimeConfig {
  readonly locale: TimeFieldLocale; readonly cycle: 'h23' | 'h12'; readonly precision: 'minute' | 'second';
  readonly minimum: LocalizedTime | null; readonly maximum: LocalizedTime | null;
  readonly editGeneration: bigint; readonly disabled: boolean; readonly readonly: boolean;
  readonly ownerInvalid: boolean; readonly names: readonly string[];
}
export interface LocalizedTimeChange {
  readonly handle: Readonly<{slot: number; generation: number}>;
  readonly frame: bigint; readonly node: LocalizedTimeField | undefined;
  readonly previous: LocalizedTime; readonly value: LocalizedTime;
  readonly validation: 0 | 3 | 4 | 5;
  readonly rejectedCount: number; readonly frameStatus: 0 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10;
}
export interface LocalizedTimeResult extends LocalizedTimeChange {
  readonly status: 0 | 1 | 2 | 3 | 4 | 5 | 6;
  readonly changed: boolean; readonly queuedChangeCount: 0 | 1;
}
export interface LocalizedTimeField extends Label {
  time_value(hour: number, minute: number, second?: number): this;
  current_time(): [number, number, number];
  configure(config: LocalizedTimeConfigInput): this;
  get_config(): LocalizedTimeConfig; latest_result(): LocalizedTimeResult;
  disabled(value?: boolean): this; readonly(value?: boolean): this;
  owner_invalid(value?: boolean): this; clear_validation(): this;
  on_localized_change(callback: ((change: LocalizedTimeChange) => void) | null): this;
}
export function localized_time_config(config?: LocalizedTimeConfigInput): LocalizedTimeConfig;
export function time_locale_english(): TimeFieldLocale;
export function time_locale_arabic(): TimeFieldLocale;
export function localized_time_field(key: string, config?: LocalizedTimeConfigInput, text?: string): LocalizedTimeField;
export interface App {
  supports_localized_time_field(): boolean;
  enable_localized_time_fields(capacity?: number): this;
  /** Copied applied record; explicitly drain after a failed step as well. */
  poll_localized_time_change(): LocalizedTimeChange | undefined;
  dispatch_localized_time_changes(): number;
}

export const LocalizedTimeField: {new(key: string, config?: LocalizedTimeConfigInput, text?: string): LocalizedTimeField};

export type SkeletonWidth = 'fixed' | 'fraction' | 'grow';
export interface SkeletonConfigInput {
  widthMode?: SkeletonWidth;
  width?: number;
  height?: number;
  maxWidth?: number;
  radius?: number;
  duration?: number;
  /** Numeric 0xRRGGBBAA. Null uses the active palette. */
  backgroundRgba?: number | null;
  secondary?: boolean;
  reducedMotion?: boolean;
}
export type SkeletonConfig = Readonly<Required<SkeletonConfigInput>>;
export interface SkeletonPresentation {
  readonly frameSequence: bigint;
  readonly coreTime: number;
  /** Absolute Core-clock deadline. Zero means static. */
  readonly nextWakeSeconds: number;
  readonly phase: number;
  readonly opacity: number;
}
export interface ResponsiveSkeleton extends Node {
  configure(config: SkeletonConfigInput): this;
  get_config(): SkeletonConfig;
  presentation(): SkeletonPresentation | undefined;
}
export const ResponsiveSkeleton: {new(key?: string, config?: SkeletonConfigInput): ResponsiveSkeleton};
export function responsive_skeleton(key?: string, config?: SkeletonConfigInput): ResponsiveSkeleton;
export interface App {
  supports_skeleton_presentation(): boolean;
  supports_spinner_icon_resource(): boolean;
  supports_spinner_presentation(): boolean;
  supports_text_defaults(): boolean;
  supports_pagination_custom_size(): boolean;
  supports_rating_options(): boolean;
  supports_dialog_composition(): boolean;
  supports_popover_options(): boolean;
  supports_input_layout(): boolean;
  /** Whether per-field editing overrides and the extended headless key set are available. */
  supports_edit_shortcuts(): boolean;
  /** Whether the bridge provides retained Input and Input Group Submit capture. */
  supports_input_submit(): boolean;
  supports_textarea_layout(): boolean;
  supports_popover_secondary_trigger(): boolean;
  supports_pagination_options(): boolean;
}

/** Source values are copied into an app-owned Icon resource. */
export type IconSourceValue =
  | Readonly<{kind: 'empty'; text: ''}>
  | Readonly<{kind: 'name' | 'path'; text: string}>
  | Readonly<{kind: 'data'; text: string}>;
export const IconSource: Readonly<{
  empty(): IconSourceValue;
  named(name: string): IconSourceValue;
  path(path: string): IconSourceValue;
  svg(svg: string | Uint8Array): IconSourceValue;
}>;
export const IconError: Readonly<{OK: 0; INVALID: 1; NOT_FOUND: 2; PARSE: 3; LIMIT: 4; ALLOCATION: 5}>;
export type IconErrorValue = typeof IconError[keyof typeof IconError];
export const IconAvailability: Readonly<{UNKNOWN: 0; CATALOG_NOT_EMBEDDED: 1; EMBEDDED: 2}>;
export type IconAvailabilityValue = typeof IconAvailability[keyof typeof IconAvailability];
export type IconTransform = readonly [number, number, number, number, number, number];
export interface IconLimitsInput {
  /** Zero selects the C default for the corresponding limit. */
  maxSvgBytes?: number;
  maxPixels?: number;
  maxCacheBytes?: number;
  maxVersions?: number;
}
export type IconLimits = Readonly<Required<IconLimitsInput>>;
export interface IconResourceInfo {
  readonly error: IconErrorValue;
  readonly references: number;
  readonly parseCount: bigint;
  readonly rasterCount: bigint;
  readonly cacheBytes: bigint;
  readonly cacheVersions: bigint;
  readonly sourceRevision: bigint;
  readonly sourceKind: IconSourceValue['kind'];
}
export interface IconCatalogEntry {
  readonly name: string;
  readonly path: string;
  readonly defaultEmbedded: boolean;
}
export interface IconBitmap {
  readonly width: number;
  readonly height: number;
  readonly stride: number;
  readonly revision: bigint;
  readonly paint: Readonly<{x: number; y: number; width: number; height: number}>;
  /** Packed straight RGBA8 in an independent copy. */
  readonly rgba: Uint8Array;
}
export class IconResource {
  private readonly resourceBrand: never;
  constructor(app: App, source?: IconSourceValue, limits?: IconLimitsInput);
  set_source(source: IconSourceValue): this;
  source(): IconSourceValue;
  info(): IconResourceInfo;
  set_limits(limits: IconLimitsInput): this;
  limits(): IconLimits;
  put_asset(path: string, svg: string | Uint8Array): this;
  remove_asset(path: string): this;
  clear_assets(): this;
  reload(): this;
  collect(): this;
  prepare(width: number, height: number, transform?: IconTransform): IconErrorValue;
  bitmap(): IconBitmap;
  close(): void;
}
export interface App {
  supports_icon_resources(): boolean;
  icon_resource(source?: IconSourceValue, limits?: IconLimitsInput): IconResource;
  default_icon_limits(): IconLimits;
  icon_catalog_count(): number;
  icon_catalog_entry(index: number): IconCatalogEntry;
  query_icon(name: string): IconAvailabilityValue;
  copy_icon_asset(name: string): string | undefined;
}

export type IconSize = 'inherited' | 'xsmall' | 'small' | 'medium' | 'large' | 'custom';
export type IconAlign = 'start' | 'center' | 'end';
export type IconEdges = readonly [number, number, number, number];
export interface IconBoxStyleInput {
  width?: number;
  height?: number;
  padding?: number;
  gap?: number;
  radius?: number;
  backgroundRgba?: number;
  borderRgba?: number;
  borderWidth?: number;
  alignX?: IconAlign;
  alignY?: IconAlign;
  offsetX?: number;
  offsetY?: number;
  /** TL, TR, BL, BR. Null uses the common radius. */
  corners?: IconEdges | null;
  /** L, R, T, B. Null uses the common border width. */
  borderEdges?: IconEdges | null;
  maxWidth?: number;
  maxHeight?: number;
  opacity?: number | null;
  /** L, R, T, B. Null uses the common padding. */
  paddingEdges?: IconEdges | null;
  row?: boolean;
  clip?: boolean;
  fixedWidth?: boolean;
  fixedHeight?: boolean;
  layoutOnly?: boolean;
  inert?: boolean;
  widthPercent?: boolean;
  heightPercent?: boolean;
}
export interface IconConstraintsInput {
  minWidth?: number | null;
  minHeight?: number | null;
  maxWidth?: number | null;
  maxHeight?: number | null;
}
export interface IconOptionsInput {
  size?: IconSize;
  designSize?: DesignSize;
  customSize?: number;
  inheritedTextSize?: number;
  width?: number | null;
  height?: number | null;
  opacity?: number | null;
  remSize?: number;
  /** 0xRRGGBBAA. Null uses the inherited tint. */
  colorRgba?: number | null;
  inheritedColorRgba?: number | null;
  transform?: IconTransform | null;
  decorative?: boolean;
  style?: IconBoxStyleInput | null;
  constraints?: IconConstraintsInput | null;
  debugPlaceholder?: boolean;
}
export type IconOptions = Readonly<Omit<Required<IconOptionsInput>, 'style' | 'constraints'> & {
  style: Readonly<Required<IconBoxStyleInput>> | null;
  constraints: Readonly<Required<IconConstraintsInput>> | null;
}>;
export interface RetainedIconConfig {
  readonly resource: IconResource;
  readonly options: IconOptions;
  readonly name: string;
}
export interface RetainedIconResult {
  readonly frameSequence: bigint;
  readonly iconError: IconErrorValue;
  readonly frameStatus: number;
}
export interface ConfiguredIcon extends Node {
  configure(resource: IconResource, options?: IconOptionsInput, semantic?: {name?: string}): this;
  get_config(): RetainedIconConfig | undefined;
  result(): RetainedIconResult | undefined;
  reset(): this;
}
export const ConfiguredIcon: {
  new(key: string | undefined, resource: IconResource, options?: IconOptionsInput,
    semantic?: {name?: string; fallback?: string | null}): ConfiguredIcon;
};
export function configured_icon(key: string | undefined, resource: IconResource,
  options?: IconOptionsInput, semantic?: {name?: string; fallback?: string | null}): ConfiguredIcon;
export function icon_rotation(radians: number): IconTransform;

export type BadgeControlSize = 'medium' | 'small' | 'large' | 'xsmall';
type BadgeSharedInput = {
  count?: number | bigint;
  maximum?: number | bigint;
  size?: BadgeControlSize;
  designSize?: DesignSize;
  colorRgba?: number | null;
  name?: string;
};
export type BadgeConfigInput = BadgeSharedInput & (
  | {variant?: 'count' | 'dot'; namedIcon?: ''; artwork?: null; artworkOptions?: null}
  | {variant: 'icon'; namedIcon: string; artwork?: null; artworkOptions?: null}
  | {variant: 'icon'; namedIcon?: ''; artwork: IconResource; artworkOptions?: IconOptionsInput | null}
);
export type BadgeConfig = Readonly<Required<Omit<BadgeSharedInput, 'count' | 'maximum'>> & {
  count: bigint;
  maximum: bigint;
} & (
  | {variant: 'count' | 'dot'; namedIcon: ''; artwork: null; artworkOptions: null}
  | {variant: 'icon'; namedIcon: string; artwork: null; artworkOptions: null}
  | {variant: 'icon'; namedIcon: ''; artwork: IconResource; artworkOptions: IconOptions}
)>;
export interface ConfiguredBadgeResult {
  readonly frameSequence: bigint;
  readonly iconError: IconErrorValue | null;
  readonly frameStatus: number;
  readonly submitted: boolean;
}
export interface ConfiguredBadge extends Composite {
  configure(config: BadgeConfigInput): this;
  get_config(): BadgeConfig;
  result(): ConfiguredBadgeResult | undefined;
  indicator_bounds(): Readonly<Bounds> | undefined;
  disabled(value?: boolean): this;
}
export const ConfiguredBadge: {new(key?: string, config?: BadgeConfigInput): ConfiguredBadge};
export function configured_badge(key?: string, config?: BadgeConfigInput): ConfiguredBadge;
export interface App {
  supports_icon_presentation(): boolean;
  supports_configured_badge(): boolean;
}

export type Cursor = "default" | "pointer" | "text" | "resize_horizontal"
  | "resize_vertical" | "move" | "not_allowed" | "crosshair" | "grab" | "grabbing"
  | "zoom_in" | "zoom_out" | "wait" | "help";
export type DisclosureCursor = Cursor;

export interface DisclosureConfig {
  /** Accordion only. */
  joined?: boolean;
  bordered?: boolean;
  single?: boolean;
  allowCollapse?: boolean;
  /** Collapsible only. */
  borderless?: boolean;
  designSize?: DesignSize | null;
  /** -1 fills, 0 fits, and a positive width sets logical pixels. */
  width?: number;
  customCard?: boolean;
  clipCard?: boolean;
  cardRadius?: number;
  cardBorderWidth?: number;
  cardPadding?: number;
  cardGap?: number;
  cardBackgroundRgba?: number;
  cardBorderRgba?: number;
  collapsedIcon?: string;
  expandedIcon?: string;
}

export interface DisclosureTriggerStyle {
  hoverRgba?: number | null;
  pressedRgba?: number | null;
  expandedRgba?: number | null;
  disabledRgba?: number | null;
  focusRgba?: number | null;
  cursor?: DisclosureCursor | null;
}

export interface DisclosureConfigured {
  disclosure_configure(config: DisclosureConfig | null): this;
}
export interface DisclosureTriggerStyled {
  set_trigger_style(style: DisclosureTriggerStyle | null): this;
}
export interface App {
  supports_disclosure_presentation(): boolean;
  supports_disclosure_change_notifications(): boolean;
}

export type DisclosureTitleState = "hovered" | "focus-visible" | "pressed";
export interface DisclosureTitleStyle {
  typography?: DisclosureTypography | null; titleRgba?: number | null;
}
export type DisclosureHeadingLayer = "normal" | "expanded" | "disabled";
export interface DisclosureHeadingBox {
  width?: number; height?: number; padding?: number; gap?: number;
  radius?: number; borderWidth?: number; backgroundRgba?: number; borderRgba?: number;
}
export interface DisclosureTypography {
  /** Positive logical pixels; required when typography is supplied. */
  fontSize: number;
  lineHeight?: number;
  letterSpacing?: number;
  weight?: 0 | 1 | 2 | 3; align?: 0 | 1 | 2;
  wrap?: boolean; italic?: boolean; monospace?: boolean;
}
export interface DisclosureHeading {
  box?: DisclosureHeadingBox | null; typography?: DisclosureTypography | null; titleRgba?: number | null;
}
export interface DisclosureDivider { thickness?: number; insetLeft?: number; insetRight?: number; colorRgba?: number; }
export interface DisclosureConfigured {
  set_disclosure_title_state(state: DisclosureTitleState, style: DisclosureTitleStyle | null): this;
  set_disclosure_heading(layer: DisclosureHeadingLayer, style: DisclosureHeading | null): this;
}
export interface DisclosureTriggerStyled {
  set_disclosure_title_state(state: DisclosureTitleState, style: DisclosureTitleStyle | null): this;
  set_disclosure_heading(layer: DisclosureHeadingLayer, style: DisclosureHeading | null): this;
}
export interface App {
  supports_disclosure_title_state(): boolean;
  supports_disclosure_heading(): boolean;
  supports_disclosure_divider(): boolean;
}

export interface DisclosureDividerStyled { set_disclosure_divider(style: DisclosureDivider | null): this; }

/** Optional copied retained Attachment presentation. Width uses visual_size. */
export interface AttachmentTextStyle {
  fontSize?: number; weight?: 0 | 1 | 2 | 3; letterSpacing?: number;
  italic?: boolean; monospace?: boolean; colorRgba?: number;
}
export interface AttachmentOptions {
  vertical?: boolean; media?: boolean; indeterminate?: boolean; mediaAspect?: number;
  titleStatus?: AttachmentStatus; descriptionStatus?: AttachmentStatus;
  title?: AttachmentTextStyle; description?: AttachmentTextStyle;
}
export interface Attachment extends DesignSized {
  attachment_options(options: AttachmentOptions | null): this;
  attachment_preview_rgba(pixels: Uint8Array | Uint8ClampedArray, width: number, height: number, stride?: number): this;
  clear_attachment_preview(): this;
}
export interface App {
  supports_attachment_options(): boolean;
  supports_attachment_preview(): boolean;
}

export interface AttachmentActions {open?: boolean; remove?: boolean; retry?: boolean}
export interface Attachment {
  attachment_actions(options?: AttachmentActions): this;
  /** Observe enabled actions after step. Pass null to clear the handler. */
  on_attachment_action(
    callback: ((event: AttachmentActionNotificationV1 & {readonly node: Attachment}) => void) | null
  ): this;
}
export interface AttachmentActionNotificationV1 extends NotificationBaseV1 {
  readonly kind: 'attachment-action';
  readonly action: 'open' | 'remove' | 'retry';
  readonly part: 'unknown' | 'card' | 'remove' | 'media-retry' | 'description-retry';
  readonly source: 'pointer' | 'keyboard' | 'accessibility' | undefined;
  readonly eventIndex: number | undefined;
}
export type ComponentNotificationV1 = ValueNotificationV1 | AttachmentActionNotificationV1;

/** Structural containers created by the optional retained Attachment slot factory.
 * Actions require preferred_width in (0,4096]; other roles require zero.
 * Slots must be direct Attachment children. Descendant controls keep ordinary events. */
export type AttachmentSlotRole = 'media' | 'overlay' | 'metadata' | 'actions';
export interface AttachmentSlot extends Container { disabled(value?: boolean): this }
export function attachment_slot(key: string, role: 'actions', preferred_width: number): AttachmentSlot;
export function attachment_slot(key: string, role: Exclude<AttachmentSlotRole, 'actions'>, preferred_width?: 0): AttachmentSlot;
export interface Attachment { children(...items: (AttachmentSlot | AttachmentSlot[])[]): this }
export interface App { supports_attachment_slots(): boolean }

/** Passive control content; previous/next belong to Carousel, marker to a direct Carousel Item. */
export type CarouselSlotRole = 'previous' | 'next' | 'marker';
export interface CarouselSlot extends Container {}
export function carousel_slot(key: string, role: CarouselSlotRole, label?: string): CarouselSlot;
export interface App { supports_carousel_slots(): boolean }

export interface KbdStrokeOptions {
  /** SHIFT=1, CTRL=2, ALT=4, META=8. */
  modifiers?: number;
  plain?: boolean;
  outline?: boolean;
  macSymbols?: boolean;
  accessibleName?: string;
}
/** Retained typed keyboard stroke. Requires the optional Kbd V1 bridge. */
export function kbdStroke(key: string, strokeKey: string, options?: KbdStrokeOptions): Kbd;
export interface App { supportsKbdStroke(): boolean; }

export type SpinnerSize = 'custom' | 'xsmall' | 'small' | 'medium' | 'large';
export type SpinnerEasing = 'quadratic' | 'linear';
export interface SpinnerConfigInput {
  size?: SpinnerSize;
  pixels?: number;
  remSize?: number;
  duration?: number;
  rgba?: number | null;
  easing?: SpinnerEasing;
  /** Embedded catalog key, empty selects Loader. */
  icon?: string;
  reducedMotion?: boolean;
}
export type SpinnerConfig = Readonly<Required<SpinnerConfigInput>>;
export interface SpinnerPresentation {
  readonly frameSequence: bigint;
  readonly coreTime: number;
  readonly nextWakeSeconds: number;
  readonly phase: number;
}
export interface RotatingSpinner extends Node {
  /** Mounted-only shared SVG artwork; null restores configured catalog artwork. */
  set_icon_resource(resource: IconResource | null): this;
  configure(config: SpinnerConfigInput): this;
  get_config(): SpinnerConfig;
  presentation(): SpinnerPresentation | undefined;
}
export const RotatingSpinner: {new(key?: string, config?: SpinnerConfigInput): RotatingSpinner};
export function rotating_spinner(key?: string, config?: SpinnerConfigInput): RotatingSpinner;

/** Numeric RGBA colors (0xRRGGBBAA); logical pixel dimensions. */
export interface KbdGradient {
  stops: ReadonlyArray<{position: number; color: number}>;
  x0?: number; y0?: number; x1?: number; y1?: number;
}
/** Replacement style. Missing padding axis defaults to X=4/Y=2; border requires both fields. */
export type KbdStyle = {
  maxWidth?: number; fill?: boolean; wrap?: boolean;
  paddingX?: number; paddingY?: number; radius?: number; background?: number;
  fontSize?: number; lineHeight?: number;
  weight?: 'normal' | 'medium' | 'semibold' | 'bold'; italic?: boolean; monospace?: boolean;
} & ({borderWidth: number; borderColor: number} | {borderWidth?: never; borderColor?: never})
  & ({textColor?: number; textGradient?: never} | {textColor?: never; textGradient?: KbdGradient});
export interface Kbd extends Label { setKbdStyle(style?: KbdStyle | null): this; }
export interface App { supportsKbdStyle(): boolean; }

export interface App { supports_notification_action(): boolean }

export interface App {
  supports_notification_slots(): boolean;
  /** Check a Node.kind for either Notification slot. Normal parent and factory rules apply. */
  supports_notification_slot_kind(kind: Node['kind']): boolean;
}

export interface App {
  supports_notification_card_style(): boolean;
  supports_notification_close_style(): boolean;
}

export interface App { supports_notification_auto_hide(): boolean }
