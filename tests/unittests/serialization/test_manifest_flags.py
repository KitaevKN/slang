#!/usr/bin/env python3
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT

import importlib.util
from pathlib import Path
import unittest

SCRIPT = Path(__file__).resolve().parents[3] / "scripts/slcu_manifest_flags.py"
SPEC = importlib.util.spec_from_file_location("slcu_manifest_flags", SCRIPT)
gen = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(gen)


class CompilerOptionTests(unittest.TestCase):
    def test_standard_gnu_and_clang_configs_match(self):
        for options in (["-g"], ["-O3", "-DNDEBUG"], ["-O2", "-g", "-DNDEBUG"],
                        ["-Os", "-DNDEBUG"], ["-Og", "-ggdb3", "-D", "SLANG_DEBUG"]):
            with self.subTest(options=options):
                self.assertEqual(gen.normalize_compiler_options(options), [])

    def test_standard_msvc_configs_match(self):
        for options in (["/MDd", "/Zi", "/Ob0", "/Od", "/RTC1"],
                        ["/MD", "/O2", "/Ob2", "/DNDEBUG"],
                        ["/MD", "/Zi", "/O2", "/Ob1", "/DNDEBUG"]):
            with self.subTest(options=options):
                self.assertEqual(gen.normalize_compiler_options(options), [])

    def test_semantic_modes_and_unknown_switches_are_preserved(self):
        options = ["-Ofast", "-ffast-math", "-funsigned-char", "-fshort-enums", "-DVALUE=1",
                   "/fp:fast", "/DVALUE=1", "-DSLANG_DEBUG=0", "-fnew-switch"]
        self.assertEqual(gen.normalize_compiler_options(options), options)

    def test_semantic_option_order_and_duplicates_are_preserved(self):
        options = ["-DNAME=1", "-UNAME", "-DNAME=2", "-DNAME=2"]
        self.assertEqual(gen.normalize_compiler_options(options), options)
        self.assertNotEqual(gen.normalize_compiler_options(options),
                            gen.normalize_compiler_options(list(reversed(options))))

    def test_paths_and_embedded_spaces_keep_argv_boundaries(self):
        options = ["-I/work tree/build/generated", "-I/work tree/include", '-DTEXT="a b"']
        self.assertEqual(gen.normalize_compiler_options(
            options, {"source": "/work tree", "build": "/work tree/build"}),
            ["-I<build>/generated", "-I<source>/include", '-DTEXT="a b"'])
        self.assertEqual(gen.normalize_compiler_options(
            [r"/IC:\work tree\build\generated"],
            {"source": r"C:\work tree", "build": r"C:\work tree\build"}),
            [r"/I<build>\generated"])

    def test_normalization_does_not_change_definitions_or_other_directories(self):
        options = ["-I/work/root-extra", "-DTEXT=/work/root", "-isystem", "/work/root/include"]
        self.assertEqual(gen.normalize_compiler_options(options, {"source": "/work/root"}),
                         ["-I/work/root-extra", "-DTEXT=/work/root", "-isystem", "<source>/include"])
        self.assertEqual(gen.normalize_compiler_options(
            [r"/IC:\work\include"], {"source": "C:/work"}), [r"/I<source>\include"])
        self.assertEqual(gen.normalize_compiler_options(["-I", "-g"]), ["-I", "-g"])

    def test_bad_inputs_are_rejected(self):
        for options in ("-O2", None, [1]):
            with self.assertRaises(ValueError):
                gen.normalize_compiler_options(options)
        for roots in ({"unknown": "/tmp"}, {"source": ""}, {"build": 1}, {"source": "/"}):
            with self.assertRaises(ValueError):
                gen.normalize_compiler_options([], roots)


if __name__ == "__main__":
    unittest.main()
