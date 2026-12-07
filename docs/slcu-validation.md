# SLCU validation status

## Owning component graph iteration

New graph tests restore source/syntax/token/trivia after destroying the producer
tree and SourceManager, then destroy the normalized graph and continue using the
receiver. They cover macro pasting/stringification, intrinsic file/line literals,
Unicode filename, comments, enum flags, wide X/Z integers, repeated roots/shared
tokens and recovery. Malformed parent/typed references, locations/extents, cycles
and limits are rejected without publishing receiving buffers. Byte-image assembly,
metadata and full RegisteredUnit restoration remain outstanding.

Default rebuild passed. Debug [slcu]: 58 cases / 43,852 assertions. Full CTest:
20/20 passed (4.47 seconds). Targeted ASan/UBSan: 4 cases / 47 assertions,
instrumenting SyntaxGraphTests; graph capture/validation/restore; syntax/token
value and record codecs; generated syntax restoration; TokenSnapshot; SourceGraph;
SourceSnapshot; SourceManager; Token.cpp. Parser, integer codec/numeric and other
utility/Catch2 code were not instrumented; detect_leaks=0. Strict compiler checks
with -fno-exceptions -fno-rtti, formatting and diff checks passed. Component budgets
and file extents are checked; exact implicit trivia/macro spelling provenance and
the complete whole-image budget/fuzz matrix are not yet established.

## Syntax record and native value conversion iteration

All 532 concrete kinds are checked against generated field descriptors with four
list-length patterns. Payload tests include independent bytes, every truncated
prefix, reserved/domain/flag/count errors and exact item budgets. Invalid domain
259 is preserved as u32 and rejected instead of narrowing to Token code 3.
Tree reconstruction tests now traverse binary syntax payloads and typed resolvers,
including rejection of wrong child types and missing references. Producer token
storage stays alive; full owning graph and independent-process tests remain open.

Default rebuild passed. Debug [slcu]: 54 cases / 43,805 assertions. Full CTest:
20/20 passed (4.80 seconds). Targeted ASan/UBSan: 7 cases / 14,977 assertions,
instrumenting SyntaxRecordTests, SyntaxSnapshotTests, SyntaxRecords,
SyntaxValueCodec and SyntaxSnapshot. Linked parser/token/source/other library and
Catch2 code were not instrumented; detect_leaks=0. Strict compiler checks with
-fno-exceptions -fno-rtti, formatting and diff checks passed. Three syntax-generator
tests cover kind completeness, inherited fields and field-sensitive layout digest;
seventeen record-generator tests also pass.

## Generated native syntax reconstruction

The outstanding alignment rebuild finished successfully: post-fix Debug [slcu]
passed 47 cases / 28,828 assertions and full CTest 19/19 (4.37 seconds), including
the explicit trivia alignment regression. The pending status below is historical.

New generated syntax hooks compile cases for all 532 concrete SyntaxKinds.
Runtime tests reconstruct representative trees, compare declared fields, list
boundaries, separators, containsEnum and parent identities, and cover recovery
and directive syntax. Malformed field cardinalities/categories/types are rejected
before parent mutation. Two Python tests check complete registered-kind coverage
and inheritance/list capture. Tokens still borrow producer storage in these native
syntax tests; no full byte-image / independent-process import claim is made.

Default build passed. Debug [slcu]: 50 cases / 32,340 assertions. Full CTest:
20/20 passed (4.52 seconds). Targeted ASan/UBSan: 3 cases / 3,512 assertions,
instrumenting SyntaxSnapshotTests and SyntaxSnapshot including generated native
constructor calls. Linked parser/token/source/other library and Catch2 code remain
uninstrumented, detect_leaks=0. Strict warnings with -fno-exceptions -fno-rtti,
formatting and diff checks passed.

## Native value / record conversion and alignment regression

TokenValueCodec tests round-trip all missing kinds, semantic literal values,
system names and trivia text/edges through wire payloads into native restore
hooks. They check ownership after producer and record storage destruction, text
budgets, bad references and spelling. Before the native alignment correction,
Debug [slcu] passed 47 cases / 28,828 assertions and CTest 19/19 (4.43 seconds).

UBSan exposed misaligned std::string_view access in Trivia::FullLocation, which
was declared under pack(4). The definition now has natural alignment outside that
packing region; a native lexer regression covers explicit-location creation and
cloning after skewed arena allocations. After correction, targeted ASan/UBSan
passed 9 cases / 15,389 assertions, instrumenting TokenValueCodecTests,
TokenSnapshotTests, TokenValueCodec, TokenSnapshot, TokenRecords and Token.cpp.
Other library / integer / Catch2 objects are uninstrumented; detect_leaks=0.
The full post-fix rebuild and CTest rerun are pending (see slcu-progress.md).

## Scope and outstanding requirements

The requested separate-compilation feature is **not complete**. The integer wire primitive, checked container envelope and initial architecture
audit have been implemented. There
is no emit/read/import/inspect pipeline and no claim of functional SLCU support.

Outstanding work includes the exhaustive field/kind registry; controlled
RegisteredUnit preparation; container/checksum/index validation; source,
syntax/token/trivia, metadata, diagnostics and semantic codecs; restore hooks;
provider dependencies and compatibility fingerprints; Driver/SourceLoader and
depfile integration; cloneInto support; the P/A/L/S regression matrix;
whole-pipeline instrumentation, sanitizers, determinism and performance studies.
No external resource is currently identified as preventing that implementation.

## Environment and initial checks

* Checkout: master, `8970e0b1e3a9a142817e62079ea3c3b22ac3def0`.
* Existing untracked AGENTS.md and CODEX_SLCU_IMPLEMENTATION.md were preserved.
* C++20, CMake 4.2.3; fresh Debug build uses Clang 22.1.2, mimalloc disabled.
* The existing build/clang-debug cache named unavailable clang++-20 and had
  stale dependencies (fmt 11.2.0 versus the required 12.2.1).
* Tests from those old binaries produced 2 passes and 3 regression failures:
  missing delayed_reg.v and wire_module.v, and all.sv diagnostics. Those results
  do not establish the baseline of the current source revision.
* A new build/slcu configuration downloads the repository-pinned dependencies.
  No dependency version declarations were changed.

## Reproduction

```sh
cmake -S . -B build/slcu -DCMAKE_CXX_COMPILER=clang++-22 \
  -DCMAKE_BUILD_TYPE=Debug -DSLANG_INCLUDE_TESTS=ON -DSLANG_USE_MIMALLOC=OFF
cmake --build build/slcu -j 4
build/slcu/bin/unittests '[slcu]'
ctest --test-dir build/slcu --output-on-failure
```

The integer tests include an independently specified byte fixture, signed and
unsigned values across word boundaries, all four states, every truncated prefix,
invalid widths/tags/counts/padding, output preservation on failure, backing
storage lifetime, and a deterministic 4096-case malformed-input smoke test.
This smoke test is not a substitute for the required container/import fuzzer.

## Checks already completed

The codec passes Clang 22 syntax checks with `-std=c++20 -Wall -Wextra
-Wconversion -Werror`, both normally and with `-fno-exceptions -fno-rtti`.
New C++ files were formatted with the available clang-format 21.1.8 using the
repository configuration. The pinned pre-commit clang-format version is 23.1.5;
pre-commit is not installed, so the complete hook suite has not been run.

Whole-SLCU sanitizer, determinism, lifetime and performance results are not
available because the full feature is not implemented. No acceleration or
completed acceptance criterion is claimed from the primitive tests.

## Targeted sanitizer result

The five `[slcu]` test cases pass: **4,475 assertions**. The test translation
unit, IntegerCodec.cpp and SVInt.cpp were compiled with Clang 22 using
`-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
-fno-omit-frame-pointer`. Remaining utility code and Catch2 were linked from
the Debug build and are not sanitizer-instrumented. The run used
`ASAN_OPTIONS=detect_leaks=0`; LeakSanitizer was not run. This establishes only
the targeted integer codec result, not a fully sanitized library or importer.

Reproduce the targeted executable after the normal library build:

```sh
clang++-22 -std=c++20 -g -O1 -fsanitize=address,undefined \
  -fno-sanitize-recover=all -fno-omit-frame-pointer \
  -DSLANG_STATIC_DEFINE -DSLANG_DEBUG -DUNITTESTS \
  -Iinclude -Ibuild/slcu/source -Itests/unittests \
  -Ibuild/slcu/_deps/catch2-src/src \
  -Ibuild/slcu/_deps/catch2-build/generated-includes \
  -isystem external -isystem build/slcu/_deps/fmt-src/include \
  tests/unittests/serialization/IntegerCodecTests.cpp \
  source/serialization/IntegerCodec.cpp source/numeric/SVInt.cpp \
  build/slcu/lib/libsvlang.a build/slcu/lib/libCatch2Maind.a \
  build/slcu/lib/libCatch2d.a build/slcu/lib/libfmtd.a -pthread \
  -o build/slcu/slcu-integer-sanitized
ASAN_OPTIONS=detect_leaks=0 build/slcu/slcu-integer-sanitized '[slcu]'
```

## Fresh-build regression result

