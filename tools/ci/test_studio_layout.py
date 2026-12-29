# SPDX-License-Identifier: Apache-2.0
"""Exercise actual Tk geometry when a desktop is available."""

from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))


class StudioLayoutTests(unittest.TestCase):
    def test_example_and_dependency_tables(self):
        try:
            import tkinter as tk
        except ImportError:
            self.skipTest("Tk not installed")
        from dpck_tools.studio import app

        try:
            root = tk.Tk()
        except tk.TclError as exc:
            if "display" in str(exc).lower():
                self.skipTest(str(exc))
            raise
        self.addCleanup(root.destroy)
        errors = []
        root.report_callback_exception = lambda _, exc, tb: errors.append(exc)
        root.tk.call("tk", "scaling", 192 / 72)
        with patch.object(app, "load_preferences", return_value={}):
            studio = app.DPCKStudioApp(root)
        self.addCleanup(studio.session.cleanup)
        root.geometry("1000x650")
        root.update()
        self.assertTrue(studio.btn_clean_apply_deps.winfo_ismapped())
        self.assertTrue(studio.dep_tree.winfo_ismapped())
        examples = studio.ex_tree
        deps = studio.dep_tree
        for item in examples.get_children():
            self.assertGreater(examples.column("cat", "width"),
                               studio.table_font.measure(examples.set(item, "cat")))
        for tree in (examples, deps):
            self.assertGreater(tree.bbox(tree.get_children()[0])[3], studio.table_font.metrics("linespace"))
            tree.xview_moveto(1)
            root.update()
            self.assertAlmostEqual(tree.xview()[1], 1)
            tree.xview_moveto(0)
        studio.btn_clean_apply_deps.invoke()
        root.update()
        self.assertGreater(len(studio.mod_tree.get_children()), 0)
        for group in deps.get_children():
            for item in deps.get_children(group):
                self.assertGreater(deps.column("#0", "width"),
                                   studio.table_font.measure(deps.item(item, "text")) + 40)
                self.assertGreater(deps.column("status", "width"),
                                   studio.table_font.measure(deps.set(item, "status")))
        studio.var_ex_search.set("no-such-example")
        root.update()
        self.assertFalse(examples.get_children())
        studio.var_ex_search.set("")
        root.geometry("1600x900")
        root.update()
        self.assertTrue(examples.get_children())
        self.assertTrue(deps.winfo_ismapped())
        studio.notebook.select(studio.tab_lab)
        root.update()
        self.assertFalse(studio.btn_primary_action.winfo_ismapped())
        self.assertTrue(studio.lab.run.winfo_ismapped())
        self.assertTrue(studio.lab.export.winfo_ismapped())
        self.assertEqual(len(studio.lab.fields), 12)
        self.assertTrue(studio.lab.stress.winfo_ismapped())
        from importlib.util import find_spec
        if find_spec("numpy") is not None:
            with patch.object(studio.lab, "start") as start:
                studio.lab.stress.invoke()
                root.update()
                dialog = next(w for w in studio.lab.panel.winfo_children() if isinstance(w, tk.Toplevel))
                action = next(b for group in dialog.winfo_children() for b in group.winfo_children()
                              if isinstance(b, tk.Button) and b.cget("text") == "扰动整定")
                action.invoke()
                root.update()
                start.assert_called_once_with("tune", stress=studio.lab.settings)
                self.assertEqual(studio.lab.settings.pwm_delay, 1.5)
        studio.lab.fields["vin"].set("36")
        self.assertEqual(str(studio.lab.export["state"]), "disabled")
        studio.notebook.select(studio.tab_examples)
        root.update()
        self.assertTrue(studio.btn_primary_action.winfo_ismapped())
        self.assertTrue(studio.btn_clean_apply_deps.winfo_ismapped())
        self.assertFalse(errors, errors)
