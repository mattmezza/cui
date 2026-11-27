"""Real queued owning values; synthetic protocol tests are labelled separately."""
import ctypes as C
from dataclasses import FrozenInstanceError
import os
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import cui_bridge as c


def click(app, node):
    click_bounds(app, app.bounds(node))


def click_bounds(app, bounds):
    x, y, w, h = bounds
    app.queue_pointer('down', x + w / 2, y + h / 2)
    app.queue_pointer('up', x + w / 2, y + h / 2)
    app.step()


class ValueNotifications(unittest.TestCase):
    def test_dropdown_command_activation_and_primary_click(self):
        with c.App(width=800, height=800) as app:
            self.assertTrue(app.supports_menu_command_notifications())
            first, second = c.item('first', 'First'), c.item('second', 'Second')
            callbacks = []
            group = c.dropdown_button('group', 'Actions').children(first, second).select(first)
            group.on_change(callbacks.append).on_click(callbacks.append)
            app.mount(c.column().children(group))
            app.step()
            click_bounds(app, app.dropdown_bounds(group, 'action'))
            click_bounds(app, app.dropdown_bounds(group, 'menu'))
            click(app, second)
            action, command = app.poll_menu_command_notifications_v1()
            self.assertIsInstance(action, c.ActivationNotificationV1)
            self.assertIsInstance(command, c.MenuCommandNotificationV1)
            self.assertIs(action.node, group)
            self.assertIs(command.node, group)
            self.assertIs(command.command_node, second)
            self.assertEqual(command.command_handle, command.legacy.selected_handle)
            self.assertEqual(command.legacy.type, 2)
            self.assertEqual((command.source, command.event_index), ('pointer', 1))
            self.assertGreater(command.frame_sequence, action.frame_sequence)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(callbacks, [])
        with self.assertRaises(FrozenInstanceError):
            command.command_handle = (0, 0)

    def test_menu_missing_category_keeps_change_callback(self):
        library = os.environ.get('CUI_MENU_COMMAND_OLD_LIBRARY')
        with c.App(library=library, width=800, height=800) as app:
            first = c.item('first', 'First')
            callbacks = []
            group = c.menu('group', 'Commands').children(first).on_change(callbacks.append)
            app.mount(c.column().children(group))
            app.step()
            click(app, group)
            app.queue_key('down', 'enter')
            app.step()
            poll, categories = app._value_notification_api_v1()
            if library:
                self.assertFalse(categories & c._MENU_COMMAND_CATEGORY)
            with patch.object(app, '_value_notification_api_v1',
                              return_value=(poll, categories & ~c._MENU_COMMAND_CATEGORY)):
                self.assertFalse(app.supports_menu_command_notifications())
                with self.assertRaisesRegex(c.BridgeError, 'Menu command notifications unavailable'):
                    next(app.poll_menu_command_notifications_v1())
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(callbacks[0].selected_handle,
                             (first._handle.slot, first._handle.generation))

    def test_menu_rejects_invalid_envelope_and_evidence(self):
        with c.App() as app:
            for legacy_type, generation, source, flags in [(1, 2, 2, 4), (2, 3, 2, 4), (2, 2, 2, 0)]:
                def poll(_app, size, _mask, out, _buffer, _capacity, required):
                    raw = C.cast(out, C.POINTER(c._NotificationV1)).contents
                    raw.struct_size, raw.schema_version = size, 1
                    raw.kind, raw.legacy.type = 1, legacy_type
                    raw.node_kind = c._KIND['menu']
                    raw.flags, raw.payload_kind = 1, 12
                    raw.frame_sequence = raw.legacy.frame_sequence = 7
                    raw.node = raw.legacy.node = c._Handle(3, 1)
                    raw.legacy.selected, raw.legacy.value = c._Handle(4, 2), 4
                    raw.payload.menu_command = c._MenuCommandNoticeV1(
                        c._Handle(4, generation), source, flags, 0)
                    C.cast(required, C.POINTER(C.c_uint32))[0] = 1
                    return 0

                with self.subTest(legacy_type=legacy_type, generation=generation, flags=flags), \
                        patch.object(app, '_value_notification_api_v1',
                                     return_value=(poll, 28 | c._MENU_COMMAND_CATEGORY)):
                    with self.assertRaisesRegex(c.BridgeError, 'invalid'):
                        next(app.poll_menu_command_notifications_v1())

    def combobox_changes(self, app):
        first, second = c.item('first', 'First'), c.item('second', 'Second')
        group = c.combobox('group').children(first, second).select(first)
        callbacks = []
        group.on_change(callbacks.append)
        app.mount(c.column().children(group))
        app.step()
        click(app, group)
        app.queue_text('S')
        app.queue_text('ec')
        app.queue_key('down', 'enter')
        app.step()
        return group, first, second, callbacks

    def test_combobox_owned_reasons_without_replay(self):
        with c.App(width=800, height=800) as app:
            self.assertTrue(app.supports_combobox_notifications())
            group, first, second, callbacks = self.combobox_changes(app)
            group.label('later')
            query, selection = app.poll_combobox_notifications_v1()
            self.assertIsInstance(query, c.ComboBoxChangeNotificationV1)
            self.assertIsInstance(selection, c.ComboBoxChangeNotificationV1)
            self.assertEqual((query.reason, selection.reason), ('query', 'selection'))
            self.assertIs(query.node, group)
            self.assertIs(query.selected_node, first)
            self.assertIs(selection.selected_node, second)
            self.assertEqual(query.frame_sequence, selection.frame_sequence)
            self.assertEqual(selection.selected_handle, selection.legacy.selected_handle)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(callbacks, [])
        self.assertEqual((query.query, selection.query), ('Sec', 'Sec'))
        with self.assertRaises(FrozenInstanceError):
            query.reason = 'selection'

    def test_combobox_missing_category_preserves_legacy_fifo(self):
        library = os.environ.get('CUI_COMBOBOX_OLD_LIBRARY')
        with c.App(library=library, width=800, height=800) as app:
            _, first, second, callbacks = self.combobox_changes(app)
            poll, categories = app._value_notification_api_v1()
            if library:
                self.assertFalse(categories & c._COMBOBOX_CATEGORY)
            with patch.object(app, '_value_notification_api_v1',
                              return_value=(poll, categories & ~c._COMBOBOX_CATEGORY)):
                self.assertFalse(app.supports_combobox_notifications())
                with self.assertRaisesRegex(c.BridgeError, 'ComboBox notifications unavailable'):
                    next(app.poll_combobox_notifications_v1())
                query = next(app.poll_value_notifications_v1())
                self.assertIsInstance(query, c.LegacyNotificationV1)
                self.assertIs(query.selected_node, first)
                self.assertEqual(query.legacy.text, 'Sec')
                self.assertEqual(app.dispatch(), 1)
                self.assertEqual(callbacks[0].selected_handle,
                                 (second._handle.slot, second._handle.generation))
                self.assertEqual(callbacks[0].text, 'Sec')

    def test_combobox_rejects_malformed_wire_payload(self):
        with c.App() as app:
            for reason, slot, generation in [(0, 4, 2), (1, 4, 0), (2, 0, 0), (2, 4, 3)]:
                def poll(_app, size, _mask, out, _buffer, _capacity, required):
                    raw = C.cast(out, C.POINTER(c._NotificationV1)).contents
                    raw.struct_size, raw.schema_version = size, 1
                    raw.kind = raw.legacy.type = 2
                    raw.node_kind = c._KIND['combobox']
                    raw.flags, raw.payload_kind = 1, 11
                    raw.frame_sequence = raw.legacy.frame_sequence = 7
                    raw.node = raw.legacy.node = c._Handle(3, 1)
                    raw.legacy.selected = c._Handle(slot, 2 if slot else 0)
                    raw.legacy.value = slot
                    raw.payload.combobox = c._ComboBoxNoticeV1(reason, c._Handle(slot, generation))
                    C.cast(required, C.POINTER(C.c_uint32))[0] = 1
                    return 0
                with self.subTest(reason=reason, slot=slot, generation=generation), \
                        patch.object(app, '_value_notification_api_v1',
                                     return_value=(poll, 28 | c._COMBOBOX_CATEGORY)):
                    with self.assertRaisesRegex(c.BridgeError, 'invalid ComboBox change'):
                        next(app.poll_combobox_notifications_v1())

    def test_real_scalar_text_selection_shared_queue(self):
        with c.App(width=800, height=800) as app:
            number = c.number_input('number').range(0, 100000000, .25).value(16777216.25)
            callbacks = []
            number.on_change(callbacks.append)
            app.mount(c.column().children(number)); app.step()
            click(app, number); app.queue_key('down', 'up'); app.step()
            scalar = next(app.poll_value_notifications_v1())
            self.assertIsInstance(scalar, c.ScalarChangeNotificationV1)
            self.assertEqual(scalar.value, 16777216.5)
            self.assertEqual(scalar.value, scalar.legacy.value)
            self.assertEqual(callbacks, [])
            with self.assertRaises(FrozenInstanceError): scalar.value = 0
        with c.App() as app:
            text = c.input('text', '')
            app.mount(c.column().children(text)); app.step()
            click(app, text); app.queue_text('héllo ✓'); app.step()
            # Old manual poll still exposes a complete legacy snapshot.
            old = next(app.poll_notifications_v1())
            self.assertIsInstance(old, c.LegacyNotificationV1)
            self.assertEqual(old.legacy.text, 'héllo ✓')
            app.queue_text('!'); app.step()
            typed_text = next(app.poll_value_notifications_v1())
            self.assertIsInstance(typed_text, c.TextChangeNotificationV1)
            self.assertEqual(typed_text.text, 'héllo ✓!')
            self.assertEqual(list(app.poll_value_notifications_v1()), [])
        self.assertEqual(typed_text.text, 'héllo ✓!')
        self.assertEqual(scalar.value, 16777216.5)

    def test_adjacent_number_and_text_fields(self):
        with c.App(width=800, height=800) as app:
            number = c.number_input('number').range(0, 100000000, .25).value(16777216.25)
            field = c.input('text', '')
            app.mount(c.column().children(number, field))
            app.step()
            click(app, number)
            app.queue_key('down', 'up'); app.step()
            value = next(app.poll_value_notifications_v1())
            self.assertIsInstance(value, c.ScalarChangeNotificationV1)
            self.assertEqual(value.value, 16777216.5)
            click(app, field)
            app.queue_text('ready'); app.step()
            text = next(app.poll_value_notifications_v1())
            self.assertIsInstance(text, c.TextChangeNotificationV1)
            self.assertEqual(text.text, 'ready')

    def test_real_selected_generation_reuse(self):
        with c.App(width=800, height=800) as app:
            first, second = c.item('first', 'First'), c.item('second', 'Second')
            group = c.radio_group('group').children(first, second).select(first)
            app.mount(c.column().children(group)); app.step(); click(app, second)
            live = next(app.poll_value_notifications_v1())
            self.assertIsInstance(live, c.SelectionChangeNotificationV1)
            self.assertIs(live.selected_node, second)
            with self.assertRaises(FrozenInstanceError): live.selected_handle = (0, 0)
            click(app, first)
            self.assertEqual(next(app.poll_events()).selected_handle, (first._handle.slot, first._handle.generation))
            click(app, second)
            historical = (second._handle.slot, second._handle.generation)
            # C fixture-style removal: Python has no public per-node remove API.
            app._api.check(app._api.node_remove(app._ptr, second._handle))
            app._by_handle.pop(historical)
            replacement = c._Handle()
            app._api.check(app._api.node_create(app._ptr, group._handle, 20, b'replacement', C.byref(replacement)))
            self.assertEqual(replacement.slot, historical[0])
            self.assertNotEqual(replacement.generation, historical[1])
            event = next(app.poll_value_notifications_v1())
            self.assertEqual(event.selected_handle, historical)
            self.assertIsNone(event.selected_node)

    def test_existing_boolean_and_table_views_on_value_poll(self):
        with c.App(width=1200, height=800) as app:
            check = c.checkbox('check', 'Check')
            table = c.data_table('matrix').table_data(['A', 'B', 'C'], [['x', 'y', 'z']]).selection_mode('cell')
            app.mount(c.column().children(check, table)); app.step(); click(app, check)
            self.assertTrue(next(app.poll_value_notifications_v1()).value)
            x, y, w, h = table.table_cell_bounds(0, 2)
            app.queue_pointer('down', x+w/2, y+h/2); app.queue_pointer('up', x+w/2, y+h/2); app.step()
            event = next(app.poll_value_notifications_v1())
            self.assertIsInstance(event, c.TableChangeNotificationV1)
            self.assertEqual((event.row, event.column), (1, 3))

    @unittest.skipUnless(os.environ.get('CUI_BRIDGE_OLD_LIBRARY'), 'requires explicit real old library')
    def test_actual_old_library_unavailable_without_drain(self):
        with c.App(library=os.environ['CUI_BRIDGE_OLD_LIBRARY']) as app:
            field = c.input('text', '')
            app.mount(c.column().children(field)); app.step(); click(app, field)
            app.queue_text('queued in old library'); app.step()
            self.assertFalse(hasattr(app._api.lib, 'cui_bridge_poll_value_notification_v1'))
            with self.assertRaisesRegex(c.BridgeError, 'unavailable'):
                next(app.poll_value_notifications_v1())
            self.assertEqual(next(app.poll_notifications_v1()).legacy.text, 'queued in old library')

    def test_synthetic_protocol_negotiation_and_limits(self):
        with c.App() as app:
            real = app._api.lib
            def size(): return C.sizeof(c._NotificationV1)
            def versions(): return 1
            def categories(): return (1 << 2) | (1 << 31)
            calls = []
            def poll(_a, _s, mask, out, buffer, capacity, required):
                calls.append((mask, capacity))
                if len(calls) > 1: return 1
                value = C.cast(out, C.POINTER(c._NotificationV1)).contents
                value.struct_size = C.sizeof(value); value.schema_version = 1
                value.kind = value.legacy.type = 2; value.payload_kind = 2
                C.cast(required, C.POINTER(C.c_uint32))[0] = 1
                value.flags = 1
                value.frame_sequence = value.legacy.frame_sequence = (1 << 64) - 1
                value.node.slot = value.legacy.node.slot = (1 << 32) - 1
                value.node.generation = value.legacy.node.generation = (1 << 32) - 1
                value.payload.scalar_value = value.legacy.value = 16777216.5
                return 0
            symbols = SimpleNamespace(cui_bridge_notification_v1_size=size,
                cui_bridge_notification_versions=versions,
                cui_bridge_notification_value_payloads_v1=categories,
                cui_bridge_poll_value_notification_v1=poll)
            app._api.lib = symbols
            try:
                event = next(app.poll_value_notifications_v1())
                self.assertEqual(calls, [(1 << 2, 4097)])
                self.assertEqual(event.frame_sequence, (1 << 64) - 1)
                self.assertEqual(event.handle, ((1 << 32) - 1, (1 << 32) - 1))
                symbols.cui_bridge_notification_value_payloads_v1 = lambda: 1 << 31
                with self.assertRaisesRegex(c.BridgeError, 'unavailable'): next(app.poll_value_notifications_v1())
                self.assertEqual(len(calls), 1)
                symbols.cui_bridge_notification_value_payloads_v1 = categories
                symbols.cui_bridge_notification_v1_size = lambda: 0
                with self.assertRaisesRegex(c.BridgeError, 'layout'): next(app.poll_value_notifications_v1())
                symbols.cui_bridge_notification_v1_size = size
                for required_size in (0, 4097, 1048577):
                    def limited(_a, _s, _m, _o, _b, _c, required):
                        C.cast(required, C.POINTER(C.c_uint32))[0] = required_size
                        return 5
                    symbols.cui_bridge_poll_value_notification_v1 = limited
                    with self.assertRaisesRegex(c.BridgeError, 'limit|retry'): next(app.poll_value_notifications_v1())
                capacities = []
                def retry(_a, _s, _m, out, buffer, capacity, required):
                    capacities.append(capacity)
                    C.cast(required, C.POINTER(C.c_uint32))[0] = 6000
                    if capacity < 6000: return 5
                    value = C.cast(out, C.POINTER(c._NotificationV1)).contents
                    value.struct_size = C.sizeof(value); value.schema_version = 1
                    value.kind = value.legacy.type = 2; value.payload_kind = 7
                    value.text_length = value.legacy.text_length = 5999
                    C.memset(buffer, ord('x'), 5999); return 0
                symbols.cui_bridge_poll_value_notification_v1 = retry
                iterator = app.poll_value_notifications_v1(); event = next(iterator); iterator.close()
                self.assertEqual(capacities, [4097, 6000]); self.assertEqual(len(event.legacy.text), 5999)
                def repeated(_a, _s, _m, _o, _b, capacity, required):
                    C.cast(required, C.POINTER(C.c_uint32))[0] = capacity + 1; return 5
                symbols.cui_bridge_poll_value_notification_v1 = repeated
                with self.assertRaisesRegex(c.BridgeError, 'retry'): next(app.poll_value_notifications_v1())
            finally: app._api.lib = real

    def test_synthetic_malformed_tags_and_values(self):
        with c.App() as app:
            real = app._api.lib
            try:
                for tag, kind, bad in [(99, 2, ''), (2, 1, ''), (2, 2, 'nan'), (4, 2, 'handle'),
                                       (1, 2, 'boolean'), (5, 2, 'table'), (6, 3, 'surface'),
                                       (3, 2, 'utf8'), (3, 2, 'nul'), (7, 2, 'flags')]:
                    def poll(_a, _s, _m, out, buffer, _capacity, _required):
                        value = C.cast(out, C.POINTER(c._NotificationV1)).contents
                        value.struct_size = C.sizeof(value); value.schema_version = 1
                        value.kind = value.legacy.type = kind; value.payload_kind = tag
                        if bad == 'nan': value.payload.scalar_value = value.legacy.value = float('nan')
                        if bad == 'handle': value.payload.selected.slot = 1
                        if bad == 'boolean': value.payload.boolean_value = 2
                        if bad == 'table': value.payload.table.reason = 3
                        if bad == 'surface': value.payload.surface_result = 0
                        if bad == 'flags': value.flags = 2
                        C.cast(_required, C.POINTER(C.c_uint32))[0] = 1
                        if bad in ('utf8', 'nul'):
                            C.cast(_required, C.POINTER(C.c_uint32))[0] = 2
                            value.text_length = value.legacy.text_length = 1
                            C.memmove(buffer, b'\xff\x00' if bad == 'utf8' else b'xx', 2)
                        return 0
                    app._api.lib = SimpleNamespace(cui_bridge_notification_v1_size=lambda: C.sizeof(c._NotificationV1),
                        cui_bridge_notification_versions=lambda: 1,
                        cui_bridge_notification_value_payloads_v1=lambda: 28,
                        cui_bridge_poll_value_notification_v1=poll)
                    with self.subTest(tag=tag, kind=kind, bad=bad):
                        with self.assertRaises(c.BridgeError): next(app.poll_value_notifications_v1())
            finally: app._api.lib = real


if __name__ == '__main__': unittest.main()
