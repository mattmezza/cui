// SPDX-License-Identifier: MIT
'use strict';
const kbdStyleWire = require('./kbd-style.cjs');
const path = require('node:path');
const fs = require('node:fs');
const packaged = path.join(__dirname, 'native', 'cui.node');
const sourceArtifact = fs.existsSync(path.join(__dirname, '_source'));
const addonPath = process.env.CUI_NODE_ADDON || (fs.existsSync(packaged) || sourceArtifact
  ? packaged : path.resolve(__dirname, '../../build-node/cui.node'));
const native = require(addonPath);
const interactionValueCategories = [
  [2, 'scalar'], [3, 'text'], [4, 'selection'], [8, 'attachment-action'],
  [9, 'dialog-action'], [10, 'dialog-close'], [11, 'combobox-change'], [12, 'menu-command'],
  [13, 'date-change'], [14, 'time-change'], [15, 'color-change'], [16, 'command'],
  [17, 'tree-change'], [18, 'tree-activation'], [19, 'input-submit'], [20, 'disclosure-change'],
  [21, 'data-table-interaction'], [22, 'data-table-geometry'], [23, 'data-table-selection-set'],
  [24, 'data-table-row-header'],
];
const disclosureBindings = require('./disclosure.cjs');
const {BoxShadow,ShadowStyle,ShadowKind,ShadowPreset,CornerRadii,ShadowPart,canonicalPart}=require('./shadows.cjs')(native);
const {ButtonPaintPhase, paintWire: buttonPaintWire, unavailable: buttonPaintUnavailable} =
  require('./button-paint.cjs');
const designSizes = Object.freeze({inherit:0,xs:1,sm:2,base:3,md:4,lg:5,xl:6,"2xl":7,"3xl":8,"4xl":9,"5xl":10,"6xl":11,"7xl":12,"8xl":13,"9xl":14});
const NODE = Symbol('CUI node');
const BUTTON_PAINT = Symbol('Button paint phases');
const INPUT_LAYOUT = Symbol('Input layout');
const INPUT_PLACEHOLDER = Symbol('Input placeholder');
const TEXTAREA_LAYOUT = Symbol('Textarea layout');
const SUPPRESSED_EDIT_KEYS = Symbol('Suppressed editing shortcuts');
const CAPTURE_SUBMIT = Symbol('Capture Input Submit');
const SUBMIT_CALLBACK = Symbol('Input Submit callback');
const inputSubmitCategory = 1 << 19;
const inputSubmitUnavailable = 'Input submit notifications unavailable in this bridge';
const BOOLEAN_CHANGE_CALLBACK = Symbol('Boolean change callback');
const BOOLEAN_DISPATCH = Symbol('Boolean change dispatch');
const SCALAR_CHANGE_CALLBACK = Symbol('Scalar change callback');
const SCALAR_CHANGE_OWNERS = Symbol('Scalar change owners');
const TEXT_CHANGE_CALLBACK = Symbol('Text change callback');
const TEXT_CHANGE_OWNERS = Symbol('Text change owners');
const SELECTION_CHANGE_CALLBACK = Symbol('Selection change callback');
const SELECTION_CHANGE_OWNERS = Symbol('Selection change owners');
const PICKER_CHANGE_CALLBACK = Symbol('Picker change callback');
const COMBOBOX_CHANGE_CALLBACK = Symbol('ComboBox change callback');
const MENU_COMMAND_CALLBACK = Symbol('Menu Item command callback');
const ATTACHMENT_ACTION_CALLBACK = Symbol('Attachment action callback');
const DISCLOSURE_CHANGE_CALLBACK = Symbol('Disclosure change callback');
const CAPTURE_DATA_TABLE_INTERACTIONS = Symbol('Capture DataTable interactions');
const DATA_TABLE_INTERACTION_CALLBACK = Symbol('DataTable interaction callback');
const DATA_TABLE_COLUMNS = Symbol('DataTable column layouts');
const CAPTURE_DATA_TABLE_COLUMN_EVENTS = Symbol('Capture DataTable column events');
const DATA_TABLE_COLUMN_CALLBACK = Symbol('DataTable column callback');
const DATA_TABLE_PINNED_COLUMN_COUNT = Symbol('DataTable pinned column count');
const DATA_TABLE_LOADING = Symbol('DataTable loading');
const DATA_TABLE_ROW_HEADER_WIDTH = Symbol('DataTable row header width');
const CAPTURE_DATA_TABLE_ROW_HEADER_EVENTS = Symbol('Capture DataTable row header events');
const DATA_TABLE_ROW_HEADER_CALLBACK = Symbol('DataTable row header callback');
const DATA_TABLE_SELECTION_CAPACITY = Symbol('DataTable selection capacity');
const INITIAL_DATA_TABLE_SELECTION = Symbol('Initial DataTable selection set');
const CAPTURE_DATA_TABLE_SELECTION_SETS = Symbol('Capture DataTable selection sets');
const DATA_TABLE_SELECTION_SET_CALLBACK = Symbol('DataTable selection-set callback');
const COMMAND_CHANGE_CALLBACK = Symbol('Command change callback');
const COMMAND_ACTIVATE_CALLBACK = Symbol('Command activation callback');
const TREE_CHANGE_CALLBACK = Symbol('Tree change callback');
const TREE_ACTIVATE_CALLBACK = Symbol('Tree activation callback');
const TYPED_DISPATCH_CATEGORIES = Symbol('Typed dispatch categories');
const booleanChangeTag = 1;
const booleanChangeKinds = new Set([5, 7, 8]);
const scalarChangeTag = 2;
const scalarCategory = 1 << scalarChangeTag;
const scalarChangeKinds = new Set([9, 14, 42, 43]);
const textChangeTag = 3;
const textCategory = 1 << textChangeTag;
const textChangeKinds = new Set([12, 13, 61, 68]);
const selectionChangeTag = 4;
const selectionCategory = 1 << selectionChangeTag;
const selectionChangeKinds = new Set([17, 18, 21, 40, 44]);
const attachmentActionTag = 8;
const attachmentActionCategory = 1 << attachmentActionTag;
const disclosureTag = 20;
const disclosureCategory = 1 << disclosureTag;
const dataTableInteractionTag = 21;
const dataTableInteractionCategory = 1 << dataTableInteractionTag;
const dataTableInteractionUnavailable = 'DataTable interaction notifications unavailable';
const dataTableGeometryTag = 22;
const dataTableGeometryCategory = 1 << dataTableGeometryTag;
const dataTableGeometryUnavailable = 'DataTable column notifications unavailable';
const dataTableColumnsUnavailable = 'DataTable column layout unavailable';
const dataTableRowHeaderTag = 24;
const dataTableRowHeaderCategory = 1 << dataTableRowHeaderTag;
const rowHeaderLayoutUnavailable = 'DataTable row header layout unavailable';
const rowHeaderEventsUnavailable = 'DataTable row header notifications unavailable';
const dataTableSetTag = 23;
const dataTableSetCategory = 1 << dataTableSetTag;
const dataTableSetUnavailable = 'DataTable multi-selection unavailable';
const dataTableSetEventsUnavailable = 'DataTable selection-set notifications unavailable';
const collapsibleKind = 15;
const accordionKind = 19;
const comboboxTag = 11;
const comboboxCategory = 1 << comboboxTag;
const menuCommandTag = 12;
const menuCommandCategory = 1 << menuCommandTag;
const dateTag = 13;
const timeTag = 14;
const colorTag = 15;
const dateCategory = 1 << dateTag;
const timeCategory = 1 << timeTag;
const colorCategory = 1 << colorTag;
const pickerCategories = dateCategory | timeCategory | colorCategory;
const pickerByKind = new Map([[55, timeCategory], [56, colorCategory], [57, dateCategory], [58, dateCategory]]);
const pickerCategoryNames = new Map([
  [dateCategory, 'date-change'], [timeCategory, 'time-change'], [colorCategory, 'color-change'],
]);
const commandTag = 16;
const commandCategory = 1 << commandTag;
const treeChangeTag = 17;
const treeActivationTag = 18;
const treeChangeCategory = 1 << treeChangeTag;
const treeActivationCategory = 1 << treeActivationTag;
const CAROUSEL_SLOT = Symbol('Carousel slot');
const DATA_TABLE_CONTENT = Symbol('DataTable content slot');
const ATTACHMENT_SLOT = Symbol('Attachment slot');
const NOTIFICATION_SLOT = Symbol('Notification slot');
const notificationSlotRoles = Object.freeze({body: 1, actions: 2});
const attachmentStatuses = Object.freeze({pending:0, uploading:1, processing:2, failed:3, complete:4});
const buttonFocusModes = Object.freeze({legacy: 0, variant: 1, 'outer-ring': 2});
const bridgeKeys = Object.freeze({
  tab: 1, enter: 2, space: 3, escape: 4, left: 5, right: 6, up: 7, down: 8,
  home: 9, end: 10, backspace: 11, delete: 12, a: 13, z: 14, y: 15,
  c: 16, x: 17, v: 18, page_up: 19, page_down: 20,
});
const editShortcutKinds = new Set([12, 13, 14, 61, 68]);
const editShortcutsUnavailable = 'Editing shortcuts require cui_bridge_set_suppressed_edit_keys_v1';
let nextKey = 1;
const disabledKinds = new Set([4,5,6,7,8,9,12,13,14,15,17,18,19,20,21,22,23,28,29,40,41,42,43,44,48,54,55,56,57,58,59,60,61,65,66,67,68,69,71,73,74,75,77,78,79]);
const surfaces = new Set([24,25,26,27,62]);
const detailKinds = new Set([12,14,16,20,21,22,23,24,25,26,27,32,51,52,61,62,68]);
const visualKinds = new Set([30,32,33,35,36,46,50,51,52,53,54,56,58,60,61,64,65,66,67,68,69,70,71,72,73,74,75,78,79,80]);
const selectedKinds = new Set([17,18,21,22,23,40,41,44,54,65,75]);
const booleans = new Set([5,6,7,8,20]);
const numerics = new Set([9,10,14,42,43,52]);
const editable = new Set([12,13,14,22,59,61,67,68,73]);
const groups = new Set([17,18,19,21,22,23,40,41,44,45,47,48,49,54,60,61,64,65,66,70,73,74,75,78,79,80]);
const containers = new Set([1,2,15,17,18,19,20,21,22,23,24,25,26,27,29,33,40,41,44,45,46,47,48,49,54,60,61,63,64,65,66,70,71,73,74,75,76,78,79,80]);
const RadioPaintLayer = Object.freeze({
  BASE: 0, CHECKED: 1, HOVERED: 2, PRESSED: 3, FOCUSED: 4, DISABLED: 5,
});
const radioPaintUnavailable = 'Radio paint is unavailable in this bridge';
const nativeLittleEndian = require('node:os').endianness() === 'LE';
const notificationCardFields = ['fillRgba', 'borderRgba', 'borderWidth', 'corners'];
const notificationCardStyleUnavailable = 'Notification card style unavailable in this bridge';

function notificationCardStyleWire(style) {
  if (style === null) return null;
  if (!style || typeof style !== 'object' || (Object.getPrototypeOf(style) !== Object.prototype &&
      Object.getPrototypeOf(style) !== null))
    throw new TypeError('expected NotificationCardStyle or null');
  const bytes = Buffer.alloc(48);
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  view.setUint32(0, bytes.length, nativeLittleEndian);
  view.setUint32(4, 1, nativeLittleEndian);
  let mask = 0;
  for (const [name, value] of Object.entries(style)) {
    const field = notificationCardFields.indexOf(name);
    if (field < 0) throw new TypeError('unknown Notification card style field ' + name);
    if (value === undefined) continue;
    if (name === 'corners') {
      if (!(value instanceof CornerRadii))
        throw new TypeError('Notification card corners require CornerRadii');
      value.values.forEach((radius, i) => view.setFloat32(32 + i * 4, radius, nativeLittleEndian));
    } else {
      const max = name === 'borderWidth' ? 4096 : 0xffffffff;
      if (!Number.isInteger(value) || value < 0 || value > max)
        throw new RangeError('invalid Notification card style ' + name);
      view.setUint32(16 + field * 4, value, nativeLittleEndian);
    }
    mask |= 1 << field;
  }
  view.setUint32(8, mask, nativeLittleEndian);
  return mask ? bytes : null;
}
const notificationCloseColors = ['fillRgba', 'hoverRgba', 'pressedRgba', 'iconRgba', 'focusRgba'];
const notificationCloseFields = [...notificationCloseColors, 'cursor', 'focusMode', 'corners', 'icon'];
const notificationCloseStyleUnavailable = 'Notification Close style unavailable in this bridge';
function notificationCloseStyleWire(style) {
  if (style === null) return null;
  if (!style || typeof style !== 'object' ||
      ![Object.prototype, null].includes(Object.getPrototypeOf(style)) ||
      Reflect.ownKeys(style).some(name => !notificationCloseFields.includes(name)))
    throw new TypeError('expected NotificationCloseStyle or null');
  const bytes = Buffer.alloc(128);
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  view.setUint32(0, bytes.length, nativeLittleEndian);
  view.setUint32(4, 1, nativeLittleEndian);
  let mask = 0;
  notificationCloseFields.forEach((name, field) => {
    if (!Object.hasOwn(style, name)) return;
    const value = style[name];
    if (value === undefined) return;
    if (field < notificationCloseColors.length) {
      if (!Number.isInteger(value) || value < 0 || value > 0xffffffff)
        throw new RangeError('Notification Close colors must be uint32 RGBA');
      view.setUint32(16 + field * 4, value, nativeLittleEndian);
    } else if (name === 'cursor') {
      const cursor = disclosureBindings.cursors.indexOf(value);
      if (cursor < 0) throw new RangeError('invalid Notification Close cursor');
      view.setUint32(36, cursor, nativeLittleEndian);
    } else if (name === 'focusMode') {
      if (typeof value !== 'string' || !Object.hasOwn(buttonFocusModes, value))
        throw new RangeError('invalid Notification Close focus mode');
      view.setUint32(40, buttonFocusModes[value], nativeLittleEndian);
    } else if (name === 'corners') {
      if (!(value instanceof CornerRadii))
        throw new TypeError('Notification Close corners require CornerRadii');
      value.values.forEach((radius, i) => view.setFloat32(48 + i * 4, radius, nativeLittleEndian));
    } else {
      if (typeof value !== 'string' || !value || value.includes('\0') || Buffer.byteLength(value) > 63)
        throw new RangeError('Notification Close icon requires 1 to 63 UTF-8 bytes without NUL');
      bytes.write(value, 64, 63, 'utf8');
    }
    mask |= 1 << field;
  });
  view.setUint32(8, mask, nativeLittleEndian);
  return mask ? bytes : null;
}
const radioRgba = 0xffffffff;
// Each entry contains the byte offset, minimum, maximum, and optional integer flag.
// Entry order matches the C field mask.
const radioPaintFields = {
  rootBackground: [16, 0, radioRgba, true],
  rootBorder: [20, 0, radioRgba, true],
  rootBorderWidth: [44, 0, 64],
  rootRadius: [48, 0, 256],
  rootPadding: [52, 0, 256],
  rootGap: [56, 0, 256],
  indicatorBackground: [24, 0, radioRgba, true],
  indicatorBorder: [28, 0, radioRgba, true],
  indicatorBorderWidth: [60, 0, 64],
  indicatorRadius: [64, 0, 256],
  indicatorExtent: [68, 4, 128],
  markColor: [32, 0, radioRgba, true],
  labelColor: [36, 0, radioRgba, true],
  descriptionColor: [40, 0, radioRgba, true],
  labelSize: [72, 1, 128],
  descriptionSize: [76, 1, 128],
  labelWeight: [80, 0, 3, true],
  descriptionWeight: [84, 0, 3, true],
};
const radioPaintNames = Object.keys(radioPaintFields);
const radioBasePaint = new Set([
  'rootRadius', 'rootPadding', 'rootGap', 'indicatorRadius', 'indicatorExtent',
  'labelSize', 'descriptionSize', 'labelWeight', 'descriptionWeight',
]);
function radioPaint(node, layer, paint) {
  if (![6, 17, 20].includes(node.kind))
    throw new TypeError('radio_paint requires Radio, RadioGroup or a direct RadioGroup Item');
  if (!Number.isInteger(layer) || layer < RadioPaintLayer.BASE || layer > RadioPaintLayer.DISABLED)
    throw new RangeError('invalid Radio paint layer');
  if (node.kind === 17 && layer !== RadioPaintLayer.BASE && layer !== RadioPaintLayer.DISABLED)
    throw new RangeError('RadioGroup frame accepts BASE and DISABLED paint only');
  if (paint === null) return null;
  if (!paint || typeof paint !== 'object' || Array.isArray(paint))
    throw new TypeError('expected RadioPaint or null');
  const bytes = Buffer.alloc(88);
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  view.setUint32(0, bytes.length, nativeLittleEndian);
  view.setUint32(4, 1, nativeLittleEndian);
  let mask = 0;
  for (const [name, value] of Object.entries(paint)) {
    const bit = radioPaintNames.indexOf(name);
    if (bit < 0) throw new TypeError(`unknown Radio paint field ${name}`);
    if ((node.kind === 17 && !name.startsWith('root')) ||
        (node.kind !== 20 && name.startsWith('description')) ||
        (layer !== RadioPaintLayer.BASE && radioBasePaint.has(name)))
      throw new TypeError('Radio paint field is unavailable for this component or layer');
    const [offset, min, max, integer] = radioPaintFields[name];
    if (!Number.isFinite(value) || value < min || value > max || (integer && !Number.isInteger(value)))
      throw new RangeError(`invalid Radio paint ${name}`);
    if (integer) view.setUint32(offset, value, nativeLittleEndian);
    else view.setFloat32(offset, value, nativeLittleEndian);
    mask |= 1 << bit;
  }
  view.setUint32(8, mask, nativeLittleEndian);
  return mask ? bytes : null;
}
const radioMotionUnavailable = 'Radio motion is unavailable in this bridge';
const radioContentUnavailable = 'Radio decoration is unavailable in this bridge';
const radioTooltipUnavailable = 'Radio tooltips are unavailable in this bridge';
const radioTabIndexUnavailable = 'Radio tab order is unavailable in this bridge';
// Row, Column, Label, plain Badge, Avatar, Kbd, Tag, Icon and Image.
const radioContentKinds = new Set([1, 2, 3, 11, 30, 34, 37, 50, 53]);
const legacyNotificationContentKinds = new Set([
  ...radioContentKinds, 4, 5, 7, 8, 9, 10, 12, 13, 14, 35, 36,
]);
function requestsRadioMotion(node) {
  return node.radioMotionValue || node.childrenValue.some(requestsRadioMotion);
}
const stepperWrappedFillUnavailable = 'Stepper wrapped Fill requires cui_bridge_set_stepper_wrapped_fill_v1';
const stepperCenteredFillUnavailable = 'Stepper centered Fill requires cui_bridge_set_stepper_centered_fill_v1';
const stepperFillUnavailable = 'Stepper Fill requires cui_bridge_set_stepper_fill';
const inputLayoutUnavailable = 'Input options require cui_bridge_input_configure_layout_v1 and cui_bridge_input_set_placeholder_v1';
const inputAlign = Object.freeze({start: 0, center: 1, end: 2});
const inputOptionNames = new Set(['width', 'height', 'design_size', 'readonly', 'text_align']);
const textareaLayoutUnavailable = 'Textarea options require cui_bridge_textarea_configure_layout_v1';
const textareaFlagNames = ['auto_grow', 'no_wrap', 'readonly', 'no_indent'];
const textareaRowNames = ['rows', 'min_rows', 'max_rows'];
const textareaOptionNames = new Set(['width', 'height', ...textareaRowNames, ...textareaFlagNames]);

function typedCallbackMask(app) {
  if (typeof native.pollTypedDispatchEvent !== 'function' ||
      typeof native.typedDispatchCategories !== 'function') return 0;
  return native.typedDispatchCategories(app.handle) ?? 0;
}

function requirePickerCallback(app, category) {
  if (!(typedCallbackMask(app) & category)) {
    const name = pickerCategoryNames.get(category);
    throw new Error(`${name} notifications unavailable for callbacks`);
  }
}

function requireBooleanChangeCallbacks(app) {
  if (!app.supports_boolean_change_callbacks())
    throw new Error('V1 boolean change notifications unavailable for callbacks');
}

function requireScalarChangeCallbacks(app) {
  if (!app.supports_scalar_change_callbacks())
    throw new Error('V1 scalar change notifications unavailable for callbacks');
}

function requireTextChangeCallbacks(app) {
  if (!app.supports_text_change_callbacks())
    throw new Error('V1 text change notifications unavailable for callbacks');
}

function requireSelectionChangeCallbacks(app) {
  if (!app.supports_selection_change_callbacks())
    throw new Error('V1 selection change notifications unavailable for callbacks');
}

function requireComboBoxCallbacks(app) {
  if (!app.supports_combobox_callbacks()) throw new Error('ComboBox notifications unavailable for callbacks');
}

function requireMenuCommandCallbacks(app) {
  if (typeof native.pollMenuDispatchEvent !== 'function' || !app.supports_menu_command_notifications())
    throw new Error('Menu command notifications unavailable for callbacks');
}

function requireAttachmentActionCallbacks(app) {
  if (!app.supports_attachment_action_callbacks())
    throw new Error('Attachment action notifications unavailable for callbacks');
}

function requireDisclosureChangeCallbacks(app) {
  if (!app.supports_disclosure_change_notifications())
    throw new Error('Disclosure change notifications unavailable for callbacks');
}

function requireCommandCallbacks(app) {
  if (typeof native.pollCommandDispatchEvent !== 'function' || !app.supports_command_notifications())
    throw new Error('Command notifications unavailable for callbacks');
}

function requireTreeCallback(app, activate) {
  const supported = activate
    ? typeof native.setTreeRowActivation === 'function' && app.supports_tree_row_activation()
    : app.supports_tree_change_notifications();
  if (typeof native.pollTypedDispatchEvent !== 'function' || !supported)
    throw new Error(activate ? 'Tree row activation unavailable' : 'Tree change notifications unavailable');
}

