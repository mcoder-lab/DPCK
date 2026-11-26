# SPDX-License-Identifier: Apache-2.0
"""Exercise both Kconfig UI launcher entry points without needing a display."""

import importlib.util
from pathlib import Path
import sys
import tempfile
import types
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "tools/kconfig/dpc_kconfig.py"
SEED = ROOT / "configs/host_all_defconfig"


def load_cli():
    spec = importlib.util.spec_from_file_location("dpck_test_kconfig_cli", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class KconfigUiEntryTests(unittest.TestCase):
    def test_menuconfig_and_guiconfig_launch_save_and_regenerate(self):
        cli = load_cli()
        for command in ("menuconfig", "guiconfig"):
            with self.subTest(command=command), tempfile.TemporaryDirectory() as temporary:
                output = Path(temporary)
                config = output / ".config"
                with patch.object(sys, "argv", [str(SCRIPT), "defconfig", str(SEED), "-o", str(output)]):
                    cli.main()
                self.assertIn("DPC_CFG_HOST_BUILD_BENCHMARK=y", config.read_text(encoding="utf-8"))

                called = []
                ui = types.ModuleType(command)

                def menuconfig(kconf):
                    called.append(kconf.syms["APP_BUCK"].str_value)
                    self.assertEqual(kconf.syms["HOST_BUILD_BENCHMARK"].str_value, "y")
                    kconf.syms["HOST_BUILD_BENCHMARK"].set_value("n")
                    kconf.write_config(str(config), save_old=False)

                ui.menuconfig = menuconfig
                with patch.dict(sys.modules, {command: ui}), patch.object(
                    sys, "argv", [str(SCRIPT), command, "-o", str(output)]
                ):
                    cli.main()

                self.assertEqual(called, ["y"])
                self.assertIn(
                    "# DPC_CFG_HOST_BUILD_BENCHMARK is not set",
                    config.read_text(encoding="utf-8"),
                )
                self.assertIn(
                    "#define DPC_CFG_HOST_BUILD_BENCHMARK 0",
                    (output / "generated/L0/core/dpc_autoconf.h").read_text(encoding="utf-8"),
                )


if __name__ == "__main__":
    unittest.main()
