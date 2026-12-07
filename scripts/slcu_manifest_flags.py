# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
"""Classify already-tokenized compiler options for SLCU compatibility.

CMake supplies argv tokens using the platform's command-line rules. This module
must not reparse them with POSIX quoting rules on Windows.
"""

import re


# These affect optimization, debug information, assertions or runtime checking,
# not the model represented by a valid SLCU checkpoint. Keep unrecognized flags
# conservatively, notably -Ofast, floating-point modes and user definitions.
NONSEMANTIC_OPTIONS = (
    re.compile(r"-O(?:[0-3sgz]|g)"),
    re.compile(r"-g(?:[0-3]|gdb[0-3]?|dwarf-[2-5]|line-tables-only)?"),
    re.compile(r"/O(?:[d12xst]|b[0-3])"),
    re.compile(r"/Z(?:i|I|7|o)"),
    re.compile(r"/M[DT]d?"),
    re.compile(r"/RTC(?:1|s|u|su)"),
)
LAYOUT_DEFINITIONS = {"NDEBUG", "SLANG_DEBUG"}


def normalize_compiler_options(options, roots=None):
    if not isinstance(options, list) or not all(isinstance(item, str) for item in options):
        raise ValueError("compiler options must be an array of argv strings")
    replacements = []
    for name, value in (roots or {}).items():
        if name not in {"source", "build"} or not isinstance(value, str) or not value:
            raise ValueError("invalid compiler option root")
        value = value.rstrip("/\\")
        if not value:
            raise ValueError("compiler option roots must name directories below filesystem root")
        paths = {value}
        if re.match(r"^[A-Za-z]:", value):
            paths.update({value.replace("\\", "/"), value.replace("/", "\\")})
        replacements.extend((path, f"<{name}>") for path in paths)
    replacements.sort(key=lambda item: len(item[0]), reverse=True)
    result = []
    index = 0
    path_argument = False
    while index < len(options):
        option = options[index]
        index += 1
        if not path_argument:
            if option in {"-D", "/D"} and index < len(options):
                if options[index] in LAYOUT_DEFINITIONS:
                    index += 1
                    continue
            if option.startswith(("-D", "/D")) and option[2:] in LAYOUT_DEFINITIONS:
                continue
            if any(pattern.fullmatch(option) for pattern in NONSEMANTIC_OPTIONS):
                continue
        is_path = path_argument or option.startswith(("-I", "/I", "-isystem", "-iquote",
                                                       "--sysroot="))
        path_argument = not path_argument and option in {"-I", "/I", "-isystem", "-iquote",
                                                          "--sysroot"}
        if is_path:
            for path, replacement in replacements:
                option = re.sub(re.escape(path) + r"(?=$|[/\\])", lambda _: replacement, option)
        result.append(option)
    return result
