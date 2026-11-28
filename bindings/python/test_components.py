"""Real bridge component state, input and copied-event regression tests."""
import os
import unittest
from unittest.mock import patch
from cui_bridge import dropdown_button, select, combobox, collapsible, alert, radio_group, tabs, accordion, item, label, App, column, checkbox, radio, switch, toggle, slider, progress, badge, input, textarea, number_input
from cui_bridge import BridgeError, RadioPaint, RadioPaintLayer, button, editor, input_group, settings, tag

class Components(unittest.TestCase):
    def press(self, app, node):
        x,y,w,h=app.bounds(node)
        app.queue_pointer('down',x+w/2,y+h/2)
        app.queue_pointer('up',x+w/2,y+h/2)
        app.step()

    def test_edit_shortcut_overrides_keep_exact_keys_and_change_callbacks(self):
        ctrl, shift, meta = 2, 1, 8
        for create_field in (input, textarea, editor, input_group):
            with self.subTest(field=create_field.__name__), App(height=480) as app:
                self.assertTrue(app.supports_edit_shortcuts())
                changes = []
                provided = [["a", ctrl], ["left", ctrl]]
                field = (create_field("title", "Release notes").suppress_edit_keys(provided)
                         .on_change(changes.append))
                other = input("other", "Unchanged")
                provided[0][1] = meta
                provided.clear()
                app.mount(column().children(field, other)).step()
                self.press(app, field)
                with self.assertRaises(ValueError):
                    field.suppress_edit_keys([("end", 0), ("a", 0)])
                app.queue_key("down", "end")
                app.queue_key("down", "left", ctrl)
                app.queue_key("down", "a", ctrl, repeat=True)
                app.queue_text(" updated")
                app.step()
                self.assertEqual(field.current_text(), "Release notes updated")
                self.assertEqual(app.dispatch(), 1)
                self.assertIs(changes[0].node, field)
                self.assertEqual(changes[0].text, "Release notes updated")

                self.press(app, other)
                app.queue_key("down", "a", ctrl)
                app.queue_text("Other")
                app.step()
                self.assertEqual(other.current_text(), "Other")
                app.dispatch()
                self.press(app, field)
                app.queue_key("down", "a", ctrl | shift)
                app.queue_text("Shift works")
                app.step()
                self.assertEqual(field.current_text(), "Shift works")
                app.dispatch()

                self.assertIs(field.suppress_edit_keys(), field)
                app.queue_key("down", "a", ctrl)
                app.queue_text("Restored")
                app.step()
                self.assertEqual(app.dispatch(), 1)
                self.assertEqual(field.current_text(), "Restored")

    def test_number_shortcuts_and_invalid_controls(self):
        with App() as app:
            field = number_input("quantity").range(0, 99, 1).value(12)
            app.mount(column().children(field)).step()
            self.press(app, field)
            field.suppress_edit_keys([("up", 0)])
            app.queue_key("down", "up")
            app.step()
            self.assertEqual(field.current_value(), 12)
            self.assertEqual(app.dispatch(), 0)
            field.suppress_edit_keys([])
            app.queue_key("down", "up")
            app.step()
            self.assertEqual(field.current_value(), 13)
        with self.assertRaises(RuntimeError):
            field.suppress_edit_keys()
        for invalid in ([("tab", 0)], [("left", True)], [("end", 16)],
                        [("home", 0)] * 33, [("a",)]):
            with self.assertRaises((ValueError, TypeError)):
                input("invalid").suppress_edit_keys(invalid)
        with self.assertRaises(TypeError):
            button("not-a-field").suppress_edit_keys()
        with App() as app:
            field = input("field").suppress_edit_keys([("a", 2)])
            preference = settings("settings").children(
                item("page").children(item("group").children(field)))
            with self.assertRaisesRegex(ValueError, "Settings fields"):
                app.mount(column().children(preference))
            self.assertIsNone(field._handle)

    def check_older_shortcut_provider(self, app):
        self.assertFalse(app.supports_edit_shortcuts())
        field = input("legacy").suppress_edit_keys([("a", 2)])
        root = column().children(field)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_set_suppressed_edit_keys_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        field.suppress_edit_keys()
        app.mount(root).step()
        self.assertIs(field.suppress_edit_keys(), field)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_set_suppressed_edit_keys_v1"):
            field.suppress_edit_keys([("a", 2)])
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_set_suppressed_edit_keys_v1"):
            app.queue_key("down", "end")
        self.press(app, field)
        app.queue_text("Legacy")
        app.queue_key("down", "left")
        app.queue_text("!")
        app.step()
        self.assertEqual(field.current_text(), "Legac!y")

    def test_older_edit_shortcut_provider(self):
        with App() as app, patch.object(app._api, "set_suppressed_edit_keys", None):
            self.check_older_shortcut_provider(app)
        legacy = os.environ.get("CUI_EDIT_SHORTCUTS_LEGACY_LIBRARY")
        if legacy:
            with App(library=legacy) as app:
                self.check_older_shortcut_provider(app)

    def test_input_layout_and_placeholder_keep_edit_queue(self):
        changes = []
        with App(width=640, height=400) as app:
            self.assertTrue(app.supports_input_layout())
            field = (input("city").placeholder("Enter a city")
                     .input_layout(width=180, design_size="xs", readonly=True, text_align="center")
                     .on_change(changes.append))
            app.mount(column().children(field)).step()
            laid_out = app.bounds(field)
            self.assertEqual(laid_out[2:], (180, 20))
            self.press(app, field)
            app.queue_text("ignored")
            app.step()
            self.assertEqual(field.current_text(), "")
            self.assertEqual(app.dispatch(), 0)
            for options in (dict(width=float("nan")), dict(height=-1), dict(width=1e-60),
                            dict(design_size="medium"), dict(text_align="middle"), dict(readonly=1)):
                with self.assertRaises((TypeError, ValueError)):
                    field.input_layout(**options)
            for invalid in ("bad\0hint", "é" * 2049):
                with self.assertRaises(ValueError):
                    field.placeholder(invalid)
            app.step()
            self.assertEqual(app.bounds(field), laid_out)
            self.assertEqual(field._input_placeholder, b"Enter a city")

            field.input_layout(width=-1, height=56, design_size="xl", text_align="end")
            app.queue_text("Z")
            app.queue_text("ürich")
            app.step()
            self.assertEqual(app.bounds(field)[2:], (608, 56))
            field.input_layout()
            app.step()
            self.assertEqual(app.bounds(field)[2:], (280, 32))
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(changes[0].node, field)
            self.assertEqual(changes[0].text, "Zürich")
            self.assertEqual(field.current_text(), "Zürich")
            self.assertEqual(field._input_placeholder, b"Enter a city")
            field.placeholder("")
            self.assertEqual(app.dispatch(), 0)
            with self.assertRaises(TypeError):
                textarea("note").placeholder("Use detail")
        with self.assertRaises(RuntimeError):
            field.input_layout()

    def check_older_input_provider(self, app):
        self.assertFalse(app.supports_input_layout())
        field = input("city").placeholder("Enter a city").input_layout(width=-1)
        root = column().children(field)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_input_set_placeholder_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        field.placeholder("")
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_input_configure_layout_v1"):
            app.mount(root)
        field.input_layout()
        app.mount(root).step()
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_input_set_placeholder_v1"):
            field.placeholder("Enter a city")
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_input_configure_layout_v1"):
            field.input_layout(readonly=True)
        self.press(app, field)
        app.queue_text("Legacy")
        app.step()
        self.assertEqual(field.current_text(), "Legacy")

    def test_older_input_provider(self):
        with App() as app, patch.object(app._api, "set_input_placeholder", None):
            self.check_older_input_provider(app)
        legacy = os.environ.get("CUI_INPUT_LEGACY_LIBRARY")
        if legacy:
            with App(library=legacy) as app:
                self.check_older_input_provider(app)

    def test_textarea_layout_keeps_text_events_and_tab_routing(self):
        text = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
        changes = []
        with App(width=640, height=400) as app:
            self.assertTrue(app.supports_textarea_layout())
            notes = (textarea("notes", text).detail("Write a note")
                     .textarea_layout(width=90, auto_grow=True, max_rows=5, readonly=True)
                     .on_change(changes.append))
            next_field = input("next").on_change(changes.append)
            app.mount(column().children(notes, next_field)).step()
            wrapped = app.bounds(notes)
            self.assertEqual(wrapped[2], 90)
            self.press(app, notes)
            app.queue_text("ignored")
            app.step()
            self.assertEqual(notes.current_text(), text)
            self.assertEqual(app.dispatch(), 0)
            for options in (dict(width=float("nan")), dict(rows=True), dict(height=-1),
                            dict(min_rows=8, max_rows=2), dict(readonly=1)):
                with self.assertRaises((TypeError, ValueError)):
                    notes.textarea_layout(**options)
            app.step()
            self.assertEqual(app.bounds(notes), wrapped)

            notes.textarea_layout(width=90, auto_grow=True, no_wrap=True, no_indent=True)
            app.step()
            self.assertLess(app.bounds(notes)[3], wrapped[3])
            app.queue_text("é")
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(changes[0].node, notes)
            self.assertIn("é", changes[0].text)
            app.queue_key("down", "tab")
            app.step()
            app.queue_text("Next")
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(changes[1].node, next_field)
            self.assertEqual(changes[1].text, "Next")

            notes.textarea_layout(width=-1, height=105)
            app.step()
            self.assertEqual(app.bounds(notes)[2:], (608, 105))
            notes.textarea_layout().detail("")
            app.step()
            self.assertEqual(app.bounds(notes)[2], 280)
            self.assertEqual(notes.current_text(), changes[0].text)
            self.assertEqual(app.dispatch(), 0)

    def check_older_textarea_provider(self, app):
        self.assertFalse(app.supports_textarea_layout())
        notes = textarea("note").detail("Write a note")
        root = column().children(notes)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_textarea_configure_layout_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        notes.detail("").textarea_layout(rows=4)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_textarea_configure_layout_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        notes.textarea_layout()
        app.mount(root).step()
        self.press(app, notes)
        app.queue_text("Legacy")
        app.step()
        self.assertEqual(notes.current_text(), "Legacy")
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_textarea_configure_layout_v1"):
            notes.textarea_layout(readonly=True)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_textarea_configure_layout_v1"):
            notes.detail("Write a note")
        app.queue_text("!")
        app.step()
        self.assertEqual(notes.current_text(), "Legacy!")

    def test_older_textarea_provider(self):
        with App() as app, patch.object(app._api, "configure_textarea_layout", None):
            self.check_older_textarea_provider(app)
        legacy = os.environ.get("CUI_TEXTAREA_LEGACY_LIBRARY")
        if legacy:
            with App(library=legacy) as app:
                self.check_older_textarea_provider(app)

    def test_boolean_events_and_disabled(self):
        for factory in (checkbox,radio,switch,toggle):
            with self.subTest(factory=factory.__name__), App(width=800,height=800) as app:
                events=[]
                first=factory('first','First').on_change(events.append)
                second=factory('second','Disabled').disabled()
                app.mount(column().children(first,second));app.step()
                self.press(app,first);app.dispatch()
                self.assertTrue(first.is_checked());self.assertTrue(events[0].checked)
                self.press(app,second);self.assertEqual(app.dispatch(),0)
                self.assertFalse(second.is_checked())

    def test_radio_motion_preserves_callbacks(self):
        with self.assertRaises(ValueError):
            checkbox('check').animate_selection()
        with self.assertRaises(TypeError):
            radio('radio').animate_selection(1)
        with App() as app:
            self.assertTrue(app.supports_radio_motion())
            first, second = item('a', 'Standard'), item('b', 'Priority')
            changes = []
            group = radio_group('delivery').children(first, second).select(first)
            group.animate_selection().on_change(changes.append)
            single = radio('alternate', 'Use alternate pickup').on_change(changes.append)
            app.mount(column().children(group, single))
            app.step()
            self.press(app, second)
            self.assertIs(group.selected(), second)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(changes[0].selected_handle,
                             (second._handle.slot, second._handle.generation))
            single.animate_selection()
            app.step()
            self.press(app, single)
            self.assertTrue(single.is_checked())
            self.assertEqual(app.dispatch(), 1)
            self.assertTrue(changes[1].checked)
            single.animate_selection(False)
            group.animate_selection(False)
            app.step()
            self.assertEqual(app.dispatch(), 0)

    def check_radio_provider_without_motion(self, app):
        self.assertFalse(app.supports_radio_motion())
        choice = radio('choice', 'Choice').animate_selection()
        root = column().children(choice)
        with self.assertRaisesRegex(RuntimeError, 'cui_bridge_radio_set_motion_v1'):
            app.mount(root)
        self.assertIsNone(root._handle)
        choice.animate_selection(False)
        app.mount(root).step()
        self.press(app, choice)
        self.assertTrue(choice.is_checked())
        with self.assertRaisesRegex(RuntimeError, 'cui_bridge_radio_set_motion_v1'):
            choice.animate_selection()

    def test_older_provider_keeps_immediate_radio(self):
        with App() as app, patch.object(app._api, 'radio_set_motion', None):
            self.check_radio_provider_without_motion(app)
        legacy = os.environ.get('CUI_RADIO_LEGACY_LIBRARY')
        if legacy:
            with App(library=legacy) as app:
                self.check_radio_provider_without_motion(app)

    def test_radio_decoration_keeps_one_selection_event(self):
        with self.assertRaises(ValueError):
            label("Caption").decorate_content()
        with self.assertRaises(TypeError):
            item("option").decorate_content(1)
        with App() as app:
            self.assertTrue(app.supports_radio_item_content())
            first = item("first", "Standard")
            caption = tag("recommendation", "Recommended")
            second = (item("second", "Priority").detail("Tracked delivery")
                      .children(column().children(caption)).decorate_content())
            changes = []
            group = radio_group("delivery").children(first, second).select(first)
            app.mount(column().children(group.on_change(changes.append))).step()
            self.press(app, caption)
            self.assertIs(group.selected(), second)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(changes[0].node, group)
            second.decorate_content(False)
            app.step()
            with self.assertRaises(BridgeError):
                app.bounds(caption)
            self.assertIs(group.selected(), second)
            second.decorate_content()
            app.step()
            self.assertGreater(app.bounds(caption)[2], 0)
            self.assertEqual(app.dispatch(), 0)

    def test_invalid_radio_decoration_preserves_hidden_children(self):
        with App() as app:
            hidden = button("action")
            option = item("option", "Priority").children(column().children(hidden))
            group = radio_group("delivery").children(option.decorate_content())
            root = column().children(group)
            with self.assertRaisesRegex(ValueError, "button cannot decorate"):
                app.mount(root)
            self.assertIsNone(root._handle)
            option.decorate_content(False)
            app.mount(root).step()
            with self.assertRaises(BridgeError):
                option.decorate_content()
            with self.assertRaises(BridgeError):
                app.bounds(hidden)

        with App() as app:
            wrong_parent = tabs("tabs").children(item("tab").decorate_content())
            with self.assertRaisesRegex(ValueError, "direct RadioGroup Item"):
                app.mount(column().children(wrong_parent))

    def check_provider_without_radio_decoration(self, app):
        self.assertFalse(app.supports_radio_item_content())
        caption = label("Recommended")
        option = item("option", "Priority").children(caption).decorate_content()
        group = radio_group("delivery").children(option)
        root = column().children(group)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_item_set_content_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        option.decorate_content(False)
        app.mount(root).step()
        with self.assertRaises(BridgeError):
            app.bounds(caption)
        self.press(app, option)
        self.assertIs(group.selected(), option)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_item_set_content_v1"):
            option.decorate_content()

    def test_older_provider_keeps_radio_selection_without_decoration(self):
        with App() as app, patch.object(app._api, "radio_item_set_content", None):
            self.check_provider_without_radio_decoration(app)
        legacy = os.environ.get("CUI_RADIO_LEGACY_LIBRARY")
        if legacy:
            with App(library=legacy) as app:
                self.check_provider_without_radio_decoration(app)

    def test_radio_tooltip_is_optional_and_keeps_selection_events(self):
        with self.assertRaises(ValueError):
            checkbox("check").radio_tooltip("Wrong control")
        with self.assertRaises(ValueError):
            radio("radio").radio_tooltip("é" * 129)
        with self.assertRaises(ValueError):
            radio("radio").radio_tooltip("Bad\0hint")
        for delay in (-1, 10_001, True, 350.5):
            with self.subTest(delay=delay), self.assertRaises(ValueError):
                radio("radio").radio_tooltip("Hint", delay_ms=delay)
        with App() as app:
            bad = tabs("tabs").children(item("tab").radio_tooltip("Wrong parent"))
            with self.assertRaisesRegex(ValueError, "direct RadioGroup Item"):
                app.mount(column().children(bad))
            self.assertTrue(app.supports_radio_tooltip())
            standard = item("first", "Standard")
            priority = item("second", "Priority").radio_tooltip("Suivre le colis", delay_ms=0)
            alternate = radio("alternate", "Also send a copy").radio_tooltip("Email a receipt")
            changes = []
            group = radio_group("delivery").children(standard, priority).select(standard)
            app.mount(column().children(group.on_change(changes.append),
                                        alternate.on_change(changes.append))).step()
            x, y, w, h = app.bounds(priority)
            app.queue_pointer("move", x + w / 2, y + h / 2)
            app.step()
            self.assertEqual(app.dispatch(), 0)
            self.press(app, priority)
            self.assertIs(group.selected(), priority)
            self.assertEqual(app.dispatch(), 1)
            priority.radio_tooltip("Track shipment", delay_ms=0)
            alternate.radio_tooltip(None)
            app.step()
            self.assertEqual(app.dispatch(), 0)
            self.press(app, alternate)
            self.assertTrue(alternate.is_checked())
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual([event.node for event in changes], [group, alternate])

    def check_provider_without_radio_tooltip(self, app):
        self.assertFalse(app.supports_radio_tooltip())
        choice = radio("choice", "Choice").radio_tooltip("A hint")
        root = column().children(choice)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_set_tooltip_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        choice.radio_tooltip(None)
        app.mount(root).step()
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_set_tooltip_v1"):
            choice.radio_tooltip("A hint")
        choice.radio_tooltip("")
        self.press(app, choice)
        self.assertTrue(choice.is_checked())

    def test_older_provider_keeps_radio_selection_without_tooltip(self):
        with App() as app, patch.object(app._api, "radio_set_tooltip", None):
            self.check_provider_without_radio_tooltip(app)
        legacy = os.environ.get("CUI_RADIO_LEGACY_LIBRARY")
        if legacy:
            with App(library=legacy) as app:
                self.check_provider_without_radio_tooltip(app)

    def test_radio_tab_index_keeps_one_group_stop_and_existing_events(self):
        with self.assertRaises(ValueError):
            item("wrong").tab_index(-2)
        for value in (True, 1.5, "0"):
            with self.subTest(value=value), self.assertRaises(TypeError):
                radio("wrong").tab_index(value)
        for value in (-(1 << 31) - 1, 1 << 31):
            with self.subTest(value=value), self.assertRaises(ValueError):
                radio_group("outside-range").tab_index(value)

        with App() as app:
            self.assertTrue(app.supports_radio_tab_index())
            clicks, changes = [], []
            review = button("review").label("Review order").on_click(clicks.append)
            single = radio("alternate", "Alternate").tab_index((1 << 31) - 1)
            single.on_change(changes.append)
            standard, priority = item("standard", "Standard"), item("priority", "Priority")
            group = radio_group("delivery").children(standard, priority).select(standard)
            group.tab_index(-(1 << 31)).on_change(changes.append)
            app.mount(column().children(review, single, group)).step()

            def press(key, modifiers=0):
                app.queue_key("down", key, modifiers=modifiers)
                app.queue_key("up", key, modifiers=modifiers)
                app.step()

            press("tab")
            press("down")
            self.assertEqual(changes, [])
            self.assertIs(group.selected(), priority)
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual(changes[0].selected_handle,
                             (priority._handle.slot, priority._handle.generation))
            press("tab")
            press("enter")
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(clicks[0].node, review)
            press("tab", modifiers=1)
            press("up")
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(group.selected(), standard)
            press("tab")
            press("tab")
            press("enter")
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(changes[-1].node, single)
            self.assertTrue(changes[-1].checked)

            group.tab_index(None)
            single.tab_index(0)
            app.step()
            self.assertEqual(app.dispatch(), 0)
            press("tab")
            press("down")
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(group.selected(), priority)

    def check_provider_without_radio_tab_index(self, app):
        self.assertFalse(app.supports_radio_tab_index())
        choice = radio("choice", "Choice").tab_index(0)
        root = column().children(choice)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_set_tab_index_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        choice.tab_index(None)
        app.mount(root).step()
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_set_tab_index_v1"):
            choice.tab_index(-1)
        choice.tab_index(None)
        self.press(app, choice)
        self.assertTrue(choice.is_checked())

    def test_older_provider_keeps_default_radio_order(self):
        with App() as app, patch.object(app._api, "radio_set_tab_index", None):
            self.check_provider_without_radio_tab_index(app)
        legacy = os.environ.get("CUI_RADIO_LEGACY_LIBRARY")
        if legacy:
            with App(library=legacy) as app:
                self.check_provider_without_radio_tab_index(app)

    def test_radio_paint_layout_and_selection(self):
        with App(width=420, height=320) as app:
            self.assertTrue(app.supports_radio_paint())
            change = []
            first = item("standard", "Standard")
            priority = item("priority", "Priority").detail("Tracked delivery")
            group = radio_group("delivery").children(first, priority).select(first).on_change(change.append)
            single = radio("extra", "Save a copy").on_change(change.append)
            app.mount(column().children(single, group)).step()
            baseline = app.bounds(single)
            priority_height = app.bounds(priority)[3]
            group.radio_paint(RadioPaintLayer.BASE, RadioPaint(root_padding=8))
            priority.radio_paint(RadioPaintLayer.BASE, RadioPaint(
                indicator_extent=28, description_weight=3, description_size=16))
            priority.radio_paint(RadioPaintLayer.CHECKED, RadioPaint(root_background_rgba=0))
            single.radio_paint(RadioPaintLayer.BASE, RadioPaint(root_padding=9, label_size=22))
            single.radio_paint(RadioPaintLayer.HOVERED, RadioPaint(root_background_rgba=0x224466FF))
            app.step()
            styled = app.bounds(single)
            self.assertGreater(styled[3], baseline[3])
            self.assertGreater(app.bounds(priority)[3], priority_height)
            self.assertEqual(app.dispatch(), 0)

            x, y, width, height = styled
            app.queue_pointer("move", x + width / 2, y + height / 2)
            app.step()
            self.assertEqual(app.bounds(single), styled)
            self.press(app, single)
            self.assertEqual(app.dispatch(), 1)
            self.assertTrue(single.is_checked())
            self.assertTrue(change[-1].checked)
            self.press(app, priority)
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(group.selected(), priority)
            self.assertEqual(change[-1].selected_handle,
                             (priority._handle.slot, priority._handle.generation))
            single.radio_paint(RadioPaintLayer.BASE, None)
            group.radio_paint(RadioPaintLayer.BASE, RadioPaint())
            priority.radio_paint(RadioPaintLayer.BASE, None)
            app.step()
            self.assertEqual(app.bounds(single)[3], baseline[3])
            self.assertEqual(app.bounds(priority)[3], priority_height)
            self.assertEqual(app.dispatch(), 0)

    def test_radio_paint_preflight_and_wire(self):
        from cui_bridge.radio_paint import radio_paint_wire

        base, pressed = RadioPaintLayer.BASE, RadioPaintLayer.PRESSED
        wire = radio_paint_wire("item", base, RadioPaint(
            root_background_rgba=0, root_border_width=0, description_weight=3))
        self.assertEqual((wire.struct_size, wire.schema_version, wire.reserved), (88, 1, 0))
        self.assertEqual(wire.fields, (1 << 0) | (1 << 2) | (1 << 17))
        self.assertEqual(wire.root_background_rgba, 0)
        self.assertEqual(wire.description_weight, 3)
        self.assertIsNone(radio_paint_wire("radio", base, RadioPaint()))
        with self.assertRaises(TypeError):
            radio("choice").radio_paint(0, RadioPaint())
        for kind, layer, paint in (
            (checkbox("not-radio"), base, RadioPaint(root_radius=4)),
            (radio_group("group"), pressed, RadioPaint(root_background_rgba=1)),
            (radio_group("group"), base, RadioPaint(indicator_extent=18)),
            (radio("choice"), pressed, RadioPaint(root_padding=2)),
            (radio("choice"), base, RadioPaint(description_weight=3)),
            (radio("choice"), base, RadioPaint(label_size=float("nan"))),
            (radio("choice"), base, RadioPaint(label_size=129)),
            (radio("choice"), base, RadioPaint(mark_rgba=-1)),
            (radio("choice"), base, RadioPaint(root_background_rgba=True)),
        ):
            with self.subTest(kind=kind.kind, paint=paint), self.assertRaises(ValueError):
                kind.radio_paint(layer, paint)

        child = item("setting", "Setting").radio_paint(base, RadioPaint(root_padding=9))
        root = column().children(tabs("tabs").children(child))
        with App() as app:
            with self.assertRaisesRegex(ValueError, "direct RadioGroup Item"):
                app.mount(root)
            self.assertIsNone(root._handle)

    def check_provider_without_radio_paint(self, app):
        self.assertFalse(app.supports_radio_paint())
        base = RadioPaintLayer.BASE
        paint = RadioPaint(root_padding=7)
        choice = radio("choice", "Choice").radio_paint(base, paint)
        root = column().children(choice)
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_set_paint_v1"):
            app.mount(root)
        self.assertIsNone(root._handle)
        choice.radio_paint(base, None)
        app.mount(root).step()
        with self.assertRaisesRegex(RuntimeError, "cui_bridge_radio_set_paint_v1"):
            choice.radio_paint(base, paint)
        choice.radio_paint(base, None)
        self.press(app, choice)
        self.assertTrue(choice.is_checked())

    def test_older_provider_keeps_default_radio_paint(self):
        with App() as app, patch.object(app._api, "radio_set_paint", None):
            self.check_provider_without_radio_paint(app)
        legacy = os.environ.get("CUI_RADIO_LEGACY_LIBRARY")
        if legacy:
            with App(library=legacy) as app:
                self.check_provider_without_radio_paint(app)

    def test_numeric_ranges_and_static(self):
        with App(width=800,height=800) as app:
            s=slider('slider').range(10,100,5).value(30)
            n=number_input('number').range(-100,100,1).value(-20)
            p=progress('progress').value(.5)
            b=badge('badge','Ready')
            app.mount(column().children(s,n,p,b));app.step()
            self.assertEqual(s.current_value(),30)
            self.assertEqual(n.current_value(),-20)
            self.assertEqual(p.current_value(),.5)
            self.assertGreater(app.bounds(b)[2],0)
            with self.assertRaises(ValueError):s.value(float('nan'))
            self.assertEqual(s.current_value(),30)

    def test_copied_utf8_input(self):
        for factory in (input,textarea):
            with self.subTest(factory=factory.__name__), App(width=800,height=800) as app:
                events=[];field=factory('field').on_change(events.append)
                app.mount(column().children(field));app.step();self.press(app,field)
                app.queue_text('é');app.step()
                app.queue_text('✓');app.step()
                self.assertEqual(field.current_text(),'é✓')
                app.dispatch()
                self.assertEqual([e.text for e in events],['é','é✓'])
                with self.assertRaises(ValueError):app.queue_text('bad\0text')
                app.close()
                with self.assertRaises(RuntimeError):field.current_text()

    def test_group_selection_and_disclosures(self):
        with App(width=800,height=800) as app:
            a=item('a','First');b=item('b','Second');events=[]
            group=radio_group('group').children(a,b).select(a).on_change(events.append)
            content=label('Visible content');fold=item('fold','Details').children(content)
            disclosure=accordion('accordion').children(fold)
            app.mount(column().children(group,disclosure));app.step()
            self.assertIs(group.selected(),a)
            self.press(app,b);app.dispatch();self.assertIs(group.selected(),b)
            self.assertEqual(events[0].selected_handle,(b._handle.slot,b._handle.generation))
            with self.assertRaises(Exception):app.bounds(content)
            self.press(app,fold);self.assertGreater(app.bounds(content)[2],0)
            with self.assertRaises(ValueError):group.select(item('foreign'))
        for factory in (collapsible,tabs):
            with App(width=800,height=800) as app:
                content=label('Panel content')
                if factory is tabs:
                    panel=item('tab','Tab').children(content)
                    node= factory('node').children(panel).select(panel)
                else:
                    node=factory('node','Details').children(content).open()
                app.mount(column().children(node,alert('alert','Notice').detail('More detail')))
                app.step();self.assertGreater(app.bounds(content)[2],0)

    def test_select_and_combobox(self):
        with App(width=800,height=800) as app:
            events=[];a=item('a','Apple');b=item('b','Banana')
            field=select('select','Fruit').detail('Choose').children(a,b).on_change(events.append)
            combo=combobox('combo','Ch').detail('Search').children(item('cherry','Cherry'))
            app.mount(column().children(field,combo));app.step()
            self.press(app,field);self.press(app,b);app.dispatch()
            self.assertIs(field.selected(),b)
            self.assertEqual(events[0].selected_handle,(b._handle.slot,b._handle.generation))
            self.press(app,combo);app.queue_text('e');app.step()
            self.assertEqual(combo.current_text(),'Che')

    def test_dropdown_split_action_and_menu(self):
        with App() as app:
            events=[];option=item('export','Export CSV')
            node=dropdown_button('dropdown','Export').children(option).on_click(events.append).on_change(events.append)
            app.mount(column().children(node));app.step()
            for part in ('action','menu'):
                x,y,w,h=app.dropdown_bounds(node,part)
                app.queue_pointer('down',x+w/2,y+h/2);app.queue_pointer('up',x+w/2,y+h/2)
                app.step();app.dispatch()
            self.assertEqual(events[0].type,'click')
            self.press(app,option);app.dispatch()
            self.assertEqual(events[-1].selected_handle,(option._handle.slot,option._handle.generation))

if __name__=='__main__':unittest.main()
