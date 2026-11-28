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
    queue_click(app, bounds)
    app.step()


def queue_click(app, bounds, x_offset=None):
    x, y, w, h = bounds
    x += w / 2 if x_offset is None else x_offset
    app.queue_pointer('down', x, y + h / 2)
    app.queue_pointer('up', x, y + h / 2)


class ValueNotifications(unittest.TestCase):
    def test_interaction_stream_mixes_value_and_button_group_snapshots(self):
        with c.App(width=800, height=600) as app:
            command = c.item("csv", "CSV")
            menu = c.menu("export", "Export").children(command)
            field = c.input("name", "")
            button = c.button("grid").label("Grid")
            group = c.button_group("layout").children(button).selection("multiple")
            callbacks = []
            menu.on_change(callbacks.append)
            field.on_change(callbacks.append)
            button.on_click(callbacks.append)
            group.on_change(callbacks.append)
            app.mount(c.column().children(menu, field, group))
            app.step()
            click(app, menu)
            click(app, command)
            click(app, field)
            app.queue_text("Report")
            app.step()
            click(app, button)

            self.assertEqual(app.interaction_notification_categories_v1(), (
                "scalar", "text", "selection", "attachment-action", "dialog-action", "dialog-close",
                "combobox-change", "menu-command", "date-change", "time-change", "color-change",
                "command", "tree-change", "tree-activation", "input-submit", "disclosure-change",
                "data-table-interaction", "data-table-geometry",
                "data-table-selection-set", "data-table-row-header", "button-group-change",
            ))
            menu_notice, field_notice, activation, change = app.poll_interaction_notifications_v1()
            self.assertIsInstance(menu_notice, c.MenuCommandNotificationV1)
            self.assertIs(menu_notice.command_node, command)
            self.assertEqual(menu_notice.source, "pointer")
            self.assertIsInstance(field_notice, c.TextChangeNotificationV1)
            self.assertEqual(field_notice.text, "Report")
            self.assertIsInstance(activation, c.ActivationNotificationV1)
            self.assertIs(activation.node, button)
            self.assertIsInstance(change, c.ButtonGroupNotificationV1)
            self.assertIs(change.node, group)
            self.assertIs(change.activated_button, button)
            self.assertEqual(change.selected_buttons, (button,))
            self.assertEqual(change.source, "pointer")
            self.assertLess(menu_notice.frame_sequence, field_notice.frame_sequence)
            self.assertLess(field_notice.frame_sequence, activation.frame_sequence)
            self.assertEqual(activation.frame_sequence, change.frame_sequence)
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(callbacks, [])

            click(app, button)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual(callbacks[0].type, "click")
            self.assertIsInstance(callbacks[1], c.ButtonGroupChange)
            self.assertEqual(callbacks[1].selected_handles, ())
        self.assertEqual((field_notice.text, change.selected_handles),
                         ("Report", (change.activated_handle,)))

    def test_command_snapshots_share_the_interaction_queue(self):
        calls = []
        with c.App(width=640, height=480) as app:
            first = c.item("open", "Open")
            second = c.item("resume", "Résumé").on_click(calls.append)
            palette = c.command("actions").children(first, second).on_change(calls.append)
            save = c.button("save").label("Save")
            app.mount(c.column().children(palette, save))
            app.step()
            palette.label("  résumé ")
            app.step()
            click_bounds(app, palette.item_bounds(second))
            click(app, save)

            selection, query, action, other = app.poll_interaction_notifications_v1()
            self.assertIsInstance(selection, c.CommandNotificationV1)
            self.assertEqual((selection.kind, selection.reason, selection.query, selection.source),
                             ("command", "selection", "  résumé ", "programmatic"))
            self.assertIs(selection.node, palette)
            self.assertIs(selection.related_node, second)
            self.assertIsNone(selection.event_index)
            self.assertEqual((query.reason, query.frame_sequence, query.related_handle),
                             ("query", selection.frame_sequence, selection.related_handle))
            self.assertEqual((action.reason, action.source, action.event_index), ("activate", "pointer", 1))
            self.assertIs(action.node, second)
            self.assertIs(action.related_node, palette)
            self.assertIsNone(action.query)
            self.assertIs(other.node, save)
            self.assertEqual((app.dispatch(), calls), (0, []))

            click_bounds(app, palette.item_bounds(second))
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(calls[0].type, "click")
        self.assertEqual((query.query, action.handle), ("  résumé ", selection.related_handle))
        with self.assertRaises(FrozenInstanceError):
            query.reason = "selection"

    def test_command_without_category_preserves_existing_records(self):
        with c.App(library=os.environ.get("CUI_INTERACTION_PARTIAL_LIBRARY")) as app:
            target = c.item("export", "Export")
            palette = c.command("actions").children(c.item("open", "Open"), target)
            app.mount(c.column().children(palette))
            app.step()
            palette.label("export")
            app.step()
            click_bounds(app, palette.item_bounds(target))
            poll, available = app._value_notification_api_v1()
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, available & ~(1 << 16))), \
                    patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
                self.assertNotIn("command", app.interaction_notification_categories_v1())
                changes = list(app.poll_interaction_notifications_v1())
            self.assertEqual([(e.kind, e.legacy.type) for e in changes],
                             [("legacy", 2), ("legacy", 2), ("activation", 1)])
            self.assertEqual([e.legacy.text for e in changes], ["export", "export", ""])
            self.assertIs(changes[2].node, target)

    def test_command_invalid_programmatic_index_is_rejected(self):
        def poll(_app, _size, _mask, out, _text, _capacity, required):
            raw = C.cast(out, C.POINTER(c._NotificationV1)).contents
            raw.struct_size, raw.schema_version = C.sizeof(raw), 1
            raw.kind = raw.legacy.type = 2
            raw.payload_kind, raw.node_kind = 16, c._KIND["command"]
            raw.frame_sequence = raw.legacy.frame_sequence = raw.flags = 1
            raw.node = raw.legacy.node = c._Handle(5, 1)
            raw.payload.command = c._CommandNoticeV1(c._Handle(), 1, 1, 6, 1)
            C.cast(required, C.POINTER(C.c_uint32))[0] = 1
            return 0

        with c.App() as app, \
                patch.object(app, "_value_notification_api_v1", return_value=(poll, 1 << 16)), \
                patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
            with self.assertRaisesRegex(c.BridgeError, "invalid Command notification"):
                next(app.poll_interaction_notifications_v1())

    def test_tree_snapshots_preserve_shape_order_and_evidence(self):
        calls = []
        with c.App() as app:
            alpha = c.item("alpha", "Alpha").checked(True).on_change(calls.append)
            child = c.item("child", "Child").step_status(1)
            beta = c.item("beta", "Beta")
            tree = c.tree("files").children(alpha, child, beta).select(alpha).on_change(calls.append)
            app.mount(c.column().children(tree))
            app.step()
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])

            queue_click(app, app.bounds(alpha), 12)
            queue_click(app, app.bounds(beta))
            app.step()
            selection, expansion = app.poll_interaction_notifications_v1()
            self.assertIsInstance(selection, c.TreeSelectionNotificationV1)
            self.assertIsInstance(expansion, c.TreeExpansionNotificationV1)
            self.assertEqual((selection.kind, selection.reason, expansion.kind, expansion.reason),
                             ("tree-change", "selection", "tree-change", "expansion"))
            self.assertEqual((selection.node, selection.previous_node, selection.selected_node),
                             (tree, alpha, beta))
            self.assertEqual((expansion.node, expansion.tree_node, expansion.expanded),
                             (alpha, tree, False))
            self.assertEqual(selection.handle, expansion.tree_handle)
            self.assertEqual(selection.frame_sequence, expansion.frame_sequence)
            self.assertEqual((selection.source, selection.event_index), ("pointer", 3))
            self.assertEqual((expansion.source, expansion.event_index), ("pointer", 1))
            self.assertEqual((app.dispatch(), calls), (0, []))

            app.queue_text("a")
            app.step()
            # Python has no public per-node removal API. Retire the fixture's Item.
            app._api.check(app._api.node_remove(app._ptr, beta._handle))
            app._by_handle.pop(selection.selected_handle)
            typeahead, = app.poll_interaction_notifications_v1()
            self.assertEqual((typeahead.previous_handle, typeahead.previous_node),
                             (selection.selected_handle, None))
            self.assertEqual((typeahead.selected_node, typeahead.source, typeahead.event_index),
                             (alpha, None, 0))

            queue_click(app, app.bounds(alpha), 12)
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual((calls[0].node, calls[0].checked), (alpha, True))
        self.assertEqual(selection.selected_handle, typeahead.previous_handle)
        with self.assertRaises(FrozenInstanceError):
            expansion.expanded = True

    def test_tree_activation_opt_in_shares_click_queue(self):
        calls = []
        with c.App() as app:
            self.assertTrue(app.supports_tree_row_activation())
            first = c.item("first", "First")
            second = c.item("second", "Second").on_click(calls.append)
            tree = c.tree("files").children(first, second).select(first)
            app.mount(c.column().children(tree))
            app.step()
            click(app, first)
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])

            self.assertIs(tree.row_activation(), tree)
            queue_click(app, app.bounds(second))
            queue_click(app, app.bounds(second))
            app.step()
            selection, activated, repeated = app.poll_interaction_notifications_v1()
            self.assertIsInstance(selection, c.TreeSelectionNotificationV1)
            for notice, index in ((activated, 1), (repeated, 3)):
                self.assertIsInstance(notice, c.TreeActivationNotificationV1)
                self.assertEqual((notice.kind, notice.source, notice.event_index),
                                 ("tree-activation", "pointer", index))
                self.assertEqual((notice.node, notice.tree_node), (second, tree))
                self.assertEqual(notice.handle, selection.selected_handle)
                self.assertEqual(notice.tree_handle, selection.handle)
                self.assertEqual(notice.frame_sequence, selection.frame_sequence)
                self.assertEqual((notice.legacy.type, notice.legacy.text), (1, ""))
            self.assertEqual((app.dispatch(), calls), (0, []))

            app.queue_key("down", "enter")
            app.step()
            keyboard, = app.poll_interaction_notifications_v1()
            self.assertEqual((keyboard.node, keyboard.source, keyboard.event_index),
                             (second, "keyboard", 0))
            click(app, second)
            tree.row_activation(False)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual((calls[0].node, calls[0].type), (second, "click"))
            click(app, second)
            self.assertEqual(list(app.poll_interaction_notifications_v1()), [])
            tree.row_activation()
            click(app, second)
            plain, = app.poll_notifications_v1()
            self.assertIsInstance(plain, c.ActivationNotificationV1)
            self.assertIs(plain.node, second)
        with self.assertRaises(FrozenInstanceError):
            repeated.tree_handle = (0, 0)

    def test_tree_activation_preflight_and_older_provider(self):
        library = os.environ.get("CUI_INTERACTION_PARTIAL_LIBRARY")
        with c.App(library=library) as app:
            if library:
                self.assertFalse(app.supports_tree_row_activation())
            with patch.object(app._api, "tree_set_row_activation", None):
                first = c.item("first", "First")
                row = c.item("row", "Row")
                tree = c.tree("files").children(first, row).select(first).row_activation()
                root = c.column().children(tree)
                self.assertFalse(app.supports_tree_row_activation())
                with self.assertRaisesRegex(RuntimeError, "Tree row activation unavailable"):
                    app.mount(root)
                self.assertIsNone(tree._handle)
                tree.row_activation(False)
                app.mount(root)
                app.step()
                with self.assertRaisesRegex(RuntimeError, "Tree row activation unavailable"):
                    tree.row_activation()
                with self.assertRaises(TypeError):
                    tree.row_activation(1)
                with self.assertRaises(ValueError):
                    row.row_activation()
                click(app, row)
                change, = app.poll_interaction_notifications_v1()
                self.assertIs(change.node, tree)
                click(app, row)
                self.assertEqual(list(app.poll_interaction_notifications_v1()), [])

    def test_tree_activation_rejects_malformed_owner(self):
        def poll(_app, _size, _mask, out, _text, _capacity, required):
            raw = C.cast(out, C.POINTER(c._NotificationV1)).contents
            raw.struct_size, raw.schema_version = C.sizeof(raw), 1
            raw.kind = raw.legacy.type = 1
            raw.payload_kind, raw.node_kind = 18, c._KIND["item"]
            raw.frame_sequence = raw.legacy.frame_sequence = raw.flags = 1
            raw.node = raw.legacy.node = c._Handle(5, 1)
            raw.payload.tree_activation = c._TreeActivationNoticeV1(c._Handle(0, 1), 0, 0, 0)
            C.cast(required, C.POINTER(C.c_uint32))[0] = 1
            return 0

        with c.App() as app, \
                patch.object(app, "_value_notification_api_v1",
                             return_value=(poll, c._TREE_ACTIVATION_CATEGORY)), \
                patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
            with self.assertRaisesRegex(c.BridgeError, "invalid Tree activation notification"):
                next(app.poll_interaction_notifications_v1())

    def test_tree_legacy_projection_with_older_provider(self):
        library = os.environ.get("CUI_INTERACTION_PARTIAL_LIBRARY")
        with c.App(library=library) as app:
            alpha = c.item("alpha", "Alpha").checked(True)
            child = c.item("child", "Child").step_status(1)
            beta = c.item("beta", "Beta")
            tree = c.tree("files").children(alpha, child, beta).select(alpha)
            app.mount(c.column().children(tree))
            app.step()
            queue_click(app, app.bounds(alpha), 12)
            queue_click(app, app.bounds(beta))
            app.step()
            poll, available = app._value_notification_api_v1()
            if library:
                self.assertFalse(available & c._TREE_CATEGORY)
            with patch.object(app, "_value_notification_api_v1",
                              return_value=(poll, available & ~c._TREE_CATEGORY)):
                self.assertNotIn("tree-change", app.interaction_notification_categories_v1())
                selection, expansion = app.poll_interaction_notifications_v1()
            self.assertEqual((selection.kind, selection.node, selection.selected_node),
                             ("legacy", tree, beta))
            self.assertEqual((expansion.kind, expansion.node, expansion.legacy.checked_raw),
                             ("legacy", alpha, 0))

    def test_tree_invalid_expansion_value_is_rejected(self):
        def poll(_app, _size, _mask, out, _text, _capacity, required):
            raw = C.cast(out, C.POINTER(c._NotificationV1)).contents
            raw.struct_size, raw.schema_version = C.sizeof(raw), 1
            raw.kind = raw.legacy.type = 2
            raw.payload_kind, raw.node_kind = 17, c._KIND["item"]
            raw.frame_sequence = raw.legacy.frame_sequence = raw.flags = 1
            raw.node = raw.legacy.node = c._Handle(5, 1)
            raw.payload.tree = c._TreeNoticeV1(c._Handle(4, 1), 2, 0, 0, 0)
            raw.legacy.checked = 2
            C.cast(required, C.POINTER(C.c_uint32))[0] = 1
            return 0

        with c.App() as app, \
                patch.object(app, "_value_notification_api_v1",
                             return_value=(poll, c._TREE_CATEGORY)), \
                patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
            with self.assertRaisesRegex(c.BridgeError, "invalid Tree expansion notification"):
                next(app.poll_interaction_notifications_v1())

    def test_picker_snapshots_share_the_interaction_queue(self):
        callbacks = []
        with c.App(width=800, height=800) as app:
            calendar = c.calendar("calendar").date_value(2024, 2, 27)
            time = c.time_field("opens").time_value(9, 45, 30)
            color = c.color_picker("accent").color_rgba(0xff0000ff)
            date = c.date_picker("launch").date_value(2024, 2, 27)
            save = c.button("save").label("Save").on_click(callbacks.append)
            for picker in (calendar, time, color, date):
                picker.on_change(callbacks.append)
            app.mount(c.column().children(calendar, time, color, date, save))
            app.step()
            click_bounds(app, app.calendar_day_bounds(calendar, 2024, 2, 29))
            click(app, save)
            x, y, w, h = app.bounds(time)
            click_bounds(app, (x, y, w * .44, h))
            for _ in range(2):
                app.queue_key("down", "up")
                app.queue_key("up", "up")
            app.step()
            click_bounds(app, app.color_part_bounds(color, 3))
            click(app, date)
            for key in ("right", "enter"):
                app.queue_key("down", key)
                app.queue_key("up", key)
                app.step()
            calendar.date_value(2024, 1, 1)
            time.time_value(18, 0)
            color.color_rgba(0x12345678)
            date.date_value(2024, 1, 1)
            app.step()

            day, activate, clock, accent, chosen = app.poll_interaction_notifications_v1()
            self.assertIsInstance(day, c.DateChangeNotificationV1)
            self.assertIsInstance(clock, c.TimeChangeNotificationV1)
            self.assertIsInstance(accent, c.ColorChangeNotificationV1)
            self.assertIsInstance(chosen, c.DateChangeNotificationV1)
            self.assertEqual(activate.kind, "activation")
            records = (day, activate, clock, accent, chosen)
            self.assertEqual(tuple(event.node for event in records), (calendar, save, time, color, date))
            frames = [event.frame_sequence for event in records]
            self.assertEqual(frames, sorted(set(frames)))
            self.assertEqual([record.legacy.text for record in (day, clock, accent, chosen)],
                             ["2024-02-29", "11:45:30", "#FF000080", "2024-02-28"])
            self.assertEqual(app.dispatch(), 0)
            self.assertEqual(callbacks, [])
        self.assertEqual((day.date, clock.time, accent.rgba, chosen.date),
                         ((2024, 2, 29), (11, 45, 30), 0xff000080, (2024, 2, 28)))
        with self.assertRaises(FrozenInstanceError):
            day.date = (2024, 1, 1)

    def test_picker_category_negotiation_keeps_other_changes_legacy(self):
        library = os.environ.get("CUI_INTERACTION_PARTIAL_LIBRARY")
        with c.App(width=800, height=800, library=library) as app:
            calendar = c.calendar("calendar").date_value(2024, 2, 27)
            color = c.color_picker("accent").color_rgba(0xff0000ff)
            app.mount(c.column().children(calendar, color))
            app.step()
            click_bounds(app, app.calendar_day_bounds(calendar, 2024, 2, 29))
            click_bounds(app, app.color_part_bounds(color, 3))
            poll, available = app._value_notification_api_v1()
            offered = (available & (1 << 13)) | (1 << 31)
            with patch.object(app, "_value_notification_api_v1", return_value=(poll, offered)), \
                    patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
                expected = ("date-change",) if offered & (1 << 13) else ()
                self.assertEqual(app.interaction_notification_categories_v1(), expected)
                day, accent = app.poll_interaction_notifications_v1()
            self.assertEqual(day.kind, "date-change" if expected else "legacy")
            self.assertEqual((day.legacy.text, accent.kind, accent.legacy.value),
                             ("2024-02-29", "legacy", 0xff000080))

    def test_rejects_malformed_typed_picker_values(self):
        with c.App() as app:
            for tag, producer, payload in (
                    (13, "calendar", c._Date(1900, 2, 29)),
                    (14, "time_field", c._Time(23, 59, 60)),
                    (15, "color_picker", 0xfedcba98)):
                def poll(_app, _size, _mask, out, _text, _capacity, required):
                    raw = C.cast(out, C.POINTER(c._NotificationV1)).contents
                    raw.struct_size, raw.schema_version = C.sizeof(raw), 1
                    raw.kind = raw.legacy.type = 2
                    raw.payload_kind, raw.node_kind = tag, c._KIND[producer]
                    raw.frame_sequence = raw.legacy.frame_sequence = raw.flags = 1
                    raw.node = raw.legacy.node = c._Handle(5, 1)
                    if tag == 13:
                        raw.payload.date = payload
                        raw.legacy.value = 19000229
                    elif tag == 14:
                        raw.payload.time = payload
                    else:
                        raw.payload.color_rgba = payload  # Legacy scalar intentionally differs.
                    C.cast(required, C.POINTER(C.c_uint32))[0] = 1
                    return 0

                with self.subTest(producer=producer), \
                        patch.object(app, "_value_notification_api_v1", return_value=(poll, 1 << tag)), \
                        patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
                    with self.assertRaisesRegex(c.BridgeError, r"invalid (Date|Time|Color) change"):
                        next(app.poll_interaction_notifications_v1())

    def test_interaction_stream_negotiates_partial_or_unavailable_provider(self):
        library = os.environ.get("CUI_INTERACTION_PARTIAL_LIBRARY")
        with c.App(library=library) as app:
            field = c.input("name", "")
            app.mount(c.column().children(field))
            app.step()
            click(app, field)
            app.queue_text("partial")
            app.step()
            poll, available = app._value_notification_api_v1()
            if library:
                self.assertEqual(available, 28)
                self.assertFalse(app.supports_button_group_selection())

            def checked_poll(*args):
                self.assertEqual(args[2], 28)
                return poll(*args)

            with patch.object(app, "_value_notification_api_v1",
                              return_value=(checked_poll, 28 | (1 << 31))), \
                    patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
                self.assertEqual(app.interaction_notification_categories_v1(),
                                 ("scalar", "text", "selection"))
                record, = app.poll_interaction_notifications_v1()
            self.assertIsInstance(record, c.TextChangeNotificationV1)
            self.assertEqual(record.text, "partial")

            app.queue_text(" base")
            app.step()
            with patch.object(app, "_value_notification_api_v1", return_value=(poll, 1 << 31)), \
                    patch.object(app, "supports_button_group_selection", return_value=False), \
                    patch.object(app._api, "poll_collection", None):
                self.assertEqual(app.interaction_notification_categories_v1(), ())
                record, = app.poll_interaction_notifications_v1()
            self.assertIsInstance(record, c.LegacyNotificationV1)
            self.assertEqual(record.legacy.text, "partial base")

            app.queue_text(" provider")
            app.step()
            with patch.object(app, "_value_notification_api_v1",
                              side_effect=c.BridgeError(9, "V1 symbols unavailable")):
                self.assertIsNone(app.interaction_notification_categories_v1())
                with self.assertRaisesRegex(c.BridgeError, "unavailable"):
                    next(app.poll_interaction_notifications_v1())
            event, = app.poll_events()
            self.assertEqual(event.text, "partial base provider")

    def test_interaction_stream_rejects_unexpected_group_side_record(self):
        from cui_bridge.button_group import _GroupNotification

        with c.App() as app:
            button = c.button("action").label("Action")
            app.mount(c.column().children(button))
            app.step()
            click(app, button)
            name = ("poll_collection" if app.supports_data_table_selection_set_events()
                    else "poll_button_group")
            poll = getattr(app._api, name)

            def corrupt(*args):
                status = poll(*args)
                if status == 0:
                    out = C.cast(args[3], C.POINTER(_GroupNotification)).contents
                    out.change.event_index = 1
                return status

            with patch.object(app._api, name, side_effect=corrupt):
                with self.assertRaisesRegex(c.BridgeError, "invalid empty ButtonGroup"):
                    next(app.poll_interaction_notifications_v1())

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
        library = os.environ.get('CUI_MENU_COMMAND_OLD_LIBRARY') or None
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