`ctest --test-dir build/slcu -E unittests --output-on-failure` ran 15 tests:
14 passed, driver_lit_tests failed. Its inner runner reports 51 passed, 1 failed,
14 skipped. The failure is map-keyword-version.sv: slang-lit.py substitutes
shlex-quoted `%data` inside an already double-quoted argument. In this Cyrillic
checkout path that leaves literal single quotes in the wildcard pattern.
Running the same driver command with those embedded quote bytes reproduces
exit 1 (`wire do` rejected); removing only those quote bytes produces exit 0.
The unrelated test runner was not changed. The log is
`build/slcu/regression.log` (local build output, not a committed fixture).

## Normal unit test result

The normal Debug `[slcu]` run also passes all 5 cases / 4,475 assertions.
`ctest --test-dir build/slcu -R '^(unittests|reflect_unittests)$'
--output-on-failure` passes both tests (5.62 seconds total). These include the
existing main unit suite and reflect suite. Logs are in
`build/slcu/unit-results.log`.

The complete default build finished successfully (including tools and tests).
The remaining `tidy_unittests` CTest entry also passed. Across the disjoint CTest
runs, **17 of 18 entries passed**, with only the documented driver_lit_tests
quoting failure. No tests were removed or suppressed to produce this result.

## Container envelope iteration

Default build passed after adding CompiledUnitContainer.cpp and ContainerTests.
Debug and targeted ASan/UBSan each passed all 10 `[slcu]` cases / 5,468 assertions.
The targeted command above was extended with ContainerTests.cpp and
CompiledUnitContainer.cpp, producing build/slcu/slcu-sanitized. Leak checking
remains disabled; utility code and Catch2 remain uninstrumented. The new reader
also passed `-Wall -Wextra -Wconversion -Werror` syntax checking.
Known SHA-256 vectors cover empty input, abc and one million a bytes. An
independently hashed empty-table envelope verifies fixed offsets and digest
convention; it intentionally is not a valid semantic compilation unit.
Full integration tests have not been claimed for this envelope-only layer.

## Canonical writer iteration

Default rebuild and main CTest unittests entry passed. The SLCU filter now has
12 cases / 5,486 assertions, passing in Debug and targeted ASan/UBSan with the
same instrumentation boundary and detect_leaks=0 as above. Strict Clang
`-Wall -Wextra -Wconversion -Werror` syntax checking passed after correcting
an implicit narrowing conversion. Writer bytes match the independent fixture;
shuffled input sections produce the same canonical bytes. This is in-process
envelope determinism, not the required independent-process whole-SLCU proof.

## Typed records and index iteration

Default build and full main CTest unittests entry passed. The SLCU filter passed
13 cases / 5,547 assertions in Debug and targeted ASan/UBSan. Instrumented sources
now include RecordReader.cpp as well as the earlier codec/container/SVInt sources;
remaining utility/Catch2 code is still uninstrumented, detect_leaks=0.
RecordReader.cpp passes strict Clang warning syntax checks. Record/index mutations
recalculate the digest to reach schema/framing/index validation. Tests cover
unknown kinds, schema cardinalities, flags/version, truncated payload, invalid
length/padding, index fields, descriptor budget, duplicate IDs and missing index
entries. The schema used here is an explicit test fixture, not evidence that the
production AST kind/field registry or semantic graph validation is complete.

## Production primitive registry iteration

Default rebuild passed. Main CTest unittests and new slcu_schema_generator entries
passed (2.91 seconds total); the latter runs six Python generator tests. Debug
and targeted ASan/UBSan passed 14 SLCU cases / 5,570 assertions. Instrumented
translation units now also include PrimitiveRecords.cpp; detect_leaks=0 and the
remaining utility/Catch2 boundary are unchanged. Strict compiler checks passed
for PrimitiveRecords.cpp and the refactored IntegerCodec.cpp. String tests cover
empty, embedded-NUL and invalid-UTF-8 bytes plus malformed lengths and lifetime.
These checks validate two production record kinds, not full semantic coverage.

## Exact source bytes and SourceBlob iteration

Final default rebuild passed. Debug SLCU tests: 17 cases / 5,710 assertions,
including original-byte vs runtime-storage comparisons for memory, disk and moved
buffers, real final NULs, CRLF, empty files, macro-buffer exclusion and invalid
sentinel input. Disk fixtures explicitly use binary writes for portability.
SourceBlob tests cover independent abc SHA-256, every truncated prefix, digest
corruption, empty bytes, CRLF, embedded NUL and owning decode lifetime.
All 6 schema generator tests passed; strict Clang syntax/warning checks passed
for SourceManager.cpp and PrimitiveRecords.cpp.

Full CTest: 18/19 passed in 4.31 seconds. The one failure is driver_lit_tests;
map-keyword-version.sv retains the previously documented quoted-path failure.
No tests were disabled. The first long rebuild overlapped ongoing primitive
source edits and failed linking an old PrimitiveRecords object; rebuilding the
final file state regenerated the schema, updated the object and passed.

A separate targeted ASan/UBSan executable instrumented SourceManager.cpp,
PrimitiveRecords.cpp, CompiledUnitContainer.cpp, IntegerCodec.cpp and SVInt.cpp;
its memory/moved-buffer and source-blob smoke assertions passed, detect_leaks=0.
Utility code linked from the ordinary library remains uninstrumented. This is
not a complete source provenance or importer sanitizer result.

The expanded targeted serialization ASan/UBSan test executable also passed:
15 cases / 5,666 assertions, detect_leaks=0. Its test selection excludes the two
new SourceManager FileTests (covered normally and by the separate instrumented
source smoke); this count is intentionally distinct from the 17-case Debug run.

## File-occurrence restoration iteration

Internal file snapshot hooks preserve bytes, sentinel policy, names/directories,
line and diagnostic directives, sort keys and kinds, while keeping independent
versions of the same path out of the filesystem lookup cache. Tests destroy the
original SourceManager and snapshots before observing restored views. The
standalone FileTests SLCU filter passed 5 cases / 118 assertions. A targeted
ASan/UBSan harness instrumenting SourceManager.cpp and SourceSnapshot.cpp passed;
other library utilities were not instrumented and leak detection was disabled.
These checks do not yet exercise a binary source graph or AST import.

The earlier driver regression is now fixed by changing the fixture's shell
quoting to leave already shell-escaped substitutions outside quoted text. Its
wildcard remains quoted, all checks are retained, and driver_lit_tests passes.

Final rebuild passed. Debug [slcu]: 20 cases / 5,784 assertions. Full CTest:
19/19 passed (4.31 seconds), including the formerly failing driver regression.
The complete FileTests subset passed 17 cases / 2,025 assertions. Final strict
warnings with -fno-exceptions -fno-rtti, formatting check, git diff --check and
the rebuilt targeted source-restoration ASan/UBSan harness passed.

## Macro provenance restoration iteration

Added nested macro and argument provenance comparisons against a real
preprocessor baseline, with references remapped into a different SourceManager.
The receiving side restores ExpansionInfo directly; it does not parse. Tests
also cover intrinsic macros, name lifetime after destroying the original tree,
invalid references, reversed ranges and macro-origin includes.

Final default rebuild passed. Debug [slcu]: 22 cases / 5,903 assertions.
Full CTest: 19/19 passed (4.14 seconds). Targeted ASan/UBSan with FileTests.cpp,
SourceManager.cpp and SourceSnapshot.cpp instrumented passed the final 7 SLCU
cases / 237 assertions. Before the final three checks were added, the complete
FileTests set passed under those sanitizers: 19 cases / 2,141 assertions.
Other parser/utilities/test support remain uninstrumented, detect_leaks=0.
Strict warnings with -fno-exceptions -fno-rtti and formatting/diff checks passed.
Binary source graph decoding and whole-AST import remain unimplemented.

## Source graph integration iteration

Capture now computes the needed source closure and assigns local IDs; restoration
remaps the graph into a populated receiving SourceManager. Tests cover real
preprocessor provenance, library mapping/lifetime, duplicate ordered roots,
unrelated-buffer exclusion, two same-path snapshots, cycles, bounds and failure
without publishing partial buffers. This is not yet a binary graph round trip.

Default rebuild passed. Debug [slcu]: 26 cases / 6,069 assertions. Full CTest:
19/19 passed (4.11 seconds). Targeted graph ASan/UBSan passed 4 cases / 166
assertions with SourceGraphTests.cpp, SourceGraph.cpp, SourceSnapshot.cpp and
SourceManager.cpp instrumented. Other parser/utility/test-support objects were
not instrumented; leak detection was disabled. Strict compiler checks including
-fno-exceptions -fno-rtti, formatting and diff checks passed.

## Source wire payload and typed-table writer iteration

Independent fixtures now cover source occurrences and their directive arrays,
macro expansion links, ordinary/special locations, signed library priorities and
ordered roots. Tests include every truncated prefix, invalid tags/padding/IDs,
count limits, lifetime, canonical section/index writing and exact output budgets.
The generated registry has eight kinds; its generator passes 12 tests including
structure and reference-domain checks. This remains partial schema coverage.

Default rebuild passed. Debug [slcu]: 30 cases / 6,440 assertions. Full CTest:
19/19 passed (4.10 seconds). Targeted ASan/UBSan: 4 cases / 371 assertions,
instrumenting source payload codecs, typed-table writer/reader, primitive records
and the envelope plus their new tests. Other numeric/utility/Catch2 code remains
uninstrumented, detect_leaks=0. Strict warnings with -fno-exceptions -fno-rtti,
formatting and diff checks passed. Full byte-image-to-source-graph assembly and
semantic import remain unimplemented; these results do not prove their behavior.

## Binary source-component round trip iteration