function preflightNodeOptions(app, node, insideDecoration = false, insideAttachmentSlot = false) {
  let typedCategories = 0;
  if (node[BOOLEAN_CHANGE_CALLBACK]) requireBooleanChangeCallbacks(app);
  if (node[SCALAR_CHANGE_CALLBACK]) requireScalarChangeCallbacks(app);
  if (node[TEXT_CHANGE_CALLBACK]) requireTextChangeCallbacks(app);
  if (node[SELECTION_CHANGE_CALLBACK]) requireSelectionChangeCallbacks(app);
  if (node[PICKER_CHANGE_CALLBACK]) {
    const category = pickerByKind.get(node.kind);
    requirePickerCallback(app, category);
    typedCategories |= category;
  }
  if (node[COMBOBOX_CHANGE_CALLBACK]) {
    requireComboBoxCallbacks(app);
    typedCategories |= comboboxCategory;
  }
  if (node[MENU_COMMAND_CALLBACK]) {
    requireMenuCommandCallbacks(app);
    typedCategories |= menuCommandCategory;
  }
  if (node[ATTACHMENT_ACTION_CALLBACK]) {
    requireAttachmentActionCallbacks(app);
    typedCategories |= attachmentActionCategory;
  }
  if (node[DISCLOSURE_CHANGE_CALLBACK]) {
    requireDisclosureChangeCallbacks(app);
    typedCategories |= disclosureCategory;
  }
  if (node[CAPTURE_DATA_TABLE_INTERACTIONS] && node[DATA_TABLE_INTERACTION_CALLBACK])
    typedCategories |= dataTableInteractionCategory;
  if (node[CAPTURE_DATA_TABLE_COLUMN_EVENTS] && node[DATA_TABLE_COLUMN_CALLBACK])
    typedCategories |= dataTableGeometryCategory;
  if (node[CAPTURE_DATA_TABLE_ROW_HEADER_EVENTS] && node[DATA_TABLE_ROW_HEADER_CALLBACK])
    typedCategories |= dataTableRowHeaderCategory;
  if (node[CAPTURE_DATA_TABLE_SELECTION_SETS] && node[DATA_TABLE_SELECTION_SET_CALLBACK])
    typedCategories |= dataTableSetCategory;
  if (node[COMMAND_CHANGE_CALLBACK] || node[COMMAND_ACTIVATE_CALLBACK]) {
    requireCommandCallbacks(app);
    typedCategories |= commandCategory;
  }
  if (node[TREE_CHANGE_CALLBACK]) {
    requireTreeCallback(app, false);
    typedCategories |= treeChangeCategory;
  }
  if (node[TREE_ACTIVATE_CALLBACK]) {
    requireTreeCallback(app, true);
    typedCategories |= treeActivationCategory;
  }
  if (node[SUPPRESSED_EDIT_KEYS]?.length) {
    for (let parent = node.parent; parent; parent = parent.parent)
      if (parent.kind === 80) throw new TypeError('Editing shortcuts are unavailable for built-in Settings fields');
    if (!app.supports_edit_shortcuts()) throw new Error(editShortcutsUnavailable);
  }
  if (node[CAPTURE_SUBMIT]) {
    for (let parent = node.parent; parent; parent = parent.parent)
      if (parent.kind === 80) throw new TypeError('Submit capture is unavailable for built-in Settings fields');
    if (!app.supports_input_submit()) throw new Error(inputSubmitUnavailable);
  }
  if (node.treeRowActivationValue && !node[TREE_ACTIVATE_CALLBACK] && !app.supports_tree_row_activation()) {
    throw new Error('Tree row activation unavailable');
  }
  if (node.textDefaultsValue && !app.supports_text_defaults()) {
    throw new Error('text defaults unavailable in this bridge');
  }
  if (node[INPUT_LAYOUT] || node[INPUT_PLACEHOLDER]) {
    for (let parent = node.parent; parent; parent = parent.parent)
      if (parent.kind === 80) throw new TypeError('Input options are unavailable for built-in Settings fields');
    if (!app.supports_input_layout()) throw new Error(inputLayoutUnavailable);
  }
  if (node.kind === 13 && (node[TEXTAREA_LAYOUT] || node.detailValue) &&
      !app.supports_textarea_layout()) throw new Error(textareaLayoutUnavailable);
  if (node.kbdStyleValue && !app.supportsKbdStyle()) throw new Error('Kbd style requires cui_bridge_set_kbd_style_v1');
  if (node.kbdStrokeValue && !app.supportsKbdStroke()) throw new Error('Typed Kbd requires cui_bridge_set_kbd_stroke_v1');
  if (node.virtualListAxisValue === 'horizontal' && !app.supportsVirtualListAxis()) throw new Error('VirtualList axis unavailable');
  if (node.carouselAxisValue === 'vertical' && !app.supports_carousel_axis()) throw new Error('Carousel axis unavailable');
  if (node.carouselControlSizesValue.some(Boolean) && !app.supports_carousel_control_sizes()) throw new Error('Carousel control sizes unavailable');
  if (node.carouselControlsValue && !app.supports_carousel_controls()) throw new Error('Carousel controls unavailable');
  if (node.carouselLoopingValue && !app.supports_carousel_looping()) throw new Error('Carousel looping unavailable');
  if (node.carouselFitValue) {
    if (node.parent?.kind !== 65) throw new TypeError('carousel_fit requires a direct Carousel Item');
    if (!app.supports_carousel_fit()) throw new Error('Carousel fit unavailable');
  }
  if (node.carouselBasisValue) {
    if (node.parent?.kind !== 65) throw new TypeError('carousel_basis requires a direct Carousel Item');
    if (!app.supports_carousel_basis()) throw new Error('Carousel basis unavailable');
  }
  if (node.stepperWrappedFillValue && !app.supports_stepper_wrapped_fill()) throw new Error(stepperWrappedFillUnavailable);
  if (node.stepperCenteredFillValue && !app.supports_stepper_centered_fill()) throw new Error(stepperCenteredFillUnavailable);
  if (node.stepperFillValue && !app.supports_stepper_fill()) throw new Error(stepperFillUnavailable);
  if (insideDecoration && !radioContentKinds.has(node.kind))
    throw new TypeError('RadioGroup Item decoration requires passive children');
  if (node.radioPaintValues?.size) {
    if (node.kind === 20 && node.parent?.kind !== 17) throw new TypeError('radio_paint requires a direct RadioGroup Item');
    if (!app.supports_radio_paint()) throw new Error(radioPaintUnavailable);
  }
  if (node.radioContentValue) {
    if (node.parent?.kind !== 17) throw new TypeError('decorate_content requires a direct RadioGroup Item');
    if (!app.supports_radio_item_content()) throw new Error(radioContentUnavailable);
  }
  if (node.radioTooltipValue) {
    if (node.kind === 20 && node.parent?.kind !== 17)
      throw new TypeError('radio_tooltip requires a direct RadioGroup Item');
    if (!app.supports_radio_tooltip()) throw new Error(radioTooltipUnavailable);
  }
  buttonGroups.preflight(app, node);
  if (node.kind === 4 && node.buttonFocusValue !== 'legacy' && !app.supports_button_focus())
    throw new Error('Button focus requires cui_bridge_set_button_focus_v1');
  if (node[BUTTON_PAINT]?.size && !app.supports_button_paint())
    throw new Error(buttonPaintUnavailable);
  if (node.radioTabIndexValue !== null && !app.supports_radio_tab_index())
    throw new Error(radioTabIndexUnavailable);
  const carouselSlot = node[CAROUSEL_SLOT];
  if (carouselSlot) {
    if (node.parent?.kind !== (carouselSlot === 3 ? 20 : 65) ||
        (carouselSlot === 3 && node.parent?.parent?.kind !== 65))
      throw new TypeError('Carousel slot requires its direct Carousel or Carousel Item owner');
    if (!app.supports_carousel_slots()) throw new Error('Carousel slots unavailable');
  }
  for (let ancestor = node.parent; ancestor; ancestor = ancestor.parent) {
    if (ancestor[DATA_TABLE_CONTENT] && !radioContentKinds.has(node.kind) &&
        node.kind !== iconBadges.badgeKind)
      throw new TypeError('DataTable content requires passive children');
    if (ancestor[CAROUSEL_SLOT] && !radioContentKinds.has(node.kind))
      throw new TypeError('Carousel slots require passive children');
    if (ancestor[NOTIFICATION_SLOT] && !app.supports_notification_slot_kind(node.kind))
      throw new TypeError('Unsupported child inside a Notification slot');
  }
  if (node.notificationCardStyleWire && !app.supports_notification_card_style())
    throw new Error(notificationCardStyleUnavailable);
  if (node.notificationCloseStyleWire && !app.supports_notification_close_style())
    throw new Error(notificationCloseStyleUnavailable);
  if (node.notificationAutoHideValue !== undefined && !app.supports_notification_auto_hide())
    throw new Error("Notification auto-hide unavailable");
  if (node[NOTIFICATION_SLOT]) {
    if (node.parent?.kind !== 62)
      throw new TypeError('Notification slot requires a direct Notification parent');
    if (!app.supports_notification_slots()) throw new Error('Notification slots unavailable');
  } else if (node.parent?.kind === 62) {
    if (node.kind !== 4)
      throw new TypeError('Notification accepts one Button action');
    if (!app.supports_notification_action()) throw new Error('Notification action unavailable');
  }
  const slot = node[ATTACHMENT_SLOT];
  if (slot) {
    if (node.parent?.kind !== 52) throw new TypeError('Attachment slot requires direct Attachment parent');
    if (!app.supports_attachment_slots()) throw new Error('Attachment slots unavailable');
  }
  if (insideAttachmentSlot && node.kind === 62)
    throw new TypeError('Notifications use the app-wide stack, outside Attachment slots');
  for (const child of node.childrenValue) {
    typedCategories |= preflightNodeOptions(app, child, insideDecoration || node.radioContentValue,
      insideAttachmentSlot || Boolean(slot));
  }
  return typedCategories;
}
function keyFor(node) { return `${node.slot}:${node.generation}`; }
function positive(value, name) {
  if (!Number.isFinite(value) || value <= 0) throw new TypeError(`${name} must be positive and finite`);
  return value;
}
function rgba(value) {
  if (typeof value === 'string') {
    const hex = value.startsWith('#') ? value.slice(1) : value;
    if (!/^(?:[0-9a-f]{6}|[0-9a-f]{8})$/i.test(hex)) throw new TypeError('color must be #RRGGBB or #RRGGBBAA');
    return [0, 2, 4, 6].map((at, index) => index === 3 && hex.length === 6 ? 255 : parseInt(hex.slice(at, at + 2), 16));
  }
  if (Array.isArray(value) && value.length === 4 && value.every(x => Number.isInteger(x) && x >= 0 && x <= 255)) return value;
  throw new TypeError('color must be #RRGGBB[AA] or [r,g,b,a]');
}
function validateDate(year,month,day) {
  if(![year,month,day].every(Number.isInteger) || year<1 || year>9999 || month<1 || month>12 || day<1)
    throw new TypeError('invalid date');
  const leap=year%4===0 && (year%100!==0 || year%400===0);
  if(day>[31,leap?29:28,31,30,31,30,31,31,30,31,30,31][month-1])throw new TypeError('invalid date');
}
const legacyTableRows = 32;
const maxTableRows = 10_000;
const maxTableSelection = 4096;
const emptyTableSelection = Object.freeze([]);
const tableSelectionModes = ['row', 'column', 'cell'];
function requireTableMatrix(table) {
  if (table.kind !== 71 || !table.matrixValue)
    throw new TypeError('DataTable multi-selection requires a matrix with column headers');
  const app = table.owner;
  if (app) {
    app._alive();
    if (app.closed) throw new Error('app is closed');
  }
}
function requireTableSelection(table) {
  requireTableMatrix(table);
  const capacity = table[DATA_TABLE_SELECTION_CAPACITY];
  if (!capacity) throw new Error('DataTable multi-selection requires a nonzero capacity');
  return capacity;
}
function tableSelectionPairs(table, pairs, capacity, validateKeys) {
  if (!Array.isArray(pairs)) throw new TypeError('expected an array of DataTable selection pairs');
  const count = pairs.length;
  if (count > capacity) throw new RangeError('DataTable selection exceeds the configured capacity');
  const [headers, rows, keys] = table.matrixValue;
  const keyedRows = validateKeys && keys ? new Set(keys) : null;
  const mode = table.selectionModeValue;
  const seen = new Set();
  return Object.freeze(Array.from({length: count}, (_, index) => {
    const {rowKey, column} = pairs[index] ?? {};
    if (!Number.isInteger(rowKey) || rowKey < 0 || rowKey > 0xffffffff ||
        !Number.isInteger(column) || column < 0 || column > headers.length ||
        Boolean(rowKey) !== (mode !== 1) || Boolean(column) !== (mode !== 0) ||
        (validateKeys && rowKey && !(keyedRows ? keyedRows.has(rowKey) : rowKey <= rows.length)))
      throw new RangeError('selection pair must match the DataTable mode and bound keys');
    const key = rowKey * 32 + column;
    if (seen.has(key)) throw new RangeError('DataTable selection pairs must be distinct');
    seen.add(key);
    return Object.freeze({rowKey, column});
  }));
}
function requireDataTableCapacity(app, rowCapacity) {
  const maximum = app.data_table_max_row_capacity();
  if (maximum === undefined) throw new Error('DataTable capacity is unavailable in this bridge');
  if (rowCapacity > maximum) throw new RangeError(`rowCapacity exceeds the provider's ${maximum}-row limit`);
}
function preflightDataTables(app, node) {
  const address = node[DATA_TABLE_CONTENT];
  if (address) {
    const matrix = node.parent?.matrixValue;
    if (node.parent?.kind !== 71 || !matrix)
      throw new TypeError('DataTable content requires a direct DataTable with a bound matrix');
    const [headers, , keys] = matrix;
    const [rowKey, sourceColumn] = address;
    if (sourceColumn >= headers.length || (rowKey !== 0 && !keys?.includes(rowKey)))
      throw new RangeError('DataTable content address is outside the bound matrix');
    if (!app.supports_data_table_content()) throw new Error('DataTable content unavailable');
  }
  const rowCapacity = node.matrixValue?.[3];
  if (rowCapacity !== undefined) requireDataTableCapacity(app, rowCapacity);
  else if (node.matrixValue?.[2] !== undefined && !app.supports_keyed_data_table())
    throw new Error('keyed DataTable replacement is unavailable in this bridge');
  if (node[CAPTURE_DATA_TABLE_INTERACTIONS]) {
    if (!node.matrixValue) throw new Error('DataTable interactions require column headers');
    if (!app.supports_data_table_interactions()) throw new Error(dataTableInteractionUnavailable);
  }
  if (node[DATA_TABLE_COLUMNS] && !app.supports_data_table_columns())
    throw new Error(dataTableColumnsUnavailable);
  if (node[DATA_TABLE_PINNED_COLUMN_COUNT] && !app.supports_data_table_column_pinning())
    throw new Error('DataTable column pinning unavailable');
  if (node[DATA_TABLE_LOADING] && !app.supports_data_table_loading())
    throw new Error('DataTable loading unavailable');
  if (node[CAPTURE_DATA_TABLE_COLUMN_EVENTS]) {
    if (!node.matrixValue) throw new Error('DataTable column events require column headers');
    if (!app.supports_data_table_column_events()) throw new Error(dataTableGeometryUnavailable);
  }
  if (node[DATA_TABLE_ROW_HEADER_WIDTH] != null || node[CAPTURE_DATA_TABLE_ROW_HEADER_EVENTS]) {
    if (!node.matrixValue) throw new Error('DataTable row headers require column headers');
    if (node[DATA_TABLE_ROW_HEADER_WIDTH] != null && !app.supports_data_table_row_headers())
      throw new Error(rowHeaderLayoutUnavailable);
    if (node[CAPTURE_DATA_TABLE_ROW_HEADER_EVENTS] && !app.supports_data_table_row_header_events())
      throw new Error(rowHeaderEventsUnavailable);
  }
  if (node[DATA_TABLE_SELECTION_CAPACITY] && !app.supports_data_table_multi_selection())
    throw new Error(dataTableSetUnavailable);
  if (node[CAPTURE_DATA_TABLE_SELECTION_SETS] && !app.supports_data_table_selection_set_events())
    throw new Error(dataTableSetEventsUnavailable);
  if (node.loadMoreThreshold !== undefined) {
    if (!app.supports_data_table_paging())
      throw new Error('DataTable paging is unavailable in this bridge');
    if (!node.matrixValue) throw new Error('DataTable paging requires column headers');
  }
  for (const child of node.childrenValue) preflightDataTables(app, child);
}
function applyTableData(node, [headers, rows, rowKeys, rowCapacity]) {
  const app = node.owner;
  if (rowCapacity !== undefined) {
    native.setMatrixCapacity(app.handle, node[NODE], headers, rows, rowKeys, rowCapacity);
    return;
  }
  if (rowKeys === undefined) {
    native.setMatrix(app.handle, node[NODE], headers, rows);
    return;
  }
  if (!app.supports_keyed_data_table())
    throw new Error('keyed DataTable replacement is unavailable in this bridge');
  native.setMatrixKeyed(app.handle, node[NODE], headers, rows, rowKeys);
}
class Node {
  constructor(kind, text) {
    this.kind = kind; this.textValue = text; this.parent = null; this.owner = null;
    this[NODE] = null; this.keyValue = `node-${nextKey++}`; this.childrenValue = [];
    this.questionFlags=null;this.rootPaddingValue=0;this.gapValue = undefined; this.variantValue = 0; this.sizeValue = 3;
    this.roundingValue = 0; this.radiusValue = 0; this.disabledValue = false;
    this.extentValue=null; this.anchorValue=null; this.visualValue=null; this.closeValue=null; this.totalValue=kind===43?5:kind===59?6:10; this.attachmentValue=0; this.imageValue=null;this.chartDataValue=[];this.chartKindValue=0;this.plotPointsValue=[];this.matrixValue=null;this.selectionModeValue=0;this.textFormatValue=0;this.panelValue=null; this.timeValue=[0,0,0];this.dateValue=[2026,1,1];this.colorValue=0x000000ff; this.statusValue=null; this.openValue = false;this.openSet=false;this.checkedSet=false; this.detailValue = ""; this.selectedValue = null; this.checkedValue = false; this.numericValue = kind===42?1:0; this.rangeValue = kind===42?[1,10,1]:kind===43?[0,5,1]:[0,1,.01]; this.changeValue = undefined;
    this.radioPaintValues = null;
    this.virtualListAxisValue = 'vertical';
    this.carouselAxisValue = 'horizontal';
    this.carouselControlSizesValue = [0, 0];
    this.carouselControlsValue = 0;
    this.carouselLoopingValue = false;
    this.carouselFitValue = false;
    this.carouselBasisValue = 0;
    this.radioMotionValue = false;
    this.buttonFocusValue = 'legacy';
    this.radioTabIndexValue = null;
    this.radioContentValue = false;
    this.radioTooltipValue = null;
    this.partShadowStyles=new Map(); this.shadowStyleValue = null; this.hoverValue = undefined; this.clickValue = undefined;
  }
  textDefaults(size = null, tint = null) {
    if (![1, 2].includes(this.kind)) throw new TypeError('textDefaults requires Row or Column');
    if (size !== null &&
        (typeof size !== 'number' || !Number.isFinite(size) || size < 0 || size > 4096 ||
         (size && !Math.fround(size)))) {
      throw new RangeError('size must be finite and in [0, 4096]');
    }
    if (tint !== null && (!Number.isInteger(tint) || tint < 0 || tint > 0xffffffff)) {
      throw new RangeError('tint must be numeric 0xRRGGBBAA or null');
    }
    const values = [Math.fround(size ?? 0), tint ?? 0, tint !== null ? 1 : 0];
    this.owner?._alive();
    if (this.owner) {
      if (!this.owner.supports_text_defaults()) throw new Error('text defaults unavailable in this bridge');
      native.setTextDefaults(this.owner.handle, this[NODE], ...values);
    }
    this.textDefaultsValue = values;
    return this;
  }
  setKbdStyle(style = null) {
    if (this.kind !== 34) throw new TypeError('setKbdStyle requires a Kbd');
    const wire = kbdStyleWire(style);
    this.owner?._alive();
    if (this.owner && (wire || this.kbdStyleValue)) {
      if (!this.owner.supportsKbdStyle()) throw new Error('Kbd style requires cui_bridge_set_kbd_style_v1');
      native.setKbdStyle(this.owner.handle, this[NODE], wire);
    }
    this.kbdStyleValue = wire;
    return this;
  }
  box_shadows(layers=[],radii=new CornerRadii()) {
    if(![1,2,3,4,11,12].includes(this.kind))throw new Error('unsupported shadow root');
    const style=layers instanceof ShadowStyle?layers:new ShadowStyle(layers,radii);
    if(this.owner)native.setShadows(this.owner.handle,this[NODE],style.wire());
    this.partShadowStyles.delete(0);this.shadowStyleValue=style;return this;
  }
  shadow_preset(preset,radii=new CornerRadii()){return this.box_shadows(ShadowStyle.preset(preset,radii));}
  reset_box_shadows(){if(![1,2,3,4,11,12].includes(this.kind))throw new Error('unsupported shadow root');if(this.owner)native.resetShadows(this.owner.handle,this[NODE]);this.partShadowStyles.delete(0);this.shadowStyleValue=null;return this;}
  part_shadows(part,layers=[],radii=new CornerRadii()) {
    const role=canonicalPart(this.kind,part),style=layers instanceof ShadowStyle?layers:new ShadowStyle(layers,radii);
    if(this.owner)native.setPartShadows(this.owner.handle,this[NODE],part,style.wire());
    this.partShadowStyles.set(role,style);if(role===0)this.shadowStyleValue=null;return this;
  }
  part_shadow_preset(part,preset,radii=new CornerRadii()){return this.part_shadows(part,ShadowStyle.preset(preset,radii));}
  reset_part_shadows(part){const role=canonicalPart(this.kind,part);if(this.owner)native.resetPartShadows(this.owner.handle,this[NODE],part);this.partShadowStyles.delete(role);if(role===0)this.shadowStyleValue=null;return this;}
  shadow_target(part) {
    if (!this.owner) throw new Error('capability query requires a mounted node');
    const {canonicalPart, flags} = native.shadowTarget(this.owner.handle, this[NODE], part);
    const info = {canonicalPart: canonicalPart === 0xffffffff ? null : canonicalPart,
                  flags, supported: Boolean(flags & 1)};
    Object.defineProperty(info, 'conditionalSubmission', {value: Boolean(flags & 4)});
    return Object.freeze(info);
  }
  key(value) {
    if (this.owner) throw new Error('key cannot change after mount');
    if (typeof value !== 'string' || !value) throw new TypeError('key must be a nonempty string');
    this.keyValue = value; return this;
  }
  action(button) {
    if (this.kind !== 62) throw new TypeError('action requires a Notification owner');
    if (this.owner) throw new Error('Set action before mounting');
    if (!(button instanceof Node) || button.kind !== 4 || button.parent || button.owner)
      throw new TypeError('Notification action requires an unattached Button');
    if (this.childrenValue.some(child => child[NOTIFICATION_SLOT] !== notificationSlotRoles.body))
      throw new TypeError('Notification accepts one action');
    button.parent = this; this.childrenValue.push(button); return this;
  }
  children(...items) {
    const children = items.flat();
    dialogs.validateChildren(this, children);
    const isAttachment = this.kind === 52;
    const isNotification = this.kind === 62;
    if (!containers.has(this.kind) && !isAttachment && !isNotification)
      throw new Error('component does not accept children');
    if (this.owner) throw new Error('children cannot change after mount');
    const isDataTable = this.kind === 71;
    if (children.some(child => Boolean(child?.[DATA_TABLE_CONTENT]) !== isDataTable))
      throw new TypeError('use data_table_content() as a direct child of a DataTable');
    if (isDataTable) {
      const content = [...this.childrenValue, ...children];
      const addresses = new Set(content.map(child => child[DATA_TABLE_CONTENT].join(':')));
      if (content.length > 64 || addresses.size !== content.length)
        throw new RangeError('DataTable accepts up to 64 distinct content addresses');
    }
    if (isNotification) {
      const roles = new Set(this.childrenValue.map(child =>
        child[NOTIFICATION_SLOT] ?? notificationSlotRoles.actions));
      for (const child of children) {
        if (!(child instanceof Node) || child.parent || child.owner || !child[NOTIFICATION_SLOT])
          throw new TypeError('Notification does not accept children without an unattached named slot');
        const role = child[NOTIFICATION_SLOT];
        if (roles.has(role)) throw new TypeError('Notification accepts one Body and one action position');
        roles.add(role);
      }
    } else if (children.some(child => child?.[NOTIFICATION_SLOT])) {
      throw new TypeError('Notification slot requires a direct Notification parent');
    }
    if (isAttachment) {
      const roles = new Set(this.childrenValue.map(child => child[ATTACHMENT_SLOT].role));
      for (const child of children) {
        if (!(child instanceof Node) || child.parent || child.owner || !child[ATTACHMENT_SLOT])
          throw new TypeError('Attachment children require unattached attachment_slot nodes');
        const role = child[ATTACHMENT_SLOT].role;
        if (roles.has(role)) throw new TypeError('duplicate Attachment slot role');
        roles.add(role);
      }
    }
    if (this.kind === 65 || this.kind === 20) {
      const roles = new Set(this.childrenValue.map(child => child[CAROUSEL_SLOT]));
      for (const child of children) {
        const role = child?.[CAROUSEL_SLOT];
        if (!role) continue;
        if (roles.has(role)) throw new TypeError('duplicate Carousel slot role');
        roles.add(role);
      }
    }
    for (const item of children) {
      if (!(item instanceof Node) || item.parent || item.owner) throw new TypeError('child must be an unattached CUI node');
      if (item[ATTACHMENT_SLOT] && !isAttachment) throw new TypeError('Attachment slot requires direct Attachment parent');
      if (item[CAROUSEL_SLOT] && this.kind !== (item[CAROUSEL_SLOT] === 3 ? 20 : 65)) throw new TypeError('Carousel slot requires its direct owner');
      if(groups.has(this.kind) && item.kind!==20 && !(this.kind===65 && [1,2].includes(item[CAROUSEL_SLOT]))) throw new TypeError('groups require item children');
      item.parent = this; this.childrenValue.push(item);
    }
    return this;
  }
  gap(value) {
    if (this.kind !== 1 && this.kind !== 2) throw new Error('gap applies to row or column');
    if (!Number.isFinite(value) || value < 0) throw new TypeError('gap must be nonnegative and finite');
    this.gapValue = value;
    if (this.owner) native.setGap(this.owner.handle, this[NODE], value);
    return this;
  }
  gap_px(value) { return this.gap(value); }
  gap_units(value) { return this.gap(value * 4); }
  label(value) {
    if (this.kind < 3) throw new Error('label applies to label or button');
    if (typeof value !== 'string') throw new TypeError('label must be a string');
    if (this.owner) native.setText(this.owner.handle, this[NODE], value);
    this.textValue = value;
    return this;
  }
  _button() { if (this.kind !== 4) throw new Error('button style applies only to button'); }
  _variant(value) { this._button(); this.variantValue = value; if (this.owner) native.setVariant(this.owner.handle, this[NODE], value); return this; }
  primary() { return this._variant(0); }
  secondary() { return this._variant(1); }
  outline() { return this._variant(2); }
  ghost() { return this._variant(3); }
  design_size(value) {
    if (this.kind === 4) return this.size(value);
    const names = designSizes;
    if (![30,42,44,52].includes(this.kind) || typeof value !== 'string' || !Object.hasOwn(names,value)) throw new TypeError('design_size requires Button, Avatar, Pagination, Stepper or Attachment and a supported size');
    if (this.owner && this.kind === 42 && !paginationOptions.supports(this.owner))
      throw new Error('Pagination V1 requires a complete, compatible bridge symbol group');
    if (this.owner) native.setDesignSize(this.owner.handle,this[NODE],names[value]);
    this.designSizeValue=names[value]; return this;
  }
  identity_colors(enabled=true,hue=null) {
    if (this.kind!==30 || typeof enabled!=='boolean' || (hue!==null && (!Number.isInteger(hue)||hue<0||hue>11))) throw new TypeError('identity_colors requires Avatar, bool, and optional hue 0..11');
    const value=[enabled?1:0,hue===null?0:1,hue??0];
    if(this.owner) native.setAvatarIdentity(this.owner.handle,this[NODE],...value);
    this.avatarIdentityValue=value; return this;
  }
  anonymous_icon(enabled=true,name='') {
    if(this.kind!==30 || typeof enabled!=='boolean' || typeof name!=='string' || name.includes('\0') || Buffer.byteLength(name,'utf8')>4096 || /[\uD800-\uDBFF](?![\uDC00-\uDFFF])|(?<![\uD800-\uDBFF])[\uDC00-\uDFFF]/u.test(name)) throw new TypeError('anonymous_icon requires Avatar, bool, and valid UTF-8 name up to 4096 bytes');
    if(this.owner) native.setAvatarPlaceholder(this.owner.handle,this[NODE],enabled?1:0,name);
    this.avatarPlaceholderValue=[enabled?1:0,name]; return this;
  }
  _size(value) { this._button(); this.sizeValue = value; if (this.owner) native.setSize(this.owner.handle, this[NODE], value); return this; }
  inherit() { return this._size(0); }
  xs() { return this._size(1); }
  sm() { return this._size(2); }
  small() { return this.sm(); }
  base() { return this._size(3); }
  md() { return this._size(4); }
  medium() { return this.md(); }
  lg() { return this._size(5); }
  large() { return this.lg(); }
  xl() { return this._size(6); }
  size(value) { const names = designSizes; if (!Object.hasOwn(names, value)) throw new TypeError("invalid button size"); return this._size(names[value]); }
  _round(value) { this._button(); this.roundingValue = value; if (this.owner) native.setRounding(this.owner.handle, this[NODE], value); return this; }
  rounded_theme() { return this._round(0); }
  rounded_none() { return this._round(1); }
  rounded_sm() { return this._round(2); }
  rounded_md() { return this._round(3); }
  rounded_px(value) {
    this._button(); positive(value, 'radius'); this.roundingValue = 4; this.radiusValue = value;
    if (this.owner) native.setCustomRounding(this.owner.handle, this[NODE], 4, value);
    return this;
  }
  disabled(value = true) {
    if (!disabledKinds.has(this.kind) && !this[ATTACHMENT_SLOT] && !this[NOTIFICATION_SLOT] &&
        !this.dialogSlot && !this.dialogConfig) throw new Error('component does not support disabled');
    if (typeof value !== 'boolean') throw new TypeError('disabled must be boolean');
    if (this.owner) native.setDisabled(this.owner.handle, this[NODE], value ? 1 : 0);
    this.disabledValue = value;
    return this;
  }
  checked(value = true) {
    if (!booleans.has(this.kind) || typeof value !== 'boolean') throw new TypeError('checked requires a boolean component and value');
    if(this.owner) native.setChecked(this.owner.handle,this[NODE],value ? 1 : 0);
    this.checkedValue=value;this.checkedSet=true; return this;
  }
  radio_paint(layer, paint) {
    const config = radioPaint(this, layer, paint);
    if (this.owner) {
      if (this.owner.supports_radio_paint()) native.setRadioPaint(this.owner.handle, this[NODE], layer, config);
      else if (config) throw new Error(radioPaintUnavailable);
    }
    if (config) (this.radioPaintValues ??= new Map()).set(layer, config);
    else this.radioPaintValues?.delete(layer);
    return this;
  }
  animate_selection(enabled = true) {
    if (this.kind !== 6 && this.kind !== 17) throw new TypeError('selection motion requires a Radio or RadioGroup');
    if (typeof enabled !== 'boolean') throw new TypeError('selection motion requires a boolean');
    if (this.owner) {
      if (this.owner.supports_radio_motion()) native.setRadioMotion(this.owner.handle, this[NODE], enabled);
      else if (enabled) throw new Error(radioMotionUnavailable);
    }
    this.radioMotionValue = enabled;
    return this;
  }
  focus_treatment(mode) {
    if (this.kind !== 4) throw new TypeError('focus_treatment requires Button');
    if (typeof mode !== 'string' || !Object.hasOwn(buttonFocusModes, mode))
      throw new TypeError('focus treatment must be legacy, variant or outer-ring');
    if (this.owner) {
      if (this.owner.supports_button_focus())
        native.setButtonFocus(this.owner.handle, this[NODE], buttonFocusModes[mode]);
      else if (mode !== 'legacy') throw new Error('Button focus requires cui_bridge_set_button_focus_v1');
    }
    this.buttonFocusValue = mode;
    return this;
  }
  button_paint(phase, paint) {
    if (this.kind !== 4) throw new TypeError('button_paint requires Button');
    if (!this.owner && this[NODE]) throw new Error('node is removed');
    if (this.owner?.closed) throw new Error('app is closed');
    const wire = buttonPaintWire(phase, paint, CornerRadii, BoxShadow);
    if (this.owner) {
      if (this.owner.supports_button_paint()) native.setButtonPaint(this.owner.handle, this[NODE], phase, wire);
      else if (wire) throw new Error(buttonPaintUnavailable);
    }
    if (wire) (this[BUTTON_PAINT] ??= new Map()).set(phase, wire);
    else if (this[BUTTON_PAINT]) {
      this[BUTTON_PAINT].delete(phase);
      if (!this[BUTTON_PAINT].size) delete this[BUTTON_PAINT];
    }
    return this;
  }
  tab_index(index) {
    if (this.kind !== 6 && this.kind !== 17) throw new TypeError('tab_index requires Radio or RadioGroup');
    if (index !== null && typeof index !== 'number') throw new TypeError('expected a tab index or null');
    if (index !== null && (!Number.isInteger(index) || index < -0x80000000 || index > 0x7fffffff))
      throw new RangeError('tab index must fit a signed 32-bit integer');
    if (this.owner) {
      if (this.owner.supports_radio_tab_index())
        native.setRadioTabIndex(this.owner.handle, this[NODE], index !== null, index ?? 0);
      else if (index !== null) throw new Error(radioTabIndexUnavailable);
    }
    this.radioTabIndexValue = index;
    return this;
  }
  decorate_content(enabled = true) {
    if (this.kind !== 20) throw new TypeError('decorate_content requires a RadioGroup Item');
    if (typeof enabled !== 'boolean') throw new TypeError('Radio decoration requires a boolean');
    if (this.owner) {
      if (this.owner.supports_radio_item_content())
        native.setRadioItemContent(this.owner.handle, this[NODE], enabled);
      else if (enabled) throw new Error(radioContentUnavailable);
    }
    this.radioContentValue = enabled;
    return this;
  }
  radio_tooltip(text, delayMs = 350) {
    if (this.kind !== 6 && this.kind !== 20)
      throw new TypeError('radio_tooltip requires Radio or a direct RadioGroup Item');
    if (text !== null && typeof text !== 'string') throw new TypeError('expected tooltip text or null');
    let config = null;
    if (text) {
      if (text.includes('\0') || Buffer.byteLength(text, 'utf8') > 256)
        throw new RangeError('Radio tooltip text must fit in 256 UTF-8 bytes without NUL');
      if (!Number.isInteger(delayMs) || delayMs < 0 || delayMs > 10000)
        throw new RangeError('Radio tooltip delay must be an integer from 0 to 10000');
      config = [text, delayMs];
    }
    if (this.owner) {
      if (this.owner.supports_radio_tooltip())
        native.setRadioTooltip(this.owner.handle, this[NODE], ...(config ?? ['', 0]));
      else if (config) throw new Error(radioTooltipUnavailable);
    }
    this.radioTooltipValue = config;
    return this;
  }
  is_checked() { if(!booleans.has(this.kind)) throw new Error('no checked state'); return this.owner ? native.getChecked(this.owner.handle,this[NODE]) : this.checkedValue; }
  value(value) {
    if(!numerics.has(this.kind) || !Number.isFinite(value) || value<this.rangeValue[0] || value>this.rangeValue[1]) throw new TypeError('invalid numeric value');
    if(this.owner) native.setValue(this.owner.handle,this[NODE],value); this.numericValue=value; return this;
  }
  current_value() { if(!numerics.has(this.kind)) throw new Error('no numeric state'); return this.owner ? native.getValue(this.owner.handle,this[NODE]) : this.numericValue; }
  range(minimum,maximum,step=1) {
    if(![9,14].includes(this.kind) || ![minimum,maximum,step].every(Number.isFinite) || minimum>=maximum || step<=0) throw new TypeError('invalid range');
    if(this.owner) native.setRange(this.owner.handle,this[NODE],minimum,maximum,step);
    this.rangeValue=[minimum,maximum,step]; this.numericValue=Math.max(minimum,Math.min(maximum,this.numericValue)); return this;
  }
  current_text() { if(!editable.has(this.kind)) throw new Error('no editable text'); return this.owner ? native.getText(this.owner.handle,this[NODE]) : this.textValue; }
  on_change(callback) { if((!disabledKinds.has(this.kind) && ![46,64,74,80].includes(this.kind) || [4,19,60].includes(this.kind)) || typeof callback!=='function') throw new TypeError('invalid change callback'); this.changeValue=callback; return this; }
  on_boolean_change(callback) {
    if (!booleanChangeKinds.has(this.kind))
      throw new TypeError('boolean change handler requires Checkbox, Switch or Toggle');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('boolean change handler requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireBooleanChangeCallbacks(app);
        app[BOOLEAN_DISPATCH] = true;
      }
    }
    this[BOOLEAN_CHANGE_CALLBACK] = callback;
    return this;
  }
  on_scalar_change(callback) {
    if (!scalarChangeKinds.has(this.kind))
      throw new TypeError('scalar change handler requires Slider, NumberInput, Rating or Pagination');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('scalar change handler requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireScalarChangeCallbacks(app);
        app[SCALAR_CHANGE_OWNERS].add(this);
      } else {
        app[SCALAR_CHANGE_OWNERS].delete(this);
      }
    } else if (this[NODE]) {
      throw new Error('node is removed');
    }
    this[SCALAR_CHANGE_CALLBACK] = callback;
    return this;
  }
  on_text_change(callback) {
    if (!textChangeKinds.has(this.kind))
      throw new TypeError('text change handler requires Input, Textarea, Editor or InputGroup');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('text change handler requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireTextChangeCallbacks(app);
        app[TEXT_CHANGE_OWNERS].add(this);
      } else {
        app[TEXT_CHANGE_OWNERS].delete(this);
      }
    } else if (this[NODE]) {
      throw new Error('node is removed');
    }
    this[TEXT_CHANGE_CALLBACK] = callback;
    return this;
  }
  on_selection_change(callback) {
    if (!selectionChangeKinds.has(this.kind))
      throw new TypeError('selection change handler requires RadioGroup, Tabs, Select, List or Stepper');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('selection change handler requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireSelectionChangeCallbacks(app);
        app[SELECTION_CHANGE_OWNERS].add(this);
      } else {
        app[SELECTION_CHANGE_OWNERS].delete(this);
      }
    } else if (this[NODE]) {
      throw new Error('node is removed');
    }
    this[SELECTION_CHANGE_CALLBACK] = callback;
    return this;
  }
  on_date_change(callback) {
    return this.#setPickerChangeCallback(callback, dateCategory, 'Calendar or DatePicker');
  }
  on_time_value_change(callback) {
    return this.#setPickerChangeCallback(callback, timeCategory, 'default TimeField');
  }
  on_color_change(callback) {
    return this.#setPickerChangeCallback(callback, colorCategory, 'ColorPicker');
  }
  #setPickerChangeCallback(callback, category, control) {
    if (pickerByKind.get(this.kind) !== category ||
        (category === timeCategory && this instanceof localizedTimes.exports.LocalizedTimeField))
      throw new TypeError(`picker change handler requires ${control}`);
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('picker change handler requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requirePickerCallback(app, category);
        app[TYPED_DISPATCH_CATEGORIES] |= category;
      }
    }
    this[PICKER_CHANGE_CALLBACK] = callback;
    return this;
  }
  on_combobox_change(callback) {
    if (this.kind !== 22) throw new TypeError('on_combobox_change requires ComboBox');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('on_combobox_change requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireComboBoxCallbacks(app);
        app[TYPED_DISPATCH_CATEGORIES] |= comboboxCategory;
      }
    }
    this[COMBOBOX_CHANGE_CALLBACK] = callback;
    return this;
  }
  on_menu_command(callback) {
    if (this.kind !== 41 && this.kind !== 23)
      throw new TypeError('on_menu_command requires Menu or DropdownButton');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('on_menu_command requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireMenuCommandCallbacks(app);
        app[TYPED_DISPATCH_CATEGORIES] |= menuCommandCategory;
      }
    }
    this[MENU_COMMAND_CALLBACK] = callback;
    return this;
  }
  on_attachment_action(callback) {
    if (this.kind !== 52) throw new TypeError('on_attachment_action requires Attachment');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('on_attachment_action requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireAttachmentActionCallbacks(app);
        app[TYPED_DISPATCH_CATEGORIES] |= attachmentActionCategory;
      }
    }
    this[ATTACHMENT_ACTION_CALLBACK] = callback;
    return this;
  }
  on_disclosure_change(callback) {
    if (this.kind !== accordionKind && this.kind !== collapsibleKind)
      throw new TypeError('on_disclosure_change requires Accordion or Collapsible');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('on_disclosure_change requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireDisclosureChangeCallbacks(app);
        app[TYPED_DISPATCH_CATEGORIES] |= disclosureCategory;
      }
    }
    this[DISCLOSURE_CHANGE_CALLBACK] = callback;
    return this;
  }
  on_command_change(callback) {
    return this.#setCommandCallback(COMMAND_CHANGE_CALLBACK, callback);
  }
  on_command_activate(callback) {
    return this.#setCommandCallback(COMMAND_ACTIVATE_CALLBACK, callback);
  }
  #setCommandCallback(slot, callback) {
    if (this.kind !== 73) throw new TypeError('Command callbacks require Command');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('Command callbacks require a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireCommandCallbacks(app);
        app[TYPED_DISPATCH_CATEGORIES] |= commandCategory;
      }
    }
    this[slot] = callback;
    return this;
  }
  on_tree_change(callback) {
    return this.#setTreeCallback(TREE_CHANGE_CALLBACK, callback);
  }
  on_tree_activate(callback) {
    return this.#setTreeCallback(TREE_ACTIVATE_CALLBACK, callback);
  }
  #setTreeCallback(slot, callback) {
    if (this.kind !== 54) throw new TypeError('Tree callbacks require Tree');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('Tree callbacks require a callback or null');
    const app = this.owner;
    const activate = slot === TREE_ACTIVATE_CALLBACK;
    const enableCapture = activate && callback !== null && !this.treeRowActivationValue;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (callback) {
        requireTreeCallback(app, activate);
        if (enableCapture) native.setTreeRowActivation(app.handle, this[NODE], true);
        app[TYPED_DISPATCH_CATEGORIES] |= activate ? treeActivationCategory : treeChangeCategory;
      }
    }
    if (enableCapture) this.treeRowActivationValue = true;
    this[slot] = callback;
    return this;
  }
  detail(text) {
    if ((this.kind !== 13 && !detailKinds.has(this.kind)) || typeof text !== 'string')
      throw new TypeError('detail requires text and a widget that supports it');
    if (this.kind === 13 && (text.includes('\0') || Buffer.byteLength(text) > 4096))
      throw new RangeError('Textarea placeholder must fit 4096 UTF-8 bytes with no NUL');
    if (this.owner) {
      this.owner._alive();
      if (this.kind !== 13 || text || this.detailValue) {
        if (this.kind === 13 && !this.owner.supports_textarea_layout())
          throw new Error(textareaLayoutUnavailable);
        native.setDetail(this.owner.handle, this[NODE], text);
      }
    }
    this.detailValue = text;
    return this;
  }
  input_layout(options = null) {
    if (this.kind !== 12) throw new TypeError('input_layout requires Input');
    let layout = null;
    if (options !== null) {
      if (typeof options !== 'object' || (Object.getPrototypeOf(options) !== Object.prototype &&
          Object.getPrototypeOf(options) !== null))
        throw new TypeError('expected an Input layout object or null');
      for (const name of Object.keys(options))
        if (!inputOptionNames.has(name)) throw new TypeError(`unknown Input option ${name}`);
      const {width = 0, height = 0, design_size = 'inherit', readonly = false,
        text_align = 'start'} = options;
      if (!Number.isFinite(width) || !(width === -1 || (width >= 0 && width <= 4096)) ||
          (width && !Math.fround(width)))
        throw new RangeError('width must be -1 or in [0, 4096] and fit a bridge float');
      if (!Number.isFinite(height) || height < 0 || height > 4096 ||
          (height && !Math.fround(height)))
        throw new RangeError('height must be in [0, 4096] and fit a bridge float');
      if (typeof design_size !== 'string' || !Object.hasOwn(designSizes, design_size))
        throw new TypeError('invalid Input design size');
      if (typeof text_align !== 'string' || !Object.hasOwn(inputAlign, text_align))
        throw new TypeError('text_align must be start, center or end');
      if (typeof readonly !== 'boolean') throw new TypeError('readonly must be boolean');
      const size = designSizes[design_size], align = inputAlign[text_align];
      if (width || height || size || readonly || align)
        layout = [width, height, size, Number(readonly), align];
    }
    if (this.owner) {
      this.owner._alive();
      if (layout || this[INPUT_LAYOUT]) {
        if (!this.owner.supports_input_layout()) throw new Error(inputLayoutUnavailable);
        native.inputLayout(this.owner.handle, layout ? 1 : 2, this[NODE], ...(layout ?? []));
      }
    }
    this[INPUT_LAYOUT] = layout;
    return this;
  }
  placeholder(text) {
    if (this.kind !== 12 || typeof text !== 'string')
      throw new TypeError('placeholder requires Input and a string');
    if (text.includes('\0') || Buffer.byteLength(text) > 4096)
      throw new RangeError('Input placeholder must fit 4096 UTF-8 bytes with no NUL');
    if (this.owner) {
      this.owner._alive();
      if (text || this[INPUT_PLACEHOLDER]) {
        if (!this.owner.supports_input_layout()) throw new Error(inputLayoutUnavailable);
        native.inputLayout(this.owner.handle, 3, this[NODE], text);
      }
    }
    this[INPUT_PLACEHOLDER] = text;
    return this;
  }
  suppress_edit_keys(chords = []) {
    if (!editShortcutKinds.has(this.kind))
      throw new TypeError('suppress_edit_keys requires Input, Textarea, Editor, Input Group or NumberInput');
    if (!Array.isArray(chords)) throw new TypeError('expected an array of editing key chords');
    const count = chords.length;
    if (count > 32) throw new RangeError('at most 32 editing key chords are supported');
    const codes = [];
    for (let i = 0; i < count; i++) {
      const pair = chords[i];
      if (!Array.isArray(pair) || pair.length !== 2) throw new TypeError('expected [key, modifiers] pairs');
      const [key, modifiers] = pair;
      if (typeof key !== 'string' || !Object.hasOwn(bridgeKeys, key) || bridgeKeys[key] < bridgeKeys.left)
        throw new TypeError('expected an editing key');
      if (!Number.isInteger(modifiers) || modifiers < 0 || modifiers > 15)
        throw new RangeError('modifiers must contain only the four supported bits');
      if (key.length === 1 && !(modifiers & (2 | 8)))
        throw new RangeError('editing letter chords require Ctrl or Meta');
      codes.push([bridgeKeys[key], modifiers]);
    }
    if (this.owner) {
      this.owner._alive();
      if (codes.length || this[SUPPRESSED_EDIT_KEYS]?.length) {
        if (!this.owner.supports_edit_shortcuts()) throw new Error(editShortcutsUnavailable);
        native.setSuppressedEditKeys(this.owner.handle, this[NODE], codes);
      }
    }
    this[SUPPRESSED_EDIT_KEYS] = codes;
    return this;
  }
  capture_submit(enabled = true) {
    if (this.kind !== 12 && this.kind !== 61)
      throw new TypeError('capture_submit requires Input or InputGroup');
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be boolean');
    if (this.owner && (enabled || this[CAPTURE_SUBMIT])) {
      if (!this.owner.supports_input_submit()) throw new Error(inputSubmitUnavailable);
      native.setInputSubmit(this.owner.handle, this[NODE], enabled);
      if (enabled) this.owner.inputSubmitEvents = true;
    }
    this[CAPTURE_SUBMIT] = enabled;
    return this;
  }
  on_submit(callback) {
    if (typeof callback !== 'function') throw new TypeError('on_submit requires a function');
    this.capture_submit();
    this[SUBMIT_CALLBACK] = callback;
    return this;
  }
  textarea_layout(options = null) {
    if (this.kind !== 13) throw new TypeError('textarea_layout requires Textarea');
    let layout = null;
    if (options !== null) {
      if (typeof options !== 'object' || (Object.getPrototypeOf(options) !== Object.prototype &&
          Object.getPrototypeOf(options) !== null))
        throw new TypeError('expected a Textarea layout object or null');
      for (const name of Object.keys(options))
        if (!textareaOptionNames.has(name)) throw new TypeError(`unknown Textarea option ${name}`);
      const { width = 0, height = 0 } = options;
      if (!Number.isFinite(width) || !(width === -1 || (width >= 0 && width <= 4096)) ||
          (width && !Math.fround(width)))
        throw new RangeError('width must be -1 or in [0, 4096] and fit a bridge float');
      if (!Number.isFinite(height) || height < 0 || height > 4096 ||
          (height && !Math.fround(height)))
        throw new RangeError('height must be in [0, 4096] and fit a bridge float');
      const rowCounts = textareaRowNames.map(name => {
        const { [name]: value = 0 } = options;
        if (!Number.isInteger(value) || value < 0 || value > 512)
          throw new RangeError(`${name} must be an integer in [0, 512]`);
        return value;
      });
      const [, minRows, maxRows] = rowCounts;
      if (maxRows && maxRows < minRows)
        throw new RangeError('max_rows must be at least min_rows when specified');
      let flags = 0;
      for (const [bit, name] of textareaFlagNames.entries()) {
        const { [name]: value = false } = options;
        if (typeof value !== 'boolean') throw new TypeError(`${name} must be boolean`);
        if (value) flags |= 1 << bit;
      }
      if (width || height || rowCounts.some(Boolean) || flags)
        layout = [width, height, ...rowCounts, flags];
    }
    if (this.owner) {
      this.owner._alive();
      if (layout || this[TEXTAREA_LAYOUT]) {
        if (!this.owner.supports_textarea_layout()) throw new Error(textareaLayoutUnavailable);
        native.textareaLayout(this.owner.handle, layout ? 1 : 2, this[NODE], ...(layout ?? []));
      }
    }
    this[TEXTAREA_LAYOUT] = layout;
    return this;
  }
  set_card_style(style) {
    if (this.kind !== 62) throw new TypeError('set_card_style requires Notification');
    const wire = notificationCardStyleWire(style);
    if (this.owner) {
      this.owner._alive();
      if (wire || this.notificationCardStyleWire) {
        if (!this.owner.supports_notification_card_style())
          throw new Error(notificationCardStyleUnavailable);
        native.setNotificationCardStyle(this.owner.handle, this[NODE], wire);
      }
    }
    this.notificationCardStyleWire = wire;
    return this;
  }
  set_close_style(style) {
    if (this.kind !== 62) throw new TypeError('set_close_style requires Notification');
    const wire = notificationCloseStyleWire(style);
    if (this.owner) {
      this.owner._alive();
      if (wire || this.notificationCloseStyleWire) {
        if (!this.owner.supports_notification_close_style())
          throw new Error(notificationCloseStyleUnavailable);
        native.setNotificationCloseStyle(this.owner.handle, this[NODE], wire);
      }
    }
    this.notificationCloseStyleWire = wire;
    return this;
  }
  auto_hide(enabled=true) {
    if (this.kind !== 62 || typeof enabled !== 'boolean') throw new TypeError('auto_hide requires Notification and boolean');
    if (this.owner) {
      if (!this.owner.supports_notification_auto_hide()) throw new Error('Notification auto-hide unavailable');
      native.setNotificationAutoHide(this.owner.handle, this[NODE], enabled);
    }
    this.notificationAutoHideValue = enabled;
    return this;
  }
  row_activation(enabled = true) {
    if (this.kind !== 54 || typeof enabled !== 'boolean')
      throw new TypeError('row_activation requires Tree and boolean');
    if (this.owner) {
      if (this.owner.supports_tree_row_activation())
        native.setTreeRowActivation(this.owner.handle, this[NODE], enabled);
      else if (enabled)
        throw new Error('Tree row activation unavailable');
    }
    this.treeRowActivationValue = enabled;
    return this;
  }
  open(value=true) {if(!([15,20,58,63,75].includes(this.kind)||surfaces.has(this.kind))||typeof value!=='boolean')throw new TypeError('invalid open state');if(this.owner)native.setOpen(this.owner.handle,this[NODE],value?1:0);this.openValue=value;this.openSet=true;return this;}
  select(item) {if(!selectedKinds.has(this.kind)||!this.childrenValue.includes(item))throw new TypeError('selection must belong to group');if(this.owner)native.setSelected(this.owner.handle,this[NODE],item[NODE]);this.selectedValue=item;return this;}
  selected() {if(!selectedKinds.has(this.kind)&&this.kind!==73)throw new Error('component has no selection');return this.owner ? this.owner.nodes.get(keyFor(native.getSelected(this.owner.handle,this[NODE]))) : this.selectedValue;}
  anchor(node) {if(![27,28,29].includes(this.kind)||!(node instanceof Node))throw new TypeError('invalid anchor');if(this.owner){if(node.owner!==this.owner)throw new Error('foreign anchor');native.setAnchor(this.owner.handle,this[NODE],node[NODE]);}this.anchorValue=node;return this;}
  is_open() {if(![15,20,24,25,26,27,28,29,58,62,63,75].includes(this.kind))throw new Error('component has no open state');if(!this.owner)return this.openValue;return native.getOpen(this.owner.handle,this[NODE]);}
  on_close(callback) {if(!surfaces.has(this.kind)||typeof callback!=='function')throw new TypeError('invalid close callback');this.closeValue=callback;return this;}
  carousel_axis(axis) {
    if (this.kind !== 65) throw new TypeError('carousel_axis requires a Carousel');
    if (!['horizontal', 'vertical'].includes(axis)) throw new TypeError('axis must be horizontal or vertical');
    if (this.owner) {
      this.owner._alive();
      if (axis === 'vertical' || this.carouselAxisValue === 'vertical') {
        if (!this.owner.supports_carousel_axis()) throw new Error('Carousel axis unavailable');
        native.setCarouselAxis(this.owner.handle, this[NODE], axis === 'vertical' ? 1 : 0);
      }
    }
    this.carouselAxisValue = axis;
    return this;
  }
  carousel_control_sizes({arrows = 'inherit', pagination = 'inherit'} = {}) {
    if (this.kind !== 65) throw new TypeError('carousel_control_sizes requires a Carousel');
    if (typeof arrows !== 'string' || !Object.hasOwn(designSizes, arrows) ||
        typeof pagination !== 'string' || !Object.hasOwn(designSizes, pagination))
      throw new TypeError('invalid Carousel control size');
    const sizes = [designSizes[arrows], designSizes[pagination]];
    if (this.owner) {
      this.owner._alive();
      if (sizes.some((size, i) => size !== this.carouselControlSizesValue[i])) {
        if (!this.owner.supports_carousel_control_sizes()) throw new Error('Carousel control sizes unavailable');
        native.setCarouselControlSizes(this.owner.handle, this[NODE], ...sizes);
      }
    }
    this.carouselControlSizesValue = sizes;
    return this;
  }
  carousel_controls({arrows = true, pagination = true} = {}) {
    if (this.kind !== 65) throw new TypeError('carousel_controls requires a Carousel');
    if (typeof arrows !== 'boolean' || typeof pagination !== 'boolean')
      throw new TypeError('arrows and pagination must be booleans');
    const mask = Number(arrows) | (Number(pagination) << 1);
    if (this.owner) {
      this.owner._alive();
      if (mask !== this.carouselControlsValue) {
        if (!this.owner.supports_carousel_controls()) throw new Error('Carousel controls unavailable');
        native.setCarouselControls(this.owner.handle, this[NODE], mask);
      }
    }
    this.carouselControlsValue = mask;
    return this;
  }
  carousel_looping(enabled = true) {
    if (this.kind !== 65) throw new TypeError('carousel_looping requires a Carousel');
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be a boolean');
    if (this.owner) {
      this.owner._alive();
      if (enabled !== this.carouselLoopingValue) {
        if (!this.owner.supports_carousel_looping()) throw new Error('Carousel looping unavailable');
        native.setCarouselLooping(this.owner.handle, this[NODE], enabled);
      }
    }
    this.carouselLoopingValue = enabled;
    return this;
  }
  _carousel_navigation(operation, next) {
    if (this.kind !== 65) throw new TypeError('Carousel navigation requires a Carousel');
    if (typeof next !== 'boolean') throw new TypeError('next must be a boolean');
    if (!this.owner) throw new Error('Carousel navigation requires a mounted node');
    this.owner._alive();
    if (!this.owner.supports_carousel_navigation()) throw new Error('Carousel navigation unavailable');
    return this.owner.nodes.get(keyFor(native[operation](this.owner.handle, this[NODE], next)));
  }
  carousel_adjacent(next = true) { return this._carousel_navigation('carouselAdjacent', next); }
  carousel_step(next = true) { return this._carousel_navigation('carouselStep', next); }
  carousel_fit(enabled = true) {
    if (this.kind !== 20) throw new TypeError('carousel_fit requires an Item');
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be a boolean');
    if (this.owner) {
      this.owner._alive();
      if (this.owner.supports_carousel_fit()) native.setCarouselFit(this.owner.handle, this[NODE], enabled);
      else if (enabled) throw new Error('Carousel fit unavailable');
    }
    this.carouselFitValue = enabled;
    if (enabled) this.carouselBasisValue = 0;
    return this;
  }
  carousel_basis(fraction) {
    if (this.kind !== 20) throw new TypeError('carousel_basis requires an Item');
    if (!Number.isFinite(fraction) || fraction < 0 || fraction > 1)
      throw new TypeError('fraction must be finite and in [0, 1]');
    if (this.owner) {
      this.owner._alive();
      if (fraction || this.carouselBasisValue || this.carouselFitValue) {
        if (!this.owner.supports_carousel_basis()) throw new Error('Carousel basis unavailable');
        native.setCarouselBasis(this.owner.handle, this[NODE], fraction);
      }
    }
    this.carouselFitValue = false;
    this.carouselBasisValue = fraction;
    return this;
  }
  visual_size(width,height) {if(!visualKinds.has(this.kind)||![width,height].every(x=>Number.isFinite(x)&&x>=0&&x<=4096))throw new TypeError('invalid visual size');if(this.owner)native.setVisualSize(this.owner.handle,this[NODE],width,height);this.visualValue=[width,height];return this;}
  total(value) {if(![42,43,59].includes(this.kind)||!Number.isInteger(value)||value<1||value>(this.kind===43?10:this.kind===59?256:1000000))throw new TypeError('invalid total');if(this.owner)native.setTotal(this.owner.handle,this[NODE],value);this.totalValue=value;if(this.kind===59)return this;this.rangeValue=[this.kind===42?1:0,value,1];this.numericValue=Math.min(this.numericValue,value);return this;}
  step_status(value) {if(this.kind!==20||!Number.isInteger(value)||value<0||value>63)throw new TypeError('invalid step status/depth');if(this.owner)native.setStepStatus(this.owner.handle,this[NODE],value);this.statusValue=value;return this;}
  numeric_part_bounds(part) {if(!this.owner||!Number.isInteger(part))throw new TypeError('invalid numeric part');return native.numericBounds(this.owner.handle,this[NODE],part);}
  scroll_extent(width,height) {if(this.kind!==46||![width,height].every(x=>Number.isFinite(x)&&x>=0&&x<=32768))throw new TypeError('invalid scroll extent');if(this.owner)native.setScrollExtent(this.owner.handle,this[NODE],width,height);this.extentValue=[width,height];return this;}
  scroll_offset() {if(![46,64,74,80].includes(this.kind))throw new Error('component has no scroll offset');return this.owner?native.getValue(this.owner.handle,this[NODE]):0;}
  attachment_status(value) {
    const names=attachmentStatuses;
    if(this.kind!==52 || !Object.hasOwn(names,value))throw new TypeError('invalid attachment status');
    if(this.owner)native.setAttachmentStatus(this.owner.handle,this[NODE],names[value]);
    this.attachmentValue=names[value];return this;
  }
  stepper_visual(enabled=true,vertical=false,density='md') {
    const densities={md:0,xs:1,sm:2,lg:3};
    if(this.kind!==44 || typeof enabled!=='boolean' || typeof vertical!=='boolean' || !Object.hasOwn(densities,density))throw new TypeError('stepper_visual requires Stepper, bools and md/xs/sm/lg density');
    const value=[+enabled,+vertical,densities[density]];
    if(this.owner)native.setStepperVisual(this.owner.handle,this[NODE],...value);
    this.stepperVisualValue=value;this.stepperWrappedFillValue=null;this.stepperCenteredFillValue=null;this.stepperFillValue=null;return this;
  }
  stepper_fill(vertical=false,density='md',width=0,height=0) {
    const densities={md:0,xs:1,sm:2,lg:3};
    if(this.kind!==44 || typeof vertical!=='boolean' || typeof density!=='string' || !Object.hasOwn(densities,density) ||
       ![width,height].every(x=>Number.isFinite(x)&&x>=0&&x<=4096))
      throw new TypeError('stepper_fill requires Stepper, bool, md/xs/sm/lg and finite dimensions in [0,4096]');
    const value=[+vertical,densities[density],width,height];
    if(this.owner){
      if(!this.owner.supports_stepper_fill())throw new Error(stepperFillUnavailable);
      native.setStepperFill(this.owner.handle,this[NODE],...value);
    }
    this.stepperWrappedFillValue=null;this.stepperCenteredFillValue=null;this.stepperFillValue=value;this.stepperVisualValue=null;return this;
  }
  stepper_wrapped_fill(vertical=false,density='md',width=0,height=0) {
    const densities={md:0,xs:1,sm:2,lg:3};
    if(this.kind!==44 || typeof vertical!=='boolean' || typeof density!=='string' || !Object.hasOwn(densities,density) ||
       ![width,height].every(x=>Number.isFinite(x)&&x>=0&&x<=4096))
      throw new TypeError('stepper_wrapped_fill requires Stepper, bool, md/xs/sm/lg and finite dimensions in [0,4096]');
    const value=[+vertical,densities[density],width,height];
    if(this.owner){
      if(!this.owner.supports_stepper_wrapped_fill())throw new Error(stepperWrappedFillUnavailable);
      native.setStepperWrappedFill(this.owner.handle,this[NODE],...value);
    }
    this.stepperCenteredFillValue=null;this.stepperWrappedFillValue=value;this.stepperFillValue=null;this.stepperVisualValue=null;return this;
  }
  stepper_centered_fill(vertical=false,density='md',width=0,height=0) {
    const densities={md:0,xs:1,sm:2,lg:3};
    if(this.kind!==44 || typeof vertical!=='boolean' || typeof density!=='string' || !Object.hasOwn(densities,density) ||
       ![width,height].every(x=>Number.isFinite(x)&&x>=0&&x<=4096))
      throw new TypeError('stepper_centered_fill requires Stepper, bool, md/xs/sm/lg and finite dimensions in [0,4096]');
    const value=[+vertical,densities[density],width,height];
    if(this.owner){
      if(!this.owner.supports_stepper_centered_fill())throw new Error(stepperCenteredFillUnavailable);
      native.setStepperCenteredFill(this.owner.handle,this[NODE],...value);
    }
    this.stepperWrappedFillValue=null;this.stepperCenteredFillValue=value;this.stepperFillValue=null;this.stepperVisualValue=null;return this;
  }
  image_rgba(pixels,width,height,stride=width*4) {
    if(![53,20].includes(this.kind) || !(pixels instanceof Uint8Array) || ![width,height].every(x=>Number.isInteger(x)&&x>0&&x<=2048) ||
       !Number.isInteger(stride) || stride<width*4 || stride*height>16777216 || pixels.byteLength!==stride*height)
       throw new TypeError('invalid RGBA byte buffer/dimensions/stride');
    const copy=Uint8Array.from(pixels);
    if(this.owner)native.setImage(this.owner.handle,this[NODE],copy,width,height,stride);
    this.imageValue=[copy,width,height,stride];return this;
  }
  time_value(hour,minute,second=0) {
    if(this.kind!==55 || ![hour,minute,second].every(Number.isInteger) || hour<0 || hour>23 || minute<0 || minute>59 || second<0 || second>59)
      throw new TypeError('invalid time');
    if(this.owner)native.setTime(this.owner.handle,this[NODE],hour,minute,second);
    this.timeValue=[hour,minute,second];return this;
  }
  current_time() {if(this.kind!==55)throw new Error('component has no time');return this.owner?native.getTime(this.owner.handle,this[NODE]):this.timeValue.slice();}
  date_value(year,month,day) {
    validateDate(year,month,day);
    if(![57,58].includes(this.kind))throw new Error('component has no date');
    if(this.owner)native.setDate(this.owner.handle,this[NODE],year,month,day);
    this.dateValue=[year,month,day];return this;
  }
  current_date() {if(![57,58].includes(this.kind))throw new Error('component has no date');return this.owner?native.getDate(this.owner.handle,this[NODE]):this.dateValue.slice();}
  color_rgba(value) {if(this.kind!==56 || !Number.isInteger(value) || value<0 || value>0xffffffff)throw new TypeError('invalid packed RGBA');if(this.owner)native.setColor(this.owner.handle,this[NODE],value);this.colorValue=value;return this;}
  current_color() {if(this.kind!==56)throw new Error('component has no color');return this.owner?native.getColor(this.owner.handle,this[NODE]):this.colorValue;}
  color_part_bounds(part) {if(!this.owner || this.kind!==56 || ![1,2,3].includes(part))throw new TypeError('invalid color part');return native.colorBounds(this.owner.handle,this[NODE],part);}
  calendar_day_bounds(year,month,day) {validateDate(year,month,day);if(!this.owner || this.kind!==57)throw new Error('calendar must be mounted');return native.dayBounds(this.owner.handle,this[NODE],year,month,day);}
  _settings_child(child) {
    if(this.kind!==80 || !this.owner || !(child instanceof Node) || child.owner!==this.owner)
      throw new TypeError('mounted same-app Settings child required');
  }
  settings_query(query) {
    if(this.kind!==80 || !this.owner) throw new TypeError('mounted Settings required');
    if(typeof query!=='string' || query.includes('\0') || Buffer.byteLength(query)>256)
      throw new TypeError('query must contain at most 256 UTF-8 bytes without NUL');
    native.querySettings(this.owner.handle,this[NODE],query); return this;
  }
  settings_page() {
    if(this.kind!==80 || !this.owner) throw new TypeError('mounted Settings required');
    return this.owner.nodes.get(keyFor(native.pageSettings(this.owner.handle,this[NODE])));
  }
  settings_select(page) {this._settings_child(page); native.selectSettings(this.owner.handle,this[NODE],page[NODE]); return this;}
  settings_reset(page) {this._settings_child(page); native.resetSettings(this.owner.handle,this[NODE],page[NODE]); return this;}
  settings_field_bounds(field) {this._settings_child(field); return native.boundsSettings(this.owner.handle,this[NODE],field[NODE]);}
  _dock_panel(panel) {if(this.kind!==79||!this.owner||!(panel instanceof Node)||panel.owner!==this.owner||!this.childrenValue.includes(panel))throw new TypeError('mounted same-app Dock panel required');}
  dock_activate(panel) {this._dock_panel(panel);native.activateDock(this.owner.handle,this[NODE],panel[NODE]);return this;}
  dock_move_split(panel,reference,axis='horizontal',ratio=.5,before=false) {this._dock_panel(panel);this._dock_panel(reference);const axes={horizontal:0,vertical:1};if(!Object.hasOwn(axes,axis)||!Number.isFinite(ratio)||ratio<=0||ratio>=1||typeof before!=='boolean')throw new TypeError('invalid dock split');native.moveDock(this.owner.handle,this[NODE],panel[NODE],reference[NODE],axes[axis],ratio,before?1:0);return this;}
  dock_active() {if(this.kind!==79||!this.owner)throw new TypeError('mounted Dock required');return this.owner.nodes.get(keyFor(native.activeDock(this.owner.handle,this[NODE])));}
  dock_panel_bounds(panel) {this._dock_panel(panel);return native.boundsDock(this.owner.handle,this[NODE],panel[NODE]);}
  dock_serialize() {if(this.kind!==79||!this.owner)throw new TypeError('mounted Dock required');return native.serializeDock(this.owner.handle,this[NODE]);}
  question(required=false,multiple=false) {if(this.kind!==20||typeof required!=='boolean'||typeof multiple!=='boolean')throw new TypeError('question requires Item and bool flags');if(this.owner)native.questionConfig(this.owner.handle,this[NODE],required?1:0,multiple?1:0);this.questionFlags=[required,multiple];return this;}
  questionnaire_state() {if(this.kind!==78||!this.owner)throw new TypeError('mounted Questionnaire required');const state=native.questionState(this.owner.handle,this[NODE]);return {current:this.owner.nodes.get(keyFor(state)),complete:state.complete};}
  choice_selected() {if(this.kind!==20||!this.owner)throw new TypeError('mounted Questionnaire choice required');return native.choiceSelected(this.owner.handle,this[NODE]);}
  questionnaire_next() {if(this.kind!==78||!this.owner)throw new TypeError('mounted Questionnaire required');native.nextQuestion(this.owner.handle,this[NODE]);return this;}
  questionnaire_submit() {if(this.kind!==78||!this.owner)throw new TypeError("mounted Questionnaire required");native.submitQuestion(this.owner.handle,this[NODE]);return this;}
  questionnaire_previous() {if(this.kind!==78||!this.owner)throw new TypeError('mounted Questionnaire required');native.previousQuestion(this.owner.handle,this[NODE]);return this;}
  speech_start() {if(this.kind!==77||!this.owner)throw new TypeError('mounted Speech required');native.startSpeech(this.owner.handle,this[NODE]);return this;}
  speech_finish() {if(this.kind!==77||!this.owner)throw new TypeError('mounted Speech required');native.finishSpeech(this.owner.handle,this[NODE]);return this;}
  speech_report(text,final=false) {if(this.kind!==77||!this.owner||typeof text!=='string'||typeof final!=='boolean')throw new TypeError('mounted Speech and bool final required');native.reportSpeech(this.owner.handle,this[NODE],text,final?1:0);return this;}
  speech_transcript() {if(this.kind!==77||!this.owner)throw new TypeError('mounted Speech required');return native.getSpeech(this.owner.handle,this[NODE]);}
  speech_active() {if(this.kind!==77||!this.owner)throw new TypeError('mounted Speech required');return native.getChecked(this.owner.handle,this[NODE]);}
  padding(value) {if(this.kind!==76||!Number.isFinite(value)||value<0||value>256)throw new TypeError('root padding requires 0..256 pixels');if(this.owner)native.setRootPadding(this.owner.handle,this[NODE],value);this.rootPaddingValue=value;return this;}
  chart_data(data) {
    if(this.kind!==69 || !Array.isArray(data) || data.length>64 || data.some(p=>!Array.isArray(p)||p.length!==2||typeof p[0]!=='string'||p[0].includes('\0')||Buffer.byteLength(p[0])>128||!Number.isFinite(p[1])||Math.abs(p[1])>1e9||(this.chartKindValue===3&&p[1]<0)))throw new TypeError('invalid chart data');
    const copied=data.map(p=>[...p]);if(this.owner)native.setChart(this.owner.handle,this[NODE],copied);this.chartDataValue=copied;return this;
  }
  chart_kind(value) {const names={line:0,area:1,bar:2,pie:3};if(this.kind!==69 || !Object.hasOwn(names,value) || (value==='pie'&&this.chartDataValue.some(p=>p[1]<0)))throw new TypeError('invalid chart kind');if(this.owner)native.setChartKind(this.owner.handle,this[NODE],names[value]);this.chartKindValue=names[value];return this;}
  current_datum(index) {if(this.kind!==69 || !Number.isInteger(index)||index<0||index>=64)throw new TypeError('invalid datum index');if(this.owner)return native.getChart(this.owner.handle,this[NODE],index);if(!this.chartDataValue[index])throw new RangeError('missing datum');return [...this.chartDataValue[index]];}
  plot_points(points) {if(this.kind!==72 || !Array.isArray(points)||points.length>256||points.some(p=>!Array.isArray(p)||p.length!==2||p.some(v=>!Number.isFinite(v)||Math.abs(v)>16384)))throw new TypeError('invalid plot points');const copied=points.map(p=>[...p]);if(this.owner)native.setPlot(this.owner.handle,this[NODE],copied);this.plotPointsValue=copied;return this;}
  current_point(index) {if(this.kind!==72 || !Number.isInteger(index)||index<0||index>=256)throw new TypeError('invalid point index');if(this.owner)return native.getPlot(this.owner.handle,this[NODE],index);if(!this.plotPointsValue[index])throw new RangeError('missing point');return [...this.plotPointsValue[index]];}
  table_data(headers, rows, rowKeys, options) {
    if (this.kind !== 71 || !Array.isArray(headers) || !Array.isArray(rows))
      throw new TypeError('invalid table matrix');
    let rowCapacity;
    if (options !== undefined) {
      if (!options || typeof options !== 'object' || Array.isArray(options))
        throw new TypeError('DataTable capacity requires an options object');
      ({rowCapacity} = options);
      if (!Number.isInteger(rowCapacity) || rowCapacity < 1 || rowCapacity > maxTableRows)
        throw new RangeError(`rowCapacity must be an integer in 1..${maxTableRows}`);
      if (rowKeys === undefined) throw new TypeError('rowCapacity requires rowKeys');
      if (this.owner) requireDataTableCapacity(this.owner, rowCapacity);
    }
    const columnCount = headers.length, rowCount = rows.length;
    if (!Number.isInteger(columnCount) || columnCount < 1 || columnCount > 16 ||
        !Number.isInteger(rowCount) || rowCount < 0 || rowCount > (rowCapacity ?? legacyTableRows))
      throw new TypeError('invalid table matrix');
    const text = value => typeof value === 'string' && !value.includes('\0') &&
      Buffer.byteLength(value) <= 128;
    const copiedHeaders = Array.from({length: columnCount}, (_, index) => headers[index]);
    if (!copiedHeaders.every(text)) throw new TypeError('invalid table matrix');
    const copiedRows = Array.from({length: rowCount}, (_, index) => {
      const row = rows[index];
      if (!Array.isArray(row) || row.length !== copiedHeaders.length)
        throw new TypeError('invalid table matrix');
      const cells = Array.from({length: copiedHeaders.length}, (_, column) => row[column]);
      if (!cells.every(text)) throw new TypeError('invalid table matrix');
      return cells;
    });
    let keys;
    if (rowKeys !== undefined) {
      if (!Array.isArray(rowKeys) || rowKeys.length !== copiedRows.length)
        throw new TypeError('rowKeys must contain one distinct nonzero uint32 per row');
      keys = Array.from({length: copiedRows.length}, (_, index) => rowKeys[index]);
      if (keys.some(key => !Number.isInteger(key) || key < 1 || key > 0xffffffff) ||
          new Set(keys).size !== keys.length)
        throw new TypeError('rowKeys must contain one distinct nonzero uint32 per row');
    }
    const copied = [copiedHeaders, copiedRows, keys, rowCapacity];
    if (this.owner) applyTableData(this, copied);
    if (keys === undefined || this.matrixValue?.[0].length !== columnCount) {
      this[DATA_TABLE_COLUMNS] = null;
      this[DATA_TABLE_PINNED_COLUMN_COUNT] = 0;
      this[INITIAL_DATA_TABLE_SELECTION] = emptyTableSelection;
    } else if (this[INITIAL_DATA_TABLE_SELECTION]?.length) {
      const rowKeys = new Set(keys);
      this[INITIAL_DATA_TABLE_SELECTION] = Object.freeze(this[INITIAL_DATA_TABLE_SELECTION]
        .filter(pair => !pair.rowKey || rowKeys.has(pair.rowKey)));
    }
    this.matrixValue = copied;
    return this;
  }
  capture_data_table_interactions(enabled = true) {
    if (this.kind !== 71) throw new TypeError('capture_data_table_interactions requires DataTable');
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be boolean');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (enabled !== Boolean(this[CAPTURE_DATA_TABLE_INTERACTIONS])) {
        if (!app.supports_data_table_interactions()) throw new Error(dataTableInteractionUnavailable);
        native.setDataTableInteractions(app.handle, this[NODE], enabled);
        if (enabled && this[DATA_TABLE_INTERACTION_CALLBACK])
          app[TYPED_DISPATCH_CATEGORIES] |= dataTableInteractionCategory;
      }
    }
    this[CAPTURE_DATA_TABLE_INTERACTIONS] = enabled;
    return this;
  }
  on_data_table_interaction(callback) {
    if (this.kind !== 71) throw new TypeError('on_data_table_interaction requires DataTable');
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('on_data_table_interaction requires a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
    }
    if (callback) {
      this.capture_data_table_interactions();
      if (app) app[TYPED_DISPATCH_CATEGORIES] |= dataTableInteractionCategory;
    }
    this[DATA_TABLE_INTERACTION_CALLBACK] = callback;
    return this;
  }
  configure_table_columns(columns) {
    if (this.kind !== 71 || !this.matrixValue)
      throw new TypeError('column layout requires a DataTable matrix');
    const count = this.matrixValue[0].length;
    if (columns !== null && (!Array.isArray(columns) || columns.length !== count))
      throw new TypeError('provide one layout per source column');
    const copied = columns === null ? null : Array.from({length: count}, (_, index) => {
      const layout = columns[index];
      if (!layout || typeof layout !== 'object' || Array.isArray(layout))
        throw new TypeError('expected a DataTable column layout');
      const {width, minimum = 0, maximum = 0, resizable = false, movable = false} = layout;
      if (![width, minimum, maximum].every(Number.isFinite) || minimum < 0 ||
          maximum < 0 || maximum > 65536 || width < Math.max(16, minimum) ||
          width > (maximum || 65536))
        throw new RangeError('DataTable column width is outside its finite bounds');
      if (typeof resizable !== 'boolean' || typeof movable !== 'boolean')
        throw new TypeError('DataTable column flags must be boolean');
      return [width, minimum, maximum, Number(resizable) | (Number(movable) << 1)];
    });
    const app = this.owner;
    if (app) {
      if (!app.supports_data_table_columns()) throw new Error(dataTableColumnsUnavailable);
      native.configureTableColumns(app.handle, this[NODE], copied);
    }
    this[DATA_TABLE_COLUMNS] = copied;
    return this;
  }
  table_column_layout(sourceColumn) {
    const app = this.owner;
    if (this.kind !== 71 || !app || !this.matrixValue)
      throw new Error('table_column_layout requires a mounted DataTable matrix');
    const count = this.matrixValue[0].length;
    if (!Number.isInteger(sourceColumn) || sourceColumn < 0 || sourceColumn >= count)
      throw new RangeError('invalid source column index');
    if (!app.supports_data_table_columns()) throw new Error(dataTableColumnsUnavailable);
    const [width, minimum, maximum, flags, displayIndex] =
      native.getTableColumnLayout(app.handle, this[NODE], sourceColumn);
    if (![width, minimum, maximum].every(Number.isFinite) || minimum < 0 ||
        maximum < 0 || maximum > 65536 || width < Math.max(16, minimum) ||
        width > (maximum || 65536) || !Number.isInteger(flags) || flags < 0 || flags > 3 ||
        !Number.isInteger(displayIndex) || displayIndex < 0 || displayIndex >= count)
      throw new Error('invalid DataTable column layout');
    return Object.freeze({layout: Object.freeze({width, minimum, maximum,
      resizable: Boolean(flags & 1), movable: Boolean(flags & 2)}), displayIndex});
  }
  table_loading(loading = true) {
    if (this.kind !== 71 || !this.matrixValue || typeof loading !== 'boolean')
      throw new TypeError('table_loading requires a DataTable matrix and a boolean');
    const app = this.owner;
    if (app) {
      if (app.supports_data_table_loading())
        native.setTableLoading(app.handle, this[NODE], loading);
      else if (loading)
        throw new Error('DataTable loading unavailable');
    }
    this[DATA_TABLE_LOADING] = loading;
    return this;
  }
  pin_table_columns(count) {
    if (this.kind !== 71 || !this.matrixValue)
      throw new TypeError('pin_table_columns requires a DataTable matrix');
    if (!Number.isInteger(count) || count < 0 || count > this.matrixValue[0].length)
      throw new RangeError('pinned count must be between zero and the column count');
    const app = this.owner;
    if (app) {
      if (app.supports_data_table_column_pinning())
        native.pinTableColumns(app.handle, this[NODE], count);
      else if (count)
        throw new Error('DataTable column pinning unavailable');
    }
    this[DATA_TABLE_PINNED_COLUMN_COUNT] = count;
    return this;
  }
  table_pinned_column_count() {
    const app = this.owner;
    if (this.kind !== 71 || !app || !this.matrixValue)
      throw new Error('table_pinned_column_count requires a mounted DataTable matrix');
    if (!app.supports_data_table_column_pinning())
      throw new Error('DataTable column pinning unavailable');
    const count = native.tablePinnedColumnCount(app.handle, this[NODE]);
    if (count > this.matrixValue[0].length) throw new Error('invalid DataTable pinned column count');
    return count;
  }
  configure_table_row_headers(enabled = true, width = 0) {
    if (this.kind !== 71 || typeof enabled !== 'boolean')
      throw new TypeError('configure_table_row_headers requires DataTable and a boolean');
    if (!Number.isFinite(width) || (width !== 0 && (!enabled || width < 16 || width > 256)))
      throw new RangeError('DataTable row header width must be zero or between 16 and 256');
    const app = this.owner, nextWidth = enabled ? width : null;
    if (app && nextWidth !== (this[DATA_TABLE_ROW_HEADER_WIDTH] ?? null)) {
      if (!app.supports_data_table_row_headers()) throw new Error(rowHeaderLayoutUnavailable);
      native.configureTableRowHeaders(app.handle, this[NODE], enabled, width);
    }
    this[DATA_TABLE_ROW_HEADER_WIDTH] = nextWidth;
    return this;
  }
  table_row_header_bounds(rowKey) {
    const app = this.owner;
    if (this.kind !== 71 || !app)
      throw new Error('table_row_header_bounds requires a mounted DataTable');
    if (!Number.isInteger(rowKey) || rowKey < 1 || rowKey > 0xffffffff)
      throw new RangeError('invalid DataTable row key');
    if (!app.supports_data_table_row_headers()) throw new Error(rowHeaderLayoutUnavailable);
    return native.tableRowHeaderBounds(app.handle, this[NODE], rowKey);
  }
  capture_data_table_row_header_events(enabled = true) {
    if (this.kind !== 71 || typeof enabled !== 'boolean')
      throw new TypeError('capture_data_table_row_header_events requires DataTable and a boolean');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (enabled !== Boolean(this[CAPTURE_DATA_TABLE_ROW_HEADER_EVENTS])) {
        if (!app.supports_data_table_row_header_events()) throw new Error(rowHeaderEventsUnavailable);
        native.setTableRowHeaderEvents(app.handle, this[NODE], enabled);
        if (enabled && this[DATA_TABLE_ROW_HEADER_CALLBACK])
          app[TYPED_DISPATCH_CATEGORIES] |= dataTableRowHeaderCategory;
      }
    }
    this[CAPTURE_DATA_TABLE_ROW_HEADER_EVENTS] = enabled;
    return this;
  }
  on_data_table_row_header_event(callback) {
    if (this.kind !== 71 || (callback !== null && typeof callback !== 'function'))
      throw new TypeError('on_data_table_row_header_event requires DataTable and a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
    }
    if (callback) {
      this.capture_data_table_row_header_events();
      if (app) app[TYPED_DISPATCH_CATEGORIES] |= dataTableRowHeaderCategory;
    }
    this[DATA_TABLE_ROW_HEADER_CALLBACK] = callback;
    return this;
  }
  capture_data_table_column_events(enabled = true) {
    if (this.kind !== 71 || typeof enabled !== 'boolean')
      throw new TypeError('capture_data_table_column_events requires DataTable and a boolean');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
      if (enabled !== Boolean(this[CAPTURE_DATA_TABLE_COLUMN_EVENTS])) {
        if (!app.supports_data_table_column_events()) throw new Error(dataTableGeometryUnavailable);
        native.setTableColumnEvents(app.handle, this[NODE], enabled);
        if (enabled && this[DATA_TABLE_COLUMN_CALLBACK])
          app[TYPED_DISPATCH_CATEGORIES] |= dataTableGeometryCategory;
      }
    }
    this[CAPTURE_DATA_TABLE_COLUMN_EVENTS] = enabled;
    return this;
  }
  on_data_table_column_event(callback) {
    if (this.kind !== 71 || (callback !== null && typeof callback !== 'function'))
      throw new TypeError('on_data_table_column_event requires DataTable and a callback or null');
    const app = this.owner;
    if (app) {
      app._alive();
      if (app.closed) throw new Error('app is closed');
    }
    if (callback) {
      this.capture_data_table_column_events();
      if (app) app[TYPED_DISPATCH_CATEGORIES] |= dataTableGeometryCategory;
    }
    this[DATA_TABLE_COLUMN_CALLBACK] = callback;
    return this;
  }
  configure_table_multi_selection(capacity) {
    requireTableMatrix(this);
    if (!Number.isInteger(capacity) || capacity < 0 || capacity > maxTableSelection)
      throw new RangeError(`DataTable selection capacity must be an integer in 0..${maxTableSelection}`);
    if (capacity === (this[DATA_TABLE_SELECTION_CAPACITY] ?? 0)) return this;
    const app = this.owner;
    if (app) {
      if (!app.supports_data_table_multi_selection()) throw new Error(dataTableSetUnavailable);
      native.configureTableMultiSelection(app.handle, this[NODE], capacity);
    } else if (capacity && capacity < (this[INITIAL_DATA_TABLE_SELECTION]?.length ?? 0)) {
      throw new RangeError('DataTable selection exceeds the requested capacity');
    }
    this[DATA_TABLE_SELECTION_CAPACITY] = capacity;
    if (!capacity) {
      this[INITIAL_DATA_TABLE_SELECTION] = emptyTableSelection;
      this[CAPTURE_DATA_TABLE_SELECTION_SETS] = false;
    }
    return this;
  }
  table_selection_set() {
    const capacity = requireTableSelection(this);
    const app = this.owner;
    if (!app) return this[INITIAL_DATA_TABLE_SELECTION] ?? emptyTableSelection;
    if (!app.supports_data_table_multi_selection()) throw new Error(dataTableSetUnavailable);
    const pairs = native.getTableSelectionSet(app.handle, this[NODE], capacity);
    return tableSelectionPairs(this, pairs, capacity, false);
  }
  replace_table_selection_set(pairs) {
    const capacity = requireTableSelection(this);
    const selected = tableSelectionPairs(this, pairs, capacity, true);
    const app = this.owner;
    if (app) {
      if (!app.supports_data_table_multi_selection()) throw new Error(dataTableSetUnavailable);
      native.replaceTableSelectionSet(app.handle, this[NODE], selected);
    } else {
      this[INITIAL_DATA_TABLE_SELECTION] = selected;
    }
    return this;
  }
  capture_data_table_selection_sets(enabled = true) {
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be boolean');
    if (enabled) requireTableSelection(this);
    else requireTableMatrix(this);
    const app = this.owner;
    if (app && enabled !== Boolean(this[CAPTURE_DATA_TABLE_SELECTION_SETS])) {
      if (!app.supports_data_table_selection_set_events()) throw new Error(dataTableSetEventsUnavailable);
      native.setTableSelectionSetEvents(app.handle, this[NODE], enabled);
      if (enabled && this[DATA_TABLE_SELECTION_SET_CALLBACK])
        app[TYPED_DISPATCH_CATEGORIES] |= dataTableSetCategory;
    }
    this[CAPTURE_DATA_TABLE_SELECTION_SETS] = enabled;
    return this;
  }
  on_data_table_selection_set(callback) {
    requireTableMatrix(this);
    if (callback !== null && typeof callback !== 'function')
      throw new TypeError('on_data_table_selection_set requires a callback or null');
    if (callback) {
      this.capture_data_table_selection_sets();
      if (this.owner) this.owner[TYPED_DISPATCH_CATEGORIES] |= dataTableSetCategory;
    }
    this[DATA_TABLE_SELECTION_SET_CALLBACK] = callback;
    return this;
  }
  configure_load_more(options = {}) {
    if (this.kind !== 71) throw new TypeError('configure_load_more requires DataTable');
    if (!options || typeof options !== 'object' || Array.isArray(options))
      throw new TypeError('DataTable paging requires an options object');
    const {enabled = true, threshold = 0} = options;
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be boolean');
    if (!Number.isInteger(threshold) || threshold < 0 || threshold > 32)
      throw new RangeError('threshold must be an integer in 0..32');
    if (this.owner) {
      if (!this.owner.supports_data_table_paging())
        throw new Error('DataTable paging is unavailable in this bridge');
      native.configureDataTableLoadMore(this.owner.handle, this[NODE], Number(enabled), threshold);
    }
    this.loadMoreThreshold = enabled ? threshold : undefined;
    return this;
  }
  poll_load_more() {
    if (this.kind !== 71 || !this.owner) throw new Error('poll_load_more requires a mounted DataTable');
    if (!this.owner.supports_data_table_paging())
      throw new Error('DataTable paging is unavailable in this bridge');
    const request = native.pollDataTableLoadMore(this.owner.handle, this[NODE]);
    if (request === undefined) return undefined;
    if (request.capacity !== (this.matrixValue?.[3] ?? legacyTableRows))
      throw new Error('malformed DataTable load-more record');
    return Object.freeze(request);
  }
  current_cell(row,column) {if(this.kind!==71||![row,column].every(v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff))throw new TypeError('invalid cell');if(this.owner)return native.getMatrixCell(this.owner.handle,this[NODE],row,column);if(!this.matrixValue||!this.matrixValue[1][row]||column>=this.matrixValue[0].length)throw new RangeError('missing cell');return this.matrixValue[1][row][column];}
  selection_mode(value) {
    const mode = tableSelectionModes.indexOf(value);
    if (this.kind !== 71 || mode === -1) throw new TypeError('invalid table selection mode');
    if (this.owner) native.setSelectionMode(this.owner.handle, this[NODE], mode);
    this.selectionModeValue = mode;
    this[INITIAL_DATA_TABLE_SELECTION] = emptyTableSelection;
    return this;
  }
  table_state() {if(this.kind!==71||!this.owner)throw new TypeError('mounted DataTable required');return native.getMatrixState(this.owner.handle,this[NODE]);}
  table_cell_bounds(row,column) {if(this.kind!==71||!this.owner||![row,column].every(v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff))throw new TypeError('invalid mounted cell');return native.matrixCellBounds(this.owner.handle,this[NODE],row,column);}
  table_header_bounds(column) {if(this.kind!==71||!this.owner||!Number.isInteger(column)||column<0||column>0xffffffff)throw new TypeError('invalid mounted header');return native.matrixHeaderBounds(this.owner.handle,this[NODE],0,column);}
  setVirtualListAxis(axis) {
    if (this.kind !== 74) throw new TypeError('VirtualList required');
    if (axis !== 'vertical' && axis !== 'horizontal') throw new TypeError('axis must be vertical or horizontal');
    this.owner?._alive();
    if (this.owner && axis !== this.virtualListAxisValue) {
      if (!this.owner.supportsVirtualListAxis()) throw new Error('VirtualList axis unavailable');
      native.setVirtualListAxis(this.owner.handle, this[NODE], axis === 'horizontal' ? 1 : 0);
    }
    this.virtualListAxisValue = axis;
    return this;
  }
  _liveVirtualList() {
    if (this.kind !== 74 || !this.owner) throw new TypeError('mounted VirtualList required');
    this.owner._alive();
    if (!this.owner.supportsVirtualListRows())
      throw new Error('VirtualList live rows require both V1 bridge symbols');
    return this.owner;
  }
  preserveVirtualListAnchor(enabled = true) {
    const app = this._liveVirtualList();
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be boolean');
    native.virtualRowsOptions(app.handle, 1, this[NODE], enabled ? 1 : 0);
    return this;
  }
  setVirtualListRows(rows) {
    const app = this._liveVirtualList();
    if (!Array.isArray(rows) || rows.length > 64 || rows.length !== this.childrenValue.length)
      throw new RangeError('projection requires all children, at most 64');
    const seen = new Set(), ordered = [], wire = [];
    for (const row of rows.slice(0, 65)) {
      if (!row) throw new TypeError('row required');
      // Capture user-controlled accessors once; commit exactly the validated snapshot.
      const item = row.item, extent = row.extent;
      if (!(item instanceof Node) || item.kind !== 20 || item.owner !== app ||
          item.parent !== this || !this.childrenValue.includes(item) || seen.has(item))
        throw new TypeError('unique live direct Items required');
      if (typeof extent !== 'number' || !Number.isFinite(extent) ||
          !(extent === 0 || (extent >= 1 && extent <= 4096)))
        throw new RangeError('extent must be zero or finite in 1..4096');
      seen.add(item);
      ordered.push(item);
      wire.push({item: item[NODE], extent});
    }
    native.virtualRowsOptions(app.handle, 2, this[NODE], wire);
    this.childrenValue = ordered;
    return this;
  }
  appendVirtualListItem(item) {
    const app = this._liveVirtualList();
    if (!(item instanceof Node) || item.kind !== 20 || item.owner || item.parent ||
        item.childrenValue.length || this.childrenValue.length >= 64)
      throw new TypeError('unattached leaf Item required; capacity is 64');
    if (item.carouselFitValue) throw new TypeError('carousel_fit requires a direct Carousel Item');
    if (item.carouselBasisValue) throw new TypeError('carousel_basis requires a direct Carousel Item');
    if (item.radioContentValue || item.radioTooltipValue || item.radioMotionValue ||
        item.radioTabIndexValue !== null || item.radioPaintValues)
      throw new TypeError('RadioGroup Item options unavailable here');
    if ([...app.nodes.values()].some(node => node.keyValue === item.keyValue))
      throw new Error('duplicate key');
    item[NODE] = native.makeNode(app.handle, this[NODE], 20, item.keyValue);
    try {
      native.setText(app.handle, item[NODE], item.textValue);
      if (item.detailValue) native.setDetail(app.handle, item[NODE], item.detailValue);
      if (item.disabledValue) native.setDisabled(app.handle, item[NODE], 1);
      if (item.checkedSet) native.setChecked(app.handle, item[NODE], item.checkedValue ? 1 : 0);
      if (item.openSet) native.setOpen(app.handle, item[NODE], item.openValue ? 1 : 0);
      if (item.visualValue) native.setVisualSize(app.handle, item[NODE], ...item.visualValue);
      if (item.imageValue) native.setImage(app.handle, item[NODE], ...item.imageValue);
      if (item.statusValue !== null) native.setStepStatus(app.handle, item[NODE], item.statusValue);
      if (item.panelValue !== null) native.setValue(app.handle, item[NODE], item.panelValue);
      if (item.questionFlags)
        native.questionConfig(app.handle, item[NODE], ...item.questionFlags.map(value => value ? 1 : 0));
      for (const [part, style] of item.partShadowStyles)
        native.setPartShadows(app.handle, item[NODE], part, style.wire());
    } catch (error) {
      native.removeNode(app.handle, item[NODE]);
      item[NODE] = null;
      throw error;
    }
    item.owner = app;
    item.parent = this;
    app.nodes.set(keyFor(native.nodeId(item[NODE])), item);
    this.childrenValue.push(item);
    return this;
  }
  removeVirtualListItem(item) {
    this._liveVirtualList();
    if (!(item instanceof Node) || item.owner !== this.owner || item.parent !== this ||
        !this.childrenValue.includes(item)) throw new TypeError('live direct Item required');
    item.remove();
    return this;
  }
  item_bounds(item) {if(![73,74].includes(this.kind)||!this.owner||!(item instanceof Node)||item.owner!==this.owner||!this.childrenValue.includes(item))throw new TypeError('item_bounds requires mounted same-app child');return this.kind===73?native.commandBounds(this.owner.handle,this[NODE],item[NODE]):native.virtualBounds(this.owner.handle,this[NODE],item[NODE]);}
  scroll_to(offset) {if(![64,74].includes(this.kind) || !this.owner || !Number.isFinite(offset) || offset<0 || offset>1000000)throw new TypeError('message scroll_to requires a mounted component after first frame and valid offset');native.setValue(this.owner.handle,this[NODE],offset);return this;}
  panel_size(size) {if(this.kind!==20 || !Number.isFinite(size) || size<100 || size>4096)throw new TypeError('Resizable panel requires 100..4096 pixels');if(this.owner)native.setValue(this.owner.handle,this[NODE],size);this.panelValue=size;return this;}
  current_panel_size() {if(this.kind!==20)throw new Error('panel_size requires Resizable Item');return this.owner?native.getValue(this.owner.handle,this[NODE]):this.panelValue??0;}
  resizable_handle_bounds(preceding) {if(this.kind!==66 || !this.owner || !(preceding instanceof Node) || preceding.owner!==this.owner)throw new TypeError('invalid Resizable Item');return native.resizableBounds(this.owner.handle,this[NODE],preceding[NODE]);}
  text_format(value) {const names={markdown:0,html:1,plain:2};if(this.kind!==67 || !Object.hasOwn(names,value))throw new TypeError('invalid text format');if(this.owner)native.setTextFormat(this.owner.handle,this[NODE],names[value]);this.textFormatValue=names[value];return this;}
  select_text(anchor,cursor) {if(this.kind!==67 || !this.owner || ![anchor,cursor].every(x=>Number.isInteger(x)&&x>=0&&x<=0xffffffff))throw new TypeError('selection requires mounted TextView and rendered UTF-8 byte offsets');native.selectText(this.owner.handle,this[NODE],anchor,cursor);return this;}
  selection_text() {if(this.kind!==67 || !this.owner)throw new Error('selection requires mounted TextView');return native.getSelection(this.owner.handle,this[NODE]);}
  hover_color(value) { this._button(); this.hoverValue = rgba(value); if (this.owner) native.setHoverRgba(this.owner.handle, this[NODE], ...this.hoverValue); return this; }
  on_click(callback) { if(![4,20,23,62].includes(this.kind))throw new Error("click requires button"); if (typeof callback !== 'function') throw new TypeError('callback must be a function'); this.clickValue = callback; return this; }
  part_bounds(part) {if(!this.owner || !['action','menu'].includes(part))throw new Error('invalid dropdown part');return native.dropdownBounds(this.owner.handle,this[NODE],part==='action'?0:1);}
  bounds() { if (!this.owner) throw new Error('node is not mounted'); this.owner._alive(); return native.bounds(this.owner.handle, this[NODE]); }
  remove() { if (!this.owner) throw new Error('node is not mounted'); this.owner._remove(this); return this; }
}
function row() { return new Node(1); }
function column() { return new Node(2); }
function label(value = '') { return new Node(3, value); }
function button(key) { const node = new Node(4, ''); return key === undefined ? node : node.key(key); }
function checkbox(key, text = "") { const node = new Node(5,text); return key === undefined ? node : node.key(key); }
function radio(key, text = "") { const node = new Node(6,text); return key === undefined ? node : node.key(key); }
function switch_control(key, text = "") { const node = new Node(7,text); return key === undefined ? node : node.key(key); }
function toggle(key, text = "") { const node = new Node(8,text); return key === undefined ? node : node.key(key); }
function slider(key, text = "") { const node = new Node(9,text); return key === undefined ? node : node.key(key); }
function progress(key, text = "") { const node = new Node(10,text); return key === undefined ? node : node.key(key); }
function badge(key, text = "") { const node = new Node(11,text); return key === undefined ? node : node.key(key); }
function input(key, text = "") { const node = new Node(12,text); return key === undefined ? node : node.key(key); }
function textarea(key, text = "") { const node = new Node(13,text); return key === undefined ? node : node.key(key); }
function number_input(key, text = "") { const node = new Node(14,text); return key === undefined ? node : node.key(key); }
function collapsible(key,text="") {const node=new Node(collapsibleKind,text);return key===undefined?node:node.key(key);}
function alert(key,text="") {const node=new Node(16,text);return key===undefined?node:node.key(key);}
function radio_group(key,text="") {const node=new Node(17,text);return key===undefined?node:node.key(key);}
function tabs(key,text="") {const node=new Node(18,text);return key===undefined?node:node.key(key);}
function accordion(key,text="") {const node=new Node(accordionKind,text);return key===undefined?node:node.key(key);}
function item(key,text="") {const node=new Node(20,text);return key===undefined?node:node.key(key);}
function select(key,text="") {const node=new Node(21,text);return key===undefined?node:node.key(key);}
function combobox(key,text="") {const node=new Node(22,text);return key===undefined?node:node.key(key);}

