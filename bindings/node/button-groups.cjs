// SPDX-License-Identifier: MIT
'use strict';

module.exports = (native, Node, NODE, keyFor, focusModes) => {
  const kind = 83;
  const maxChildren = 256;
  const modes = ['action', 'single', 'multiple'];
  const sources = {2: 'pointer', 3: 'keyboard', 4: 'accessibility'};
  const unsupported = 'ButtonGroup requires a compatible bridge';
  const selectionUnavailable = 'ButtonGroup selection requires a compatible bridge';

  function versions() {
    if (typeof native.buttonGroupVersions !== 'function' ||
        typeof native.configureButtonGroup !== 'function') return 0;
    const offered = native.buttonGroupVersions();
    return ['setButtonGroupSelection', 'getButtonGroupSelection', 'pollButtonGroup']
      .every(name => typeof native[name] === 'function') ? offered : offered & 1;
  }

  function configure(app, group, orientation, focus) {
    app._alive();
    native.configureButtonGroup(app.handle, group[NODE], Number(orientation === 'vertical'), focusModes[focus]);
  }

  function applySelection(app, group, mode, selected) {
    if (!app.supports_button_group_selection()) {
      if (mode !== 'action') throw new Error(selectionUnavailable);
      return;
    }
    native.setButtonGroupSelection(app.handle, group[NODE], modes.indexOf(mode),
      selected.map(child => child[NODE]));
    // Earlier queued snapshots remain typed even after the final group returns to Action.
    if (mode !== 'action') app.buttonGroupEvents = true;
  }

  function selectionValue(mode, selectedButtons) {
    return Object.freeze({mode, selectedButtons: Object.freeze(selectedButtons)});
  }

  class ButtonGroup extends Node {
    constructor(key) {
      super(kind);
      if (key !== undefined) this.key(key);
      this.groupOrientation = 'horizontal';
      this.groupMode = 'action';
      this.initialSelection = [];
    }
    children(...items) {
      const children = items.flat();
      if (children.some(child => !(child instanceof Node) || child.kind !== 4 || child.parent || child.owner) ||
          new Set(children).size !== children.length)
        throw new TypeError('ButtonGroup requires distinct unattached Button children');
      if (this.childrenValue.length + children.length > maxChildren)
        throw new RangeError('ButtonGroup supports at most 256 children');
      return super.children(...children);
    }
    orientation(value) {
      if (value !== 'horizontal' && value !== 'vertical')
        throw new TypeError('ButtonGroup orientation must be horizontal or vertical');
      if (this.owner) configure(this.owner, this, value, this.buttonFocusValue);
      this.groupOrientation = value;
      return this;
    }
    focus_treatment(mode) {
      if (typeof mode !== 'string' || !Object.hasOwn(focusModes, mode))
        throw new TypeError('focus treatment must be legacy, variant or outer-ring');
      if (this.owner) configure(this.owner, this, this.groupOrientation, mode);
      this.buttonFocusValue = mode;
      return this;
    }
    selection(mode, ...buttons) {
      if (!modes.includes(mode)) throw new TypeError('ButtonGroup mode must be action, single or multiple');
      if ((mode === 'action' && buttons.length) || (mode === 'single' && buttons.length > 1))
        throw new RangeError('ButtonGroup selection count does not fit its mode');
      const children = new Set(this.childrenValue);
      if (buttons.some(button => !children.has(button)) || new Set(buttons).size !== buttons.length)
        throw new TypeError('ButtonGroup selection requires distinct direct children');
      if (this.owner) applySelection(this.owner, this, mode, buttons);
      this.groupMode = mode;
      this.initialSelection = buttons;
      return this;
    }
    current_selection() {
      if (!this.owner)
        return selectionValue(this.groupMode, this.childrenValue.filter(child => this.initialSelection.includes(child)));
      if (!this.owner.supports_button_group_selection()) return selectionValue('action', []);
      const raw = native.getButtonGroupSelection(this.owner.handle, this[NODE]);
      const selected = raw.groupSelected.map(handle => this.owner.nodes.get(keyFor(handle)));
      if (selected.some(child => child?.parent !== this))
        throw new Error('invalid live ButtonGroup child');
      return selectionValue(modes[raw.groupMode], selected);
    }
  }

  function preflight(app, node) {
    if (node.parent?.kind === kind && node.buttonFocusValue !== 'legacy')
      throw new Error('set a grouped Button\'s focus treatment on its ButtonGroup');
    if (node.kind !== kind) return;
    if (!app.supports_button_groups()) throw new Error(unsupported);
    if (node.groupMode !== 'action' && !app.supports_button_group_selection())
      throw new Error(selectionUnavailable);
  }

  function mount(app, node) {
    if (node.kind !== kind) return;
    configure(app, node, node.groupOrientation, node.buttonFocusValue);
    if (node.groupMode !== 'action') applySelection(app, node, node.groupMode, node.initialSelection);
  }

  function removeChild(parent, child) {
    if (parent.kind === kind)
      parent.initialSelection = parent.initialSelection.filter(button => button !== child);
  }

  function change(app, raw) {
    const selectedHandles = Object.freeze(raw.groupSelected.map(handle => Object.freeze(handle)));
    const selectedButtons = Object.freeze(selectedHandles.map(handle => app.nodes.get(keyFor(handle))));
    const activatedHandle = Object.freeze(raw.activatedHandle);
    return {kind: 'button-group-change', mode: modes[raw.groupMode], selectedHandles, selectedButtons,
      activatedHandle, activatedButton: app.nodes.get(keyFor(activatedHandle)),
      source: raw.groupFlags & 4 ? sources[raw.groupSource] : undefined,
      eventIndex: raw.groupFlags & 2 ? raw.groupEventIndex : undefined};
  }

  return {kind, versions, preflight, mount, removeChild, change, buttonGroup: key => new ButtonGroup(key)};
};
