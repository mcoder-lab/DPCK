# SPDX-License-Identifier: Apache-2.0
"""Regression tests for the DPCK source formatting checker."""

import unittest

from check_code_style import ROOT, align_member_comments, member_columns, style_errors


class CodeStyleTests(unittest.TestCase):
    def test_two_structs_share_one_comment_column(self):
        original = (
            "typedef struct\n"
            "{\n"
            "    dpc_f32_t b[3];    /**< 分子系数。 */\n"
            "    dpc_f32_t out_max; /**< 上限。 */\n"
            "} cfg_t;\n\n"
            "typedef struct\n"
            "{\n"
            "    dpc_2p2z_cfg_f32_t cfg;      /**< 配置。 */\n"
            "    dpc_f32_t          state[2]; /**< 状态。 */\n"
            "} state_t;\n"
        )
        result = align_member_comments(original)
        columns = {line.index("/**<") for line in result.splitlines() if "/**<" in line}
        self.assertEqual(len(columns), 1)
        self.assertEqual(result, align_member_comments(result))
        self.assertEqual([decl.strip() for _, decl, _ in member_columns(original)],
                         [decl.strip() for _, decl, _ in member_columns(result)])

    def test_ordinary_comments_and_code_are_untouched(self):
        sample = (
            "    int x = 3; // ordinary trailing comment\n"
            "    dpc_f32_t a; /**< field a */\n"
            "    dpc_f32_t longer; /**< field b */\n"
            "    /* regular explanatory comment */\n"
        )
        result = align_member_comments(sample)
        self.assertEqual(sample.splitlines()[0], result.splitlines()[0])
        self.assertEqual(sample.splitlines()[-1], result.splitlines()[-1])
        self.assertIn("    dpc_f32_t a;      /**< field a */", result)

    def test_checker_rejects_unaligned_members(self):
        sample = (
            "typedef struct\n{\n"
            "    dpc_f32_t a; /**< one */\n"
            "    dpc_f32_t long_name; /**< two */\n"
            "} test_t;\n"
        )
        errors = style_errors(ROOT / "include" / "test.h", sample)
        self.assertTrue(any("member /**<" in error for error in errors))
        self.assertEqual([], style_errors(ROOT / "include" / "test.h",
                                          align_member_comments(sample)))

    def test_line_width_counts_chinese_and_detects_whitespace(self):
        sample = "    int a;\t \n" + "    // " + "中" * 58 + "\n"
        errors = style_errors(ROOT / "include" / "test.h", sample)
        self.assertTrue(any("tab character" in error for error in errors))
        self.assertTrue(any("trailing spaces" in error for error in errors))
        self.assertTrue(any("display columns" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
