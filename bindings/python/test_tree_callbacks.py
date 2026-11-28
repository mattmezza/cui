"""Exercise retained Tree handlers through real pointer and keyboard input."""
import ctypes as C
from dataclasses import FrozenInstanceError
import os
import unittest
from unittest.mock import patch
import weakref

import cui_bridge as cui
from test_value_notifications_v1 import click, queue_click


class TreeCallbacks(unittest.TestCase):
    def test_net_changes_then_each_invocation_with_copied_evidence(self):
        changes, activations, legacy = [], [], []
        documents = cui.item("documents", "Documents").checked(True).on_change(legacy.append)
        notes = cui.item("notes", "Release notes").step_status(1)
        overview = cui.item("overview", "Overview").on_click(legacy.append)
        tree = (cui.tree("files").children(documents, notes, overview).select(documents)
                .on_change(legacy.append).on_tree_change(changes.append)
                .on_tree_activate(activations.append))
        with cui.App(width=640, height=480) as app:
            self.assertTrue(app.supports_tree_change_notifications())
            self.assertTrue(app.supports_tree_row_activation())
            app.mount(cui.column().children(tree))
            app.step()
            queue_click(app, app.bounds(documents), 12)
            queue_click(app, app.bounds(overview))
            app.queue_key("down", "enter")
            app.queue_key("up", "enter")
            app.step()
            self.assertEqual((changes, activations, legacy), ([], [], []))
            order = []

            def change(event):
                order.append(event.reason)
                changes.append(event)

            def activate(event):
                order.append(event.kind)
                activations.append(event)

            tree.on_tree_change(change).on_tree_activate(activate)
            self.assertEqual(app.dispatch(), 4)
            self.assertEqual(order, ["selection", "expansion", "tree-activation", "tree-activation"])
            selection, expansion = changes
            self.assertIsInstance(selection, cui.TreeSelectionNotificationV1)
            self.assertIsInstance(expansion, cui.TreeExpansionNotificationV1)
            self.assertEqual((selection.node, selection.previous_node, selection.selected_node),
                             (tree, documents, overview))
            self.assertEqual((selection.source, selection.event_index), ("pointer", 3))
            self.assertEqual((expansion.node, expansion.tree_node, expansion.expanded),
                             (documents, tree, False))
            self.assertEqual((expansion.source, expansion.event_index), ("pointer", 1))
            self.assertEqual([notice.frame_sequence for notice in [expansion, *activations]],
                             [selection.frame_sequence] * 3)
            self.assertEqual([(event.node, event.tree_node, event.source, event.event_index)
                              for event in activations],
                             [(overview, tree, "pointer", 3), (overview, tree, "keyboard", 4)])
            self.assertEqual((app.dispatch(), legacy), (0, []))

            queue_click(app, app.bounds(documents))
            queue_click(app, app.bounds(overview))
            app.step()
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual(len(changes), 2)  # Returning to Overview cancels the net change.
            self.assertEqual([notice.node for notice in activations[2:]], [documents, overview])
            self.assertEqual(legacy, [])

            app.queue_text("d")
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertEqual((changes[-1].selected_node, changes[-1].source, changes[-1].event_index),
                             (documents, None, 0))
            handle = activations[0].tree_handle
        self.assertEqual(handle, selection.handle)
        with self.assertRaises(FrozenInstanceError):
            expansion.expanded = True

    def test_capture_and_handler_are_independent_and_manual_poll_does_not_dispatch(self):
        typed, ordinary = [], []
        first = cui.item("first", "First").on_click(ordinary.append)
        second = cui.item("second", "Second").on_click(ordinary.append)
        blocked = cui.item("blocked", "Blocked").disabled()
        status = cui.input("status", "Ready")
        tree = (cui.tree("files").children(first, second, blocked).select(first)
                .on_change(ordinary.append))

        class Activate:
            def __bool__(self):
                return False

            def __call__(_handler, event):
                typed.append(event)
                status.label("Opened")
                tree.on_tree_activate(None)

        with cui.App() as app:
            app.mount(cui.column().children(tree, status))
            app.step()
            click(app, first)
            self.assertEqual(app.dispatch(), 0)
            tree.on_tree_activate(Activate())
            queue_click(app, app.bounds(second))
            queue_click(app, app.bounds(second))
            app.step()
            tree.row_activation(False)
            self.assertEqual(app.dispatch(), 3)
            self.assertEqual([(event.type, event.node) for event in ordinary],
                             [("change", tree), ("click", second)])
            self.assertEqual((len(typed), typed[0].node, status.current_text()), (1, second, "Opened"))
            click(app, second)
            self.assertEqual(app.dispatch(), 0)

            tree.on_tree_activate(typed.append).on_tree_change(typed.append)
            click(app, first)
            self.assertEqual([type(event) for event in app.poll_events()], [cui.Event, cui.Event])
            click(app, second)
            self.assertEqual([type(event) for event in app.poll_interaction_notifications_v1()],
                             [cui.TreeSelectionNotificationV1, cui.TreeActivationNotificationV1])
            click(app, blocked)
            self.assertEqual((app.dispatch(), len(typed)), (0, 1))
            tree.on_tree_change(None).on_tree_activate(None)
            click(app, first)
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([(event.type, event.node) for event in ordinary[2:]],
                             [("change", tree), ("click", first)])

    def test_first_registration_mid_drain_keeps_old_categories(self):
        calls = []
        branch = cui.item("branch", "Branch").checked(True).on_change(calls.append)
        child = cui.item("child", "Child").step_status(1)
        tree = cui.tree("files").children(branch, child).row_activation()
        enable = cui.button("Enable").on_click(lambda _: tree.on_tree_change(calls.append))
        command = cui.command("actions").children(cui.item("export", "Export"))
        command.on_command_change(calls.append)
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(enable, tree, command))
            app.step()
            click(app, enable)
            queue_click(app, app.bounds(branch), 12)
            app.step()
            self.assertEqual(app.dispatch(), 2)
            self.assertEqual([(type(event), event.node) for event in calls], [(cui.Event, branch)])
            queue_click(app, app.bounds(branch), 12)
            app.step()
            self.assertEqual(app.dispatch(), 1)
            self.assertIsInstance(calls[-1], cui.TreeExpansionNotificationV1)
            self.assertTrue(calls[-1].expanded)

    def test_removal_drops_pending_origin_and_close_releases_callback(self):
        calls = []
        notes = cui.item("notes", "Notes")
        tree = cui.tree("files").children(notes).select(notes)
        row = cui.item("row", "Files").children(tree)
        listing = cui.virtual_list("workspaces").children(row)
        remove = cui.button("Remove").on_click(lambda _: listing.remove_virtual_list_item(row))

        def remember(event):
            calls.append(event)

        ref = weakref.ref(remember)
        tree.on_tree_change(remember).on_tree_activate(remember)
        del remember
        with cui.App(width=640, height=480) as app:
            app.mount(cui.column().children(remove, listing))
            listing.set_virtual_list_rows([(row, 140)])
            app.step()
            click(app, notes)
            self.assertEqual(app.dispatch(), 1)
            click(app, remove)
            click(app, notes)
            self.assertEqual((app.dispatch(), len(calls)), (1, 1))
            self.assertIsNone(ref())
            with self.assertRaisesRegex(RuntimeError, "disposed"):
                tree.on_tree_change(None)

        with cui.App() as app:
            notes = cui.item("notes", "Notes")

            def close(event):
                calls.append(event)
                app.close()

            ref = weakref.ref(close)
            tree = cui.tree("files").children(notes).select(notes).on_tree_activate(close)
            del close
            app.mount(cui.column().children(tree))
            app.step()
            queue_click(app, app.bounds(notes))
            queue_click(app, app.bounds(notes))
            app.step()
            self.assertEqual((app.dispatch(), len(calls)), (1, 2))
            self.assertIsNone(ref())

    def test_capability_and_setter_failures_leave_existing_delivery_intact(self):
        calls = []
        before = cui.item("before", "Before")
        after = cui.item("after", "After").on_click(calls.append)
        tree = (cui.tree("files").children(before, after).select(before)
                .on_change(calls.append).on_tree_change(calls.append))
        root = cui.column().children(tree)

        def without_tree(app):
            poll, categories = app._value_notification_api_v1()
            return patch.object(app, "_value_notification_api_v1", return_value=(
                poll, categories & ~(cui._TREE_CATEGORY | cui._TREE_ACTIVATION_CATEGORY)))

        path = os.environ.get("CUI_TREE_CALLBACKS_OLD_LIBRARY") or None
        with cui.App(library=path) as app:
            if path:
                self.assertFalse(app.supports_tree_change_notifications())
                self.assertFalse(app.supports_tree_row_activation())
            with without_tree(app):
                with self.assertRaisesRegex(cui.BridgeError, "Tree change notifications unavailable"):
                    app.mount(root)
                self.assertEqual(app._by_handle, {})
                tree.on_tree_change(None).on_tree_activate(calls.append).row_activation(False)
                with self.assertRaisesRegex(cui.BridgeError, "Tree row activation unavailable"):
                    app.mount(root)
                self.assertEqual(app._by_handle, {})
                tree.on_tree_activate(None)
                app.mount(root)
                app.step()
                with self.assertRaisesRegex(cui.BridgeError, "Tree row activation unavailable"):
                    tree.on_tree_activate(calls.append)
                click(app, after)
                self.assertEqual(app.dispatch(), 1)
                self.assertEqual([(event.type, event.node) for event in calls], [("change", tree)])

        calls.clear()
        with cui.App() as app:
            row = cui.item("row", "Row")
            tree = cui.tree("tree").children(row).select(row).on_tree_activate(calls.append)
            app.mount(cui.column().children(tree))
            app.step()
            tree.row_activation(False)
            with patch.object(app._api, "tree_set_row_activation", return_value=5):
                with self.assertRaises(cui.BridgeError):
                    tree.on_tree_activate(lambda _: self.fail("replaced handler"))
            click(app, row)
            self.assertEqual(app.dispatch(), 0)
            tree.row_activation()
            click(app, row)
            self.assertEqual((app.dispatch(), len(calls)), (1, 1))

    def test_tree_dispatch_retains_the_ordinary_text_limit(self):
        with self.assertRaisesRegex(TypeError, "require Tree"):
            cui.item("row").on_tree_activate(None)
        with self.assertRaisesRegex(TypeError, "callable or None"):
            cui.tree("files").on_tree_change(1)
        with cui.App() as app:
            tree = cui.tree("files").on_tree_change(lambda _: None).on_tree_activate(lambda _: None)
            app.mount(cui.column().children(tree))
            capacities = []

            def capacity(_app, _size, mask, _raw, _buffer, size, required):
                self.assertEqual(mask, cui._TREE_CATEGORY | cui._TREE_ACTIVATION_CATEGORY)
                capacities.append(size)
                C.cast(required, C.POINTER(C.c_uint32)).contents.value = 8193
                return 5

            _, categories = app._value_notification_api_v1()
            with patch.object(app, "_value_notification_api_v1", return_value=(capacity, categories)):
                with self.assertRaises(cui.BridgeError):
                    app.dispatch()
            self.assertEqual(capacities, [4097])


if __name__ == "__main__":
    unittest.main()