Tests now encode a source graph into registered records and a container image,
decode it and restore a new SourceManager after destroying the image and snapshot
storage. They cover shared blobs with distinct occurrences/sentinel policies,
owned library/directive/macro data, sparse and forward wire IDs including ordinary
SourceID UINT64_MAX, repeated encoding bytes, malformed cross-record references,
cycles, bounds and limits. A real preprocessor baseline covers nested macros,
pasting, stringification, __FILE__/__LINE__ and a Unicode filename. This is still
source-component validation, not full AST/SLCU acceptance or a fresh-process test.

Default rebuild passed. Debug [slcu]: 34 cases / 6,641 assertions. Full CTest:
19/19 passed (4.13 seconds). Targeted source-image ASan/UBSan passed 4 cases /
201 assertions with source graph codecs, graph/restore/SourceManager, source and
primitive records, record writer/reader and envelope instrumented. Parser,
numeric, other utility and Catch2 code were not instrumented; detect_leaks=0.
Strict compiler checks including -fno-exceptions -fno-rtti, formatting and diff
checks passed. Full semantic/CLI and performance requirements remain open.

## Native token/trivia restore iteration

All 352 missing-token kinds and absent tokens round-trip through native restore
hooks. Tests preserve decoded strings with NULs, wide four-state integers,
double bit patterns, time units, numeric flags, raw spelling and trivia. A lexer
baseline destroys producer storage before checking restored text, including EOF
comments. Malformed snapshots are rejected before arena allocation. Syntax and
skipped-token trivia tests check caller-resolved edges; this is not yet a binary
syntax graph or an AST import test.

Default rebuild passed. Debug [slcu]: 39 cases / 10,082 assertions. Full CTest:
19/19 passed (4.20 seconds). Targeted ASan/UBSan: 5 cases / 3,441 assertions;
TokenSnapshotTests, TokenSnapshot and Token.cpp were instrumented. Linked lexer,
numeric, remaining library and Catch2 code were not; detect_leaks=0. Strict
warnings with -fno-exceptions -fno-rtti, formatting and diff checks passed.

## Token/trivia payload and explicit enum registry iteration

Tests cover all 1,191 runtime values in six enum categories with unique checked
wire mappings. Seventeen generator tests cover schema validation, deterministic
output and enum sensitivity of the digest. Token/trivia payload tests include
independent byte fixtures, all truncated prefixes, unknown/required enum codes,
inactive fields, ordered references and allocation count limits. Every token and
trivia kind has a payload round trip. Cross-record graph identity and actual
token/syntax import are not yet exercised by these tests.

Default rebuild passed. Debug [slcu]: 43 cases / 16,880 assertions. Full CTest:
19/19 passed (4.32 seconds). Targeted ASan/UBSan: 8 cases / 7,169 assertions,
instrumenting token/source payload modules and TokenRecordTests, WireEnumTests,
SourceRecordTests; linked registry/writer/envelope/numeric/remaining library and
Catch2 objects were not instrumented, detect_leaks=0. Strict compiler checks
with -fno-exceptions -fno-rtti, formatting and diff checks passed.

## Binary syntax image and metadata capture iteration

Owning source/syntax/token/trivia graphs now round-trip through the shared binary
record image, with byte-identical re-encoding. Tests discard producer objects,
input bytes and normalized storage before inspecting the final native graph.
Forward/sparse/max wire IDs, dangling roots/strings, checksum damage and resource
limits are checked. Metadata-only node/token capture retains shared identities
and parent/source closure without adding roots. Enclosing metadata remains absent;
these are component tests, not semantic AST or independent-process acceptance.

Final Debug [slcu]: 62 cases / 43,924 assertions. Full CTest: 20/20, 4.55 seconds.
Targeted image ASan/UBSan: 7 cases / 260 assertions, instrumenting source/syntax
image codecs, record view/reader/writer, primitive records and envelope plus codec
tests. Native graph restoration, parser/numeric and remaining linked code were
uninstrumented. Additional capture ASan/UBSan: 5 cases / 60 assertions, with only
capture and SyntaxGraphTests instrumented. Both used detect_leaks=0. Strict warning
checks, formatting and git diff --check passed. Full sanitizer/fuzz, semantic/CLI,
fresh-process and performance gates remain open. See slcu-progress.md for logs.

## Direct metadata payload iteration

Parser/preprocessor metadata tests destroy producer trees and remap saved lists
through the existing syntax/source graph. Existing declared/referenced-symbol
consumers produce equivalent names. Coverage includes preprocessing state,
ordered references, historical definitions, repeated and failed includes, owned
paths, malformed target kinds, absent references and limits. These are logical
metadata payload tests; binary metadata and ready SyntaxTree import remain open.

Debug [slcu]: 64 cases / 43,992 assertions. CTest: 20/20 passed, 4.79 seconds.
Targeted ASan/UBSan: 2 cases / 68 assertions with both metadata codecs, their tests
and Test.cpp/main.cpp instrumented. Graph restoration, parser/numeric and remaining
linked library/Catch2 code were uninstrumented; detect_leaks=0. Strict warning,
formatting and diff checks passed. Logs use tree-metadata-* under build/slcu.

## Binary metadata payload iteration

Binary metadata tests cover field offsets, every truncated prefix, invalid enum
codes/flags/booleans/reserved bytes, inactive time-scale fields, sparse/max IDs,
shared include StringIDs, embedded NUL paths, absent include buffers and budgets.
Parser and preprocessor integration tests now encode/decode metadata before native
restoration and discard all producer storage. Enclosing tree/unit records and
ready SyntaxTree ownership are still pending.

Debug [slcu]: 66 cases / 44,316 assertions. CTest: 20/20 passed in 4.56 seconds.
Schema generator: 20 tests passed. Targeted ASan/UBSan: 2 cases / 320 assertions,
with MetadataRecords and its tests instrumented; remaining linked code was not,
detect_leaks=0. Strict warning, formatting and diff checks passed. Logs use
metadata-records-* under build/slcu. These tests do not establish full compiled
unit import, direct semantic AST equivalence or end-to-end performance.

## Ready SyntaxTree ownership iteration

Tests construct native SyntaxTrees from restored graph/metadata and discard
intermediate storage. Factory tests preserve supplied flags, metadata references,
diagnostics, options and library state, retain an arena while another tree uses
its objects, and release it after the last owner disappears. Ordinary parsing and
rewriter paths still perform their existing metadata/enum initialization.

Debug [slcu]: 68 cases / 44,351 assertions. Full CTest: 20/20 in 4.44 seconds.
Targeted ASan/UBSan: 2 cases / 24 assertions with factory tests, SyntaxTreeSnapshot,
SyntaxTree.cpp and BumpAllocator.cpp instrumented. Linked parser, graph/metadata,
numeric and other library/Catch2 code was not instrumented; detect_leaks=0.
Strict warnings, formatting and diff checks passed. Logs use
syntax-tree-restore-* under build/slcu. This proves the ownership hook, not a
complete .slcu reader or diagnostics/options serialization.

## Tree image metadata integration iteration

Tree image tests persist root/library identity and parser/preprocessor records
in their specified sections. Reading requires no external root ID. A maximum
wire root ID exercises normalization and parent fixups before creating a ready
SyntaxTree. Producer, byte-image and normalized graph storage are discarded before
checking native tree APIs. Missing records, invalid references, malformed nested
framing and limits are rejected before native publication.

Debug [slcu]: 70 cases / 44,603 assertions. CTest: 20/20, 4.66 seconds.
Targeted ASan/UBSan: 2 cases / 252 assertions, instrumenting tree reader/records,
both metadata codecs, ready-tree factory, SyntaxTree.cpp, BumpAllocator.cpp,
SyntaxGraph.cpp and the two image tests. Linked capture/source restore, other
image codecs, parser/numeric and remaining library/Catch2 code were not
instrumented; detect_leaks=0. Strict warnings, formatting and diff checks passed.
Logs use tree-image-* under build/slcu. UnitMetadata/UnitState, semantic objects,
diagnostics/options and complete importer acceptance remain unfinished.

## Consolidated tree codec iteration

Tree image tests now use library capture/write/restore functions. Additional cases
cover duplicate include paths in one shared string table, distinct included file
occurrences, synthetic source-free library association, and metadata/source-order
rejection before SourceManager publication. Existing maximum-ID and malformed
record cases continue through the shared validator.

Debug [slcu]: 72 cases / 44,622 assertions. CTest: 20/20, 4.60 seconds. Targeted
ASan/UBSan: 4 cases / 271 assertions, instrumenting tests/Test.cpp/main.cpp and
the tree orchestration plus SyntaxGraphCodec. Linked native graph/source/capture,
metadata codecs, parser/numeric and other library/Catch2 code were uninstrumented;
detect_leaks=0. Strict warnings, formatting and diff checks passed. Logs use
tree-codec-* under build/slcu. Diagnostics/options, unit state, semantic AST,
fresh-process equivalence and full importer/performance acceptance remain open.

## Syntax options snapshot iteration

Tests destroy all original borrowed strings and snapshot storage before inspecting
restored lexer/preprocessor/parser options. They retain ordered configuration,
empty map groups and optional Bag presence, and verify that completed source
callbacks are not replayed. Malformed enums, duplicate keys and budgets reject
before arena cursor movement. UBSan detected and drove a fix for validating an
out-of-range unscoped CommentHandler enum: snapshots now store a checked wire code.
All 19 newly registered enum values are covered by mapping round trips.

