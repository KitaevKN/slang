#!/usr/bin/env python3
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
"""Exercise CMake's manifest dependencies with real compiler invocations."""

import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


REPOSITORY = Path(__file__).resolve().parents[3]


@unittest.skipUnless(shutil.which("cmake"), "CMake unavailable")
class ManifestBuildTests(unittest.TestCase):
    def run_command(self, *args):
        result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(result.returncode, 0, result.stdout)
        return result.stdout.strip()

    def check_build(self, generator):
        with tempfile.TemporaryDirectory() as temporary:
            base = Path(temporary)
            root = base / "repository"
            for name in ("include/slang/serialization", "source", "scripts", "external", "cmake"):
                (root / name).mkdir(parents=True)
            shutil.copyfile(REPOSITORY / "scripts/slcu_manifest_gen.py",
                            root / "scripts/slcu_manifest_gen.py")
            shutil.copyfile(REPOSITORY / "scripts/slcu_manifest_flags.py",
                            root / "scripts/slcu_manifest_flags.py")
            shutil.copyfile(REPOSITORY / "cmake/SlcuCompatibility.cmake",
                            root / "cmake/SlcuCompatibility.cmake")
            (root / "include/slang/serialization/CompiledUnitContainer.h").write_text(
                "#pragma once\n#include <array>\n#include <cstdint>\n"
                "namespace slang::serialization { using Digest = std::array<uint8_t, 32>; }\n")
            source = root / "source/main.cpp"
            source.write_text('#include "SlcuCompilerFingerprint.h"\n#include <cstdio>\n'
                              'int main() { for (auto v : slang::serialization::detail::'
                              'compilerFingerprint) std::printf("%02x", v); }\n')
            dependency = base / "dependency"
            dependency.mkdir()
            (dependency / "library.h").write_text("// dependency\n")
            (root / "CMakeLists.txt").write_text('''cmake_minimum_required(VERSION 3.28)
project(manifest_test LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
include(cmake/SlcuCompatibility.cmake)
add_executable(probe source/main.cpp)
target_include_directories(probe PRIVATE include)
slang_add_compatibility_manifest(probe ROOT "${CMAKE_CURRENT_SOURCE_DIR}"
  OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated"
  FEATURES model=1 DEPENDENCIES "library=${TEST_DEPENDENCY}")
''')
            build = base / "build"
            self.run_command("cmake", "-S", str(root), "-B", str(build), "-G", generator,
                             f"-DPython_EXECUTABLE={sys.executable}",
                             f"-DTEST_DEPENDENCY={dependency}", "-DCMAKE_BUILD_TYPE=Debug")
            binary = build / ("probe.exe" if os.name == "nt" else "probe")

            def compile_and_digest(configuration="Debug"):
                self.run_command("cmake", "--build", str(build), "--parallel", "2")
                manifest = (build / "generated/slcu" / configuration /
                            "SlcuCompatibilityManifest.json").read_bytes()
                digest = hashlib.sha256(manifest.rstrip(b"\n")).hexdigest()
                self.assertEqual(self.run_command(str(binary)), digest)
                return digest

            original = compile_and_digest()
            stamp = binary.stat().st_mtime_ns
            self.assertEqual(original, compile_and_digest())
            self.assertEqual(stamp, binary.stat().st_mtime_ns)
            # Timestamp-based DEPENDS alone would miss this change.
            stat = source.stat()
            source.write_text(source.read_text() + "// changed restore rules\n")
            os.utime(source, ns=(stat.st_atime_ns, stat.st_mtime_ns))
            changed = compile_and_digest()
            self.assertNotEqual(original, changed)
            new_source = root / "source/new.cpp"
            new_source.write_text("// new native implementation\n")
            added = compile_and_digest()
            self.assertNotEqual(changed, added)
            new_source.unlink()
            self.assertEqual(changed, compile_and_digest())
            (dependency / "library.h").write_text("// changed dependency\n")
            debug = compile_and_digest()
            self.assertNotEqual(changed, debug)
            debug_header = build / "generated/slcu/Debug/SlcuCompilerFingerprint.h"
            debug_bytes = debug_header.read_bytes()
            self.run_command("cmake", "-S", str(root), "-B", str(build),
                             "-DCMAKE_BUILD_TYPE=Release")
            self.assertEqual(debug, compile_and_digest("Release"))
            self.assertEqual(debug_header.read_bytes(), debug_bytes)
            self.run_command("cmake", "-S", str(root), "-B", str(build),
                             "-DCMAKE_CXX_FLAGS_RELEASE=-O3 -DNDEBUG -DSLCU_FEATURE=1")
            self.assertNotEqual(debug, compile_and_digest("Release"))
            # A build without a named configuration still has a generated options document.
            self.run_command("cmake", "-S", str(root), "-B", str(build), "-DCMAKE_BUILD_TYPE=")
            self.assertEqual(debug, compile_and_digest(""))

    @unittest.skipUnless(shutil.which("ninja"), "Ninja unavailable")
    def test_ninja_rechecks_contents_before_compiling(self):
        self.check_build("Ninja")

    @unittest.skipUnless(shutil.which("make") and os.name != "nt", "Unix make unavailable")
    def test_make_rechecks_contents_before_compiling(self):
        self.check_build("Unix Makefiles")


if __name__ == "__main__":
    unittest.main()
