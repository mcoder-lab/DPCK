# SPDX-License-Identifier: Apache-2.0
"""Check portability diagnostics without requiring a TI toolchain."""

from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import check_tree


class PortableTypeTests(unittest.TestCase):
    def check_header(self, layer, source):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            header = root / "include" / layer / "sample.h"
            header.parent.mkdir(parents=True)
            header.write_bytes(source.encode("utf-8"))
            with patch.object(check_tree, "ROOT", root):
                return list(check_tree.violations(header))

    def test_reports_exact_width_and_source_line(self):
        errors = self.check_header("L3", "/* map\n */\nuint8_t map[8];\nint8_t offset;\n")
        self.assertEqual(len(errors), 2)
        self.assertIn(":3: uint8_t", errors[0])
        self.assertIn("uint_least8_t", errors[0])
        self.assertIn(":4: int8_t", errors[1])
        self.assertIn("int_least8_t", errors[1])

    def test_ignores_non_code_and_portable_identifiers(self):
        source = ('// int8_t\nconst char *label = "uint8_t";\n'
                  'uint_least8_t map[8]; /* uint8_t */\nint_least8_t my_int8_t;\n')
        self.assertEqual(self.check_header("L1", source), [])

    def test_platform_layer_can_select_native_types(self):
        self.assertEqual(self.check_header("L0", "#ifdef UINT8_MAX\nuint8_t value;\n#endif\n"), [])