Debug [slcu]: 74 cases / 44,762 assertions. CTest: 20/20, 4.60 seconds. Final targeted
ASan/UBSan: 2 cases / 58 assertions, with SyntaxOptions/tests and BumpAllocator
instrumented; other linked code was not, detect_leaks=0. Strict warnings, formatting
and diff checks passed. Logs use syntax-options-* under build/slcu. These tests
cover logical options snapshots; binary configuration and diagnostics persistence
and full-unit acceptance remain unfinished.

## Binary syntax options and tree integration iteration

Tests cover all presence combinations, complete option field round trips, every
truncated prefix, invalid flags/codes/reserved bytes, missing strings and resource
limits. Tree integration restores nondefault options and macro definitions after
producer/image/normalized storage destruction. Re-encoding decoded data reproduces
the exact image bytes. The shared record string table serves all component records.

Debug [slcu]: 76 cases / 45,328 assertions. CTest: 20/20, 4.64 seconds. Schema
validation: 23 tests. Targeted ASan/UBSan: 8 cases / 895 assertions, instrumenting
options/tree tests and orchestration, options codecs and shared string table.
Linked native graph/source/metadata/parser/numeric and remaining library/Catch2
code were not instrumented; detect_leaks=0. Strict warnings, formatting and diff
checks passed. Logs use options-image-* under build/slcu. Diagnostics, semantic
unit descriptors/AST, full importer equivalence and performance gates remain open.

## Type parameter wire bridge

TypeParameter records cover all six restriction codes and all local/port combinations.
Tests reject truncated/reserved/boolean/kind/identity errors and resource limits, restore
the exact preallocated alias after destroying the producer Compilation, and capture a
real parameter-type unit closure without binding types. These component tests retain
syntax storage and do not establish source-free fresh-process import.

Debug [slcu]:192 cases /65,534 assertions passed. CTest20/20 passed (5.37s).
Targeted ASan/UBSan:2 cases /2,189 assertions passed, instrumenting the type parameter
record, codec, native snapshot and codec tests; other linked components uninstrumented,
detect_leaks=0. Schema generator:25 tests passed. Strict compiler and diff checks passed.

## Type parameter alias ownership

The shared declared-type owner index now rejects missing/wrong-kind/shared internal
aliases and lost or redirected alias target links, including cached-type cases.
Tests cover sparse IDs, record order, reverse parent mismatch and aggregate limits.
A real type-parameter capture closure passes both declared-type and symbol-scope indices.

Debug [slcu]:193 cases /65,595 assertions passed; CTest20/20 passed (5.40s). Targeted
ASan/UBSan:6 cases /4,409 assertions passed, instrumenting DeclaredTypeRecords and its
record tests, with other linked components uninstrumented and detect_leaks=0. Strict
compiler and diff checks passed. This does not establish full graph or importer coverage.

## Forward typedef chains

Kind36, the native snapshot and codec preserve restriction, optional visibility and
successor identity. Tests cover producer-destroy byte restoration into preallocated
symbols, limits and invalid enum/syntax/ownership/referent states. The graph validator
checks local alias heads and successor kinds, cycles, aggregate limits and depth,
including a4096-node leaf-first chain. Real repeated forward declarations and their
concrete typedef pass binary-table, graph and scope-attachment checks.

The first full run exposed uninitialized common SymbolSnapshot fields. Explicit default
Unknown kind / null syntax fixed this for all snapshot wrappers; ASan/UBSan alone had
not detected the uninitialized pointer. Final Debug [slcu]:197 cases /67,677 assertions
passed; CTest20/20 passed (6.10s). Targeted codec ASan/UBSan:3 cases /2,012 assertions;
graph ASan/UBSan:1 case /48 assertions. Instrumented files: SymbolSnapshot, forward
snapshot/record/codec and codec tests; separately PrimitiveRecords, forward record/graph
and graph tests. Other linked components remain uninstrumented, detect_leaks=0.
Generator25 tests, strict compiler checks and diff checks passed. Provider cycles and
full source-free importer acceptance remain unfinished.

## Net symbols

Kind37, the native snapshot and codec preserve netType, expansion hint, implicit flag,
ordered ports and all three delay states. Restore leaves the embedded DeclaredType
empty for its own record. Tests cover record framing/references/budgets, producer-destroy
byte restoration and raw cache preservation. A real `wire vectored [3:0] #2 signal;`
closure keeps delay unresolved and passes binary tables, declared-type ownership and
symbol-scope indices.

A negative native enum test initially used255, outside the representable range of the
unscoped ExpansionHint enum, and UBSan reported that test's invalid load. It now uses
representable non-enumerator3; invalid wire codes remain integer-level tests. The final
ASan/UBSan run (halt_on_error=1, detect_leaks=0) passed3 cases /1,237 assertions, with
NetSnapshot/NetRecords/NetCodec/NetTests instrumented and other components uninstrumented.
Final Debug [slcu]:200 cases /68,935 assertions; CTest20/20 (6.12s), generator25 tests,
strict compiler and diff checks passed. Builtin embedded DeclaredType identities,
concrete TimingControl and user-defined NetType graphs still require implementation;
these component results do not prove complete net or source-free importer support.

## Builtin embedded declarations

The81-entry builtin DeclaredType catalogue is checked against its builtin Symbol owners
without forcing type resolution. Tests cover receiving-compilation identity, ownership,
empty / untrusted / limited catalogues, repeated and conflicting bindings, and exclusion
from the local object queue. Unresolved and cached implicit-net states round-trip bytes
after producer destruction, preserve dormant builtin links and resolve normal types in
the receiver. Shared SemanticCapture and record-table / ownership validation cover the
same graph; builtin declarations are not emitted as local clones.

Final Debug [slcu]:202 cases /70,175 assertions; CTest20/20 (6.00s). Targeted ASan/UBSan:
2 cases /1,240 assertions, instrumenting BuiltinDeclaredTypes, ObjectTable,
DeclaredTypeRecords, DeclaredTypeCodec, SemanticCapture and the new tests. Other linked
components uninstrumented; detect_leaks=0, halt_on_error=1. Generator25 tests, strict
compiler and diff checks passed. Full importer and source-free independent-process
acceptance remain unimplemented; these results cover the builtin-reference component.

## User-defined NetType native restoration

Raw snapshots preserve optional resolver and alias-target states without invoking their
semantic getters. A producer-destroy test restores pending `nettype int data; nettype
data alias_t;` objects and their DeclaredTypes, publishes the saved scope and obtains
the same canonical alias / int type / absent resolver through later normal lookup.
Tests also cover independent cache combinations, cached getters before publication and
builtin/self/foreign/initialized-target/invalid-syntax rejection. Syntax storage remains
retained in these component fixtures; wire restoration is not implemented yet.

Final Debug [slcu]:205 cases /70,299 assertions; CTest20/20 (5.95s). Targeted ASan/UBSan:
3 cases /124 assertions with NetTypeSnapshot, DeclaredTypeSnapshot, native NetType.cpp
and tests instrumented; other linked components uninstrumented, detect_leaks=0,
halt_on_error=1. The initial fixture used reserved keyword `alias` and was corrected to
`alias_t`. Build, strict compiler and diff checks passed. NetType records, typed wire
codec and cached-alias graph validation are next; complete importer acceptance remains
unfinished.

## NetType wire records and alias graph

Final NetType wire checks: Debug [slcu] passed208 cases /71,498 assertions; CTest20/20
passed in6.46s. Targeted ASan/UBSan passed codec2 cases /1,134 assertions and graph1 case
/42 assertions with detect_leaks=0 and halt_on_error=1. Codec instrumentation covers
NetTypeRecords, NetTypeCodec and NetTypeSnapshot; graph instrumentation covers
NetTypeRecords and NetTypeGraph; tests instrumented, remaining static dependencies
uninstrumented. Schema generator25 tests passed. Final build reached100%; strict log
is empty and no compiler remains running (original strict session exit not recovered).
Complete importer, CLI, provider merging, remaining AST coverage, fresh-process
acceptance and performance measurements are still pending. Next: formal argument raw
snapshot support for deferred defaults and merged variable identities.

## Formal argument native restoration

Snapshots preserve inherited variable state, direction, merged variable identity and
both default syntax / cached expression. Tests restore a deferred default after producer
destruction and bind it later through normal lookup; preserve all direction/lifetime/cache
combinations; reject the native evaluating marker and foreign merged targets; and restore
an old-style merged declaration with its DeclaredType flag and receiving variable.
Syntax storage remains retained by these component fixtures, not a fresh-process artifact.

Debug [slcu]:211 cases /71,724 assertions; CTest20/20 (6.92s). Targeted ASan/UBSan:
3 cases /226 assertions with native VariableSymbols.cpp and tests instrumented; remaining
static dependencies uninstrumented, detect_leaks=0, halt_on_error=1. Final build, strict
compiler, formatting and diff checks passed. Formal argument wire integration and full
importer acceptance remain pending.

## Formal argument wire restoration

Kind39 tests cover shared variable fields, all directions/lifetimes, reference framing,
limits and embedded type ownership. Producer-destroy byte fixtures preserve independent
syntax/cache states and receiving merged variables. A pending argument and its DeclaredType
are restored from bytes before scope publication; subsequent ordinary default binding
succeeds. The SemanticCapture fixture uses a real early function argument and checks that
its default and type remain pending. The owning Subroutine is discovered but its codec
is still missing; these are component tests with retained syntax storage.

