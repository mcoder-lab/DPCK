# SPDX-License-Identifier: Apache-2.0
"""Guard Kconfig navigation, cumulative presets, and stable saved configs."""

import importlib.util
from pathlib import Path
import unittest

import kconfiglib as kcl


ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "tools/kconfig/dpc_kconfig.py"


def load_cli():
    spec = importlib.util.spec_from_file_location("dpck_layout_cli", CLI)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def menus_and_symbols(kconf):
    """Map each visible symbol to the navigation path users actually see."""
    paths = {}
    top = []

    def walk(node, ancestry=()):
        while node is not None:
            label = node.prompt[0] if node.prompt else None
            if node.item is kcl.MENU and not ancestry:
                top.append(label)
            if isinstance(node.item, kcl.Symbol) and label:
                paths[node.item.name] = (*ancestry, label)
            if node.list:
                walk(node.list, (*ancestry, label) if node.item is kcl.MENU else ancestry)
            node = node.next

    walk(kconf.top_node.list)
    return top, paths


class KconfigNavigationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cli = load_cli()

    def test_root_has_only_eight_descriptive_menus(self):
        kconf = self.cli.new_config()
        self.cli.verify(kconf)
        titles, paths = menus_and_symbols(kconf)
        self.assertEqual(len(titles), 8)
        for index, label in enumerate(titles, start=1):
            self.assertTrue(label.startswith(f"{index:02d} "), label)
        self.assertIn("MOD_LPF1", paths)
        self.assertGreaterEqual(len(kconf.unique_defined_syms), 70)

    def test_host_tools_menu_is_hidden_on_target_boards(self):
        kconf = self.cli.new_config()
        node = kconf.top_node.list
        while node is not None:
            if node.prompt and node.prompt[0].startswith("08 "):
                break
            node = node.next
        self.assertIsNotNone(node)
        self.assertEqual(kcl.expr_value(node.dep), 2)
        kconf.syms["PLATFORM_ZYNQ7000"].set_value("y")
        self.assertEqual(kcl.expr_value(node.dep), 0)
        kconf.syms["PLATFORM_F2837XS"].set_value("y")
        self.assertEqual(kcl.expr_value(node.dep), 0)

    def test_modules_have_correct_navigation_categories(self):
        _, paths = menus_and_symbols(self.cli.new_config())
        cases = {
            "M1": ("01 ",),
            "M2_PFC": ("01 ",),
            "MOD_LPF1": ("04 ", "DSP"),
            "MOD_TRANSFORM": ("04 ", "DSP"),
            "MOD_TRIG": ("04 ", "基础数学"),
            "MOD_PR": ("05 ", "数字控制器"),
            "MOD_SMO": ("05 ", "角度与电机"),
            "MOD_RAMP": ("05 ", "参考生成"),
            "MOD_SVPWM": ("06 ", "PWM"),
            "MOD_POWER": ("06 ", "采样校准"),
            "MOD_FAULT": ("06 ", "软件阈值"),
            "APP_MC_FOC": ("07 ", "PMSM", "FOC"),
            "APP_MC_SMO": ("07 ", "PMSM", "FOC"),
            "APP_BOOST_PFC": ("07 ", "数字电源"),
            "HOST_BUILD_TESTS": ("08 ",),
        }
        for symbol, prefixes in cases.items():
            with self.subTest(symbol=symbol):
                self.assertIn(symbol, paths)
                self.assertGreaterEqual(len(paths[symbol]), len(prefixes) + 1)
                for group, prefix in zip(paths[symbol], prefixes):
                    self.assertTrue(group.startswith(prefix), paths[symbol])
        for symbol, ancestry in paths.items():
            if symbol.startswith(("MOD_", "APP_", "HOST_", "CLA_MOD_")):
                self.assertGreaterEqual(len(ancestry), 2, symbol)

    def test_standalone_app_does_not_select_cumulative_preset(self):
        kconf = self.cli.new_config()
        kconf.syms["APP_BOOST_PFC"].set_value("y")
        self.cli.verify(kconf)
        self.assertEqual(kconf.syms["APP_BOOST_PFC"].str_value, "y")
        for other in ("APP_BUCK", "APP_MC_FOC", "M1", "M2_PFC"):
            self.assertEqual(kconf.syms[other].str_value, "n", other)
        self.assertEqual(kconf.syms["MOD_SOGI_PLL"].str_value, "y")

    def test_m2_pfc_preset_remains_cumulative(self):
        kconf = self.cli.new_config()
        kconf.syms["M2_PFC"].set_value("y")
        self.cli.verify(kconf)
        for symbol in ("M1", "M2_GRID", "M2_ALGORITHMS", "APP_BUCK",
                       "APP_MC_FOC", "APP_BOOST_PFC"):
            self.assertEqual(kconf.syms[symbol].str_value, "y", symbol)

    def test_export_order_independent_of_ui_menu_position(self):
        minimal = ("DPC_CFG_M2=y\n"
                   "DPC_CFG_HOST_BUILD_TESTS=y\n"
                   "DPC_CFG_BACKEND_TRIG_POLY=y\n"
                   "# DPC_CFG_ENABLE_F64 is not set\n"
                   "DPC_CFG_PLATFORM_ZYNQ7000=y\n")
        expected = ("DPC_CFG_PLATFORM_ZYNQ7000=y\n"
                    "DPC_CFG_BACKEND_TRIG_POLY=y\n"
                    "# DPC_CFG_ENABLE_F64 is not set\n"
                    "DPC_CFG_HOST_BUILD_TESTS=y\n"
                    "DPC_CFG_M2=y\n")
        result = self.cli.stable_defconfig_order(minimal)
        self.assertEqual(result, expected)
        self.assertEqual(self.cli.stable_defconfig_order(result), result)


if __name__ == "__main__":
    unittest.main()
