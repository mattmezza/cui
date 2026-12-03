/* SPDX-License-Identifier: MIT */
/* Host-owned bridge: callbacks receive UTF-8 Uint8Array and UTF-8 byte offsets.
 * sync() must use the finalized Core focused configuration, never widget guesses.
 * The proxy is transient by default. A host may present a public
 * committed value for assistive technology. Password proxies always stay transient. */
export function createSecureInputBridge({parent, text, composition, selection, key, focusLost,
                                        changed, id = 'cui-secure-input', readonlyId = id}) {
  const encoder = new TextEncoder();
  let current = null, disposed = false;
  const bytes = value => encoder.encode(value);
  const offset = (value, endpoint) => {
    let n = Math.max(0, Math.min(value.length, endpoint));
    if (n && n < value.length && /[\uD800-\uDBFF]/.test(value[n - 1]) && /[\uDC00-\uDFFF]/.test(value[n])) n--;
    return bytes(value.slice(0, n)).length;
  };
  function clear(element) { element.value = ''; element.setSelectionRange(0, 0); }
  function restore(session) {
    const {element, publicText} = session;
    if (!publicText) { clear(element); return; }
    const {value} = publicText;
    const {start, end, direction} = session.requestedSelection ?? publicText;
    if (element.value !== value) element.value = value;
    if (element.selectionStart !== start || element.selectionEnd !== end ||
        (start !== end && element.selectionDirection !== direction))
      element.setSelectionRange(start, end, direction);
  }
  function publishSelection(session) {
    const {element, publicText} = session;
    if (!selection || !publicText?.byteOffset || session.composing || session.ended ||
        document.activeElement !== element || element.value !== publicText.value) return true;
    const start = element.selectionStart, end = element.selectionEnd;
    const direction = element.selectionDirection === 'backward' ? 'backward' : 'forward';
    const previous = session.requestedSelection ?? publicText;
    if (start === previous.start && end === previous.end &&
        (start === end || direction === previous.direction)) return true;
    const first = publicText.byteOffset(start), last = publicText.byteOffset(end);
    const [anchor, cursor] = direction === 'backward' ? [last, first] : [first, last];
    const queued = anchor !== null && cursor !== null &&
      selection(publicText.committed, anchor, cursor, session.owner, session.generation);
    if (queued) session.requestedSelection = {start, end, direction};
    else restore(session);
    changed();
    return queued;
  }
  function insertedText(session, event) {
    if (event.data != null) return event.data;
    const {element, publicText} = session;
    if (!publicText) return element.value;
    if (!event.inputType?.startsWith('insert')) return '';
    const {start, end} = session.beforeEdit ?? publicText;
    const suffix = publicText.value.slice(end);
    if (!element.value.startsWith(publicText.value.slice(0, start)) ||
        !element.value.endsWith(suffix) || element.value.length < start + suffix.length) return '';
    return element.value.slice(start, element.value.length - suffix.length);
  }
  function emit(session, kind, value = '', anchor = 0, cursor = anchor) {
    composition(kind, bytes(value), offset(value, anchor), offset(value, cursor),
                session.owner, session.generation, session.anchor);
    changed();
  }
  function reset(notify = true) {
    if (!current) return;
    const session = current;
    current = null;
    clear(session.element);
    session.element.remove();
    if (session.composing && notify) emit(session, 'cancel');
  }
  function matchesSession(config) {
    return !!config && !!current && current.owner === config.owner &&
      current.generation === config.generation && current.readonly === !!config.readonly;
  }
  function create(config) {
    const element = document.createElement(config.multiline ? 'textarea' : 'input');
    const session = {element, owner: config.owner, generation: config.generation,
                     readonly: !!config.readonly,
                     anchor: config.anchor ?? null, composing: false, ended: null, serial: 0,
                     publicText: null, requestedSelection: null, beforeEdit: null, preeditStart: 0};
    current = session;
    element.id = session.readonly ? readonlyId : id;
    element.readOnly = session.readonly;
    if (session.anchor) element.tabIndex = -1;
    if (!config.multiline) element.type = config.type === 1 ? 'password' : 'text';
    element.autocomplete = config.purpose === 2 ? 'new-password' : config.purpose === 1 ? 'current-password' : 'off';
    element.spellcheck = false; element.setAttribute('autocorrect', 'off'); element.setAttribute('autocapitalize', 'off');
    element.setAttribute('aria-label', config.label || 'Text input');
    Object.assign(element.style, {position: 'fixed', width: '1px', height: '1px', opacity: '0.01', padding: '0', border: '0'});
    if (session.anchor) session.anchor.after(element);
    else parent.append(element);
    const on = (name, callback) => element.addEventListener(name, event => {
      if (current === session) callback(event);
    });
    on('keydown', event => {
      if (session.composing || event.isComposing || event.keyCode === 229) return;
      if (!session.readonly) publishSelection(session);
      if (key(event, session.owner)) { event.preventDefault(); changed(); }
    });
    on('blur', event => {
      if (session.composing) emit(session, 'cancel');
      session.composing = false; session.ended = null; clear(element);
      focusLost(session.owner, session.generation, event); changed();
    });
    if (session.readonly) {
      on('beforeinput', event => event.preventDefault());
      on('input', () => restore(session));
      return;
    }
    for (const name of ['selectionchange', 'select']) on(name, () => publishSelection(session));
    on('compositionstart', () => {
      publishSelection(session);
      session.composing = true; session.ended = null; session.serial++;
      session.preeditStart = session.publicText ? element.selectionStart : 0;
      emit(session, 'start');
    });
    on('compositionupdate', event => {
      if (!session.composing) {
        session.composing = true;
        session.preeditStart = session.publicText?.start ?? 0;
        emit(session, 'start');
      }
      const value = event.data || '', serial = ++session.serial;
      // Native browser proxy selection is UTF-16. Clamp to the current preedit.
      queueMicrotask(() => {
        if (current === session && session.composing && serial === session.serial)
          emit(session, 'update', value,
               (element.selectionStart ?? value.length) - session.preeditStart,
               (element.selectionEnd ?? value.length) - session.preeditStart);
      });
    });
    on('compositionend', event => {
      if (!session.composing) { restore(session); return; }
      const value = event.data || '';
      session.composing = false;
      const ended = value ? {value} : null;
      session.ended = ended;
      emit(session, value ? 'commit' : 'cancel', value);
      restore(session);
      // beforeinput/input following compositionend belong to that same commit.
      if (ended) setTimeout(() => {
        if (session.ended === ended) session.ended = null;
      }, 0);
    });
    on('beforeinput', event => {
      if (session.publicText && !session.composing && !event.isComposing) {
        // The browser may deliver the edit before its async selectionchange task.
        if (!publishSelection(session)) {
          session.beforeEdit = event.cancelable ? null : {rejected: true};
          event.preventDefault();
          return;
        }
        session.beforeEdit = {start: element.selectionStart, end: element.selectionEnd};
      }
      if (event.inputType === 'insertFromPaste') return; // Browser input event supplies transient text.
      if (!session.composing && session.ended) {
        const duplicate = event.data === session.ended.value ||
          (event.data == null && /Composition/.test(event.inputType));
        if (duplicate) {
          event.preventDefault();
          if (event.cancelable) session.ended = null;
        } else if (event.inputType === 'insertText') session.ended = null;
      }
    });
    on('input', event => {
      // Chromium's accessibility Set Value on a native text field sends a
      // plain form input event. Text editing sends an InputEvent.
      if (session.replaceValue && !(event instanceof InputEvent)) {
        session.replaceValue(element.value);
        if (!session.composing) restore(session);
        return;
      }
      if (session.composing || event.isComposing) return;
      if (session.beforeEdit?.rejected) {
        session.beforeEdit = null;
        restore(session);
        return;
      }
      const value = insertedText(session, event);
      session.beforeEdit = null;
      if (session.ended && (value === session.ended.value || !value)) {
        session.ended = null; restore(session); return;
      }
      if (value) { text(bytes(value), session.owner, session.generation, session.anchor); changed(); }
      restore(session);
    });
    for (const name of ['copy', 'cut']) on(name, event => {
      // A hidden proxy has no committed content. Deny native clipboard extraction
      // as well as forwarding the shortcut to the checked CUI reducer.
      if (config.type === 1) event.preventDefault();
    });
  }
  return {
    sync(config, rect) {
      if (disposed) return;
      if (!config || !config.owner) { reset(); return; }
      if (![0, 1, 2].includes(config.type) || ![0, 1, 2].includes(config.purpose) ||
          ((config.multiline || config.readonly) && (config.type !== 0 || config.purpose !== 0))) {
        reset(); throw new TypeError('Invalid finalized CUI text input configuration');
      }
      if (!matchesSession(config) || current.anchor !== (config.anchor ?? null)) {
        reset();
        create(config);
      }
      const element = current.element;
      current.replaceValue = config.type === 0 && config.purpose === 0 && !config.multiline
        ? config.replaceValue : undefined;
      const publicText = config.type === 0 && config.purpose === 0
        ? config.publicText ?? null : null;
      if (publicText || current.publicText) {
        current.publicText = publicText;
        current.requestedSelection = null;
        if (!current.composing) restore(current);
      }
      if (rect) { element.style.left = `${rect.x}px`; element.style.top = `${rect.y}px`; element.style.height = `${Math.max(1, rect.h)}px`; }
      config.decorate?.(element);
      if (document.activeElement !== element) element.focus({preventScroll: true});
    },
    clipboardSelection() {
      if (!current || current.readonly || current.composing || current.ended) return null;
      const {element, publicText, owner, generation} = current;
      if (!publicText?.byteOffset || document.activeElement !== element ||
          element.value !== publicText.value) return null;
      const start = publicText.byteOffset(element.selectionStart);
      const end = publicText.byteOffset(element.selectionEnd);
      if (start === null || end === null || !publishSelection(current)) return null;
      return {committed: publicText.committed, start, end, owner, generation};
    },
    matchesSession,
    reset, dispose() { reset(); disposed = true; },
    get element() { return current?.element ?? null; }
  };
}