Debug [slcu]:214 cases /73,375 assertions; CTest20/20 (7.14s). Targeted ASan/UBSan:
3 cases /1,629 assertions, instrumenting FormalArgumentRecords/Codec, VariableRecords/Codec,
DeclaredTypeRecords and tests; other linked components uninstrumented, detect_leaks=0,
halt_on_error=1. Schema generator25 tests, strict compiler, formatting and diff checks
passed. Full process import, CLI, multiunit/provider merging and performance acceptance
remain unfinished.

## Native subroutine restoration

Tests preserve all native private spans and caches without invoking getArguments/getBody/
hasOutputArgs during capture or restore. A producer-destroy empty-function fixture restores
its common state, Scope and declared return type before normal body binding. Cache tests
retain independent output/body states, override/prototype identities and duplicate ordered
references, and mutate source snapshot vectors to verify receiving span ownership. A real
early function retains its argument, implicit result variable and named block without
elaborating its scope. Negative cases cover limits, null entries, enum/flag errors, foreign
scopes, self override and occupied fixup targets. Syntax remains retained in these fixtures.

Debug [slcu]:218 cases /73,567 assertions; CTest20/20 (6.48s). Targeted ASan/UBSan:
4 cases /192 assertions with SubroutineSnapshot.cpp and tests instrumented; other linked
compiler components uninstrumented, detect_leaks=0, halt_on_error=1. Build, strict compiler,
formatting and diff checks passed. Subroutine wire representation and full importer / CLI /
provider / multiunit / source-free process / performance acceptance are still pending.

## Subroutine wire restoration

Kind40 tests cover exact enums/flags/cache states, ordered references, framing/limits,
embedded declaredReturnType ownership and typed receiving edges after producer destruction.
The real simple-function capture walks all its semantic objects, including argument,
implicit result variable and their three embedded declarations, and validates scope/parent
and declared-type links while keeping the body pending. These tables omit full source/syntax
closure, and cached-body fixtures use a supplied receiving Statement resolver; they are
component checks, not fresh-process artifact acceptance.

Debug [slcu]:220 cases /74,624 assertions; CTest20/20 (6.88s). Targeted ASan/UBSan:
3 cases /1,323 assertions with SubroutineRecords/Codec/Snapshot, DeclaredTypeRecords,
SemanticCapture and tests instrumented; other linked components uninstrumented,
detect_leaks=0, halt_on_error=1. Schema generator25 tests, strict compiler, formatting and
diff checks passed. StatementBlock / MethodPrototype and broader graph coverage, complete
importer, CLI/provider/multiunit and source-free process / performance acceptance remain.

## Statement block native and wire restoration

Kind41 tests cover all four block kinds, both lifetimes, independent statement caches,
ordered nested identities, receiving span ownership, malformed/foreign/self/budget checks
and native syntax rejection. A producer-destroy fixture restores outer and inner blocks
from bytes, restores their saved scopes and then binds the function body normally. The
function itself uses its native snapshot and syntax storage stays retained in this component
fixture. The semantic closure test captures array/named-block/foreach state and confirms
iteration variables remain uncreated with needsElaboration preserved.

Debug [slcu]:223 cases /76,118 assertions; CTest20/20 (7.14s). Targeted ASan/UBSan:
4 cases /1,783 assertions with StatementBlockSnapshot/Records/Codec, SemanticCapture and
tests instrumented; other linked components uninstrumented, detect_leaks=0, halt_on_error=1.
The initial integration-test compilation lacked ScopeSnapshot.h; adding that explicit
include fixed it without production changes. Final build, strict compiler, schema25 tests,
formatting and diff checks passed. Whole-artifact nested-block context validation, remaining
kinds, full importer/CLI/provider/multiunit and source-free process / performance acceptance
remain unfinished.

## Native method prototype restoration and shared flags

Tests preserve all cached-subroutine states, deferred signature checks, both ordered argument
and external implementation lists, and receiving ownership after producer destruction. A
pure virtual task prototype is restored with a minimal receiving class context and its
normal getter creates the stub only afterward. Another fixture proves needsMatchCheck stays
set until ordinary matching and then clears without binding the method body. Negative cases
cover budgets, malformed flags/enums/syntax, wrong/self overrides, foreign targets and null
entries. Shared MethodFlagsCodec is also exercised by existing Subroutine tests. These are
native component tests with retained syntax, not full class or process import.

Debug [slcu]:226 cases /76,284 assertions; CTest20/20 (6.60s). Targeted ASan/UBSan:
9 cases /1,392 assertions with MethodPrototypeSnapshot, SubroutineSnapshot/Codec and three
test files instrumented; other linked compiler objects uninstrumented, detect_leaks=0,
halt_on_error=1. Builds, strict compiler, formatting and diff checks passed. MethodPrototype
wire integration, remaining graph coverage and complete importer/CLI/provider/multiunit,
source-free process and performance acceptance remain unfinished.

### Method prototype wire validation

Record42 tests cover canonical cache bits, reserved padding, truncation, enum/flag rejection,
trusted references, aggregate list budgets and embedded return-type ownership. Byte fixtures
destroy the producer and restore prototype/subroutine cycles through preallocated receiving
identities, retaining pending, cached-null, cached-value and deferred-match states. A real
pure virtual task capture preserves its pending cache and local class edge. ClassType remains
unsupported by the dispatcher; this is not a complete class artifact or fresh-process test.

Debug [slcu]:228 cases /77,250 assertions; CTest20/20 passed in6.67s. Targeted ASan/UBSan:
2 cases /946 assertions, instrumenting MethodPrototypeRecords/Codec/Snapshot,
DeclaredTypeRecords and new codec tests, with other linked compiler objects uninstrumented.
Leak detection disabled; UBSan halt_on_error enabled. Strict compiler and formatting checks
passed. Full importer, complete graph coverage and full sanitizer/performance acceptance
remain pending.

### Class property validation

Record43 tests cover all visibility/rand codes, malformed prefixes/suffixes, reference and
entry budgets, and sparse bidirectional embedded declaration ownership. A producer-destroy
byte fixture restores a real class property's unresolved type/initializer before ordinary
binding in a manually allocated receiving class. Syntax is retained in this component test.
SemanticCapture also preserves a real protected randc property without binding its type or
initializer. These tests do not establish complete class or fresh-process artifact import.

Debug [slcu]:231 cases /77,516 assertions; CTest20/20 in6.78s. Targeted ASan/UBSan passed
3 cases /253 assertions with ClassPropertyRecords/Codec, DeclaredTypeRecords and new tests
instrumented; other linked compiler objects remain uninstrumented. Leak detection disabled,
UBSan halt_on_error enabled. Strict compiler and formatting/diff checks passed. Full ClassType,
importer and end-to-end acceptance remain unfinished.

### Native ClassType snapshot validation

Tests cover producer destruction and preallocated destination identity, receiving-owned
ordered spans, generic origin (allocated through Compilation::allocGenericClass), hidden
this variable, forward/base/constructor links, and all optional constructor-call/width/cycle
cache states including cached null/zero/false. A real pending-extends class remains unresolved
through capture and restore; hidden-this scope attachment is restored separately. Invalid
syntax/kinds, foreign scopes, self-base/interfaces, null list entries, limits and occupied
targets are rejected. The receiver uses retained syntax and does not restore all class members;
this validates the native adapter, not complete class import.

Debug [slcu]:234 cases /77,650 assertions; CTest20/20 in6.89s. Targeted ASan/UBSan passed
3 cases /134 assertions with ClassTypeSnapshot and its tests instrumented, other compiler
objects uninstrumented, detect_leaks=0 and halt_on_error=1. Strict compiler and formatting/diff
checks passed. ClassType wire encoding, full graph/importer and original end-to-end gates
remain pending.

### ClassType wire and inheritance graph validation

Record44 tests cover cache presence/value combinations, canonical reference shape, reserved
padding, truncation, budgets, trusted references and typed receiving edges. Producer-destroy
byte fixtures restore references and raw native caches through preallocated class identities.
The inheritance validator checks exact canonical self, missing targets, cycles, shared DAGs
and longest-depth limits with4096-node chains in both orders; unrelated semantic cycles are
not rejected by that pass. A real simple-class capture walks its built-in methods, prototype,
property and hidden this variable, passing scope and declared-type graph checks. It still
uses component syntax/source callbacks and is not full class artifact import.

Debug [slcu]:237 cases /95,196 assertions; CTest20/20 in8.32s. Targeted ASan/UBSan passed
4 cases /17,905 assertions with ClassTypeRecords/Codec/Graph/Snapshot, SemanticCapture and
the two relevant test files instrumented; other linked compiler objects uninstrumented.
Leak detection disabled and UBSan halt_on_error enabled. Formatting/diff checks passed.
Full restore orchestration, remaining kinds, provider contracts and end-to-end gates remain
unfinished.

### Preallocated unit and attribute context validation

A producer-destroy byte fixture restores a unit's common attribute edge and the attribute's
scope/lookup edges back to that same unit, in both fixup orders. It checks exact identities,
lookup index, absence of implicit members and deferred value, then evaluates the value through
the normal native getter. Foreign unparented scope contexts and occupied targets are rejected.
Syntax is retained; this is a staged-fixup component test, not fresh-process artifact import.

