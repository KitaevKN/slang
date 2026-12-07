# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
"""Exercise the internal registered graph through independent OS processes."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile


def roundtrip(executable, late_error, suppress_warning):
    with tempfile.TemporaryDirectory(prefix="slcu-process-") as temporary:
        directory = Path(temporary)
        source = directory / "unit with spaces.sv"
        include = directory / "constants.svh"
        include.write_text("`define WIDTH 3\n", encoding="utf-8")
        source.write_text(
            '''`include "constants.svh"
`timescale 1ns/1ps
// WARNING_POLICY
package p; parameter int N = `WIDTH; endpackage
int values [2] = '{1, 2};
enum { Idle, Busy = `WIDTH } state = Busy;
extern module child #(parameter int W = p::N)(input logic [W-1:0] a);
module child(.*); wire [W-1:0] b = a; endmodule
module top;
    logic [p::N-1:0] a;
    child u(a);
    // LATE_ERROR
endmodule
'''.replace("// LATE_ERROR", "missing missing_i();" if late_error else "").replace(
                "// WARNING_POLICY",
                '`pragma diagnostic ignore="-Wprefer-localparam"' if suppress_warning else "",
            ),
            encoding="utf-8",
        )

        def run(mode, output, input_path, policy=None):
            command = [executable, mode, str(output), str(input_path)]
            if policy:
                command.append(policy)
            subprocess.run(
                command,
                cwd=directory,
                check=True,
                timeout=60,
            )

        first = directory / "first.slcu"
        second = directory / "second.slcu"
        baseline = directory / "baseline.json"
        restored = directory / "restored.json"
        baseline_errors = directory / "baseline-errors.json"
        restored_errors = directory / "restored-errors.json"
        run("baseline", baseline, source)
        run("baseline", baseline_errors, source, "error")
        run("emit", first, source)
        run("emit", second, source)
        if first.read_bytes() != second.read_bytes():
            raise AssertionError("independent producers emitted different images")
        expected = json.loads(baseline.read_text(encoding="utf-8"))
        if expected["topNames"] != ["top"] or expected["diagnosticCount"] != 1 + int(late_error):
            raise AssertionError("unexpected ordinary compilation roots or diagnostic count")
        if ("prefer-localparam" in expected["diagnostics"]) == suppress_warning:
            raise AssertionError("incorrect package warning suppression")
        if expected["reportedErrors"] != int(late_error):
            raise AssertionError("incorrect ordinary diagnostic severity")
        expected_errors = json.loads(baseline_errors.read_text(encoding="utf-8"))
        if expected_errors["reportedErrors"] != int(late_error) + int(not suppress_warning):
            raise AssertionError("incorrect warning-as-error policy")
        if late_error and "unknown module" not in expected["diagnostics"]:
            raise AssertionError("missing expected late elaboration error")
        source.unlink()
        include.unlink()
        relocated = directory / "relocated artifact.slcu"
        first.rename(relocated)
        run("import", restored, relocated)
        actual = json.loads(restored.read_text(encoding="utf-8"))
        if actual != expected:
            raise AssertionError(
                "restored AST, source information or diagnostics differ from ordinary compilation: "
                + repr({key: actual[key] for key in actual if key != "ast"})
            )
        run("import", restored_errors, relocated, "error")
        if json.loads(restored_errors.read_text(encoding="utf-8")) != expected_errors:
            raise AssertionError("restored warning-as-error behavior differs")
        print("Independent-process determinism and source-free AST/diagnostic policy comparison passed")


if __name__ == "__main__":
    executable = str(Path(sys.argv[1]).resolve())
    for late_error in (False, True):
        for suppress_warning in (False, True):
            roundtrip(executable, late_error, suppress_warning)
