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

    def test_root_has_seven_menus_without_numbers_or_fast_build(self):
        kconf = self.cli.new_config()
        self.cli.verify(kconf)
        titles, paths = menus_and_symbols(kconf)
        self.assertEqual(titles, [
            "平台与硬件后端",
            "L0 核心：数值精度与调试",
            "L1 基础算法",
            "L2 控制与观测",
            "L2 电力电子基础",
            "L3 控制应用",
            "主机测试、仿真与性能基准",
        ])
        self.assertFalse(any(label[:1].isdigit() for label in titles))
        self.assertFalse(any("快速构建方案" in label for label in titles))
        self.assertIn("MOD_LPF1", paths)
        self.assertGreaterEqual(len(kconf.unique_defined_syms), 70)

    def test_host_tools_menu_is_hidden_on_target_boards(self):
        kconf = self.cli.new_config()
        node = kconf.top_node.list
        while node is not None:
            if node.prompt and node.prompt[0] == "主机测试、仿真与性能基准":
                break
            node = node.next
        self.assertIsNotNone(node)
        self.assertEqual(kcl.expr_value(node.dep), 2)
        kconf.syms["PLATFORM_ZYNQ7000"].set_value("y")
        self.assertEqual(kcl.expr_value(node.dep), 0)
        kconf.syms["PLATFORM_F2837XS"].set_value("y")
        self.assertEqual(kcl.expr_value(node.dep), 0)
        kconf.syms["PLATFORM_CORTEX_M"].set_value("y")
        self.assertEqual(kcl.expr_value(node.dep), 0)

    def test_cortex_m_defaults_and_fpu_capabilities(self):
        kconf = self.cli.new_config()
        kconf.syms["PLATFORM_CORTEX_M"].set_value("y")
        kconf.syms["SECT_RAMFUNC_ENABLE"].set_value("y")
        self.cli.verify(kconf)
        self.assertEqual(kconf.syms["ARCH_ARMV7M"].str_value, "y")
        self.assertEqual(kconf.syms["CORTEX_M_M4F"].str_value, "y")
        self.assertEqual(kconf.syms["BACKEND_TRIG_POLY"].str_value, "y")
        self.assertEqual(kconf.syms["ENABLE_F64"].str_value, "n")
        self.assertEqual(kconf.syms["SECT_RAMFUNC_NAME"].str_value, ".RamFunc")

        h7 = self.cli.new_config()
        h7.syms["PLATFORM_CORTEX_M"].set_value("y")
        h7.syms["CORTEX_M_M7F_DP"].set_value("y")
        self.cli.verify(h7)
        self.assertEqual(h7.syms["HW_HAS_FPU64"].str_value, "y")
        self.assertEqual(h7.syms["ENABLE_F64"].str_value, "y")

    def test_modules_have_correct_navigation_categories(self):
        _, paths = menus_and_symbols(self.cli.new_config())
        cases = {
            "M1": ("L3 控制应用", "旧配置兼容"),
            "M2_PFC": ("L3 控制应用", "旧配置兼容"),
            "M3": ("L3 控制应用", "旧配置兼容"),
            "MOD_LPF1": ("L1 基础算法", "DSP"),
            "MOD_TRANSFORM": ("L1 基础算法", "DSP"),
            "MOD_TRIG": ("L1 基础算法", "基础数学"),
            "MOD_PR": ("L2 控制与观测", "数字控制器"),
            "MOD_SMO": ("L2 控制与观测", "角度与电机"),
            "MOD_FRA": ("L2 控制与观测", "频率响应"),
            "MOD_FLUX": ("L2 控制与观测", "角度与电机"),
            "MOD_RAMP": ("L2 控制与观测", "参考生成"),
            "MOD_PID": ("L2 控制与观测", "数字控制器"),
            "MOD_ADRC": ("L2 控制与观测", "数字控制器"),
            "MOD_SINEGEN": ("L2 控制与观测", "参考生成"),
            "MOD_SCURVE": ("L2 控制与观测", "参考生成"),
            "MOD_SVPWM": ("L2 电力电子基础", "PWM"),
            "MOD_PHASE_SHIFT": ("L2 电力电子基础", "PWM"),
            "MOD_PHASE_SHIFT_EPS": ("L2 电力电子基础", "PWM"),
            "MOD_PFM": ("L2 电力电子基础", "PWM"),
            "MOD_INTERLEAVE": ("L2 电力电子基础", "PWM"),
            "MOD_BURST": ("L2 电力电子基础", "PWM"),
            "MOD_SPWM": ("L2 电力电子基础", "PWM"),
            "MOD_MINPULSE": ("L2 电力电子基础", "PWM"),
            "MOD_DPWM": ("L2 电力电子基础", "PWM"),
            "MOD_THI": ("L2 电力电子基础", "PWM"),
            "MOD_OVERMOD": ("L2 电力电子基础", "PWM"),
            "MOD_DITHER": ("L2 电力电子基础", "PWM"),
            "MOD_POWER": ("L2 电力电子基础", "采样校准"),
            "MOD_NTC": ("L2 电力电子基础", "采样校准"),
            "MOD_ENERGY": ("L2 电力电子基础", "采样校准"),
            "MOD_THD": ("L2 电力电子基础", "采样校准"),
            "MOD_I2T": ("L2 电力电子基础", "软件阈值"),
            "MOD_DERATE": ("L2 电力电子基础", "软件阈值"),
            "MOD_PLAUSIBILITY": ("L2 电力电子基础", "软件阈值"),
            "MOD_FAULT": ("L2 电力电子基础", "软件阈值"),
            "APP_MC_FOC": ("L3 控制应用", "PMSM", "FOC"),
            "APP_MC_SMO": ("L3 控制应用", "PMSM", "FOC"),
            "APP_MC_MTPA_FW": ("L3 控制应用", "PMSM", "FOC"),
            "APP_MC_HFI": ("L3 控制应用", "PMSM", "FOC"),
            "APP_MC_SERVO": ("L3 控制应用", "PMSM", "工业伺服"),
            "APP_MC_BLDC": ("L3 控制应用", "PMSM", "BLDC"),
            "APP_BOOST_PFC": ("L3 控制应用", "数字电源", "PFC"),
            "APP_DAB_SPS": ("L3 控制应用", "数字电源", "DC-DC"),
            "APP_DAB_EPS": ("L3 控制应用", "数字电源", "DC-DC"),
            "APP_LLC": ("L3 控制应用", "数字电源", "DC-DC"),
            "APP_TOTEM_PFC": ("L3 控制应用", "数字电源", "PFC"),
            "APP_GRID_TIE": ("L3 控制应用", "数字电源", "DC-AC"),
            "APP_FSBB": ("L3 控制应用", "数字电源", "DC-DC"),
            "APP_BUCK_IL": ("L3 控制应用", "数字电源", "DC-DC"),
            "APP_PSFB": ("L3 控制应用", "数字电源", "DC-DC"),
            "APP_INV_1PH": ("L3 控制应用", "数字电源", "DC-AC"),
            "APP_VSG_PCS": ("L3 控制应用", "数字电源", "DC-AC"),
            "APP_MPPT": ("L3 控制应用", "数字电源", "新能源"),
            "APP_CHARGER": ("L3 控制应用", "数字电源", "新能源"),
            "APP_BIDIR_DCDC": ("L3 控制应用", "数字电源", "新能源"),
            "APP_VIENNA_PFC": ("L3 控制应用", "数字电源", "PFC"),
            "APP_MOTOR_ID": ("L3 控制应用", "PMSM", "电机参数"),
            "MOD_FSM": ("L3 控制应用", "公共运行框架"),
            "MOD_RATEDIV": ("L3 控制应用", "公共运行框架"),
            "MOD_PARAM_SHADOW": ("L3 控制应用", "公共运行框架"),
            "MOD_SEQ": ("L3 控制应用", "公共运行框架"),
            "MOD_SCOPE": ("L3 控制应用", "公共运行框架"),
            "HOST_BUILD_TESTS": ("主机测试",),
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

    def test_standalone_dab_does_not_pull_in_other_applications(self):
        kconf = self.cli.new_config()
        for symbol in ("APP_DAB_SPS", "MOD_FRA", "MOD_PFM",
                       "MOD_INTERLEAVE", "MOD_BURST"):
            kconf.syms[symbol].set_value("y")
        self.cli.verify(kconf)
        for symbol in ("APP_DAB_SPS", "MOD_PHASE_SHIFT", "MOD_PI",
                       "MOD_SOFTSTART", "MOD_FAULT", "MOD_FRA",
                       "MOD_PFM", "MOD_INTERLEAVE", "MOD_BURST"):
            self.assertEqual(kconf.syms[symbol].str_value, "y", symbol)
        for symbol in ("M1", "M2", "M2_PFC", "APP_BUCK",
                       "APP_MC_FOC", "APP_MC_SMO", "APP_BOOST_PFC"):
            self.assertEqual(kconf.syms[symbol].str_value, "n", symbol)

    def test_m3_standalone_apps_and_full_cumulative_preset(self):
        kconf = self.cli.new_config()
        kconf.syms["APP_DAB_EPS"].set_value("y")
        self.cli.verify(kconf)
        for name in ("APP_DAB_SPS", "APP_DAB_EPS", "MOD_PHASE_SHIFT_EPS",
                     "MOD_PI", "MOD_FAULT"):
            self.assertEqual(kconf.syms[name].str_value, "y", name)
        for name in ("M1", "M2", "M3", "APP_MC_FOC", "APP_GRID_TIE"):
            self.assertEqual(kconf.syms[name].str_value, "n", name)
        full = self.cli.new_config()
        full.syms["M3"].set_value("y")
        self.cli.verify(full)
        for name in ("M1", "M2", "M3", "APP_DAB_EPS", "APP_LLC",
                     "APP_TOTEM_PFC", "APP_GRID_TIE", "APP_MOTOR_ID",
                     "MOD_FLUX", "MOD_FRA"):
            self.assertEqual(full.syms[name].str_value, "y", name)

    def test_m2_pfc_preset_remains_cumulative(self):
        kconf = self.cli.new_config()
        kconf.syms["M2_PFC"].set_value("y")
        self.cli.verify(kconf)
        for symbol in ("M1", "M2_GRID", "M2_ALGORITHMS", "APP_BUCK",
                       "APP_MC_FOC", "APP_BOOST_PFC"):
            self.assertEqual(kconf.syms[symbol].str_value, "y", symbol)

    def test_l1_l2_module_discovery_excludes_l3_sensor_mods(self):
        names = self.cli.l0_l2_modules(self.cli.new_config())
        self.assertEqual(len(names), 82)
        self.assertIn("MOD_BASIC", names)
        for symbol in ("MOD_QMATH", "MOD_PI_Q31", "MOD_SVPWM_Q15"):
            self.assertIn(symbol, names)
        for symbol in ("MOD_SPWM", "MOD_MINPULSE", "MOD_DPWM",
                       "MOD_THI", "MOD_OVERMOD", "MOD_DITHER"):
            self.assertIn(symbol, names)
        for symbol in ("MOD_NTC", "MOD_ENERGY", "MOD_I2T", "MOD_DERATE",
                       "MOD_THD", "MOD_PLAUSIBILITY"):
            self.assertIn(symbol, names)
        for name in ("MOD_PID", "MOD_GAINSCHED", "MOD_FF", "MOD_ADRC",
                     "MOD_REPETITIVE", "MOD_DEADBEAT", "MOD_SMC",
                     "MOD_SINEGEN", "MOD_SCURVE"):
            self.assertIn(name, names)
        for name in ("MOD_HPF1", "MOD_MAVG", "MOD_INTEGRATOR", "MOD_MEDIAN",
                     "MOD_DIFF", "MOD_GOERTZEL", "MOD_SYMCOMP", "MOD_FIR",
                     "MOD_SDFT", "MOD_KALMAN1"):
            self.assertIn(name, names)
        for name in ("MOD_CONST", "MOD_FASTMATH", "MOD_POLY", "MOD_INTERP2D", "MOD_MATRIX", "MOD_STAT"):
            self.assertIn(name, names)
        self.assertIn("MOD_FRA", names)
        self.assertIn("MOD_FAULT", names)
        self.assertNotIn("MOD_ENC_INC", names)
        self.assertNotIn("MOD_HALL", names)

    def test_host_can_select_single_non_pi_module_and_tests(self):
        kconf = self.cli.new_config()
        kconf.syms["PLATFORM_HOST"].set_value("y")
        kconf.syms["MOD_FRA"].set_value("y")
        kconf.syms["HOST_BUILD_TESTS"].set_value("y")
        self.cli.verify(kconf)
        for name in ("MOD_FRA", "HOST_BUILD_TESTS", "MOD_TRIG"):
            self.assertEqual(kconf.syms[name].str_value, "y", name)
        for name in ("MOD_PI", "M1", "M2", "M3", "APP_DAB_SPS"):
            self.assertEqual(kconf.syms[name].str_value, "n", name)

    def test_l0_denormal_default_and_assert_level_range(self):
        kconf = self.cli.new_config()
        self.assertEqual(kconf.syms["SAFE_DENORMAL"].str_value, "y")
        self.assertEqual(kconf.syms["DEBUG_ASSERT_LEVEL"].str_value, "0")
        kconf.syms["SAFE_DENORMAL"].set_value("n")
        self.cli.verify(kconf)
        self.assertEqual(kconf.syms["SAFE_DENORMAL"].str_value, "n")
        for level in ("0", "1", "2"):
            with self.subTest(level=level):
                selected = self.cli.new_config()
                selected.syms["DEBUG_ASSERT_LEVEL"].set_value(level)
                self.cli.verify(selected)
                self.assertEqual(selected.syms["DEBUG_ASSERT_LEVEL"].str_value, level)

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