Debug [slcu]:239 cases /95,249 assertions; CTest20/20 in8.09s. Targeted ASan/UBSan passed
3 cases /74 assertions with AttributeSnapshot/Codec and CompilationUnitSnapshot/Codec plus
new context tests and existing attribute-codec tests instrumented; other compiler objects
uninstrumented, leak detection disabled, UBSan halt_on_error enabled. Strict compiler and
formatting/diff checks passed. Shared receiving registry, orchestration and full acceptance
remain unfinished.

### Receiving symbol table validation

Tests validate sparse/max IDs, expected native kind, idempotent binding, replacement/alias
rejection, foreign parent scopes, exact embedded declared-type identity, missing owners,
resource limits and move construction. The producer-destroy unit/attribute cycle fixture
now uses this table for both restoration orders. Generator tests reject displaced, duplicated
or incorrectly length-prefixed CommonSymbol payloads. These are component checks; they do not
prove full artifact allocation, fixup or source-free process restoration.

Debug [slcu]:241 cases /95,304 assertions; CTest20/20 in8.53s. Targeted ASan/UBSan passed
4 cases /108 assertions with RestoredSymbolTable, DeclaredTypeRecords and table/context tests
instrumented; other compiler objects uninstrumented, detect_leaks=0, halt_on_error=1. Strict
compiler and formatting/diff checks passed; schema generator26 tests passed. Full staged
restorer and all original end-to-end gates remain unfinished.


### Staged semantic dispatcher validation

The unit/attribute producer-destroy fixture now uses generic allocation and fixup. A multi-kind
fixture restores class/property, method/prototype cycles, arguments, blocks, variables,
alias/forward and user net types in both allocation/fixup orders, then restores embedded types.
It checks foreign Compilation rejection, byte/object limits, early fixup rejection and receiving
pointer identity. Ownership-boundary validation passed Debug242 cases /95,446 assertions,
CTest20/20 in8.51s and targeted ASan/UBSan6 cases /431 assertions. Instrumented objects were
SemanticRestore, VariableCodec, ClassPropertyCodec, RestoredSymbolTable, VariableSymbols.cpp
and dispatcher/context/formal snapshot tests; other linked compiler objects were uninstrumented.
These fixtures omit full source/scope/registration graphs and do not establish end-to-end
artifact restoration. Subsequent parameter-dispatch validation is recorded in slcu-progress.md.


Parameter dispatch extends the both-order fixture with cached value identity, immutable
local/port flags and rejection of incompatible/occupied targets. Debug242 cases /95,470
assertions and CTest20/20 in8.11s passed. Targeted ASan/UBSan8 cases /1,153 assertions passed
with SemanticRestore, ParameterSymbolCodec, ParameterSymbolSnapshot, RestoredSymbolTable and
dispatcher/parameter snapshot/parameter codec tests instrumented (remaining archive
uninstrumented, leak detection off). Strict compilation and diff checks passed.


Net allocation validation explicitly places the net record (ID10) before its required NetType
(ID17); reversing writer inputs alone is insufficient because RecordWriter sorts records.
The staged allocator preserves the receiving type, raw implicit/expansion flags and cached-null
delay. Net validation passed Debug242 cases /95,488 assertions, CTest20/20 in8.39s and targeted
ASan/UBSan6 cases /1,484 assertions, instrumenting SemanticRestore, NetCodec, NetSnapshot,
RestoredSymbolTable and dispatcher/net/context tests. Remaining compiler code uninstrumented.

Type-parameter validation places the parameter before its hidden alias, verifies the exact
alias identity and unresolved declared-type link, and checks raw flags/restriction without
creating or linking a replacement alias. Debug242 cases /95,524 assertions, CTest20/20 in8.33s
and strict compilation passed. Sanitizer result is recorded in slcu-progress.md.

Targeted type-parameter ASan/UBSan passed6 cases /2,518 assertions with SemanticRestore,
TypeParameterCodec, TypeParameterSnapshot, RestoredSymbolTable and dispatcher/type-parameter
snapshot/type-parameter codec tests instrumented. Other compiler objects remain uninstrumented;
leak detection was disabled and UBSan halt-on-error enabled. No sanitizer reports occurred.


Package/import/deferred dispatcher tests restore exact receiving package, imported parameter,
default NetType and deferred syntax identities in both fixup orders. Native adapters also retain
existing cache/export-map/deferred-expansion tests. A negative import test checks foreign
unparented scope rejection before names or cache mutation. Final Debug243 cases /95,587
assertions and CTest20/20 in8.93s passed. Strict compilation and diff checks passed. Targeted
ASan/UBSan9 cases /1,657 assertions passed with SemanticRestore, import/package codecs and
snapshots, DeferredMemberCodec, Scope.cpp and dispatcher/import/package/deferred tests
instrumented. Other compiler objects were uninstrumented; leak detection disabled, UBSan
halt-on-error enabled. No sanitizer reports occurred. These remain component checks rather
than complete artifact or fresh-process acceptance.


Staged Definition tests allocate two unique-owned objects, fix their fields while unparented,
reject adoption before member publication, reject duplicate ownership edges, then adopt the
exact objects in reversed saved registration order. A failed registry validation must preserve
the table's ownership for retry. The scope record validator also rejects mismatched duplicated
Definition/SymbolScope parent or index fields. Final Debug243 cases /95,643 assertions,
CTest20/20 in8.47s, strict compilation and diff checks passed. Targeted sanitizer status is
recorded in slcu-progress.md; complete registration-record and artifact acceptance remain open.


The Definition sanitizer rerun after temporary-artifact quota cleanup passed12 cases /997
assertions, with the dispatcher, native unit/definition adapters, definition codec/registry,
receiving table, scope records and their targeted tests instrumented. No sanitizer reports;
remaining compiler objects uninstrumented, leak detection disabled, halt-on-error enabled.

The dispatcher fixture now includes complete local ScopeState/SymbolScope services, nested
class/method/package memberships, wildcard caches, a hidden alias and builtin-root parent.
It checks early/foreign/over-budget publication rejection, local member publication, root
registration, parent fixup and Definition adoption. Both service-record orders are exercised.
Debug243 cases /95,713 assertions and CTest20/20 in8.27s passed. This uses retained component
syntax and native registration snapshots; it does not prove complete artifact restoration.

Scope-publication strict checks and targeted ASan/UBSan passed16 cases /1,094 assertions.
Instrumentation covered SemanticRestore, ScopeSnapshot, ScopeCodec, ScopeRecords,
RestoredSymbolTable, CompilationRegistrationSnapshot and dispatcher/scope/registration tests;
other compiler objects remained uninstrumented. Leak detection was disabled, UBSan halt-on-error
enabled. No sanitizer reports occurred.


PortSymbol capture and restoration include the native cached/pending fields and reciprocal
ValueSymbol port lists, with hidden ports attached through SymbolScope publication. Debug246
cases /96,386 assertions and CTest20/20 in8.13s passed. Strict compilation passed. Targeted
ASan/UBSan passed5 cases /1,462 assertions without reports, instrumenting PortSnapshot/Records/
Codec, SemanticCapture/Restore, ValueSymbolCodec, native ValueSymbol.cpp and their targeted
Port/capture/restore tests. Other compiler objects remained uninstrumented; leak detection
was disabled and UBSan halt-on-error enabled. These are component checks, not fresh-process
whole-artifact acceptance.


Shared tree metadata capture tests use two native trees and common sparse identity maps,
checking macro-definition reuse, separate source occurrences and EOF tokens, limits before
discovery, and callback failure propagation. Debug247 cases /96,408 assertions and CTest20/20
in8.89s passed after correcting the test to account for predefined macros. Strict compilation
passed. Targeted ASan/UBSan passed5 cases /1,097 assertions with SyntaxTreeCodec and
SyntaxTreeRecordTests instrumented, other objects uninstrumented, leak detection disabled;
no reports. The shared capture API still requires production artifact collector integration.


The shared tree collector now emits one record set for two native trees, with producer
SourceManager destruction before decoding and ready-tree restoration in one receiving arena.
Tests preserve distinct roots, macro metadata and source occurrences for identical paths with
different contents; additional AST-only syntax/locations, NoLocation, registration-only
libraries and invalid inputs are covered. Debug248 cases /96,504 assertions and CTest20/20
in8.22s passed. Strict compilation passed. Targeted ASan/UBSan passed6 cases /1,193 assertions,
with SyntaxTreeCapture, SyntaxTreeCodec and SyntaxTreeRecordTests instrumented; other objects
were uninstrumented, leak detection disabled, no reports. This validates shared source/syntax
capture and restoration, not complete semantic artifact or fresh-process CLI acceptance.


Combined semantic graph capture now uses actual early unit/definition/tree roots from a
Compilation containing a package, parameterized module and initialized array variable. The
record image survives producer destruction and validates typed scope/declared-type graphs,
shared tree state, embedded dimension-list identity and a cached shared attribute value.
Deferred type/initializer state remains unchanged by capture. Debug249 cases /96,558 assertions,
CTest20/20 in8.27s and strict compilation passed. Targeted ASan/UBSan passed2 cases /483 assertions
with SemanticGraphCapture, SemanticCapture, SyntaxTreeCapture and SemanticCaptureTests instrumented;
other objects were uninstrumented and leak detection disabled. An initial link failed for lack
of temporary storage; the successful rerun followed cleanup of completed generated binaries.

Native Compilation registration now restores sorted user package bindings while retaining the
receiving builtin std identity. Tests cover exact getPackage identity after producer destruction
and rejection of foreign, duplicate, builtin and null entries before root publication. Debug250
cases /96,578 assertions, CTest20/20 in8.38s and strict compilation passed. Serialized registration
state and complete receiving Compilation orchestration remain outstanding.