function dropdown_button(key,text="") {const node=new Node(23,text);return key===undefined?node:node.key(key);}

function dialog(key,text="") {const node=new Node(24,text);return key===undefined?node:node.key(key);}
function alert_dialog(key,text="") {const node=new Node(25,text);return key===undefined?node:node.key(key);}
function sheet(key,text="") {const node=new Node(26,text);return key===undefined?node:node.key(key);}
function popover(key,text="") {const node=new Node(27,text);return key===undefined?node:node.key(key);}
function tooltip(key,text="") {const node=new Node(28,text);return key===undefined?node:node.key(key);}
function hover_card(key,text="") {const node=new Node(29,text);return key===undefined?node:node.key(key);}
function avatar(key,text="") {const node=new Node(30,text);return key===undefined?node:node.key(key);}
function bubble(key,text="") {const node=new Node(31,text);return key===undefined?node:node.key(key);}
function empty_view(key,text="") {const node=new Node(32,text);return key===undefined?node:node.key(key);}
function group_box(key,text="") {const node=new Node(33,text);return key===undefined?node:node.key(key);}
function kbd(key,text="") {const node=new Node(34,text);return key===undefined?node:node.key(key);}
function kbdStroke(key, strokeKey, options = {}) {
  if (!options || typeof options !== 'object' || Array.isArray(options)) throw new TypeError('Kbd options must be an object');
  const {modifiers = 0, plain = false, outline = false, macSymbols = false, accessibleName = ''} = options;
  if (!Number.isInteger(modifiers) || modifiers < 0 || modifiers > 15) throw new TypeError('invalid Kbd modifiers');
  if ([plain, outline, macSymbols].some(value => typeof value !== 'boolean')) throw new TypeError('Kbd presentation options must be boolean');
  const text = (value, limit, required) => {
    if (typeof value !== 'string') throw new TypeError('Kbd text must be string');
    if (value.length > limit) throw new TypeError('Kbd text exceeds its UTF-8 byte limit');
    const bytes = Buffer.from(value, 'utf8');
    if ((required && !bytes.length) || bytes.length > limit ||
        /[\x00-\x1f\x7f\x85\u2028\u2029]/.test(value) || bytes.toString('utf8') !== value)
      throw new TypeError('invalid Kbd UTF-8 text');
    return value;
  };
  const node = kbd(key);
  node.kbdStrokeValue = [modifiers, Number(plain) | Number(outline) << 1 | Number(macSymbols) << 2,
    text(strokeKey, 128, true), text(accessibleName, 1024, false)];
  return node;
}

