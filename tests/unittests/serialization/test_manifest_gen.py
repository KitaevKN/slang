#!/usr/bin/env python3
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
"""Independent checks of the content-based compiler compatibility manifest."""

import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest.mock import patch


SCRIPT = Path(__file__).resolve().parents[3] / "scripts" / "slcu_manifest_gen.py"
sys.path.insert(0, str(SCRIPT.parent))
SPEC = importlib.util.spec_from_file_location("slcu_manifest_gen", SCRIPT)
gen = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(gen)


class ManifestTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.base = Path(self.temporary.name)
        self.root = self.base / "repository"
        self.root.mkdir()
        for name in gen.SOURCE_ROOTS:
            (self.root / name).mkdir()
        (self.root / "CMakeLists.txt").write_bytes(b"project(slang)\n")
        (self.root / "include" / "Compiler.h").write_bytes(b"// compiler\n")
        (self.root / "scripts" / "schema.json").write_bytes(b'{"kind": 1}\n')
        (self.root / "scripts" / "generator.py").write_bytes(b"# generator\n")
        self.output = self.base / "output"

    def digest(self, root=None, **kwargs):
        return hashlib.sha256(gen.canonical_bytes(gen.make_manifest(root or self.root,
                                                                    **kwargs))).digest()

    def test_exact_canonical_manifest(self):
        manifest = gen.make_manifest(self.root, {"threads": "on", "language": "c++20"})
        names = ["CMakeLists.txt", "include/Compiler.h", "scripts/generator.py", "scripts/schema.json"]
        expected = {"formatVersion": 1, "features": {"language": "c++20", "threads": "on"},
                    "inputs": [{"path": name,
                                "sha256": hashlib.sha256((self.root / name).read_bytes()).hexdigest()}
                               for name in names]}
        self.assertEqual(manifest, expected)
        self.assertEqual(gen.canonical_bytes(manifest),
                         json.dumps(expected, sort_keys=True, separators=(",", ":")).encode())

    def test_relocation_and_timestamps_do_not_change_digest(self):
        other = self.base / "other machine" / "репозиторий"
        shutil.copytree(self.root, other)
        self.assertEqual(self.digest(), self.digest(other))
        (other / "include" / "Compiler.h").touch()
        self.assertEqual(self.digest(), self.digest(other))

    def test_all_input_categories_change_digest(self):
        for name in ("CMakeLists.txt", "include/Compiler.h", "scripts/schema.json",
                     "scripts/generator.py"):
            with self.subTest(name=name):
                path = self.root / name
                original = path.read_bytes()
                before = self.digest()
                path.write_bytes(original + b" ")
                self.assertNotEqual(before, self.digest())
                path.write_bytes(original)
                self.assertEqual(before, self.digest())

    def test_new_and_removed_untracked_sources_change_digest(self):
        before = self.digest()
        path = self.root / "source" / "New.cpp"
        path.write_bytes(b"int x;\n")
        self.assertNotEqual(before, self.digest())
        path.rename(path.with_name("Renamed.cpp"))
        renamed = self.digest()
        path.with_name("Renamed.cpp").unlink()
        self.assertNotEqual(renamed, self.digest())
        self.assertEqual(before, self.digest())

    def test_irrelevant_generated_files_are_excluded(self):
        before = self.digest()
        (self.root / "build").mkdir()
        (self.root / "build" / "Generated.h").write_bytes(b"machine-dependent\n")
        (self.root / "scripts" / "__pycache__").mkdir()
        (self.root / "scripts" / "__pycache__" / "cache.py").write_bytes(b"cache\n")
        (self.root / "source" / "Compiler.cpp.o").write_bytes(b"object layout\n")
        self.assertEqual(before, self.digest())

    def test_features_are_order_independent_and_affect_digest(self):
        first = self.digest(features={"a": "1", "b": "2"})
        self.assertEqual(first, self.digest(features={"b": "2", "a": "1"}))
        self.assertNotEqual(first, self.digest(features={"a": "1", "b": "3"}))

    def test_actual_dependency_contents_and_labels_are_hashed(self):
        dependency = self.base / "system headers"
        dependency.mkdir()
        header = dependency / "implementation.ipp"
        header.write_bytes(b"dependency\n")
        before = self.digest(dependencies={"regex": dependency})
        other = self.base / "relocated dependency"
        shutil.copytree(dependency, other)
        self.assertEqual(before, self.digest(dependencies={"regex": other}))
        self.assertNotEqual(before, self.digest(dependencies={"different": other}))
        header.write_bytes(b"changed dependency\n")
        self.assertNotEqual(before, self.digest(dependencies={"regex": dependency}))

    def test_generation_is_stable_and_provenance_is_separate(self):
        with patch.object(gen, "git_provenance", return_value={"revision": "aaa", "dirty": False}):
            digest = gen.generate(self.root, self.output)
        header = self.output / "SlcuCompilerFingerprint.h"
        original = header.read_bytes()
        stamp = header.stat().st_mtime_ns
        with patch.object(gen, "git_provenance", return_value={"revision": "bbb", "dirty": True}):
            self.assertEqual(digest, gen.generate(self.root, self.output))
        self.assertEqual(original, header.read_bytes())
        self.assertEqual(stamp, header.stat().st_mtime_ns)
        manifest = (self.output / "SlcuCompatibilityManifest.json").read_bytes()
        self.assertEqual(digest, hashlib.sha256(manifest.rstrip(b"\n")).digest())
        provenance = json.loads((self.output / "SlcuBuildProvenance.json").read_bytes())
        self.assertEqual(provenance, {"revision": "bbb", "dirty": True})
        self.assertNotIn(str(self.root).encode(), original)
        self.assertIn(b"inline constexpr Digest compilerFingerprint", original)

    def test_invalid_configuration_is_rejected(self):
        for values in (["flag"], ["=x"], ["flag="], ["flag=1", "flag=2"], ["../flag=1"]):
            with self.subTest(values=values), self.assertRaises(ValueError):
                gen.named_values(values)
        with self.assertRaises(ValueError):
            gen.make_manifest(self.base)
        with self.assertRaises(ValueError):
            gen.make_manifest(self.root, dependencies={"missing": self.base / "missing"})
        with self.assertRaises(ValueError):
            gen.make_manifest(self.root, dependencies={"empty": self.root / "external"})
        with self.assertRaises(ValueError):
            gen.generate(self.root, self.root / "source")

    def test_compiler_options_are_classified_before_hashing(self):
        def generate(options):
            return gen.generate(self.root, self.output,
                                compiler_options={"options": options, "roots": {}})
        before = generate(["-g"])
        self.assertEqual(before, generate(["-O3", "-DNDEBUG"]))
        self.assertNotEqual(before, generate(["-Ofast"]))
        self.assertNotEqual(before, generate(["-O3", "-DNDEBUG", "-DFEATURE=1"]))
        with self.assertRaises(ValueError):
            gen.generate(self.root, self.output, compiler_options={"options": []})
        with self.assertRaises(ValueError):
            gen.generate(self.root, self.output, {"compiler-options": "manual"},
                         compiler_options={"options": [], "roots": {}})

    def test_symlink_inputs_cannot_silently_escape_or_be_skipped(self):
        outside = self.base / "outside.h"
        outside.write_bytes(b"external code\n")
        link = self.root / "include" / "outside.h"
        try:
            link.symlink_to(outside)
        except OSError:
            self.skipTest("symlinks unavailable")
        with self.assertRaises(ValueError):
            self.digest()
        link.unlink()
        link = self.root / "include" / "linked"
        link.symlink_to(self.root / "source", target_is_directory=True)
        with self.assertRaises(ValueError):
            self.digest()


if __name__ == "__main__":
    unittest.main()
