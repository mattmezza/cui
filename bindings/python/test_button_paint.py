"""Headless Button paint authoring, compatibility and interaction checks."""
import os
import unittest

import cui_bridge as cui


def click(app, node):
    x, y, width, height = app.bounds(node)
    for phase in ("down", "up"):
        app.queue_pointer(phase, x + width / 2, y + height / 2)


class ButtonPaintTests(unittest.TestCase):
    def test_validation_and_copied_values(self):
        phase = cui.ButtonPaintPhase
        source = [cui.BoxShadow(offset_y=1, kind=cui.ShadowKind.INSET)]
        value = cui.ButtonPaint(background_rgba=0, radius=0, opacity=0,
                                corners=cui.CornerRadii(1, 2, 3, 4), shadows=source)
        source.clear()
        wire = value._wire(None)
        self.assertEqual((wire.struct_size, wire.fields, wire.shadow_count), (248, 121, 1))
        self.assertEqual((wire.bottom_left, wire.shadows[0].offset_y, wire.shadows[0].kind), (3, 1, 1))
        self.assertEqual(cui.ButtonPaint(shadows=())._wire(None).fields, 64)
        with self.assertRaises(ValueError):
            cui.column().button_paint(phase.HOVER, value)
        with self.assertRaises(TypeError):
            cui.button().button_paint(1, value)
        for invalid in ({"opacity": float("nan")}, {"radius": 16385},
                        {"foreground_rgba": True}, {"shadows": [cui.BoxShadow()] * 9}):
            with self.assertRaises(ValueError):
                cui.ButtonPaint(**invalid)

    def test_provider_without_paint_preserves_default_behavior(self):
        phase = cui.ButtonPaintPhase.HOVER
        with cui.App(backend="none") as app:
            expected = os.getenv("CUI_EXPECT_BUTTON_PAINT")
            if expected is not None:
                self.assertEqual(app.supports_button_paint(), expected == "1")
            app._api.button_set_paint = None
            self.assertFalse(app.supports_button_paint())
            node = cui.button("save").button_paint(phase, cui.ButtonPaint(background_rgba=0))
            root = cui.column().children(node)
            with self.assertRaisesRegex(RuntimeError, "cui_bridge_button_set_paint_v1"):
                app.mount(root)
            self.assertIsNone(node._handle)
            self.assertIs(node.button_paint(phase, None), node)
            app.mount(root)
            app.step()
            before = app.bounds(node)
            with self.assertRaises(RuntimeError):
                node.button_paint(phase, cui.ButtonPaint(shadows=()))
            self.assertIsNone(node._button_paints)
            node.button_paint(phase, cui.ButtonPaint())
            app.step()
            self.assertEqual(app.bounds(node), before)

    def test_live_group_and_named_actions(self):
        phase = cui.ButtonPaintPhase
        with cui.App(backend="none", width=640, height=480) as app:
            if not app.supports_button_paint():
                self.skipTest("provider has no Button paint")
            events = []
            list_view = cui.button("list").label("List")
            grid = cui.button("grid").label("Grid").on_click(events.append)
            grid.button_paint(phase.SELECTED, cui.ButtonPaint(
                background_rgba=0x154467ff, foreground_rgba=0xffffffff,
                shadows=(cui.BoxShadow.css(0, 1, 2, kind=cui.ShadowKind.INSET),)))
            modes = cui.button_group("view").children(list_view, grid).selection(
                "single", list_view).on_change(events.append)
            standalone = cui.button("save").label("Save").button_paint(
                phase.DISABLED, cui.ButtonPaint(opacity=0.5))
            publish = cui.button("publish").label("Publish").dialog_action("confirm")
            publish.button_paint(phase.FOCUS, cui.ButtonPaint(border_rgba=0x154467ff))
            dialog = cui.dialog("confirm", "Publish report?").dialog_options(centered=True)
            dialog.children(cui.dialog_slot("actions", "footer").children(publish))
            undo = cui.button("undo").label("Undo").on_click(events.append)
            undo.button_paint(phase.HOVER, cui.ButtonPaint(radius=2, shadows=()))
            notice = cui.notification("notice", "Saved").action(undo)
            app.mount(cui.column().gap(12).children(modes, standalone, dialog, notice))
            app.step()
            before = app.bounds(grid)
            grid.button_paint(phase.ACTIVE, cui.ButtonPaint(shadows=()))
            app.step()
            self.assertEqual(app.bounds(grid), before)
            self.assertEqual(app.dispatch(), 0)
            click(app, grid)
            app.step()
            self.assertEqual(modes.current_selection(), ("single", (grid,)))
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([event.type for event in events], ["click", "change"])
            grid.button_paint(phase.SELECTED, None)
            dialog.open()
            app.step()
            click(app, publish)
            app.step()
            self.assertFalse(dialog.is_open())
            app.dispatch()
            notice.open()
            app.step()
            click(app, undo)
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertIs(events[-1].node, undo)
            self.assertTrue(notice.is_open())


if __name__ == "__main__":
    unittest.main()