function skeleton(key,text="") {const node=new Node(35,text);return key===undefined?node:node.key(key);}
function spinner(key,text="") {const node=new Node(36,text);return key===undefined?node:node.key(key);}
function tag(key,text="") {const node=new Node(37,text);return key===undefined?node:node.key(key);}
function marker(key,text="") {const node=new Node(38,text);return key===undefined?node:node.key(key);}
function shimmer(key,text="") {const node=new Node(39,text);return key===undefined?node:node.key(key);}
function list_view(key,text="") {const node=new Node(40,text);return key===undefined?node:node.key(key);}
function menu(key,text="") {const node=new Node(41,text);return key===undefined?node:node.key(key);}
function pagination(key,text="") {const node=new Node(42,text);return key===undefined?node:node.key(key);}
function rating(key,text="") {const node=new Node(43,text);return key===undefined?node:node.key(key);}
function stepper(key,text="") {const node=new Node(44,text);return key===undefined?node:node.key(key);}
function description_list(key,text="") {const node=new Node(45,text);return key===undefined?node:node.key(key);}
function scrollable(key,text="") {const node=new Node(46,text);return key===undefined?node:node.key(key);}
function status_bar(key,text="") {const node=new Node(47,text);return key===undefined?node:node.key(key);}
function toolbar(key,text="") {const node=new Node(48,text);return key===undefined?node:node.key(key);}
function title_bar(key,text="") {const node=new Node(49,text);return key===undefined?node:node.key(key);}
function icon(key,text="") {const node=new Node(50,text);return key===undefined?node:node.key(key);}
function message(key,text="") {const node=new Node(51,text);return key===undefined?node:node.key(key);}
const attachmentSlotRoles = Object.freeze({media: 1, overlay: 2, metadata: 3, actions: 4});
function carousel_slot(key, role, label) {
  const roles = {previous: 1, next: 2, marker: 3};
  if (typeof role !== 'string' || !Object.hasOwn(roles, role)) throw new TypeError('invalid Carousel slot role');
  if (typeof key !== 'string' || !key || key.includes('\0') || Buffer.byteLength(key) > 4096) throw new TypeError('invalid Carousel slot key');
  if (label !== undefined && (typeof label !== 'string' || label.includes('\0') || Buffer.byteLength(label) > 4096)) throw new TypeError('invalid Carousel slot label');
  const node = new Node(1, label).key(key);
  node[CAROUSEL_SLOT] = roles[role];
  return node;
}
function attachment_slot(key, role, preferredWidth = 0) {
  if (typeof role !== 'string' || !Object.hasOwn(attachmentSlotRoles, role))
    throw new TypeError('invalid Attachment slot role');
  const actions = role === 'actions';
  if (!Number.isFinite(preferredWidth) ||
      (actions ? Math.fround(preferredWidth) <= 0 || preferredWidth > 4096 : preferredWidth !== 0))
    throw new RangeError('invalid Attachment slot width');
  if (typeof key !== 'string' || !key || key.includes('\0') || Buffer.byteLength(key) > 4096)
    throw new TypeError('invalid Attachment slot key');
  const node = new Node(actions ? 1 : 2).key(key);
  node[ATTACHMENT_SLOT] = Object.freeze({role: attachmentSlotRoles[role], width: preferredWidth});
  return node;
}
function attachment(key,text="") {const node=new Node(52,text);return key===undefined?node:node.key(key);}
function image(key,text="") {const node=new Node(53,text);return key===undefined?node:node.key(key);}
function tree(key,text="") {const node=new Node(54,text);return key===undefined?node:node.key(key);}
function time_field(key,text="") {const node=new Node(55,text);return key===undefined?node:node.key(key);}
function color_picker(key,text="") {const node=new Node(56,text);return key===undefined?node:node.key(key);}
function calendar(key,text="") {const node=new Node(57,text);return key===undefined?node:node.key(key);}
function date_picker(key,text="") {const node=new Node(58,text);return key===undefined?node:node.key(key);}
function otp_input(key,text="") {const node=new Node(59,text);return key===undefined?node:node.key(key);}
function form(key,text="") {const node=new Node(60,text);return key===undefined?node:node.key(key);}
function input_group(key,text="") {const node=new Node(61,text);return key===undefined?node:node.key(key);}
function notification(key,text="") {const node=new Node(62,text);return key===undefined?node:node.key(key);}
function notification_slot(key, role) {
  if (typeof key !== 'string' || !key || key.includes('\0') || Buffer.byteLength(key) > 4096)
    throw new TypeError('invalid Notification slot key');
  if (typeof role !== 'string' || !Object.hasOwn(notificationSlotRoles, role))
    throw new TypeError('Notification slot role must be body or actions');
  const slot = new Node(2).key(key);
  slot[NOTIFICATION_SLOT] = notificationSlotRoles[role];
  return slot;
}
function focus_trap(key,text="") {const node=new Node(63,text);return key===undefined?node:node.key(key);}
function message_scroller(key,text="") {const node=new Node(64,text);return key===undefined?node:node.key(key);}
function carousel(key,text="") {const node=new Node(65,text);return key===undefined?node:node.key(key);}
function resizable(key,text="") {const node=new Node(66,text);return key===undefined?node:node.key(key);}
function text_view(key,text="") {const node=new Node(67,text);return key===undefined?node:node.key(key);}
function editor(key,text="") {const node=new Node(68,text);return key===undefined?node:node.key(key);}
function chart(key,text=""){const node=new Node(69,text);return key===undefined?node:node.key(key);}
function table(key,text=""){const node=new Node(70,text);return key===undefined?node:node.key(key);}
function data_table(key,text=""){const node=new Node(71,text);return key===undefined?node:node.key(key);}
function data_table_content(key, rowKey, sourceColumn) {
  if (typeof key !== 'string' || !key || key.includes('\0') || Buffer.byteLength(key) > 4096)
    throw new TypeError('invalid DataTable content key');
  if (!Number.isInteger(rowKey) || rowKey < 0 || rowKey > 0xffffffff ||
      !Number.isInteger(sourceColumn) || sourceColumn < 0 || sourceColumn >= 16)
    throw new RangeError('invalid DataTable content address');
  const slot = new Node(1).key(key);
  slot[DATA_TABLE_CONTENT] = [rowKey, sourceColumn];
  return slot;
}
function plot(key,text=""){const node=new Node(72,text);return key===undefined?node:node.key(key);}
function command(key,text=""){const node=new Node(73,text);return key===undefined?node:node.key(key);}
function virtual_list(key,text=""){const node=new Node(74,text);return key===undefined?node:node.key(key);}
function sidebar(key,text=""){const node=new Node(75,text);return key===undefined?node:node.key(key);}
function root_view(key="root"){return new Node(76,"").key(key);}
function speech(key){return new Node(77,"").key(key);}
function settings(key,text=""){return new Node(80,text).key(key);}
function questionnaire(key,text=""){return new Node(78,text).key(key);}
function dock(key,text=""){return new Node(79,text).key(key);}
const sliderModels = require('./slider-model.cjs')(native, Node, NODE, keyFor);
const localizedTimes = require('./time-field-localized.cjs')(native, Node, NODE, keyFor);
const icons = require('./icon-resources.cjs')(native);
const iconBadges = require('./icon-badge.cjs')(native, Node, NODE, icons, designSizes);
containers.add(iconBadges.badgeKind);
legacyNotificationContentKinds.add(iconBadges.badgeKind);
const spinners = require('./spinner-presentation.cjs')(native, Node, NODE, icons);
const skeletons = require('./skeleton-presentation.cjs')(native, Node, NODE);
const popoverOptions = require('./popover-options.cjs')(native, Node, NODE);
const dialogs = require('./dialog-composition.cjs')(native, Node, NODE);
const dialog_slot = dialogs.slot;
const paginationOptions = require('./pagination-options.cjs')(native, Node, NODE);
const ratingOptions = require('./rating-options.cjs')(native, Node, NODE, icons, designSizes);
const attachments = require('./attachment-options.cjs')(native, Node, NODE, attachmentStatuses);
const disclosures = disclosureBindings(native, Node, NODE, designSizes);
const buttonGroups = require('./button-groups.cjs')(native, Node, NODE, keyFor, buttonFocusModes);
legacyNotificationContentKinds.add(buttonGroups.kind);
containers.add(buttonGroups.kind);
disabledKinds.add(buttonGroups.kind);
class App {
  constructor(options = {}) {
    if (options.initiallyHidden !== undefined && typeof options.initiallyHidden !== "boolean") throw new TypeError("initiallyHidden must be boolean");
    this.disposed = false; this.closed = false; this.nodes = new Map(); this.root = null; this.timer = null;
    this.buttonGroupEvents = false;
    // Keep this queue view once enabled so pending Submit records survive disabling capture.
    this.inputSubmitEvents = false;
    this.dialogDispatchCategories = 0;
    this[TYPED_DISPATCH_CATEGORIES] = 0;
    this[BOOLEAN_DISPATCH] = false;
    this[SCALAR_CHANGE_OWNERS] = new Set();
    this[TEXT_CHANGE_OWNERS] = new Set();
    this[SELECTION_CHANGE_OWNERS] = new Set();
    this.handle = native.create({width: positive(options.width ?? 640, 'width'), height: positive(options.height ?? 480, 'height'),
      backend: options.backend === 'sdl' ? 1 : options.backend === undefined || options.backend === 'headless' ? 0 : NaN,
      maxNodes: options.maxNodes ?? 1024, maxEvents: options.maxEvents ?? 1024,
      title: options.title, fontPath: options.fontPath, initiallyHidden: options.initiallyHidden ? 1 : 0});
  }
  supportsVirtualListAxis() {
    this._alive();
    return typeof native.supportsVirtualListAxis === 'function' && typeof native.setVirtualListAxis === 'function' &&
      native.supportsVirtualListAxis();
  }
  supportsVirtualListRows() {
    this._alive();
    return native.virtualRowsOptions(this.handle, 0);
  }
  _alive() { if (this.disposed) throw new Error('app is disposed'); }
  font_fallbacks(paths) {
    this._alive();
    if(!Array.isArray(paths) || paths.length>32 || paths.some(p=>typeof p!=='string'||!p))throw new TypeError('fallbacks require at most 32 nonempty paths');
    native.setFontFallbacks(this.handle,paths);return this;
  }
  supports_font_placeholders() {
    this._alive();
    return typeof native.fontPlaceholdersSupported === 'function' &&
        native.fontPlaceholdersSupported(this.handle);
  }
  font_placeholders(enabled) {
    this._alive();
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be boolean');
    if (typeof native.setFontPlaceholders !== 'function')
      throw new Error('Font placeholders unavailable');
    native.setFontPlaceholders(this.handle, enabled);
    return this;
  }
  mount(root) {
    this._alive();
    if (this.root) throw new Error('app already has a root');
    if (!(root instanceof Node) || root.parent || root.owner || ![1,2,76].includes(root.kind)) throw new TypeError('root must be an unattached row, column or root_view');
    if (!this.supports_radio_motion() && requestsRadioMotion(root)) throw new Error(radioMotionUnavailable);
    const typedCategories = preflightNodeOptions(this, root);
    preflightDataTables(this, root);
    skeletons.preflight(this, root);
    spinners.preflight(this, root);
    popoverOptions.preflight(this, root);
    const dialogCategories = dialogs.preflight(this, root);
    paginationOptions.preflight(this, root);
    ratingOptions.preflight(this, root);
    disclosures.preflight(this, root);
    attachments.preflight(this, root);
    sliderModels.preflight(this, root);
    localizedTimes.preflight(this, root);
    iconBadges.preflight(this, root);
    const attach = (node, parent) => {
      const parentHandle = parent && parent[NODE];
      const slot = node[ATTACHMENT_SLOT];
      const tableContent = node[DATA_TABLE_CONTENT];
      if (tableContent)
        node[NODE] = native.tableContent(this.handle, parentHandle, ...tableContent, node.keyValue);
      else if (node.dialogSlot) node[NODE] = native.dialogSlot(this.handle,parentHandle,node.dialogSlot,node.keyValue);
      else if (node[CAROUSEL_SLOT]) node[NODE] = native.carouselSlot(this.handle, parentHandle, node[CAROUSEL_SLOT], node.keyValue);
      else if (node[NOTIFICATION_SLOT])
        node[NODE] = native.notificationSlot(this.handle, parentHandle, node[NOTIFICATION_SLOT], node.keyValue);
      else if (parent?.kind === 62) node[NODE] = native.notificationAction(this.handle, parentHandle, node.keyValue);
      else if (slot) node[NODE] = native.attachmentSlot(this.handle, parentHandle, slot.role, node.keyValue, slot.width);
      else if (node.kind === 81) node[NODE] = sliderModels.mount(this, node, parentHandle);
      else if (node.kind === iconBadges.badgeKind) node[NODE] = iconBadges.createBadge(this, node, parentHandle);
      else node[NODE] = native.makeNode(this.handle, parentHandle, node.kind, node.keyValue);
      node.owner = this;
      const id = native.nodeId(node[NODE]); this.nodes.set(keyFor(id), node);
      dialogs.mount(this, node);
      if(node.kind===76)native.setRootPadding(this.handle,node[NODE],node.rootPaddingValue);
      if(node.kind===59)native.setTotal(this.handle,node[NODE],node.totalValue);
      if (node.textValue !== undefined) native.setText(this.handle, node[NODE], node.textValue);
      if (node.gapValue !== undefined) native.setGap(this.handle, node[NODE], node.gapValue);
      if ([5,6,7,8].includes(node.kind) || (node.kind===20 && node.checkedSet)) native.setChecked(this.handle,node[NODE],node.checkedValue ? 1 : 0);
      if (node.radioPaintValues) {
        for (const [layer, paint] of node.radioPaintValues)
          native.setRadioPaint(this.handle, node[NODE], layer, paint);
      }
      if (node.virtualListAxisValue === 'horizontal') native.setVirtualListAxis(this.handle, node[NODE], 1);
      if (node.carouselAxisValue === 'vertical') native.setCarouselAxis(this.handle, node[NODE], 1);
      if (node.carouselControlSizesValue.some(Boolean)) native.setCarouselControlSizes(this.handle, node[NODE], ...node.carouselControlSizesValue);
      if (node.carouselControlsValue) native.setCarouselControls(this.handle, node[NODE], node.carouselControlsValue);
      if (node.carouselLoopingValue) native.setCarouselLooping(this.handle, node[NODE], true);
      if (node.carouselFitValue) native.setCarouselFit(this.handle, node[NODE], true);
      if (node.carouselBasisValue) native.setCarouselBasis(this.handle, node[NODE], node.carouselBasisValue);
      if (node.radioMotionValue) native.setRadioMotion(this.handle, node[NODE], true);
      if (node.kind === 4 && node.buttonFocusValue !== 'legacy')
        native.setButtonFocus(this.handle, node[NODE], buttonFocusModes[node.buttonFocusValue]);
      if (node[BUTTON_PAINT]) {
        for (const [phase, paint] of node[BUTTON_PAINT])
          native.setButtonPaint(this.handle, node[NODE], phase, paint);
      }
      if (node.radioTabIndexValue !== null)
        native.setRadioTabIndex(this.handle, node[NODE], true, node.radioTabIndexValue);
      if (node.radioContentValue) native.setRadioItemContent(this.handle, node[NODE], true);
      if (node.kbdStrokeValue) native.setKbdStroke(this.handle, node[NODE], ...node.kbdStrokeValue);
      if (node.kbdStyleValue) native.setKbdStyle(this.handle, node[NODE], node.kbdStyleValue);
      if (node.radioTooltipValue) native.setRadioTooltip(this.handle, node[NODE], ...node.radioTooltipValue);
      if ([9,14].includes(node.kind)) native.setRange(this.handle,node[NODE],...node.rangeValue);
      if([42,43].includes(node.kind))native.setTotal(this.handle,node[NODE],node.totalValue);
      if (numerics.has(node.kind)) native.setValue(this.handle,node[NODE],node.numericValue);
      if ((node.dialogSlot || node.dialogConfig || node[ATTACHMENT_SLOT] || node[NOTIFICATION_SLOT] ||
           node.kind === 81 || disabledKinds.has(node.kind)) && (node.kind !== 20 || node.disabledValue))
        native.setDisabled(this.handle, node[NODE], node.disabledValue ? 1 : 0);
      if (node.notificationCardStyleWire)
        native.setNotificationCardStyle(this.handle, node[NODE], node.notificationCardStyleWire);
      if (node.notificationCloseStyleWire)
        native.setNotificationCloseStyle(this.handle, node[NODE], node.notificationCloseStyleWire);
      if(node.notificationAutoHideValue !== undefined) native.setNotificationAutoHide(this.handle,node[NODE],node.notificationAutoHideValue);
      if (node.treeRowActivationValue) native.setTreeRowActivation(this.handle, node[NODE], true);
      if (node[CAPTURE_SUBMIT]) {
        native.setInputSubmit(this.handle, node[NODE], true);
        this.inputSubmitEvents = true;
      }
      if(node.kind===15 || (node.kind===20 && node.openSet))native.setOpen(this.handle,node[NODE],node.openValue?1:0);
      if (detailKinds.has(node.kind) || (node.kind === 13 && node.detailValue))
        native.setDetail(this.handle, node[NODE], node.detailValue);
      if (node[INPUT_LAYOUT]) native.inputLayout(this.handle, 1, node[NODE], ...node[INPUT_LAYOUT]);
      if (node[INPUT_PLACEHOLDER]) native.inputLayout(this.handle, 3, node[NODE], node[INPUT_PLACEHOLDER]);
      if (node[TEXTAREA_LAYOUT]) native.textareaLayout(this.handle, 1, node[NODE], ...node[TEXTAREA_LAYOUT]);
      if (node[SUPPRESSED_EDIT_KEYS]?.length)
        native.setSuppressedEditKeys(this.handle, node[NODE], node[SUPPRESSED_EDIT_KEYS]);
      if(node.kind===52)native.setAttachmentStatus(this.handle,node[NODE],node.attachmentValue);
      if(node.imageValue)native.setImage(this.handle,node[NODE],...node.imageValue);
      if(node.kind===55)native.setTime(this.handle,node[NODE],...node.timeValue);
      localizedTimes.mount(this,node);
      skeletons.mount(this, node);
      if (node.textDefaultsValue) native.setTextDefaults(this.handle, node[NODE], ...node.textDefaultsValue);
      spinners.mount(this, node);
      popoverOptions.mount(this, node);
      paginationOptions.mount(this, node);
      ratingOptions.mount(this, node);
      disclosures.mount(this, node);
      attachments.mount(this, node);
      iconBadges.mount(this, node);
      if([57,58].includes(node.kind))native.setDate(this.handle,node[NODE],...node.dateValue);
      if(node.kind===56)native.setColor(this.handle,node[NODE],node.colorValue);
      if(node.kind===69){native.setChartKind(this.handle,node[NODE],node.chartKindValue);native.setChart(this.handle,node[NODE],node.chartDataValue);}
      if(node.kind===72)native.setPlot(this.handle,node[NODE],node.plotPointsValue);
      if(node.kind===71)native.setSelectionMode(this.handle,node[NODE],node.selectionModeValue);
      if(node.kind===75 && node.openSet)native.setOpen(this.handle,node[NODE],node.openValue?1:0);
      if (node.kind === 71 && node.matrixValue) applyTableData(node, node.matrixValue);
      if (node[CAPTURE_DATA_TABLE_INTERACTIONS])
        native.setDataTableInteractions(this.handle, node[NODE], true);
      if (node[DATA_TABLE_COLUMNS])
        native.configureTableColumns(this.handle, node[NODE], node[DATA_TABLE_COLUMNS]);
      if (node[CAPTURE_DATA_TABLE_COLUMN_EVENTS])
        native.setTableColumnEvents(this.handle, node[NODE], true);
      if (node[DATA_TABLE_PINNED_COLUMN_COUNT])
        native.pinTableColumns(this.handle, node[NODE], node[DATA_TABLE_PINNED_COLUMN_COUNT]);
      if (node[DATA_TABLE_LOADING])
        native.setTableLoading(this.handle, node[NODE], true);
      if (node[DATA_TABLE_ROW_HEADER_WIDTH] != null)
        native.configureTableRowHeaders(this.handle, node[NODE], true, node[DATA_TABLE_ROW_HEADER_WIDTH]);
      if (node[CAPTURE_DATA_TABLE_ROW_HEADER_EVENTS])
        native.setTableRowHeaderEvents(this.handle, node[NODE], true);
      if (node[DATA_TABLE_SELECTION_CAPACITY]) {
        native.configureTableMultiSelection(this.handle, node[NODE], node[DATA_TABLE_SELECTION_CAPACITY]);
        if (node[INITIAL_DATA_TABLE_SELECTION]?.length)
          native.replaceTableSelectionSet(this.handle, node[NODE], node[INITIAL_DATA_TABLE_SELECTION]);
      }
      if (node[CAPTURE_DATA_TABLE_SELECTION_SETS])
        native.setTableSelectionSetEvents(this.handle, node[NODE], true);
      if (node.loadMoreThreshold !== undefined)
        node.configure_load_more({threshold: node.loadMoreThreshold});
      if(node.kind===67)native.setTextFormat(this.handle,node[NODE],node.textFormatValue);
      if(node.questionFlags)native.questionConfig(this.handle,node[NODE],...node.questionFlags.map(v=>v?1:0));
      if(node.panelValue!==null)native.setValue(this.handle,node[NODE],node.panelValue);
      if(node.extentValue)native.setScrollExtent(this.handle,node[NODE],...node.extentValue);
      if(node.visualValue)native.setVisualSize(this.handle,node[NODE],...node.visualValue);
      if(node.statusValue!==null)native.setStepStatus(this.handle,node[NODE],node.statusValue);
      if(node.stepperWrappedFillValue)native.setStepperWrappedFill(this.handle,node[NODE],...node.stepperWrappedFillValue);
      if(node.stepperCenteredFillValue)native.setStepperCenteredFill(this.handle,node[NODE],...node.stepperCenteredFillValue);
      if(node.stepperFillValue)native.setStepperFill(this.handle,node[NODE],...node.stepperFillValue);
      if(node.stepperVisualValue)native.setStepperVisual(this.handle,node[NODE],...node.stepperVisualValue);
      if(node.designSizeValue!==undefined)native.setDesignSize(this.handle,node[NODE],node.designSizeValue);
      if(node.shadowStyleValue)native.setShadows(this.handle,node[NODE],node.shadowStyleValue.wire());
      for(const [part,style] of node.partShadowStyles)native.setPartShadows(this.handle,node[NODE],part,style.wire());
      if(node.avatarIdentityValue)native.setAvatarIdentity(this.handle,node[NODE],...node.avatarIdentityValue);
      if(node.avatarPlaceholderValue)native.setAvatarPlaceholder(this.handle,node[NODE],...node.avatarPlaceholderValue);
      if (node.kind === 4) {
        native.setVariant(this.handle, node[NODE], node.variantValue);
        native.setSize(this.handle, node[NODE], node.sizeValue);
        if (node.roundingValue === 4) native.setCustomRounding(this.handle, node[NODE], 4, node.radiusValue);
        else native.setRounding(this.handle, node[NODE], node.roundingValue);
        if (node.disabledValue) native.setDisabled(this.handle, node[NODE], 1);
        if (node.hoverValue) native.setHoverRgba(this.handle, node[NODE], ...node.hoverValue);
      }
      for (const child of node.childrenValue) attach(child, node);
    };
    try { attach(root, null);
      for(const node of this.nodes.values())if(node.anchorValue){if(node.anchorValue.owner!==this)throw new Error('foreign/unmounted anchor');native.setAnchor(this.handle,node[NODE],node.anchorValue[NODE]);}
      for(const node of this.nodes.values()){if((surfaces.has(node.kind)||[58,63].includes(node.kind))&&node.openValue)native.setOpen(this.handle,node[NODE],1);if(node.selectedValue)native.setSelected(this.handle,node[NODE],node.selectedValue[NODE]);}
      for (const node of this.nodes.values()) buttonGroups.mount(this, node);
      this.root = root;
      for (const node of this.nodes.values()) {
        attachments.finishMount(node);
        if (node[SCALAR_CHANGE_CALLBACK]) this[SCALAR_CHANGE_OWNERS].add(node);
        if (node[TEXT_CHANGE_CALLBACK]) this[TEXT_CHANGE_OWNERS].add(node);
        if (node[SELECTION_CHANGE_CALLBACK]) this[SELECTION_CHANGE_OWNERS].add(node);
      }
      this.dialogDispatchCategories |= dialogCategories;
      this[TYPED_DISPATCH_CATEGORIES] |= typedCategories;
      this[BOOLEAN_DISPATCH] ||= [...this.nodes.values()].some(node => node[BOOLEAN_CHANGE_CALLBACK]);
    } catch (error) { this.dispose(); throw error; }
    return this;
  }
  _remove(node) {
    this._alive();
    native.removeNode(this.handle, node[NODE]);
    const clear = current => {
      this.#releaseBuilderNode(current);
      this.nodes.delete(keyFor(native.nodeId(current[NODE])));
      current.owner = null;
      for (const child of current.childrenValue) clear(child);
    };
    clear(node);
    if (node === this.root) this.root = null;
    if (node.parent) {
      node.parent.childrenValue = node.parent.childrenValue.filter(child => child !== node);
      buttonGroups.removeChild(node.parent, node);
    }
  }
  pointer(phase, x, y, button = 'primary') {
    this._alive();
    const phases = {move: 0, down: 1, up: 2};
    const buttons = {primary: 0, secondary: 1, middle: 2};
    if (!Object.hasOwn(phases, phase)) throw new TypeError('phase must be move, down, or up');
    if (!Object.hasOwn(buttons, button) || (phase === 'move' && button !== 'primary')) {
      throw new TypeError('use a primary, secondary or middle button for down/up');
    }
    if (button === 'primary') native.pointer(this.handle, phases[phase], x, y);
    else {
      if (typeof native.pointerButton !== 'function') {
        throw new Error('Non-primary pointer input requires a compatible bridge');
      }
      native.pointerButton(this.handle, phases[phase], buttons[button], x, y);
    }
    return this;
  }
  scroll(x,y,dx,dy) {this._alive();native.scroll(this.handle,x,y,dx,dy);return this;}
  text_input(text) { this._alive(); native.textInput(this.handle,text); return this; }
  key(phase, key, modifiers = 0, repeat = false) {
    this._alive();
    const phases = {down: 0, up: 1};
    if (!Object.hasOwn(phases, phase) || !Object.hasOwn(bridgeKeys, key)) throw new TypeError('invalid key input');
    if (bridgeKeys[key] > bridgeKeys.down && !this.supports_edit_shortcuts())
      throw new Error(editShortcutsUnavailable);
    native.key(this.handle, phases[phase], bridgeKeys[key], modifiers, repeat ? 1 : 0);
    return this;
  }
  step(dt = 1 / 60) {
    if(this.sliderDispatching)throw new Error('step unavailable during controlled Slider callback');
    if(this.localizedTimeDispatching)throw new Error('step unavailable during localized TimeField callback');
    this._alive();
    if (this.running) throw new Error("step is unavailable during run");
    native.step(this.handle, dt);
    return this._dispatch();
  }
  step_only(dt = 1 / 60) {
    if(this.sliderDispatching)throw new Error('step_only unavailable during controlled Slider callback');
    if(this.localizedTimeDispatching)throw new Error('step_only unavailable during localized TimeField callback');
    this._alive();
    if (this.running) throw new Error("step is unavailable during run");
    native.step(this.handle, dt);
    return this;
  }
  poll_notification_v1() {
    this._alive();
    if (typeof native.pollNotificationV1 !== 'function') throw new Error('V1 notification addon unavailable');
    return this._notification_v1(native.pollNotificationV1(this.handle));
  }
  poll_button_group_notification_v1() {
    if (!this.supports_button_group_selection())
      throw new Error('ButtonGroup selection requires a compatible bridge');
    return this._notification_v1(native.pollButtonGroup(this.handle, true));
  }
  _notification_v1(raw) {
    if (raw === undefined) return undefined;
    const handle = Object.freeze({slot: raw.slot, generation: raw.generation});
    const selectedHandle = Object.freeze({slot: raw.selectedSlot, generation: raw.selectedGeneration});
    const legacy = Object.freeze({type: raw.type, checkedRaw: raw.checkedRaw, value: raw.value,
      text: raw.text, selectedHandle});
    const common = {schemaVersion: 1, handle, node: this.nodes.get(keyFor(handle)),
      frame: raw.frame, hasFrame: raw.hasFrame, nodeKind: raw.nodeKind, legacy};
    if (raw.groupMode) return Object.freeze({...common, ...buttonGroups.change(this, raw)});
    switch (raw.payloadKind) {
      case 0: return Object.freeze({...common, kind: 'activation'});
      case 1: return Object.freeze({...common, kind: 'boolean-change', value: raw.booleanValue});
      case 5: return Object.freeze({...common, kind: 'table-change', reason: raw.reason === 1 ? 'selection' : 'sort',
        row: raw.row, column: raw.column, sortColumn: raw.sortColumn, sortDirection: raw.sortDirection});
      case 6: return Object.freeze({...common, kind: 'surface-close', result: raw.result});
      default: return Object.freeze({...common, kind: 'legacy', selectedNode: this.nodes.get(keyFor(selectedHandle))});
    }
  }
  supports_attachment_actions() { this._alive(); return typeof native.attachmentActions === "function" && native.attachmentActions(this.handle); }
  supports_attachment_action_callbacks() {
    return this.supports_attachment_actions() && Boolean(typedCallbackMask(this) & attachmentActionCategory);
  }
  supports_disclosure_change_notifications() {
    this._alive();
    return Boolean(typedCallbackMask(this) & disclosureCategory);
  }
  supports_tree_change_notifications() {
    return this.interaction_notification_categories_v1()?.includes('tree-change') ?? false;
  }
  supports_tree_row_activation() {
    this._alive();
    return typeof native.supportsTreeRowActivation === 'function' &&
      native.supportsTreeRowActivation(this.handle);
  }
  poll_component_notification_v1() {
    if (!this.supports_attachment_actions()) throw new Error("Attachment actions unavailable");
    return this._poll_value_notification_v1(true);
  }
  poll_value_notification_v1() { return this._poll_value_notification_v1(false); }
  supports_dialog_action_notifications() {
    this._alive();
    return typeof native.dialogActionNotifications === 'function' &&
      typeof native.pollDialogActionNotificationV1 === 'function' &&
      native.dialogActionNotifications(this.handle);
  }
  poll_dialog_action_notification_v1() {
    this._alive();
    if (typeof native.pollDialogActionNotificationV1 !== 'function')
      throw new Error('Dialog action notifications unavailable');
    return this._value_notification_v1(native.pollDialogActionNotificationV1(this.handle));
  }
  supports_dialog_close_notifications() {
    this._alive();
    return typeof native.dialogCloseNotifications === 'function' &&
      typeof native.pollDialogNotificationV1 === 'function' &&
      native.dialogCloseNotifications(this.handle);
  }
  poll_dialog_notification_v1() {
    this._alive();
    if (typeof native.pollDialogNotificationV1 !== 'function')
      throw new Error('Dialog close notifications unavailable');
    return this._value_notification_v1(native.pollDialogNotificationV1(this.handle));
  }
  picker_callback_categories_v1() {
    this._alive();
    const mask = typedCallbackMask(this);
    return Object.freeze([...pickerCategoryNames].filter(([category]) => mask & category)
      .map(([, name]) => name));
  }
  supports_combobox_notifications() {
    this._alive();
    return typeof native.comboboxNotifications === 'function' &&
      typeof native.pollComboboxNotificationV1 === 'function' &&
      native.comboboxNotifications(this.handle);
  }
  supports_combobox_callbacks() {
    this._alive();
    return typeof native.pollTypedDispatchEvent === 'function' &&
      typeof native.comboboxCallbackNotifications === 'function' &&
      native.comboboxCallbackNotifications(this.handle);
  }
  poll_combobox_notification_v1() {
    this._alive();
    if (typeof native.pollComboboxNotificationV1 !== 'function')
      throw new Error('ComboBox notifications unavailable');
    return this._value_notification_v1(native.pollComboboxNotificationV1(this.handle));
  }
  supports_menu_command_notifications() {
    this._alive();
    return typeof native.menuCommandNotifications === 'function' &&
      typeof native.pollMenuCommandNotificationV1 === 'function' &&
      native.menuCommandNotifications(this.handle);
  }
  poll_menu_command_notification_v1() {
    this._alive();
    if (typeof native.pollMenuCommandNotificationV1 !== 'function')
      throw new Error('Menu command notifications unavailable');
    return this._value_notification_v1(native.pollMenuCommandNotificationV1(this.handle));
  }
  supports_command_notifications() {
    return this.interaction_notification_categories_v1()?.includes('command') ?? false;
  }
  interaction_notification_categories_v1() {
    this._alive();
    if (typeof native.interactionNotificationCategories !== 'function' ||
        typeof native.pollInteractionNotificationV1 !== 'function') return undefined;
    const capabilities = native.interactionNotificationCategories(this.handle);
    if (capabilities === undefined) return undefined;
    const categories = interactionValueCategories
      .filter(([tag]) => capabilities.values & (1 << tag)).map(([, name]) => name);
    if (capabilities.buttonGroup) categories.push('button-group-change');
    return Object.freeze(categories);
  }
  poll_interaction_notification_v1() {
    this._alive();
    if (typeof native.pollInteractionNotificationV1 !== 'function')
      throw new Error('Interaction notifications unavailable');
    return this._value_notification_v1(native.pollInteractionNotificationV1(this.handle));
  }
  _poll_value_notification_v1(actions) {
    this._alive();
    if (typeof native.pollValueNotificationV1 !== 'function') throw new Error('V1 notification addon unavailable');
    const raw = actions ? native.pollComponentNotificationV1(this.handle) : native.pollValueNotificationV1(this.handle);
    return this._value_notification_v1(raw);
  }
  _value_notification_v1(raw) {
    if (raw === undefined) return undefined;
    const handle = Object.freeze({slot: raw.slot, generation: raw.generation});
    const selectedHandle = Object.freeze({slot: raw.selectedSlot, generation: raw.selectedGeneration});
    const legacy = Object.freeze({type: raw.type, checkedRaw: raw.checkedRaw, value: raw.value,
      text: raw.text, selectedHandle});
    const common = {schemaVersion: 1, handle, node: this.nodes.get(keyFor(handle)),
      frame: raw.frame, hasFrame: raw.hasFrame, nodeKind: raw.nodeKind, legacy};
    if (raw.groupMode) return Object.freeze({...common, ...buttonGroups.change(this, raw)});
    switch (raw.payloadKind) {
      case attachmentActionTag: return Object.freeze({...common, kind: 'attachment-action',
        action: {1:'open',2:'remove',4:'retry'}[raw.action],
        part: ['unknown','card','remove','media-retry','description-retry'][raw.part],
        source: raw.actionFlags & 4 ? {2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
        eventIndex: raw.actionFlags & 2 ? raw.eventIndex : undefined});
      case dataTableInteractionTag: {
        const evidence = {
          source: raw.interactionFlags & 4 ? {2: 'pointer', 3: 'keyboard', 4: 'accessibility'}[raw.source] : undefined,
          eventIndex: raw.interactionFlags & 2 ? raw.eventIndex : undefined,
        };
        const interaction = {...common, ...evidence, kind: 'data-table-interaction', column: raw.column};
        if (raw.reason === 1) return Object.freeze({...interaction, reason: 'selection',
          phase: 'change', rowKey: raw.rowKey, previousRowKey: raw.previousRowKey,
          previousColumn: raw.previousColumn, mode: ['row', 'column', 'cell'][raw.mode]});
        if (raw.reason === 2) {
          const directions = ['default', 'ascending', 'descending'];
          return Object.freeze({...interaction, reason: 'sort', phase: 'change',
            previousColumn: raw.previousColumn, previousDirection: directions[raw.previousDirection],
            direction: directions[raw.direction]});
        }
        if (raw.reason === 3) return Object.freeze({...interaction, reason: 'activate',
          phase: 'activate', rowKey: raw.rowKey});
        return Object.freeze({...interaction, reason: 'context', phase: 'request',
          rowKey: raw.rowKey, area: raw.area === 1 ? 'cell' : 'column-header'});
      }
      case dataTableSetTag: return Object.freeze({...common, kind: 'data-table-selection-set',
        phase: 'change', mode: tableSelectionModes[raw.mode],
        previousPrimary: Object.freeze({rowKey: raw.previousRowKey, column: raw.previousColumn}),
        primary: Object.freeze({rowKey: raw.rowKey, column: raw.column}),
        previous: Object.freeze(raw.previousSet.map(Object.freeze)),
        value: Object.freeze(raw.valueSet.map(Object.freeze)),
        source: raw.selectionSetFlags & 4 ? {2: 'pointer', 3: 'keyboard', 4: 'accessibility'}[raw.source] : undefined,
        eventIndex: raw.selectionSetFlags & 2 ? raw.eventIndex : undefined});
      case dataTableRowHeaderTag: {
        const activate = raw.reason === 1;
        return Object.freeze({...common, kind: 'data-table-row-header', rowKey: raw.rowKey,
          reason: activate ? 'activate' : 'context', phase: activate ? 'activate' : 'request',
          source: raw.rowHeaderFlags & 4 ? {2: 'pointer', 3: 'keyboard', 4: 'accessibility'}[raw.source] : undefined,
          eventIndex: raw.rowHeaderFlags & 2 ? raw.eventIndex : undefined});
      }
      case dataTableGeometryTag: {
        const geometry = {...common, kind: 'data-table-geometry', phase: 'change', column: raw.column,
          source: raw.geometryFlags & 4 ? {2: 'pointer', 3: 'keyboard'}[raw.source] : undefined,
          eventIndex: raw.geometryFlags & 2 ? raw.eventIndex : undefined};
        return raw.reason === 1
          ? Object.freeze({...geometry, reason: 'width', previousWidth: raw.previousWidth, width: raw.width})
          : Object.freeze({...geometry, reason: 'move', previousIndex: raw.previousIndex, index: raw.index});
      }
      case disclosureTag: {
        const ownerHandle = Object.freeze({slot: raw.ownerSlot, generation: raw.ownerGeneration});
        const ownerNode = this.nodes.get(keyFor(ownerHandle));
        return Object.freeze({...common, kind: 'disclosure-change', ownerHandle, ownerNode,
          previous: Boolean(raw.previous), expanded: Boolean(raw.expanded),
          source: raw.disclosureFlags & 4 ? {2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
          eventIndex: raw.disclosureFlags & 2 ? raw.eventIndex : undefined});
      }
      case 9: {
        const dialogHandle = Object.freeze({slot: raw.dialogSlot, generation: raw.dialogGeneration});
        return Object.freeze({...common, kind: 'dialog-action', dialogHandle,
          dialog: this.nodes.get(keyFor(dialogHandle)),
          role: ['confirm', 'cancel', 'close'][raw.role - 1],
          source: raw.actionFlags & 4 ? {2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
          eventIndex: raw.actionFlags & 2 ? raw.eventIndex : undefined});
      }
      case 10: return Object.freeze({...common, kind: 'dialog-close', result: raw.result,
        cause: ['confirm', 'cancel', 'close-icon', 'escape', 'outside-press', 'request'][raw.cause - 1],
        source: raw.closeFlags & 4 ? {2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
        eventIndex: raw.closeFlags & 2 ? raw.eventIndex : undefined});
      case comboboxTag: return Object.freeze({...common, kind: 'combobox-change',
        reason: raw.reason === 1 ? 'query' : 'selection', query: raw.text, selectedHandle,
        selectedNode: this.nodes.get(keyFor(selectedHandle))});
      case menuCommandTag: return Object.freeze({...common, kind: 'menu-command', commandHandle: selectedHandle,
        commandNode: this.nodes.get(keyFor(selectedHandle)),
        source: raw.commandFlags & 4 ? {2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
        eventIndex: raw.commandFlags & 2 ? raw.eventIndex : undefined});
      case dateTag: return Object.freeze({...common, kind: 'date-change',
        date: Object.freeze([raw.year, raw.month, raw.day])});
      case timeTag: return Object.freeze({...common, kind: 'time-change',
        time: Object.freeze([raw.hour, raw.minute, raw.second])});
      case colorTag: return Object.freeze({...common, kind: 'color-change', rgba: raw.rgba});
      case commandTag: {
        const relatedHandle = Object.freeze({slot: raw.relatedSlot, generation: raw.relatedGeneration});
        return Object.freeze({...common, kind: 'command', reason: ['query', 'selection', 'activate'][raw.reason - 1],
          relatedHandle, relatedNode: this.nodes.get(keyFor(relatedHandle)),
          query: raw.reason === 3 ? undefined : raw.text,
          source: raw.commandFlags & 4 ? {1:'programmatic',2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
          eventIndex: raw.commandFlags & 2 ? raw.eventIndex : undefined});
      }
      case treeChangeTag: {
        const relatedHandle = Object.freeze({slot: raw.relatedSlot, generation: raw.relatedGeneration});
        const relatedNode = this.nodes.get(keyFor(relatedHandle));
        const evidence = {
          source: raw.treeFlags & 4 ? {2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
          eventIndex: raw.treeFlags & 2 ? raw.eventIndex : undefined,
        };
        if (raw.reason === 1) {
          return Object.freeze({...common, ...evidence, kind: 'tree-change', reason: 'selection',
            previousHandle: relatedHandle, previousNode: relatedNode, selectedHandle,
            selectedNode: this.nodes.get(keyFor(selectedHandle))});
        }
        return Object.freeze({...common, ...evidence, kind: 'tree-change', reason: 'expansion',
          treeHandle: relatedHandle, treeNode: relatedNode, expanded: raw.checkedRaw === 1});
      }
      case treeActivationTag: {
        const treeHandle = Object.freeze({slot: raw.treeSlot, generation: raw.treeGeneration});
        return Object.freeze({...common, kind: 'tree-activation', treeHandle,
          treeNode: this.nodes.get(keyFor(treeHandle)),
          source: raw.treeFlags & 4 ? {2:'pointer',3:'keyboard',4:'accessibility'}[raw.source] : undefined,
          eventIndex: raw.treeFlags & 2 ? raw.eventIndex : undefined});
      }
      case 19: return Object.freeze({...common, kind: 'input-submit',
        text: raw.submitFlags & 8 ? raw.text : undefined,
        source: raw.submitFlags & 4 ? 'keyboard' : undefined,
        eventIndex: raw.submitFlags & 2 ? raw.eventIndex : undefined,
        modifiers: raw.submitFlags & 2 ? raw.modifiers : undefined});
      case 0: return Object.freeze({...common, kind: 'activation'});
      case 1: return Object.freeze({...common, kind: 'boolean-change', value: raw.booleanValue});
      case scalarChangeTag: return Object.freeze({...common, kind: 'scalar-change', value: raw.value});
      case textChangeTag: return Object.freeze({...common, kind: 'text-change', text: raw.text});
      case selectionChangeTag: return Object.freeze({...common, kind: 'selection-change', selectedHandle,
        selectedNode: this.nodes.get(keyFor(selectedHandle))});
      case 5: return Object.freeze({...common, kind: 'table-change', reason: raw.reason === 1 ? 'selection' : 'sort',
        row: raw.row, column: raw.column, sortColumn: raw.sortColumn, sortDirection: raw.sortDirection});
      case 6: return Object.freeze({...common, kind: 'surface-close', result: raw.result});
      default: return Object.freeze({...common, kind: 'legacy', selectedNode: this.nodes.get(keyFor(selectedHandle))});
    }
  }
  _dispatch() {
    if(this.sliderDispatching)throw new Error('nested controlled Slider dispatch unavailable');
    if(this.localizedTimeDispatching)throw new Error('nested localized TimeField dispatch unavailable');
    let delivered = 0;
    const dialogCategories = this.dialogDispatchCategories;
    const typedCategories = this[TYPED_DISPATCH_CATEGORIES] |
      (this[SCALAR_CHANGE_OWNERS].size ? scalarCategory : 0) |
      (this[TEXT_CHANGE_OWNERS].size ? textCategory : 0) |
      (this[SELECTION_CHANGE_OWNERS].size ? selectionCategory : 0);
    const booleanDispatch = this[BOOLEAN_DISPATCH];
    const requestedCategories = typedCategories | dialogCategories |
      (this.inputSubmitEvents ? inputSubmitCategory : 0);
    while (true) {
      let event;
      if (typedCategories & (scalarCategory | textCategory | selectionCategory | pickerCategories | comboboxCategory |
        treeChangeCategory | treeActivationCategory | attachmentActionCategory | disclosureCategory |
        dataTableInteractionCategory | dataTableGeometryCategory | dataTableSetCategory |
        dataTableRowHeaderCategory)) {
        event = native.pollTypedDispatchEvent(this.handle, requestedCategories);
      } else if (typedCategories & commandCategory) {
        event = native.pollCommandDispatchEvent(this.handle, requestedCategories);
      } else if (typedCategories) {
        event = native.pollMenuDispatchEvent(this.handle, requestedCategories);
      } else if (dialogCategories) {
        event = native.pollDialogDispatchEvent(this.handle, requestedCategories);
      } else if (booleanDispatch && !this.inputSubmitEvents) {
        event = native.pollBooleanDispatchEvent(this.handle, this.buttonGroupEvents);
      } else {
        event = this.inputSubmitEvents ? native.pollInputSubmitDispatchEvent(this.handle) :
          this.buttonGroupEvents ? native.pollButtonGroup(this.handle, false) : native.poll(this.handle);
      }
      if (event === undefined) break;
      const node = this.nodes.get(keyFor(event));
      let callbackOwner = node;
      let typedCallback;
      if (booleanDispatch && event.payloadKind === booleanChangeTag) {
        typedCallback = node?.[BOOLEAN_CHANGE_CALLBACK];
        if (typedCallback &&
            (event.nodeKind !== node.kind || !event.slot || !event.generation ||
             event.text.length || event.selectedSlot || event.selectedGeneration ||
             event.checkedRaw !== Number(event.booleanValue)))
          throw new Error('invalid V1 boolean payload');
      } else if ((typedCategories & scalarCategory) && event.payloadKind === scalarChangeTag) {
        typedCallback = node?.[SCALAR_CHANGE_CALLBACK];
        if (typedCallback &&
            (event.nodeKind !== node.kind || !event.slot || !event.generation ||
             event.text.length || event.selectedSlot || event.selectedGeneration))
          throw new Error('invalid V1 scalar payload');
      } else if ((typedCategories & textCategory) && event.payloadKind === textChangeTag) {
        typedCallback = node?.[TEXT_CHANGE_CALLBACK];
        if (typedCallback &&
            (event.nodeKind !== node.kind || !event.slot || !event.generation ||
             event.selectedSlot || event.selectedGeneration || Buffer.byteLength(event.text) > 4096))
          throw new Error('invalid V1 text payload');
      } else if ((typedCategories & selectionCategory) && event.payloadKind === selectionChangeTag) {
        typedCallback = node?.[SELECTION_CHANGE_CALLBACK];
        if (typedCallback &&
            (event.nodeKind !== node.kind || !event.slot || !event.generation ||
             event.text.length || event.value !== event.selectedSlot))
          throw new Error('invalid V1 selection payload');
      } else if (typedCategories & pickerCategories & (1 << event.payloadKind)) {
        typedCallback = node?.[PICKER_CHANGE_CALLBACK];
      } else if ((typedCategories & comboboxCategory) && event.payloadKind === comboboxTag) {
        typedCallback = node?.[COMBOBOX_CHANGE_CALLBACK];
      } else if ((typedCategories & commandCategory) && event.payloadKind === commandTag) {
        if (event.reason === 3) {
          callbackOwner = node && this.nodes.get(keyFor({
            slot: event.relatedSlot, generation: event.relatedGeneration,
          }));
          typedCallback = callbackOwner?.[COMMAND_ACTIVATE_CALLBACK];
        } else {
          typedCallback = node?.[COMMAND_CHANGE_CALLBACK];
        }
      } else if ((typedCategories & menuCommandCategory) && event.payloadKind === menuCommandTag) {
        typedCallback = node?.[MENU_COMMAND_CALLBACK];
      } else if ((typedCategories & attachmentActionCategory) && event.payloadKind === attachmentActionTag) {
        typedCallback = node?.[ATTACHMENT_ACTION_CALLBACK];
      } else if (event.payloadKind === dataTableInteractionTag) {
        typedCallback = node?.[DATA_TABLE_INTERACTION_CALLBACK];
        if (!typedCallback) continue;
      } else if (event.payloadKind === dataTableSetTag) {
        typedCallback = node?.[DATA_TABLE_SELECTION_SET_CALLBACK];
        if (!typedCallback) continue;
      } else if (event.payloadKind === dataTableRowHeaderTag) {
        typedCallback = node?.[DATA_TABLE_ROW_HEADER_CALLBACK];
        if (!typedCallback) continue;
      } else if (event.payloadKind === dataTableGeometryTag) {
        typedCallback = node?.[DATA_TABLE_COLUMN_CALLBACK];
        if (!typedCallback) continue;
      } else if ((typedCategories & disclosureCategory) && event.payloadKind === disclosureTag) {
        callbackOwner = node && this.nodes.get(keyFor({
          slot: event.ownerSlot, generation: event.ownerGeneration,
        }));
        typedCallback = callbackOwner?.[DISCLOSURE_CHANGE_CALLBACK];
      } else if ((typedCategories & treeChangeCategory) && event.payloadKind === treeChangeTag) {
        if (event.reason === 2) {
          callbackOwner = node && this.nodes.get(keyFor({
            slot: event.relatedSlot, generation: event.relatedGeneration,
          }));
        }
        typedCallback = callbackOwner?.[TREE_CHANGE_CALLBACK];
      } else if ((typedCategories & treeActivationCategory) && event.payloadKind === treeActivationTag) {
        callbackOwner = node && this.nodes.get(keyFor({
          slot: event.treeSlot, generation: event.treeGeneration,
        }));
        typedCallback = callbackOwner?.[TREE_ACTIVATE_CALLBACK];
      } else if (dialogCategories) {
        typedCallback = dialogs.callback(node, event, dialogCategories);
      }
      const frame = Number(event.frame);
      if (typedCallback) {
        typedCallback.call(callbackOwner, this._value_notification_v1(event));
        delivered++;
      } else if (event.type === 1 && node?.clickValue) {
        node.clickValue({node, frame});
        delivered++;
      } else if (event.type === 2 && node?.changeValue) {
        const change = {node, frame, checked: event.checked ?? Boolean(event.checkedRaw),
          value: event.value, text: event.text,
          selectedHandle: {slot: event.selectedSlot, generation: event.selectedGeneration}};
        node.changeValue(event.groupMode ? Object.freeze({...change,
          selectedHandle: Object.freeze(change.selectedHandle), ...buttonGroups.change(this, event)}) : change);
        delivered++;
      } else if (event.type === 3 && node?.closeValue) {
        node.closeValue({node, frame, result: event.value});
        delivered++;
      } else if (event.type === 4 && node?.[SUBMIT_CALLBACK]) {
        node[SUBMIT_CALLBACK](this._value_notification_v1(event));
        delivered++;
      }
      if (this.disposed || this.closed) break;
    }
    if(this.sliderEnabled && !this.closed && !this.disposed)delivered+=sliderModels.dispatch(this);
    if(this.localizedTimeEnabled && !this.closed && !this.disposed)delivered+=localizedTimes.dispatch(this);
    return delivered;
  }
  supports_boolean_change_callbacks() {
    this._alive();
    return typeof native.pollBooleanDispatchEvent === 'function' &&
      typeof native.booleanChangeCallbacksSupported === 'function' &&
      native.booleanChangeCallbacksSupported(this.handle);
  }
  supports_scalar_change_callbacks() {
    this._alive();
    return (typedCallbackMask(this) & scalarCategory) !== 0;
  }
  supports_text_change_callbacks() {
    this._alive();
    return (typedCallbackMask(this) & textCategory) !== 0;
  }
  supports_selection_change_callbacks() {
    this._alive();
    return (typedCallbackMask(this) & selectionCategory) !== 0;
  }
  supports_icon_presentation() { return iconBadges.supported(this, 'iconNode'); }
  supports_configured_badge() { return iconBadges.supported(this, 'configuredBadge'); }
  supports_icon_resources() { return icons.supports(this); }
  icon_resource(source, limits) { return new icons.IconResource(this, source, limits); }
  default_icon_limits() { return icons.defaultLimits(this); }
  icon_catalog_count() { return icons.catalogCount(this); }
  icon_catalog_entry(index) { return icons.catalogEntry(this, index); }
  query_icon(name) { return icons.query(this, name); }
  copy_icon_asset(name) { return icons.copyAsset(this, name); }
  supports_keyed_data_table() {
    this._alive();
    return typeof native.supportsKeyedDataTable === 'function' && native.supportsKeyedDataTable();
  }
  data_table_max_row_capacity() {
    this._alive();
    if (typeof native.maxMatrixCapacity === 'function' && typeof native.setMatrixCapacity === 'function')
      return native.maxMatrixCapacity() || undefined;
    return undefined;
  }
  supports_data_table_interactions() {
    this._alive();
    return typeof native.setDataTableInteractions === 'function' &&
      typeof native.supportsDataTableInteractions === 'function' &&
      native.supportsDataTableInteractions() && Boolean(typedCallbackMask(this) & dataTableInteractionCategory);
  }
  supports_data_table_columns() {
    this._alive();
    return typeof native.configureTableColumns === 'function' &&
      typeof native.getTableColumnLayout === 'function' &&
      typeof native.supportsTableColumns === 'function' && native.supportsTableColumns();
  }
  supports_data_table_column_events() {
    this._alive();
    return typeof native.setTableColumnEvents === 'function' &&
      typeof native.supportsTableColumnEvents === 'function' &&
      native.supportsTableColumnEvents() && Boolean(typedCallbackMask(this) & dataTableGeometryCategory);
  }
  supports_data_table_content() {
    this._alive();
    return typeof native.supportsTableContent === 'function' &&
      typeof native.tableContent === 'function' && native.supportsTableContent(this.handle);
  }
  supports_data_table_loading() {
    this._alive();
    return typeof native.setTableLoading === 'function' &&
      typeof native.supportsTableLoading === 'function' && native.supportsTableLoading();
  }
  supports_data_table_column_pinning() {
    this._alive();
    return typeof native.supportsTableColumnPinning === 'function' &&
      typeof native.pinTableColumns === 'function' &&
      typeof native.tablePinnedColumnCount === 'function' && native.supportsTableColumnPinning();
  }
  supports_data_table_row_headers() {
    this._alive();
    return typeof native.supportsTableRowHeaders === 'function' &&
      typeof native.configureTableRowHeaders === 'function' &&
      typeof native.tableRowHeaderBounds === 'function' && native.supportsTableRowHeaders();
  }
  supports_data_table_row_header_events() {
    this._alive();
    return typeof native.setTableRowHeaderEvents === 'function' &&
      typeof native.supportsTableRowHeaderEvents === 'function' &&
      native.supportsTableRowHeaderEvents() && Boolean(typedCallbackMask(this) & dataTableRowHeaderCategory);
  }
  supports_data_table_multi_selection() {
    this._alive();
    return typeof native.supportsTableMultiSelection === 'function' &&
      typeof native.configureTableMultiSelection === 'function' &&
      typeof native.getTableSelectionSet === 'function' &&
      typeof native.replaceTableSelectionSet === 'function' && native.supportsTableMultiSelection();
  }
  supports_data_table_selection_set_events() {
    this._alive();
    return typeof native.setTableSelectionSetEvents === 'function' &&
      Boolean(typedCallbackMask(this) & dataTableSetCategory);
  }
  supports_data_table_paging() {
    this._alive();
    return typeof native.supportsDataTablePaging === 'function' &&
      typeof native.configureDataTableLoadMore === 'function' &&
      typeof native.pollDataTableLoadMore === 'function' && native.supportsDataTablePaging();
  }
  supports_pagination_custom_size() { return paginationOptions.supportsCustom(this); }
  supports_radio_paint() {
    this._alive();
    return typeof native.supportsRadioPaint === 'function' && typeof native.setRadioPaint === 'function' && native.supportsRadioPaint();
  }
  supports_button_paint() {
    this._alive();
    return typeof native.supportsButtonPaint === 'function' &&
      typeof native.setButtonPaint === 'function' && native.supportsButtonPaint();
  }
  supports_responsive_notifications() {
    this._alive();
    return typeof native.supportsResponsiveNotifications === 'function' &&
      typeof native.setResponsiveNotifications === 'function' && native.supportsResponsiveNotifications();
  }
  set_responsive_notifications(enabled) {
    this._alive();
    if (typeof enabled !== 'boolean') throw new TypeError('enabled must be boolean');
    if (!this.supports_responsive_notifications()) throw new Error('responsive notifications unavailable in this bridge');
    native.setResponsiveNotifications(this.handle, enabled);
    return this;
  }
  supports_stepper_fill() {
    this._alive();
    return typeof native.supportsStepperFill==='function' && typeof native.setStepperFill==='function' && native.supportsStepperFill();
  }
  supports_stepper_wrapped_fill() {
    this._alive();
    return typeof native.supportsStepperWrappedFill==='function' && typeof native.setStepperWrappedFill==='function' && native.supportsStepperWrappedFill();
  }
  supports_stepper_centered_fill() {
    this._alive();
    return typeof native.supportsStepperCenteredFill==='function' && typeof native.setStepperCenteredFill==='function' && native.supportsStepperCenteredFill();
  }
  supports_carousel_axis() {
    this._alive();
    return typeof native.supportsCarouselAxis === 'function' &&
      typeof native.setCarouselAxis === 'function' && native.supportsCarouselAxis();
  }
  supports_carousel_control_sizes() {
    this._alive();
    return typeof native.supportsCarouselControlSizes === 'function' &&
      typeof native.setCarouselControlSizes === 'function' && native.supportsCarouselControlSizes();
  }
  supports_carousel_controls() {
    this._alive();
    return typeof native.supportsCarouselControls === 'function' &&
      typeof native.setCarouselControls === 'function' && native.supportsCarouselControls();
  }
  supports_carousel_looping() {
    this._alive();
    return typeof native.supportsCarouselLooping === 'function' &&
      typeof native.setCarouselLooping === 'function' && native.supportsCarouselLooping();
  }
  supports_carousel_navigation() {
    this._alive();
    return typeof native.supportsCarouselNavigation === 'function' &&
      typeof native.carouselAdjacent === 'function' && typeof native.carouselStep === 'function' &&
      native.supportsCarouselNavigation();
  }
  supports_carousel_fit() {
    this._alive();
    return typeof native.supportsCarouselFit === 'function' &&
      typeof native.setCarouselFit === 'function' && native.supportsCarouselFit();
  }
  supports_carousel_basis() {
    this._alive();
    return typeof native.supportsCarouselBasis === 'function' &&
      typeof native.setCarouselBasis === 'function' && native.supportsCarouselBasis();
  }
  supports_radio_motion() {
    this._alive();
    return typeof native.supportsRadioMotion === 'function' &&
      typeof native.setRadioMotion === 'function' && native.supportsRadioMotion();
  }
  supports_button_focus() {
    this._alive();
    return typeof native.supportsButtonFocus === 'function' &&
      typeof native.setButtonFocus === 'function' && native.supportsButtonFocus(this.handle);
  }
  supports_button_groups() {
    this._alive();
    return Boolean(buttonGroups.versions() & 1);
  }
  supports_button_group_selection() {
    this._alive();
    return Boolean(buttonGroups.versions() & 2);
  }
  supports_radio_tab_index() {
    this._alive();
    return typeof native.supportsRadioTabIndex === 'function' &&
      typeof native.setRadioTabIndex === 'function' && native.supportsRadioTabIndex();
  }
  supports_radio_item_content() {
    this._alive();
    return typeof native.supportsRadioItemContent === 'function' &&
      typeof native.setRadioItemContent === 'function' && native.supportsRadioItemContent();
  }
  supports_text_defaults() {
    this._alive();
    return typeof native.supportsTextDefaults === 'function' &&
      typeof native.setTextDefaults === 'function' && native.supportsTextDefaults(this.handle);
  }
  supportsKbdStyle() {
    this._alive();
    return typeof native.supportsKbdStyle === 'function' && typeof native.setKbdStyle === 'function' && native.supportsKbdStyle();
  }
  supportsKbdStroke() {
    this._alive();
    return typeof native.supportsKbdStroke === 'function' && typeof native.setKbdStroke === 'function' && native.supportsKbdStroke();
  }
  supports_radio_tooltip() {
    this._alive();
    return typeof native.supportsRadioTooltip === 'function' &&
      typeof native.setRadioTooltip === 'function' && native.supportsRadioTooltip();
  }
  supports_disclosure_title_state() { return disclosures.supportsTitle(this); }
  supports_disclosure_heading() { return disclosures.supportsHeading(this); }
  supports_disclosure_divider() { return disclosures.supportsDivider(this); }
  supports_disclosure_presentation() { return disclosures.supports(this); }
  supports_carousel_slots() {
    this._alive();
    return typeof native.carouselSlots === 'function' && typeof native.carouselSlot === 'function' && native.carouselSlots(this.handle);
  }
  supports_notification_card_style() {
    this._alive();
    return typeof native.supportsNotificationCardStyle === 'function' &&
      typeof native.setNotificationCardStyle === 'function' && native.supportsNotificationCardStyle(this.handle);
  }
  supports_notification_close_style() {
    this._alive();
    return typeof native.supportsNotificationCloseStyle === 'function' &&
      typeof native.setNotificationCloseStyle === 'function' && native.supportsNotificationCloseStyle(this.handle);
  }
  supports_notification_auto_hide() {
    this._alive();
    return typeof native.notificationAutoHide === 'function' && typeof native.setNotificationAutoHide === 'function' && native.notificationAutoHide(this.handle);
  }
  supports_notification_action() {
    this._alive();
    return typeof native.notificationActions === 'function' && typeof native.notificationAction === 'function' &&
      native.notificationActions(this.handle);
  }
  supports_attachment_slots() {
    this._alive();
    return typeof native.attachmentSlots === 'function' && typeof native.attachmentSlot === 'function' &&
      native.attachmentSlots(this.handle);
  }
  supports_notification_slots() {
    this._alive();
    return typeof native.notificationSlots === 'function' && typeof native.notificationSlot === 'function' &&
      native.notificationSlots(this.handle);
  }
  supports_notification_slot_kind(kind) {
    if (!this.supports_notification_slots() ||
        !Number.isInteger(kind) || kind < 0 || kind > 0xffffffff) return false;
    const supported = native.notificationSlotKind?.(this.handle, kind);
    return supported ?? legacyNotificationContentKinds.has(kind);
  }
  supports_attachment_options() { return attachments.supports(this); }
  supports_attachment_preview() { return attachments.supports(this,true); }
  supports_rating_options() { return ratingOptions.supports(this); }
  supports_dialog_composition() { return dialogs.supports(this); }
  supports_popover_options() { return popoverOptions.supports(this); }
  supports_input_layout() {
    this._alive();
    return typeof native.inputLayout === 'function' && native.inputLayout(this.handle, 0);
  }
  supports_edit_shortcuts() {
    this._alive();
    return typeof native.supportsEditShortcuts === 'function' &&
      typeof native.setSuppressedEditKeys === 'function' && native.supportsEditShortcuts(this.handle);
  }
  supports_input_submit() {
    this._alive();
    return typeof native.supportsInputSubmit === 'function' && typeof native.setInputSubmit === 'function' &&
      typeof native.pollInteractionNotificationV1 === 'function' &&
      typeof native.pollInputSubmitDispatchEvent === 'function' && native.supportsInputSubmit(this.handle);
  }
  supports_textarea_layout() {
    this._alive();
    return typeof native.textareaLayout === 'function' && native.textareaLayout(this.handle, 0);
  }
  supports_popover_secondary_trigger() { return popoverOptions.supportsSecondaryTrigger(this); }
  supports_pagination_options() { return paginationOptions.supports(this); }
  supports_spinner_icon_resource() { return spinners.supportsResource(this); }
  supports_spinner_presentation() { return spinners.supports(this); }
  supports_skeleton_presentation() { return skeletons.supports(this); }
  supports_localized_time_field(){return localizedTimes.supports(this);}
  enable_localized_time_fields(capacity=4096){return localizedTimes.enable(this,capacity);}
  poll_localized_time_change(){if(this.localizedTimeDispatching)throw new Error('poll unavailable during localized TimeField callback');return localizedTimes.poll(this);}
  dispatch_localized_time_changes(){return localizedTimes.dispatch(this);}
  supports_slider_model(){this._alive();return sliderModels.supports(this);}
  enable_slider_requests(capacity=4096){return sliderModels.enable(this,capacity);}
  poll_slider_request(){return sliderModels.poll(this);}
  accept_slider_request(receipt,value){sliderModels.accept(this,receipt,value);}
  dispatch_slider_requests(){if(this.localizedTimeDispatching)throw new Error('nested typed dispatch unavailable');return sliderModels.dispatch(this);}
  run(afterFrame) {
    if(this.sliderDispatching)throw new Error('run unavailable during controlled Slider callback');
    if(this.localizedTimeDispatching)throw new Error('run unavailable during localized TimeField callback');
    this._alive();
    if (afterFrame !== undefined && typeof afterFrame !== 'function')
      throw new TypeError('after-frame hook must be a function');
    if (this.running || this.timer) throw new Error('app is already running');
    this.running = true;
    try {
      native.run(this.handle, () => {
        this._dispatch();
        if (afterFrame && !this.disposed && !this.closed) afterFrame(this);
      });
    }
    finally { this.running = false; }
    return this;
  }
  start(fps = 60) {
    this._alive(); positive(fps, 'fps');
    if (this.timer || this.running) throw new Error('app is already running');
    const interval = 1000 / fps;
    this.timer = setInterval(() => { try { this.step(1 / fps); } catch (error) {
      this.stop();
      if (error.message === 'closed') { this.dispose(); return; }
      process.nextTick(() => { throw error; });
    } }, interval);
    return this;
  }
  set_window_visible(visible) {this._alive();if(typeof visible!=="boolean")throw new TypeError("visible must be boolean");native.setWindowVisible(this.handle,visible?1:0);return this;}
  window_visible() {this._alive();return native.getWindowVisible(this.handle);}
  clipboard_set(text) {this._alive();if(typeof text!=="string"||text.includes("\0")||Buffer.byteLength(text)>65536)throw new TypeError("clipboard accepts UTF-8 text up to 65536 bytes without NUL");native.setClipboard(this.handle,text);return this;}
  clipboard_get() {this._alive();return native.getClipboard(this.handle);}
  theme_presets() {this._alive();return native.themePresets();}
  theme_preset(index) {this._alive();if(!Number.isInteger(index)||index<0||index>0xffffffff)throw new TypeError("invalid theme index");native.setThemePreset(this.handle,index);return this;}
  current_theme_preset() {this._alive();return native.getThemePreset(this.handle);}
  stop() { if (this.timer) { clearInterval(this.timer); this.timer = null; } return this; }
  #releaseBuilderNode(node) {
    localizedTimes.release(node);
    iconBadges.release(node);
    ratingOptions.release(node);
    dialogs.release(node);
    if (node[BOOLEAN_CHANGE_CALLBACK]) node[BOOLEAN_CHANGE_CALLBACK] = null;
    if (node[SCALAR_CHANGE_CALLBACK]) {
      this[SCALAR_CHANGE_OWNERS].delete(node);
      node[SCALAR_CHANGE_CALLBACK] = null;
    }
    if (node[TEXT_CHANGE_CALLBACK]) {
      this[TEXT_CHANGE_OWNERS].delete(node);
      node[TEXT_CHANGE_CALLBACK] = null;
    }
    if (node[SELECTION_CHANGE_CALLBACK]) {
      this[SELECTION_CHANGE_OWNERS].delete(node);
      node[SELECTION_CHANGE_CALLBACK] = null;
    }
    if (node[PICKER_CHANGE_CALLBACK]) node[PICKER_CHANGE_CALLBACK] = null;
    if (node[COMBOBOX_CHANGE_CALLBACK]) node[COMBOBOX_CHANGE_CALLBACK] = null;
    if (node[MENU_COMMAND_CALLBACK]) node[MENU_COMMAND_CALLBACK] = null;
    if (node[ATTACHMENT_ACTION_CALLBACK]) node[ATTACHMENT_ACTION_CALLBACK] = null;
    if (node[DISCLOSURE_CHANGE_CALLBACK]) node[DISCLOSURE_CHANGE_CALLBACK] = null;
    if (node[DATA_TABLE_INTERACTION_CALLBACK]) node[DATA_TABLE_INTERACTION_CALLBACK] = null;
    if (node[DATA_TABLE_COLUMN_CALLBACK]) node[DATA_TABLE_COLUMN_CALLBACK] = null;
    node[DATA_TABLE_ROW_HEADER_CALLBACK] = null;
    if (node[DATA_TABLE_SELECTION_SET_CALLBACK]) node[DATA_TABLE_SELECTION_SET_CALLBACK] = null;
    if (node[COMMAND_CHANGE_CALLBACK]) node[COMMAND_CHANGE_CALLBACK] = null;
    if (node[COMMAND_ACTIVATE_CALLBACK]) node[COMMAND_ACTIVATE_CALLBACK] = null;
    if (node[TREE_CHANGE_CALLBACK]) node[TREE_CHANGE_CALLBACK] = null;
    if (node[TREE_ACTIVATE_CALLBACK]) node[TREE_ACTIVATE_CALLBACK] = null;
    if (node.kind === 81) node.requestValue = null;
  }
  close() {
    this._alive();
    this.stop();
    native.close(this.handle);
    this.closed = true;
    for (const node of this.nodes.values()) this.#releaseBuilderNode(node);
    return this;
  }
  dispose() {
    if (this.disposed) return;
    this.stop();
    native.dispose(this.handle);
    this.disposed = true;
    for (const node of this.nodes.values()) this.#releaseBuilderNode(node);
    this.nodes.clear();
  }
}
module.exports = {dialog_slot,carousel_slot,RadioPaintLayer,radio_item:item,ShadowPart,BoxShadow,ShadowStyle,ShadowKind,ShadowPreset,CornerRadii,App,row,column,label,button,checkbox,radio,switch: switch_control,switch_control,toggle,slider,progress,badge,input,textarea,number_input,collapsible,alert,radio_group,tabs,accordion,item,select,combobox,dropdown_button,dialog,alert_dialog,sheet,popover,tooltip,hover_card,avatar,bubble,empty_view,group_box,kbd,kbdStroke,skeleton,spinner,tag,marker,shimmer,list_view,menu,pagination,rating,stepper,description_list,scrollable,status_bar,toolbar,title_bar,icon,message,attachment,attachment_slot,image,tree,time_field,color_picker,calendar,date_picker,otp_input,form,input_group,notification,focus_trap,message_scroller,carousel,resizable,text_view,editor,chart,table,data_table,data_table_content,plot,command,virtual_list,sidebar,root_view,speech,questionnaire,dock,settings};

Object.assign(module.exports, sliderModels.exports);
module.exports.button_group = buttonGroups.buttonGroup;
module.exports.ButtonPaintPhase = ButtonPaintPhase;
module.exports.notification_slot = notification_slot;

Object.assign(module.exports, localizedTimes.exports, skeletons.exports, icons.exports, iconBadges.exports);
module.exports.RotatingSpinner = spinners.exports.RotatingSpinner;
module.exports.rotating_spinner = spinners.exports.rotating_spinner;
