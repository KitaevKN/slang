#!/usr/bin/env python3
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
"""Generate a content-based SLCU compatibility manifest, independent of Git state."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

from slcu_manifest_flags import normalize_compiler_options


# Include full generator inputs and build rules, not generated object layouts.
SOURCE_ROOTS = ("include", "source", "scripts", "external", "cmake")
SOURCE_SUFFIXES = {".h", ".hpp", ".hh", ".hxx", ".inc", ".ipp", ".tpp", ".def",
                   ".c", ".cc", ".cpp", ".cxx", ".in", ".py", ".txt", ".json", ".cmake"}


def canonical_bytes(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True).encode("ascii")


def named_values(values):
    result = {}
    for value in values:
        name, separator, content = value.partition("=")
        if not separator or not re.fullmatch(r"[A-Za-z][A-Za-z0-9_.-]*", name) or not content:
            raise ValueError(f"invalid named value: {value}")
        if name in result:
            raise ValueError(f"duplicate name: {name}")
        result[name] = content
    return result


def source_files(root):
    for path in sorted(root.rglob("*")):
        if path.is_symlink() and path.is_dir():
            raise ValueError(f"directory symlinks require an explicit dependency root: {path}")
        if path.is_file() and path.suffix in SOURCE_SUFFIXES:
            # Output directories and Python bytecode are never compiler inputs.
            if any(part in {".git", "__pycache__"} for part in path.relative_to(root).parts):
                continue
            if not path.resolve().is_relative_to(root.resolve()):
                raise ValueError(f"source input escapes its root: {path}")
            yield path


def make_manifest(root, features=None, dependencies=None):
    root = Path(root).resolve()
    inputs = []

    def add_file(path, name):
        inputs.append({"path": name, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()})

    build_file = root / "CMakeLists.txt"
    if not build_file.is_file():
        raise ValueError("repository has no CMakeLists.txt")
    add_file(build_file, "CMakeLists.txt")
    for directory in SOURCE_ROOTS:
        base = root / directory
        if not base.is_dir():
            raise ValueError(f"repository has no {directory} directory")
        for path in source_files(base):
            add_file(path, path.relative_to(root).as_posix())
    # Callers supply actual dependency trees, including system headers when selected.
    # Stable labels replace machine-specific package / build directory paths.
    for name, directory in sorted((dependencies or {}).items()):
        base = Path(directory).resolve()
        if not base.is_dir():
            raise ValueError(f"dependency {name} has no source directory")
        paths = list(source_files(base))
        if not paths:
            raise ValueError(f"dependency {name} has no source inputs")
        for path in paths:
            add_file(path, f"dependencies/{name}/{path.relative_to(base).as_posix()}")
    inputs.sort(key=lambda item: item["path"])
    return {"formatVersion": 1, "features": dict(features or {}), "inputs": inputs}


def git_provenance(root):
    def git(*args):
        result = subprocess.run(["git", "-C", str(root), *args], check=False,
                                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        return result.stdout.strip() if result.returncode == 0 else None

    try:
        revision = git("rev-parse", "HEAD")
        status = git("status", "--porcelain", "--untracked-files=normal")
    except OSError:
        revision = status = None
    return {"revision": revision.decode("ascii") if revision else None,
            "dirty": bool(status) if status is not None else None}


def write_changed(path, content):
    path = Path(path)
    if path.exists() and path.read_bytes() == content:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as output:
        temporary = Path(output.name)
        output.write(content)
    try:
        temporary.replace(path)
    finally:
        temporary.unlink(missing_ok=True)


def generate(root, output, features=None, dependencies=None, compiler_options=None):
    output = Path(output).resolve()
    input_roots = [Path(root).resolve() / name for name in SOURCE_ROOTS]
    input_roots.extend(Path(path).resolve() for path in (dependencies or {}).values())
    if any(output.is_relative_to(path) for path in input_roots):
        raise ValueError("manifest output must be outside compiler input directories")
    features = dict(features or {})
    if compiler_options is not None:
        if (not isinstance(compiler_options, dict) or set(compiler_options) != {"options", "roots"}
                or not isinstance(compiler_options["roots"], dict)):
            raise ValueError("invalid compiler options document")
        if "compiler-options" in features:
            raise ValueError("compiler-options is a reserved feature")
        options = normalize_compiler_options(compiler_options["options"], compiler_options["roots"])
        features["compiler-options"] = hashlib.sha256(canonical_bytes(options)).hexdigest()
    manifest = make_manifest(root, features, dependencies)
    data = canonical_bytes(manifest)
    fingerprint = hashlib.sha256(data).digest()
    # Git provenance is diagnostic metadata and deliberately outside the hashed manifest.
    provenance = git_provenance(root)
    write_changed(output / "SlcuCompatibilityManifest.json", data + b"\n")
    write_changed(output / "SlcuBuildProvenance.json", canonical_bytes(provenance) + b"\n")
    values = ", ".join(f"0x{value:02x}" for value in fingerprint)
    header = ("// Generated by slcu_manifest_gen.py; do not edit.\n#pragma once\n"
              '#include "slang/serialization/CompiledUnitContainer.h"\n'
              "namespace slang::serialization::detail {\n"
              f"inline constexpr Digest compilerFingerprint = {{{values}}};\n"
              "}\n")
    write_changed(output / "SlcuCompilerFingerprint.h", header.encode("ascii"))
    revision = json.dumps(provenance["revision"] or "", ensure_ascii=True)
    dirty = "std::nullopt" if provenance["dirty"] is None else str(provenance["dirty"]).lower()
    header = ("// Generated by slcu_manifest_gen.py; do not edit.\n#pragma once\n"
              "#include <optional>\n#include <string_view>\n"
              "namespace slang::serialization::detail {\n"
              f"inline constexpr std::string_view compilerRevision = {revision};\n"
              f"inline constexpr std::optional<bool> compilerDirty = {dirty};\n"
              "}\n")
    write_changed(output / "SlcuCompilerProvenance.h", header.encode("ascii"))
    return fingerprint


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--feature", action="append", default=[])
    parser.add_argument("--dependency", action="append", default=[])
    parser.add_argument("--compiler-options-file", type=Path)
    args = parser.parse_args()
    try:
        options = json.loads(args.compiler_options_file.read_bytes()) if args.compiler_options_file else None
        generate(args.root, args.out, named_values(args.feature), named_values(args.dependency), options)
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
