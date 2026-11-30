"""Headless retained Notification slot contracts and legacy provider fallback."""
import ctypes as C
import os
import unittest

import cui_bridge as cui


def click(app, widget):
    click_bounds(app, app.bounds(widget))


def click_bounds(app, bounds):
    x, y, width, height = bounds
    assert width > 0 and height > 0
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + width / 2, y + height / 2)
    app.step()


class NotificationComposition(unittest.TestCase):
    def test_direct_ownership_and_action_conflicts(self):
        card = cui.notification("card")
        body = cui.notification_slot("body", "body")
        actions = cui.notification_slot("actions", "actions")
        for key, role in (("", "body"), ("slot", "footer"), ("a\0b", "body")):
            with self.assertRaises(ValueError):
                cui.notification_slot(key, role)
        with self.assertRaisesRegex(ValueError, "direct child"):
            cui.column().children(body)
        with self.assertRaisesRegex(ValueError, "direct child"):
            card.children(body, cui.column())
        with self.assertRaisesRegex(ValueError, "one Body"):
            card.children(body, cui.notification_slot("second", "body"))
        self.assertEqual(card._children, [])

        card.action(cui.button("legacy")).children(body)
        with self.assertRaisesRegex(ValueError, "one action position"):
            card.children(actions)
        other = cui.notification("other").children(actions)
        with self.assertRaisesRegex(ValueError, "one action"):
            other.action(cui.button("conflict"))

    def test_preflight_rejects_portals_before_allocating(self):
        with cui.App() as app:
            tooltip = cui.tooltip("tooltip", "Help")
            body = cui.notification_slot("body", "body").children(cui.row().children(tooltip))
            root = cui.column().children(cui.notification("card").children(body))
            with self.assertRaisesRegex(ValueError, "tooltip cannot be placed"):
                app.mount(root)
            for widget in (root, body, tooltip):
                self.assertIsNone(widget._handle)
            app.mount(cui.column().children(cui.label("Subsequent mount works")))
            app.step()

    def test_body_and_legacy_action_can_coexist(self):
        calls = []
        status = cui.label("Private report")
        body = cui.notification_slot("body", "body").children(status)
        review = cui.button("review").label("Review").on_click(lambda event: calls.append(event.node))
        card = cui.notification("card", "Draft").children(body).action(review).open()
        with cui.App() as app:
            app.mount(cui.column().children(card))
            app.step(.4)
            app.step()
            self.assertGreater(app.bounds(status)[3], 0)
            click(app, review)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(calls, [review])
            self.assertTrue(card.is_open())

    def test_expanded_slot_content_with_typed_rating(self):
        changes = []
        rating = cui.rating("rating", "Rate this build").total(3).on_scalar_change(changes.append)
        alert = cui.alert("result", "Checks passed").detail("Ready to publish.")
        group = cui.group_box("checks", "Checks").children(alert, rating)
        details = cui.collapsible("details", "Details").children(group).on_change(changes.append)
        body = cui.notification_slot("body", "body").children(details)
        card = cui.notification("card", "Build ready").children(body).open()
        with cui.App(width=260, height=440) as app:
            for widget in (rating, alert, group, details):
                self.assertTrue(app.supports_notification_slot_kind(widget.kind))
            self.assertFalse(app.supports_notification_slot_kind("dialog"))
            self.assertFalse(app.supports_notification_slot_kind("unknown"))
            app.mount(cui.column().children(card))
            app.step(.4)
            app.step()
            self.assertFalse(details.is_open())
            click(app, details)
            self.assertTrue(details.is_open())
            self.assertGreater(app.bounds(alert)[3], 0)
            click_bounds(app, app.numeric_part_bounds(rating, 11))
            self.assertEqual(changes, [])
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([event.node for event in changes], [details, rating])
            self.assertIsInstance(changes[1], cui.ScalarChangeNotificationV1)
            self.assertEqual(changes[1].value, 2)
            self.assertTrue(card.is_open())
            self.assertEqual(app.dispatch(), 0)

    def test_choices_share_the_existing_slot_and_typed_callbacks(self):
        events = []
        pdf = cui.item("pdf", "PDF")
        csv = cui.item("csv", "CSV")
        export = cui.select("format", "Export format").children(pdf, csv)
        export.select(pdf).on_selection_change(events.append)
        robin = cui.item("robin", "Robin")
        combo = cui.combobox("reviewer").detail("Find reviewer").children(
            cui.item("alex", "Alex"), robin
        ).on_combobox_change(events.append)
        body = cui.notification_slot("body", "body").children(export)
        actions = cui.notification_slot("actions", "actions").children(combo)
        card = cui.notification("card", "Report ready").children(body, actions).open()
        with cui.App(width=300, height=460) as app:
            for widget in (export, combo, pdf):
                self.assertTrue(app.supports_notification_slot_kind(widget.kind))
            app.mount(cui.column().children(card))
            app.step(.4)
            app.step()
            click(app, export)
            click(app, csv)
            click(app, combo)
            app.queue_text("Rob")
            app.step()
            app.queue_key("down", "enter")
            app.step()
            self.assertEqual(events, [])
            self.assertEqual(app.dispatch(), 3, events)
            selection, query, reviewer = events
            self.assertEqual((selection.node, selection.selected_node), (export, csv))
            self.assertEqual((query.node, query.reason, query.query), (combo, "query", "Rob"))
            self.assertEqual((reviewer.reason, reviewer.selected_node, reviewer.query),
                             ("selection", robin, "Rob"))
            self.assertTrue(card.is_open())
            self.assertEqual(app.dispatch(), 0)

    def check_original_slot_provider(self, app):
        self.assertTrue(app.supports_notification_slots())
        self.assertTrue(app.supports_notification_slot_kind("checkbox"))
        for kind in ("rating", "select", "combobox", "item"):
            self.assertFalse(app.supports_notification_slot_kind(kind))
        rating = cui.rating("rating")
        body = cui.notification_slot("body", "body").children(rating)
        root = cui.column().children(cui.notification("card").children(body))
        with self.assertRaisesRegex(ValueError, "rating cannot be placed"):
            app.mount(root)
        for widget in (root, body, rating):
            self.assertIsNone(widget._handle)
        check = cui.checkbox("pin", "Pin")
        body = cui.notification_slot("new-body", "body").children(check)
        card = cui.notification("new-card", "Ready").children(body).open()
        app.mount(cui.column().children(card))
        app.step(.4)
        app.step()
        self.assertGreater(app.bounds(check)[3], 0)

    def test_missing_slot_kind_query_preserves_original_content(self):
        with cui.App() as app:
            app._api.notification_slot_supports_kind = None
            self.check_original_slot_provider(app)

    @unittest.skipUnless(os.getenv("CUI_PY_NOTIFICATION_ORIGINAL_SLOT_LIBRARY"),
                         "requires a real bridge with the original slot factory")
    def test_real_original_slot_provider(self):
        library = os.environ["CUI_PY_NOTIFICATION_ORIGINAL_SLOT_LIBRARY"]
        with cui.App(library=library) as app:
            self.assertIsNone(app._api.notification_slot_supports_kind)
            self.check_original_slot_provider(app)

    def test_child_events_disable_and_reopen(self):
        events = []
        pin = cui.checkbox("pin", "Pin").on_change(
            lambda event: events.append((event.node, event.checked))
        )
        review = cui.button("review").label("Review").on_click(lambda event: events.append(event.node))
        archive = cui.button("archive").label("Archive").on_click(lambda event: events.append(event.node))
        body = cui.notification_slot("body", "body").children(cui.label("Private"), pin)
        actions = cui.notification_slot("actions", "actions").gap(4).children(review, archive)
        card = (cui.notification("card", "Report ready").children(actions, body).open()
                .on_close(lambda event: events.append(event.node)))
        with cui.App(width=300, height=460) as app:
            self.assertTrue(app.supports_notification_slots())
            app.mount(cui.column().children(card))
            app.step(.4)
            app.step()
            # Geometry follows slot roles regardless of authoring order.
            bounds = [app.bounds(widget) for widget in (pin, review, archive)]
            for first, second in zip(bounds, bounds[1:]):
                self.assertLessEqual(first[1] + first[3], second[1])

            click(app, pin)
            self.assertEqual(events, [])
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(events, [(pin, True)])
            click(app, archive)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(events[-1], archive)
            self.assertTrue(card.is_open())

            actions.disabled()
            app.step()
            click(app, review)
            event, = app.poll_events()
            # The inert slot has no pointer target. The independent card can
            # still receive a body click and start its usual dismissal.
            self.assertEqual(event.type, "click")
            self.assertIs(event.node, card)
            self.assertFalse(card.is_open())
            app.step(.4)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(events[-1], card)
            actions.disabled(False)
            card.open()
            app.step(.4)
            app.step()
            click(app, review)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(events[-1], review)
            self.assertTrue(card.is_open())
        with self.assertRaisesRegex(RuntimeError, "disposed App"):
            actions.disabled()

    def test_card_style_replaces_copied_fields(self):
        style = cui.NotificationCardStyle(fill_rgba=0, border_rgba=0x8a9cb4ff,
                                          border_width=2, corners=cui.CornerRadii(9.5, 0, 7, 3))
        for values in ({"fill_rgba": True}, {"border_rgba": 0x100000000},
                       {"border_width": 4097}, {"border_width": 1.5}):
            with self.assertRaises(ValueError):
                cui.NotificationCardStyle(**values)
        with self.assertRaises(TypeError):
            cui.NotificationCardStyle(corners=(9, 0, 7, 3))
        with self.assertRaises(ValueError):
            cui.column().set_card_style(style)
        card = cui.notification("card", "Report ready").set_card_style(style)
        calls = []
        with cui.App() as app:
            self.assertTrue(app.supports_notification_card_style())
            provider = app._api.notification_card_style_set

            def observe(ptr, handle, size, record):
                wire = C.string_at(record, size) if record else None
                calls.append((size, wire))
                return provider(ptr, handle, size, record)

            app._api.notification_card_style_set = observe
            app.mount(cui.column().children(card))
            self.assertFalse(card.is_open())
            card.open()
            app.step(.4)
            card.set_card_style(cui.NotificationCardStyle(border_width=0))
            app.step()
            card.set_card_style(cui.NotificationCardStyle())
            app.step()
            self.assertTrue(card.is_open())
            self.assertEqual(list(app.poll_events()), [])
        from cui_bridge.notification_card_style import _Wire
        first = _Wire.from_buffer_copy(calls[0][1])
        self.assertEqual((first.struct_size, first.schema_version, first.fields), (48, 1, 15))
        self.assertEqual((first.fill_rgba, first.border_rgba, first.border_width),
                         (0, 0x8a9cb4ff, 2))
        self.assertEqual((first.top_left, first.top_right, first.bottom_left, first.bottom_right),
                         (9.5, 0, 7, 3))
        replacement = _Wire.from_buffer_copy(calls[1][1])
        self.assertEqual((replacement.fields, replacement.border_width), (4, 0))
        self.assertEqual(calls[2:], [(0, None)])
        with self.assertRaisesRegex(RuntimeError, "disposed App"):
            card.set_card_style(None)

    def check_card_style_fallback(self, app):
        self.assertFalse(app.supports_notification_card_style())
        style = cui.NotificationCardStyle(fill_rgba=0)
        card = cui.notification("card", "Report ready").set_card_style(style).open()
        root = cui.column().children(card)
        with self.assertRaisesRegex(RuntimeError, "card style unavailable"):
            app.mount(root)
        self.assertIsNone(root._handle)
        self.assertIsNone(card._handle)
        card.set_card_style(None)
        app.mount(root)
        app.step(.4)
        self.assertTrue(card.is_open())
        with self.assertRaisesRegex(RuntimeError, "card style unavailable"):
            card.set_card_style(style)
        self.assertIsNone(card._notification_card_style)

    def test_missing_card_style_symbol(self):
        with cui.App() as app:
            app._api.notification_card_style_set = None
            self.check_card_style_fallback(app)

    def test_close_style_packs_and_replaces_each_field(self):
        from cui_bridge.notification_close_style import _Wire

        style = cui.NotificationCloseStyle(
            fill_rgba=0, hover_rgba=0x11223344, pressed_rgba=0x22334455,
            icon_rgba=0x33445566, focus_rgba=0x44556677, cursor="crosshair",
            focus_mode="outer-ring", corners=cui.CornerRadii(9.5, 0, 7, 3), icon="check",
        )
        for values in ({"fill_rgba": True}, {"hover_rgba": -1}, {"cursor": "invalid"},
                       {"focus_mode": "outline"}, {"icon": ""}, {"icon": "a\0b"},
                       {"icon": "é" * 32}):
            with self.assertRaises(ValueError):
                cui.NotificationCloseStyle(**values)
        with self.assertRaises(TypeError):
            cui.NotificationCloseStyle(corners=(9, 0, 7, 3))
        with self.assertRaises(ValueError):
            cui.column().set_close_style(style)

        calls = []
        card = cui.notification("card", "Report ready").set_close_style(style).open()
        with cui.App() as app:
            self.assertTrue(app.supports_notification_close_style())
            provider = app._api.notification_close_style_set

            def observe(ptr, handle, size, record):
                calls.append(C.string_at(record, size) if record else None)
                return provider(ptr, handle, size, record)

            app._api.notification_close_style_set = observe
            app.mount(cui.column().children(card))
            app.step(.4)
            with self.assertRaises(cui.BridgeError):
                card.set_close_style(cui.NotificationCloseStyle(icon="unknown-notification-icon"))
            self.assertEqual(card._notification_close_style.icon_key, b"check")
            card.set_close_style(cui.NotificationCloseStyle(focus_mode="legacy", cursor="default"))
            card.set_close_style(cui.NotificationCloseStyle())
            app.step()
            self.assertTrue(card.is_open())
            self.assertEqual(list(app.poll_events()), [])

        first = _Wire.from_buffer_copy(calls[0])
        self.assertEqual((first.struct_size, first.schema_version, first.fields), (128, 1, 511))
        self.assertEqual((first.fill_rgba, first.hover_rgba, first.pressed_rgba,
                          first.icon_rgba, first.focus_rgba, first.cursor, first.focus_mode),
                         (0, 0x11223344, 0x22334455, 0x33445566, 0x44556677, 7, 2))
        self.assertEqual((first.top_left, first.top_right, first.bottom_left, first.bottom_right),
                         (9.5, 0, 7, 3))
        self.assertEqual(first.icon_key, b"check")
        replacement = _Wire.from_buffer_copy(calls[2])
        self.assertEqual((replacement.fields, replacement.cursor, replacement.focus_mode), (96, 0, 0))
        self.assertEqual(calls[3:], [None])
        with self.assertRaisesRegex(RuntimeError, "disposed App"):
            card.set_close_style(None)

    def check_close_style_fallback(self, app):
        self.assertFalse(app.supports_notification_close_style())
        style = cui.NotificationCloseStyle(cursor="pointer")
        card = cui.notification("close-style", "Report ready").set_close_style(style).open()
        root = cui.column().children(card)
        with self.assertRaisesRegex(RuntimeError, "Close style unavailable"):
            app.mount(root)
        self.assertIsNone(card._handle)
        card.set_close_style(None)
        app.mount(root)
        with self.assertRaisesRegex(RuntimeError, "Close style unavailable"):
            card.set_close_style(style)
        card.set_close_style(None)
        app.step(.4)
        self.assertTrue(card.is_open())

    def test_missing_close_style_symbol(self):
        with cui.App() as app:
            app._api.notification_close_style_set = None
            self.check_close_style_fallback(app)

    def check_older_provider(self, app):
        self.assertFalse(app.supports_notification_slots())
        self.assertFalse(app.supports_notification_slot_kind("checkbox"))
        self.assertTrue(app.supports_notification_action())
        body = cui.notification_slot("body", "body")
        root = cui.column().children(cui.notification("card").children(body))
        with self.assertRaisesRegex(RuntimeError, "slots unavailable"):
            app.mount(root)
        self.assertIsNone(root._handle)
        self.assertIsNone(body._handle)
        calls = []
        action = cui.button("legacy-action").label("Review").on_click(lambda event: calls.append(event.node))
        card = cui.notification("legacy-card", "Report").action(action).open()
        app.mount(cui.column().children(card))
        app.step(.4)
        app.step()
        click(app, action)
        self.assertEqual(app.dispatch(), 1)
        self.assertEqual(calls, [action])
        self.assertTrue(card.is_open())

    def test_missing_optional_symbol(self):
        with cui.App() as app:
            app._api.create_notification_slot = None
            self.check_older_provider(app)

    @unittest.skipUnless(os.getenv("CUI_PY_NOTIFICATION_SLOT_LEGACY_LIBRARY"),
                         "requires a real bridge without the slot symbol")
    def test_real_older_provider(self):
        with cui.App(library=os.environ["CUI_PY_NOTIFICATION_SLOT_LEGACY_LIBRARY"]) as app:
            self.check_older_provider(app)
        with cui.App(library=os.environ["CUI_PY_NOTIFICATION_SLOT_LEGACY_LIBRARY"]) as app:
            self.check_card_style_fallback(app)
        with cui.App(library=os.environ["CUI_PY_NOTIFICATION_SLOT_LEGACY_LIBRARY"]) as app:
            self.check_close_style_fallback(app)


if __name__ == "__main__":
    unittest.main()