Targeted package registration ASan/UBSan passed3 cases /59 assertions without reports, with
CompilationRegistrationSnapshot, PackageSnapshot and their registration tests instrumented;
other linked compiler objects were uninstrumented and leak detection was disabled.


CompilationRegistration record tests cover fixed metadata entries, optional states, retained-tree
membership, ordered roots, aggregate nested/outer limits, duplicate IDs, all-byte truncation and
service cardinality. The schema build and suite passed252 cases /96,917 assertions, CTest20/20
in8.38s; targeted RegistrationRecords/ScopeRecords ASan/UBSan passed2 cases /339 assertions.

Typed RegistrationCodec tests round-trip binary registration state after producer destruction,
resolve receiving units/packages/builtins and retained trees, reject malformed references before
root mutation, and publish via the native helper. The fixture retains syntax, so it remains a
component check. Debug253 cases /96,956 assertions, CTest20/20 in8.55s, strict compilation and
diff checks passed. Targeted ASan/UBSan passed3 cases /88 assertions with RegistrationCodec,
RegistrationRecords, ScopeCodec, CompilationRegistrationSnapshot and their codec tests
instrumented; other objects uninstrumented, leak detection disabled, no reports.


Registration-aware graph capture now discovers unit/tree/package/owned-definition roots directly
from native registration state and emits kind46 alongside their shared source/syntax/AST records.
Tests resolve registration target kinds in the same image and compare images from two independent,
simultaneously alive producers with distinct object addresses. The latter is in-process evidence,
not separate-process determinism acceptance. Debug254 cases /96,989 assertions, CTest20/20 in8.15s,
strict compilation and diff checks passed. Targeted ASan/UBSan passed3 cases /516 assertions with
SemanticGraphCapture, SemanticCapture, SyntaxTreeCapture, RegistrationCodec and SemanticCaptureTests
instrumented; other compiler objects uninstrumented, leak detection disabled, no reports.

DefinitionRegistry wire/typed tests and integrated graph checks passed256 cases /97,284 assertions,
CTest20/20 in8.23s and strict compilation. Targeted ASan/UBSan passed4 cases /328 assertions with
DefinitionRegistryRecords, DefinitionRegistryCodec, DefinitionRegistrySnapshot and their wire/native
tests instrumented; other linked objects uninstrumented, leak detection disabled, no reports.

The shared receiving pipeline passed260 SLCU cases /97,459 assertions, CTest20/20 in8.90s,
strict compilation and diff checks. New coverage destroys the producer before reading and the
image/temporary reader before elaborating two units, checks a preserved deferred array type and
a module parameter resolved from a restored package, and repeats with reversed record order.
Retained-tree tests cover shared arena/library lifetime, sparse tree IDs, macros, extra semantic
syntax/string/value records and invalid resolver IDs. Incomplete registration/tree images and
zero byte budgets reject before unit/tree publication.

Targeted ASan/UBSan passed7 cases /202 assertions with SyntaxTreeRestore, SemanticGraphRestore,
CompilationRegistrationSnapshot and their three test files instrumented; other linked compiler
objects uninstrumented, leak detection disabled, no reports. An initial link failed for lack of
/tmp space; the successful rerun followed removal of known completed generated binaries. Negative
fixture additions made afterward passed the Debug suite, not this earlier sanitizer run. These
checks remain in-process component evidence; new-process, instrumentation and full fidelity
acceptance are still outstanding.

CompilationSyntaxState validation passed264 SLCU cases /97,831 assertions, CTest20/20 in8.90s,
strict compilation and diff checks. Native tests cover extern definitions, out-of-block functions
and constraints, reserved indices/used flags, read/written usage, name ownership, foreign scopes,
duplicates and validation before table publication. Wire tests cover every truncation length,
flags/padding/count/byte limits, scoped keys, trusted builtin codes and service cardinality.
The common graph test restores all three tables after producer and image release and compares
repeated in-process captures. It does not claim independent-process determinism or full elaboration
of the intentionally unresolved class-member fixture.

Targeted ASan/UBSan passed4 cases /362 assertions without reports. Compilation.cpp, the new records
and typed codec, both semantic graph orchestrators and both new test files were instrumented;
other linked compiler objects uninstrumented, leak detection disabled, halt-on-error enabled.
-g1 limited temporary debug storage. The existing common package-parameter elaboration test and
reversed record-order test also pass the full Debug suite with the new required service.

Independent-process validation now runs as CTest slcu_process_roundtrip. Ordinary compilation,
two emits, and imports run in separate OS processes. The test removes the original .sv and included
.svh and relocates the image before import; temporary reader/image storage is released before
elaboration. It compares detailed AST including source coordinates and diagnostics. Four fixtures
combine late unknown-module error on/off and pragma warning suppression on/off, and each also
compares warning promotion to errors using the native DiagnosticEngine. Independent emits compare
byte-for-byte. This is a test-only internal driver, not the public CLI or proof of its exit behavior.

The initial test exposed a lost early PreferLocalparam warning (ordinary count1, restored count0).
CompilationDiagnosticState now retains raw groups and counters, and the fixture keeps that warning.
Native tests verify duplicate groups, notes, error counts, foreign root/note scopes, active capture,
frozen destinations and invalid framing/phase/limits. Debug266 cases /98,134 assertions and
CTest21/21 passed in9.18s; strict compilation and diff checks passed.

Targeted ASan/UBSan passed3 native/graph cases /395 assertions and all four subprocess scenarios
without reports. CompilationDiagnosticState, SemanticGraphCapture/Restore, DiagnosticCodec/Records
and relevant test/helper translation units were instrumented; other linked compiler objects were
uninstrumented, leak detection disabled, halt-on-error enabled, -g1. Whole-library sanitizers and
forbidden-entry-point instrumentation remain mandatory: source deletion and equal reports alone
would not detect an implementation that reparsed embedded text.

Native construction observations are being added to the process helper. In test
builds, per-source `SLANG_SLCU_TEST_HOOKS` enables atomic observations of source-file
read attempts, lexing, preprocessing, parser construction, metadata rescanning,
`addSyntaxTree`, `addMembers`, and ordinary unit / definition / variable / parameter
factories. Common symbol restoration and unit registration have separate counters.
The helper positively checks normal parsing and early construction, probes metadata
rescanning independently, requires zero forbidden calls and nonzero restore /
registration observations on import, and samples subsequent elaboration separately.
Export must leave all observations zero; these all-artifact scenarios must also
avoid parsing during later elaboration. The updated full build and runtime checks
are pending; previous test totals above predate these observations.

This instrumentation is not yet a complete Section 21 gate: all concrete factory
coverage, per-unit attribution for mixed inputs / CLI expressions, and defparam /
bind clone-path coverage remain required. A phase-wide counter is sufficient for
these single-source subprocess fixtures, but cannot distinguish saved and new raw
units in a mixed compilation.

The native-observation update passed its four subprocess scenarios and CTest21/21
in9.24s. The SLCU suite remains266 cases /98,134 assertions. The positive restore
observation caught stale object code without the hook after interrupted builds;
recompiling the affected objects resolved it, without relaxing any assertion.
Targeted sanitizer validation for these new observations is still in progress.
Targeted ASan/UBSan for native construction observations passed all four subprocess
fixtures without reports. Instrumented translation units were ConstructionCounters,
SymbolSnapshot, CompilationRegistrationSnapshot and the helper; other linked objects
were uninstrumented. Leak checks were disabled and UBSan halt-on-error enabled.

Enum native snapshots passed2 cases /59 assertions under targeted ASan/UBSan,
then Debug268 SLCU cases /98,193 assertions and CTest21/21 (9.42s). New enum record /
typed codec tests passed4 cases /423 assertions under targeted ASan/UBSan, before
registry/container coverage was added. They verify unresolved caches, relocation
into a separate Compilation, shared-type identity, malformed framing, budgets,
reserved bytes, duplicate values and builtin/external reference distinctions.
ObjectTable now interns EnumDeclaration independently from symbols. A full rebuild
with the new registry entries and container test is in progress; these are component
checks, not source-free enum acceptance or whole-library sanitizer coverage.

Native enum-index integration subsequently passed the independent-process test
(0.89s), including identical elaboration/diagnostics after source deletion and zero
enum declaration/value builder calls during import and later elaboration. The full
SLCU suite passed283 cases /99,091 assertions before the new graph-lifetime case was
registered. Targeted ASan/UBSan for CompilationEnumState and the two enum-index test
files passed4 cases /185 assertions, including root/package scopes, zero-value enums,
released producer/image storage, and missing/incomplete/dangling registry failures.
Other linked library objects were uninstrumented; leak checking was disabled and
UBSan halt-on-error enabled. The registered graph-lifetime case and complete CTest
rerun are still pending. These results do not cover the public CLI or multiunit merge.

The registered graph-lifetime case subsequently passed in the full SLCU suite:
284 cases /99,195 assertions. CTest passed21/21 in10.35s. This includes the enum
index work through kind53; later materialized EnumType work is tracked separately.

EnumType integration through kind54 passed289 SLCU cases /100,001 assertions and
CTest21/21 (9.46s). A subsequent real materialized-enum graph regression exposed
dangling cached ConstantValue pointers after the shared reader was destroyed, as
well as the missing native nominal counters. The shared resolver now moves values
into Compilation's constant pool; kind55 preserves allocation counters and validates
local enum IDs before publication. Targeted ASan/UBSan passed6 cases /206 assertions
for this correction, including AST/diagnostic equality after producer/image release,
retained constant pointers, allocation gaps and malformed ID/counter rejection.
Instrumented units were CompilationTypeState, CompilationTypeSnapshot,
SyntaxTreeRestore, SemanticGraphCapture, SemanticGraphRestore and PrimitiveRecords;
other library objects were uninstrumented. Leak checking was disabled and UBSan
halt-on-error enabled. Full build and suite validation for kind55 are still pending.

Kind55 and the shared constant-lifetime fix subsequently passed294 SLCU cases /
100,166 assertions and CTest21/21 in9.58s. Nominal allocation exhaustion and the new
history-limit checks are later changes and are not included in these suite totals.

Nominal exhaustion and history limits passed a subsequent targeted ASan/UBSan run:
4 cases /146 assertions. Compilation.cpp and AllTypes.cpp were instrumented, so
the checks exercise actual enum, packed/unpacked struct and packed/unpacked union
constructors at exhaustion, alongside repeated getter failures with unchanged
counters. CompilationTypeState, CompilationTypeSnapshot and common graph
capture/restore were also instrumented; remaining library objects were not.
Leak checking was disabled and UBSan halt-on-error enabled. Strict no-exception
source compilation passed; full rebuild and regression suites remain pending.

The nominal limit changes subsequently passed295 SLCU cases /100,194 assertions
and CTest21/21 in10.02s. Array component tests then passed4 cases /1,041 assertions
under targeted ASan/UBSan, instrumenting ArrayTypeSnapshot/Records/Codec and their
tests. The subsequent array integration run passed2 cases /368 assertions, covering
all6 native array families, forward immutable dependencies, cycles, missing targets,
depth budgets and real cached typedef/DPI argument types through the common graph.
It compares AST and diagnostics after producer and image release. Instrumented units
were the three array components, SemanticCapture, SemanticRestore,
SemanticGraphRestore, RestoredSymbolTable, ScopeRecords and PrimitiveRecords; other
linked objects were uninstrumented. Both runs disabled leak checking and enabled
UBSan halt-on-error. The full array integration build and regression suites are pending.

The full array build succeeded, but SLCU had1 failure among300 cases /101,176
assertions and CTest passed20/21. The failing negative test assumed packed vector
types still lacked a codec; its input now uses a standalone scalar outside the
builtin catalogue to preserve the unsupported-kind rejection check. Revalidation
is pending in the vector integration build.

Vector cache targeted ASan/UBSan passed4 cases /408 assertions, instrumenting
CompilationVectorState, CompilationVectorSnapshot, SemanticGraphCapture,
SemanticGraphRestore and PrimitiveRecords plus3 test files. Other linked compiler
objects remained uninstrumented; leaks were disabled, UBSan halted on error.
This includes exact getType pointer identity in a frozen destination after the
producer and image are released, with cache-only discovery roots. Two subsequent
corrupt-image variants (missing target and key/type mismatch) await the full test
run; they are not included in the408-assertion sanitizer result.

The vector integration full build subsequently passed304 SLCU cases /102,008
assertions and all21 CTest entries in9.92s, including missing vector target and
key/type mismatch cases. Field component tests passed2 cases /306 assertions under
ASan/UBSan with only FieldRecords, FieldCodec and their tests instrumented, leaks
disabled and UBSan halt-on-error. Field graph registration and aggregate native
snapshots are subsequent changes and are not covered by that full green baseline.

Aggregate integration passed5 cases /1,102 assertions under targeted ASan/UBSan,
including real cached typedefs for all four struct/union forms and common Field
restoration, source-free AST/diagnostic comparison, native nominal counters and
field-list/scope/index consistency. Instrumented units were StructUnionTypeSnapshot,
Records, Codec and Graph; FieldRecords/Codec; DeclaredTypeRecords; SemanticCapture,
SemanticRestore, SemanticGraphCapture, SemanticGraphRestore; RestoredSymbolTable,
ScopeRecords, EnumGraph and PrimitiveRecords, plus the four relevant test files.
Other compiler objects were uninstrumented; leaks disabled, UBSan halt-on-error.
The initial integration build found a Catch2 assertion-parenthesization error,
which was fixed before this successful run. Full registry67 validation is pending.

The full registry67 build subsequently passed308 SLCU cases /103,012 assertions
and all21 CTest entries in10.87s. This includes the common graph integration of
FieldSymbol and all four struct/union types. It does not cover the later expression
snapshot work, which is not yet registered in the normal build or wire schema.

Subsequent native expression/literal snapshots passed3 cases /89 assertions under
ASan/UBSan; adding string literals extended this to4 cases /113 assertions. Both
runs instrumented ExpressionSnapshot, LiteralSnapshot, native Expression and
LiteralExpressions and their tests; other linked objects were uninstrumented.
Common expression wire validation passed2 cases /9,358 assertions with
ExpressionRecords/SymbolRecords instrumented. Typed expression/Symbol codecs then
passed3 cases /161 assertions with their four record/codec sources instrumented,
including existing SymbolCodec tests after attribute-helper reuse. All runs disabled
leaks and enabled UBSan halt-on-error. These are component checks; concrete
expression record registration and common graph import are still pending.

## Literal payload and native codec integration

Literal payloads and typed codecs preserve integer values, exact double bits,
time scales, four-state unsized bits, null/unbounded expressions and string text
with shared integer storage. The component sanitizer suite passed 3 cases / 1,046
assertions after destroying producer objects, including malformed payloads and
incorrect value targets. Instrumented units were LiteralRecords/Codec/Snapshot,
ExpressionSnapshot/Records/Codec, SymbolRecords/Codec, native LiteralExpressions,
and literal record/snapshot tests; other linked compiler objects were not
instrumented. Leak detection was disabled; UBSan halted on errors.

Registry kinds 68–74 now participate in common receiving identities and semantic
allocation. Strict no-exception/no-RTTI checks passed integration sources and 27
schema generator tests passed. Full graph tests/build are pending; this does not
yet establish complete expression coverage or public checkpoint compatibility.

The first full registry-74 integration build passed 317 SLCU cases / 113,577
assertions and all 21 CTest targets (10.79 seconds). Targeted graph sanitizer
coverage additionally passed 2 cases / 91 assertions with literal/common expression
codecs, RestoredSymbolTable, semantic capture/restore and graph capture/restore,
native LiteralExpressions, and both graph/identity tests instrumented. It checked
materialized integer/real initializers, cached and uncached, after producer and image
release. Remaining linked compiler objects were not instrumented.

A subsequent build adds malformed graph targets and test hooks at all eight native
literal syntax factories plus successful common-expression restoration. Its results
are pending. These counters cover this literal path, not all semantic builders or
per-unit provenance required by the final acceptance matrix.

## Invalid expressions and expression allocation order

Registry 75 adds InvalidExpression with its optional child and cached failure.
The full build passed 321 SLCU cases / 114,297 assertions and all 21 CTest targets
(10.86 seconds). A targeted ASan/UBSan run passed 3 cases / 522 assertions with
InvalidExpressionCodec, ExpressionGraph, ExpressionSnapshot/Records/Codec,
PrimitiveRecords, RestoredSymbolTable, SemanticCapture/Restore/GraphCapture/GraphRestore
and three new tests instrumented. Other linked compiler objects were uninstrumented;
leaks were disabled and UBSan halted on errors.

Real failed initializers retain their InvalidExpression and optional NullLiteral
child after producer, source manager and image destruction; formatted diagnostics
match ordinary compilation. Child-before-parent ordering preserves shared children;
cycles, self-links, missing local targets and object/byte/edge/depth limits reject.
Successful cached values are rejected for InvalidExpression.

The preceding literal-counter iteration passed 318 SLCU cases / 113,774 assertions,
21 CTest targets and 701 targeted sanitizer assertions. Positive controls observe
native literal syntax factories; import and subsequent saved-initializer reuse
observe zero calls. These controls remain limited to the implemented literal path.

## Named value expressions

Registry 76 preserves NamedValueExpression through a required ValueSymbol reference
and an explicit saved expression type. The native restore constructor bypasses
ValueSymbol::getType; its unit test verifies that the receiving DeclaredType remains
unresolved until the normal graph fixup stage. Typed decoding rejects missing or
non-value targets.

Full validation passed 324 SLCU cases / 114,776 assertions and all 21 CTest targets
(11.26 seconds). A corrected producer fixture resolves its deferred enum declaration
before capture; the receiver continues reading restored raw maps. The graph test
passed 356 assertions covering enum/parameter references, cached/uncached states,
producer/source/image release, pointer identity, full AST equality and malformed
references. Positive controls call the existing ValueExpressionBase::fromSymbol;
export, import and saved initializer reuse do not call it.

The repeated targeted sanitizer run passed 3 cases / 478 assertions. It instrumented
ConstructionCounters, SymbolSnapshot, CompilationRegistrationSnapshot,
NamedValueSnapshot/Codec, ExpressionGraph/Snapshot/Records/Codec, PrimitiveRecords,
RestoredSymbolTable, SemanticCapture/Restore/GraphCapture/GraphRestore, native
MiscExpressions and the three named tests. Other library objects were uninstrumented;
leaks were disabled and UBSan halted on errors. The earlier failed run exposed the
producer fixture's premature raw-map access, not an accepted reader fallback.
