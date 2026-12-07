# SLCU implementation progress

## Objective and status

The complete contract in CODEX_SLCU_IMPLEMENTATION.md remains mandatory.
Goal active; no complete emit/import/inspect implementation exists yet.
Current implementation includes wire primitives, the checked container and record
index, generated primitive schemas and file-occurrence snapshot restoration.
No external blocker currently prevents further implementation work.

## Completed work and evidence

- Integer wire payload preserves width, sign, X/Z and rejects malformed data.
- Five integer tests: 4,475 assertions passed in Debug and targeted ASan/UBSan.
- Fresh Clang 22 Debug build completed. Across disjoint CTest runs 17/18 passed.
- Remaining driver_lit_tests failure traced to double quoting of Cyrillic paths
  in slang-lit.py; no tests disabled. See docs/slcu-validation.md.
- Initial audit records non-forcing Scope access and the defparam clone hazard.
- BinaryIO.h integrated into the envelope reader and tested for failed-read cursor preservation.

## Current iteration

Restore file occurrences directly into SourceManager with independent ownership,
exact source bytes and directive metadata. Use build/slcu for validation.
Detailed iteration results below supersede historical test counts.

## Mandatory work still remaining

- Complete checkpoint field/kind inventory and schema coverage registry.
- Controlled RegisteredUnit preparation and non-forcing semantic snapshot.
- Container writer/reader, checksums, indexes, fingerprint build dependencies.
- Source provenance, tokens/trivia/syntax, metadata and diagnostic codecs.
- Semantic restore factories, scopes/types/values and builtin canonicalization.
- External dependencies, providers and multi-unit/mixed import.
- Driver/SourceLoader, CLI, library discovery, depfiles and atomic publication.
- Defparam/bind temporary Compilation restoration without semantic rebuild.
- Full acceptance matrix, instrumentation, negative/lifetime tests and fuzzing.
- Whole-pipeline ASan/UBSan, deterministic independent processes, benchmarks.
- Requirement-by-requirement final audit. Never infer completion from this log.

## Next step

Complete source graph records, macro provenance and location remapping, then
generated token/trivia/syntax restoration and direct early-semantic hooks.

## Iteration: container envelope and SHA-256

Changed: CompiledUnitContainer.h/.cpp, BinaryIO.h, ContainerTests.cpp,
source/test CMake targets, external/picosha2.h, REUSE.toml and format docs.
Pinned PicoSHA2 at 161cb3fc4170fa7a3eca9e582cebd27cc4d1fe29 with full MIT license.
Implemented header/directory limits and bounds, mandatory section presence,
flags/counts, overlap and zero-padding checks, digest with bytes 72..103 zeroed.
Returned descriptors own their state. Envelope success deliberately does NOT
mean record schemas, references, compatibility or semantic unit validity passed.
Tests use independent 944-byte envelope/hash fixture, known SHA-256 vectors,
every truncated prefix, structural mutations with recalculated digest and cursor
failure-position checks. Fresh default build passed. Debug [slcu]: 10 cases,
5,468 assertions passed. Strict Clang warning syntax check passed.
Targeted ASan/UBSan passed all 10 cases / 5,468 assertions
(build/slcu/slcu-sanitized; detect_leaks=0). Integer, container and SVInt
translation units were instrumented; remaining utilities/Catch2 were not.

Next: typed-record/index validation backed by a single kind/field schema,
canonical container writing, compatibility manifest, followed by generated
syntax/source codecs and controlled semantic snapshot/restore integration.
All semantic/CLI acceptance requirements remain open. Goal remains active.


## Iteration: canonical envelope writer

Previous goal turn classified as progress (container validation and tested SHA).
Current authoritative changes: SectionInput and writeContainerEnvelope API,
canonical sorted section assembly, zero padding, checked aggregate sizing,
digest computation and shared envelope validation. Magic bytes now have one
implementation definition shared by reader/writer. Added writer tests against
the independent complete-byte fixture, reversed section order, optional short
payloads, byte caps, record-count overflow, missing/duplicate/unknown-required
sections and nonzero padding.
Debug tests passed: 12 cases / 5,486 assertions. Strict compiler checking found
and corrected an implicit int-to-uint8 conversion in magic-byte emission; final
strict syntax check passes. Final default rebuild passed; the full main CTest
unittests entry passed. Targeted ASan/UBSan passed 12 cases / 5,486 assertions
with detect_leaks=0 (same instrumentation boundary as the previous iteration).
Next required implementation: schema-driven typed-record parsing and OBJECT_INDEX
bijection checks, then compiled-unit payload codecs and semantic restore hooks.
Container envelope writing is not complete SLCU emission; the full goal is active.

## Iteration: typed-record tables and OBJECT_INDEX

Previous turn was progress (canonical envelope writer and passing checks).
Added internal RecordReader.h/.cpp and build integration. The decoder uses
trusted schema entries to constrain kind/section/domain/cardinality/payload,
checks exact framing/version/flags/padding, rejects unknown record kinds and
validates a sorted bijection between actual addressable records and index entries.
Descriptors own offsets, not input views. Allocation is bounded before reserve.
The internal schema interface is not the completed production kind/field registry.
Added independently laid out string-record/index fixture and deep mutations with
regenerated digest. Initial tests: 13 cases / 5,539 assertions passed. Final duplicate-ID, distinct-ID and missing-index scenarios also passed:
13 cases / 5,547 assertions in Debug and targeted ASan/UBSan (detect_leaks=0).
Default rebuild and full main CTest unittests entry passed. Strict warning syntax check passed for RecordReader.cpp.
Next: establish production kind/field registry with primitive/metadata codecs,
then generated syntax/source codecs and RegisteredUnit semantic restoration.
Full semantic/CLI goal remains active; no acceptance completion is claimed.

## Iteration: generated production registry and primitive payloads

Previous turn was progress (record/index validator and verified tests).
Added scripts/slcu-schema.json and slcu_schema_gen.py with build dependencies,
generated kind enum/registry and canonical schema digest. This is a partial
production registry (StringBytes and IntegerValue); full AST field coverage and
compiler compatibility manifest are not yet implemented. Added PrimitiveRecords
string encoding/owning decoding and registry accessor. Refactored integer
validation into an allocation-free API reused by decoding and registry checks.
Tests cover generated production schema with a real record/index fixture,
empty/NUL/non-UTF-8 strings, corrupted payloads and preserved storage lifetime.
Six generator tests cover determinism, fingerprint input changes, invalid kinds,
count references and domain/section mapping, registered as a CTest entry.
Default rebuild and strict syntax checks passed. Debug [slcu]: 14 cases /
5,570 assertions passed. Main CTest unittests and slcu_schema_generator passed.
Targeted ASan/UBSan also passed all 14 cases / 5,570 assertions, detect_leaks=0.
Next: complete metadata and source/syntax record schemas and codecs, compatibility
manifest generation, then controlled RegisteredUnit export/semantic restoration.
Goal remains active; complete emit/import/CLI is still absent.

## Iteration: original source lengths and SourceBlob

Previous turn was progress (generated primitive registry and verified tests).
Audited OS::readFile and assignText sentinel conventions. FileData now tracks
explicit originalLength; getSourceOriginalText exposes exact original bytes.
assignText retains its old final-NUL reuse behavior; disk reads retain their
separate appended sentinel. assignBuffer contract explicitly requires a runtime
sentinel and validates it. Added tests using TempFile, memory text and moved
buffers for empty/CRLF/no-final-newline/real-final-NUL bytes and macro buffers.
Added registered SourceBlob kind 3: length, SHA-256, exact bytes. Added schema
support for fixed-length byte fields and owning blob decode with digest checks.
Generator's six tests passed. A standalone linked SourceManager check verifies
final-NUL input is retained without changing runtime length. Final rebuild passed
(build/slcu/source-length-final-build.log); an initial link used a stale primitive
object while edits continued, corrected by rebuilding the final state. Debug:
17 SLCU cases / 5,710 assertions. Full CTest: 18/19 passed; only the existing
map-keyword-version quoted-path regression fails. Targeted serialization ASan/
UBSan: 15 cases / 5,666 assertions passed, detect_leaks=0. A separate instrumented
SourceManager + SourceBlob smoke also passed. Strict warning checks passed.
Source occurrences/restoration/metadata and early AST remain outstanding.


Next implementation: preserve source occurrence identity, paths, runtime sentinel
policy, include/expansion provenance and mappings; restore independent snapshots
without SourceManager path-cache collisions. Then syntax/metadata codecs and
controlled semantic RegisteredUnit snapshot/restore remain mandatory. No change
to the full goal or its completion criteria.

## Iteration: file-occurrence snapshot restoration

Added internal SourceSnapshotAccess and owning FileSnapshot in
source/serialization/SourceSnapshot.h/.cpp. A narrow friend hook captures and
restores normal SourceManager FileData/FileInfo without opening files or using
path-cache lookups. Imported file storage belongs to SourceManager and is
included in getMemoryUsage. Independent snapshots of the same path coexist with
each other and a raw-source cache entry. Preserved original bytes, runtime
sentinel policy, reported and full paths, directory, kind, sort key, line names
(including written spelling), diagnostic mappings and waiver endpoints. Include
and library references are supplied by the caller after identity remapping.
This is a file-occurrence hook, not yet a complete source graph/wire codec.

Added three focused tests in FileTests.cpp for snapshot lifetime, same-path
versions, line/diagnostic directives, exact sentinel preservation and invalid
state rejection before buffer publication. Standalone FileTests [slcu]: 5 cases,
118 assertions passed. Strict Clang warning syntax check passed. Targeted
SourceManager.cpp / SourceSnapshot.cpp ASan+UBSan harness passed with
ASAN_OPTIONS=detect_leaks=0; linked utility library remains uninstrumented.
Full default rebuild and final suite results will be recorded below.

Fixed existing map-keyword-version.sv RUN-line shell quoting: placeholders are
already shell-escaped by slang-lit, so quote only the wildcard portion instead
of surrounding a substituted argument with another pair of quotes. All original
checks remain enabled. driver_lit_tests now passes in the Cyrillic checkout.

Next: macro expansion provenance and source-graph identity remapping with wire
records, then token/trivia/syntax restoration and direct early-semantic graph
restoration. All remaining mandatory implementation and acceptance requirements
above remain open. No completed SLCU or performance claim is made.

Final verification for this iteration: default rebuild passed
(build/slcu/source-restore-final-build.log); Debug [slcu] passed 20 cases /
5,784 assertions; full CTest passed all 19 entries in 4.31 seconds
(build/slcu/source-restore-ctest.log). All FileTests passed separately: 17 cases /
2,025 assertions. Final SourceSnapshot.cpp strict warning check with
-fno-exceptions -fno-rtti passed, as did clang-format dry-run and git diff --check.
The targeted source-restoration ASan/UBSan harness was rebuilt and rerun after
the final location-limit and line-offset-cache changes and passed. No full
importer sanitizer or performance result exists yet. Goal remains active.

## Iteration: macro expansion restore hooks

Previous turn was progress: file snapshots and a fully passing 19-entry CTest
suite. Added owning ExpansionSnapshot capture and restoration into the existing
SourceManager::ExpansionInfo representation. Preserves original location,
expansion range, macro argument flag and exact name; importedNames now backs
both macro names and diagnostic directive names. Restored expansion targets must
already exist, preventing new cycles. Rejects missing/file-out-of-bounds targets,
reversed same-buffer ranges and exhausted runtime source IDs before publication.
Macro offsets deliberately are not restricted to invocation text length: intrinsic
expansions such as __FILE__ can have longer generated spelling. File include
parents can also refer to valid macro positions, matching the runtime model.

Added actual-preprocessor baseline tests for nested function-like macros, macro
arguments and __FILE__/__LINE__. They remap references into a populated receiving
SourceManager, compare original/expanded/caller locations and names, then destroy
the original tree and manager before reading imported names. This exercises the
restore hooks without parsing on the receiving side; it does not yet test a
binary source-graph reader. Added missing-reference and lifetime negative tests.

Targeted ASan/UBSan instruments FileTests.cpp, SourceManager.cpp and
SourceSnapshot.cpp, linking ordinary parser/utilities/Catch2 and test support.
With detect_leaks=0 it passed 7 SLCU cases / 234 assertions and the complete
FileTests set (19 cases / 2,141 assertions). Three subsequently added checks for
reversed ranges and macro-origin includes will be included in the final Debug
run below. The initial sanitizer command lacked CMake's TEST_DATA_DIR definition
when recompiling test support; using the already configured support objects
fixed that harness build issue. Strict warnings with -fno-exceptions -fno-rtti
passed. Full build and final suite results follow below.

Remaining next: source graph IDs, closure collection, binary source/expansion/
location records and graph validation/remapping; then syntax/token/trivia and
semantic checkpoint restoration. ExpansionSnapshot contains runtime references
for the hooks only: these must never be copied as raw IDs into wire records.
All unimplemented mandatory CLI/AST/dependency/sanitizer/performance requirements
remain open; the full goal is active.

Final macro-hook results: default rebuild passed; Debug [slcu] passed 22 cases /
5,903 assertions; full CTest passed all 19 entries in 4.14 seconds. Logs:
build/slcu/expansion-restore-final-build.log, expansion-final-tests.log and
expansion-final-ctest.log. The sanitizer binary was rebuilt with the final tests:
7 cases / 237 assertions passed (expansion-final-sanitizer.log), including the
reversed-range and macro-origin include checks. Formatting and diff checks pass.
No external blocker; continue with binary source graph integration.

## Iteration: source provenance graph and automatic identity remapping

Previous turn was progress (macro restore hooks and passing tests). Added
SourceGraph.h/.cpp, library build integration and SourceGraphTests.cpp. Capture
uses an iterative dependency walk over the ordered roots and include/macro
provenance closure; unrelated buffers are excluded. It assigns artifact-local
one-based IDs in dependency order, preserving duplicate ordered roots. Runtime
BufferID mappings remain exporter-only state. File and macro records retain
owning snapshots; source-library metadata is copied, with receiving Compilation
library objects supplied as a checked canonical mapping at restoration.

Graph validation checks count/byte/depth budgets, roots, library identities,
nullable references, target categories inherent in source variants, dependency
ordering/cycles, file positions, reversed ranges and macro spelling-offset
representability. Source locations remap through explicit ID/offset pairs,
including absent locations and the distinct NoLocation sentinel. File preparation
was factored from publication: all file metadata and runtime bytes are prepared
before any new SourceManager buffer is published. Graph restore holds the manager
lock while installing the validated graph, reusing existing file/expansion hooks.
Invalid graph or later-file metadata tests verify the receiver remains unchanged.

Tests cover closure exclusion, library ownership, root order and duplicates,
all-source preprocessing provenance, independent same-path snapshots from two
graphs, missing/forward/cyclic references, limits and location remapping. The first
hand-built fixture accidentally selected createExpansionLoc's bool overload with
a C string literal; using the explicit string_view overload corrected the fixture.
Final default rebuild passed; Debug [slcu]: 26 cases / 6,069 assertions. Full CTest:
19/19 passed in 4.11 seconds. Targeted graph ASan/UBSan: 4 cases / 166 assertions
passed, instrumenting SourceGraphTests, SourceGraph, SourceSnapshot and
SourceManager; parser/utilities/Catch2/test support uninstrumented, detect_leaks=0.
Strict warnings with -fno-exceptions -fno-rtti, formatting and diff checks passed.
Logs: build/slcu/source-graph-final-build.log, source-graph-final-tests.log,
source-graph-ctest.log and source-graph-sanitizer-build.log.

This is the graph capture/validation/restoration layer, not a binary source graph
codec and not AST import. Next: connect graph records to the generated schema and
section readers/writers (strings/blobs, occurrences, expansions, locations,
libraries), then token/trivia/syntax and direct semantic checkpoint restoration.
All outstanding full-SLCU acceptance requirements remain mandatory and open.

## Iteration: binary source payloads and registered table assembly

Previous turn was progress (source graph capture/restore and passing checks).
Added SourceRecords.h/.cpp with domain-specific LocalId wrappers, stable wire
codes and explicit codecs for source occurrences, macro expansions, locations,
libraries and ordered roots. Source occurrence mappings preserve written names,
line numbers/levels and diagnostic severity/waiver kind. NoLocation is distinct
from an absent LocationID. Signed library priorities use portable 32-bit bits.
Payload validators allocate no arrays; decoders enforce exact framing, required
IDs, reserved/boolean/enum codes and counts bounded by both bytes and item budgets.
Cross-record existence checks are intentionally left to graph decoding.

Extended slcu-schema.json with kinds 4–8 and fixed directive structures; generator
validates structure layouts, array counts and compact reference domains, and
incorporates all fields into its digest. Registry contains eight kinds, still
without UnitMetadata/UnitState/AST coverage. Twelve generator tests now pass.
Added RecordWriter.h/.cpp: registered records become canonical section tables,
24-byte typed headers and a complete index, using existing envelope assembly and
reader validation. Bytes are returned only after schema/cardinality/index checks.
This writer is not an exporter and does not make partial source records into a
valid compilation unit. All previous correct changes are retained.

Tests use independent byte fixtures for each new layout, all truncated prefixes,
reserved/enum/reference mutations, signed limits, cumulative allocation counts,
array order/lifetime, canonical record output and exact byte/count limits.
Final default rebuild passed; Debug [slcu]: 30 cases / 6,440 assertions.
Full CTest: 19/19 passed in 4.10 seconds. Targeted ASan/UBSan: 4 cases / 371
assertions passed, instrumenting SourceRecordTests, SourceRecords, RecordWriter,
PrimitiveRecords, RecordReader and CompiledUnitContainer. Remaining numeric,
utility/Catch2 code is uninstrumented; detect_leaks=0. Strict warning checks with
-fno-exceptions -fno-rtti, clang-format checks and git diff --check passed.
Logs: build/slcu/source-record-final-build.log, source-record-final-tests.log,
source-record-ctest.log and source-record-sanitizer-tests.log.

Next: bridge SourceGraph to these records, including strings/blobs/location
interning and a checked index-driven graph decoder; verify complete byte-image
source restoration after discarding input bytes. Then continue token/trivia/
syntax and direct semantic RegisteredUnit restoration, CLI and all other mandatory
acceptance work. No full .slcu/AST import or performance claim is made. Goal active.

## Iteration: complete binary source-component round trip

Previous turn was progress (source payload codecs and registered table writer).
Added SourceGraphCodec.h/.cpp and SourceGraphReader.cpp. Encoding interns strings,
exact source blobs and locations, emits typed source/library/root records, and
returns LocationIDs for later syntax/semantic fixups. Equal byte blobs are shared
without merging source occurrences or their sentinel policies. Decoding validates
the container/records, resolves typed string/blob/library/location references,
checks resource limits before expanding referenced bytes, topologically normalizes
arbitrary wire SourceIDs, validates file metadata and offsets, and returns an
owning graph plus wire-to-local maps. No source paths are opened during this path.

Shared source-location bounds now come from validateSourceGraph; restore and
codec use the same bounds. File metadata validation reuses the existing prepared
file validation hook before graph publication. During audit, corrected the wire
UINT64_MAX SourceID / NoLocation ambiguity: the reader keeps the explicit
noLocation tag until after normalization. UINT64_MAX is a valid ordinary wire ID.
Tests cover that identity, sparse/forward IDs, dangling references, cycles,
missing roots, invalid sentinel/line/offset metadata and count/depth/byte limits.

SourceGraphCodecTests includes complete graph -> records -> bytes -> graph ->
SourceManager round trips. It destroys input byte and snapshot storage before
observing imported data, covers shared blobs with distinct real-NUL/runtime-
sentinel policies, library and directive ownership, repeated roots, and repeated
encoding byte equality. A real preprocessor baseline adds nested macros, token
pasting, stringification, __FILE__, __LINE__ and a Unicode filename. The receiving
side uses source restore hooks, never parsing. These are source-component tests,
not AST import or independent-process full-SLCU acceptance tests.

Final default rebuild passed; Debug [slcu]: 34 cases / 6,641 assertions.
Full CTest: 19/19 passed in 4.13 seconds. Targeted source-image ASan/UBSan:
4 cases / 201 assertions passed, instrumenting codec/graph/restore/SourceManager,
source records, record writer/reader, primitive records and envelope plus tests.
Parser/numeric/remaining utility/Catch2 code is uninstrumented; detect_leaks=0.
Strict warnings with -fno-exceptions -fno-rtti, formatting and diff checks passed.
Logs: build/slcu/source-image-final-build.log, source-image-final-tests.log,
source-image-ctest.log and source-image-sanitizer-tests.log.

Next: token/trivia value codecs and generated syntax graph traversal/restoration,
including metadata and source LocationID fixups. Continue to direct early AST
RegisteredUnit snapshot/restore; do not substitute SyntaxTree + addSyntaxTree.
Unit metadata/state, compiler compatibility, dependencies, CLI, whole-pipeline
instrumentation/sanitizers/fuzzing and benchmarks remain mandatory unfinished work.
No external blocker; full goal remains active.

## Iteration: native token and trivia restoration

Added TokenSnapshot.h/.cpp and focused TokenSnapshotTests.cpp. The narrow friend
TokenSnapshotAccess captures owning token values and restores them through native
Token constructors using decoded SVInt, double, string, logic and enum values.
It preserves missing/absent state and numeric flags without invoking the lexer.
The public Token layout is unchanged; implementation stays in serialization, not
in parsing/Token.cpp. IncludeFileName's unused extra storage is not read: normal
preprocessing leaves it uninitialized, and its semantic text is rawText.

Trivia restoration copies raw text and explicit locations into the receiving
allocator. Skipped-token arrays are copied and syntax edges bind directly to
caller-resolved nodes. Payload/type/flag/size checks run before arena allocation.
Tests cover all 352 missing-token kinds, default absence, embedded NUL strings,
130-bit four-state integers, all time units and logic bits, exact double bits,
invalid snapshots and explicit trivia edges. The lexer baseline now destroys the
producer SourceManager and allocator before comparing restored token/trivia text,
including EOF comments. No wire token/trivia graph has been implemented yet.

Default rebuild passed. Debug [slcu]: 39 cases / 10,082 assertions. Full CTest:
19/19 passed in 4.20 seconds. Targeted ASan/UBSan: 5 cases / 3,441 assertions,
instrumenting TokenSnapshotTests, TokenSnapshot and Token.cpp; the linked lexer,
numeric, other library and Catch2 objects remain uninstrumented, detect_leaks=0.
Strict warnings with -fno-exceptions -fno-rtti passed for the restore module.
clang-format-21 checks and git diff --check passed. Logs:
build/slcu/token-restore-final-build.log, token-restore-final-tests.log,
token-restore-ctest.log and token-restore-sanitizer-tests.log in that directory.

Next: explicit schema enum mappings and token/trivia wire records, followed by
generated syntax graph restoration and parser/preprocessor metadata. Source and
token helpers are components only: direct RegisteredUnit AST snapshot/restore,
compiler compatibility, dependencies, CLI, merged/mixed compilation, independent
process equivalence, full instrumentation/sanitizers/fuzzing and performance
measurements remain mandatory. No objective blocker; goal remains active.

## Iteration: enum registry and token/trivia binary payloads

Previous goal turn made progress: native token/trivia restore hooks and their
lifetime tests passed. This iteration adds explicit committed enum wire codes
to scripts/slcu-schema.json: TokenKind (352), TriviaKind (9), KnownSystemName
(287), SyntaxKind (533), LiteralBase (4), TimeUnit (6). Build-time generation
emits checked bidirectional mappings in SlcuWireEnums.h; it does not infer codes
from runtime ordinals. Invalid/duplicate codes and malformed declarations fail
schema generation. Enum changes affect the schema digest. Runtime tests require
every enum value to have a unique reversible mapping; 17 generator tests pass.

Added TokenRecords.h/.cpp and registered Token/Trivia kinds 9/10 in sections 15/16.
Token records retain explicit flags, spelling/value/location references, double
bits, logic values, semantic enum codes and ordered TriviaIDs. Trivia records
distinguish raw text/explicit location, syntax references and skipped TokenIDs.
Validators enforce kind-dependent active fields, reserved values and exact
framing without allocating arrays. Decoders bound arrays by bytes and caller
budget. Shared ID/bool/count helpers moved from SourceRecords.cpp into RecordIO.h
and remain used by the source codecs. Registry now has ten record kinds.

Added independent byte fixtures, every-prefix truncation checks, inactive field
and invalid enum mutations, bounded ordered-reference tests and round trips for
every token/trivia kind. Updated the registry-size assertion to ten while keeping
all prior checks. Default rebuild passed; Debug [slcu]: 43 cases / 16,880 assertions.
Full CTest: 19/19 passed in 4.32 seconds. Targeted ASan/UBSan: 8 cases / 7,169
assertions, instrumenting TokenRecordTests, WireEnumTests, SourceRecordTests,
TokenRecords and SourceRecords. Linked envelope, registry, writer, numeric and
remaining library/Catch2 code were not instrumented; detect_leaks=0. Strict
warnings with -fno-exceptions -fno-rtti passed for both payload modules.
clang-format-21 and git diff --check passed. Logs under build/slcu:
token-records-final-build.log, token-records-tests.log, token-records-ctest.log,
token-records-sanitizer-build.log and token-records-sanitizer-tests.log.

Next: connect TokenSnapshot restoration to typed records, resolve string/value/
location references and retain shared token/trivia identities while generating
complete syntax-field traversal and restoration. Full graph validation is not
provided by these payload codecs. Syntax metadata, direct RegisteredUnit AST
snapshot/restore, compatibility manifest, dependencies, CLI, merged/mixed and
independent-process equivalence, full sanitizer/fuzz matrix and benchmarks remain
unfinished mandatory work. No objective blocker; full goal remains active.

## Iteration: native value / record conversion and trivia alignment fix

Previous goal turn made progress: enum registry and token/trivia payload codecs.
Added TokenValueCodec.h/.cpp with typed interning/resolution callbacks. Native
snapshots translate to/from explicit wire fields without lexing: raw/decoded
strings, integer references, double bits, X/Z, signed bases, time units and enums.
Decoding owns copied text under a cumulative budget; integer resolvers must apply
width/allocation limits. Trivia conversion retains text/location flags and syntax
or skipped-token references. These callbacks are not retained; graph fixups remain
pending. Native snapshot and wire field validation are shared with the existing
restore hooks and byte readers, avoiding duplicate validation rules.

TokenValueCodecTests cover all missing kinds, literal variants, all system names,
destroyed producer/record/snapshot storage, bad references/spelling and text budgets.
Before the alignment fix below, default build and Debug [slcu] passed: 47 cases /
28,828 assertions; full CTest 19/19 in 4.43 seconds. Strict warnings with
-fno-exceptions -fno-rtti and formatting/diff checks passed at that point.

Targeted UBSan then found an existing native alignment bug: Trivia::FullLocation
was under pack(4), despite containing std::string_view (alignment 8 here). Copying
ten bytes before withLocation reproduced misaligned access at Token.cpp:231.
Moved the separately allocated FullLocation outside the packing region, retaining
the compact Trivia union packing. Added native LexerTests case "Explicit trivia
locations preserve natural alignment", covering withLocation and clone after a
skewed arena allocation. No test suppression or sanitizer workaround was applied.

After the fix, targeted ASan/UBSan passed 9 cases / 15,389 assertions. Instrumented
TokenValueCodecTests, TokenSnapshotTests, TokenValueCodec, TokenSnapshot,
TokenRecords and Token.cpp; integer codec / other library / Catch2 objects remain
uninstrumented, detect_leaks=0. Logs: build/slcu/token-value-sanitizer-build.log
and token-value-sanitizer-tests.log.

Full rebuild after the common Token.h change remains running, verified live via
exec session 38756, with AST expression compilation reached. Log:
build/slcu/token-value-final-build.log. NEXT: poll this same session, then run
Debug [slcu] and full CTest including the native alignment regression and record
post-fix results. The existing token-value-tests.log / token-value-ctest.log still
contain pre-alignment-fix results; they are not final post-fix evidence.

Next implementation: generate syntax field traversal/restoration from the existing
syntax generator, then combine token/trivia identities and typed reference
resolution. Inspection of syntax_gen.loadalltypes found 436 type descriptions,
532 kind mappings, only Unknown without a concrete mapping, and 300 inherited
types. Preserve inherited fields and list boundaries rather than relying on
flattened getChild traversal. Direct RegisteredUnit AST, metadata, compatibility,
CLI, merged/mixed imports, independent-process equivalence, full sanitizer/fuzz
matrix and benchmarks remain mandatory unfinished work. No blocker; goal active.

## Iteration: generated native syntax field capture and reconstruction

Previous goal turn made progress and left a verified full rebuild running. Polled
the same session 38756 until successful completion; no restart. Post-alignment-fix
Debug [slcu] passed 47 cases / 28,828 assertions and CTest 19/19 in 4.37 seconds,
including the new native alignment regression. Logs: token-value-postfix-tests.log
and token-value-postfix-ctest.log under build/slcu. The prior pending build is now
resolved; no build process from that iteration remains necessary to poll.

Added scripts/slcu_syntax_gen.py and SyntaxSnapshot.h/.cpp. The generator reuses
the existing syntax type model, walks complete inheritance chains and checks
field order against the native constructor argument list. Generated capture and
restore cover all 532 concrete SyntaxKinds, explicitly rejecting Unknown. Capture
retains named field boundaries, optional fields, token/syntax/separated lists,
separator order, parent and containsEnum. Restore preflights field cardinality,
token/node category and concrete node type before allocating lists and invoking
native constructors. Constructors update child parents; existing markContainsEnum
restores the flag. No parser or semantic builder is invoked on this restore path.

New runtime tests reconstruct syntax for packages/classes/interfaces/modules,
enum types, attributes, parameters, ports, functions, statements and assertions;
compare every captured field and parent identity; cover recovery and directive
nodes; and reject malformed fields before parent mutation. Source token storage
stays alive in these tests: they establish native syntax reconstruction, not
complete owning graph import. Two Python tests verify registered-kind coverage
and inherited/list field capture. Generated output is a CMake dependency and
library implementation, not a separate executable tool path.

Default build passed. Debug [slcu]: 50 cases / 32,340 assertions. Full CTest:
20/20 passed in 4.52 seconds (new syntax generator test included). Targeted
ASan/UBSan: 3 cases / 3,512 assertions passed, instrumenting SyntaxSnapshotTests
and SyntaxSnapshot (including generated native constructors); linked parser,
token/source/other library and Catch2 code were not instrumented, detect_leaks=0.
Strict warnings with -fno-exceptions -fno-rtti, formatting and git diff --check
passed. Logs: build/slcu/syntax-snapshot-build.log, syntax-snapshot-tests.log,
syntax-snapshot-ctest.log, syntax-snapshot-strict.log,
syntax-snapshot-sanitizer-build.log and syntax-snapshot-sanitizer-tests.log.

Next: wire syntax field records and complete graph assembly using these native
hooks, with shared token/trivia/syntax identities, typed references, parent and
containsEnum validation, limits, and source-location fixups. Capture has borrowed
edges; no pointer is a wire ID. Metadata installation, direct RegisteredUnit AST
snapshot/restore, compiler compatibility, dependencies, CLI, merged/mixed and
independent-process equivalence, full sanitizer/fuzz matrix and benchmarks remain
mandatory unfinished work. No objective blocker; full goal stays active.

## Iteration: syntax records and checked native reference resolution

Previous goal turn made progress: generated native syntax restoration and tests.
Added SyntaxRecords.h/.cpp and registered SyntaxNode kind 11 in section 6 / Syntax
domain. Payloads contain explicit kind/flag/parent metadata, per-field lengths and
typed element references, preserving optional fields, list boundaries and
separators. The validator uses two bounded cursors without temporary arrays;
the decoder budgets field and element counts. Registry now has eleven kinds.

Extended slcu_syntax_gen.py to generate named field descriptors, cardinality/
reference categories and native child-type predicates from the same inherited
field model. A separate syntax layout SHA-256 digest includes field names, order,
categories and declared types; a test confirms field changes alter the digest
without changing kinds. This still needs incorporation into the full compatibility
manifest. Three syntax generator tests and seventeen record generator tests pass.

Added SyntaxValueCodec.h/.cpp. Export converts borrowed field edges through typed
ID interners; restore resolves token/node references, checks concrete child types,
then invokes the existing generated native constructor path. The node's own parent
is retained as a wire reference for later graph fixup. SyntaxSnapshotTests now go
through encode -> binary payload -> decode -> native reconstruction; source token
storage still stays alive, so this is not yet a full owning graph / process import.

Tests cover all 532 concrete syntax kinds with four list-size patterns, independent
byte fixtures, truncated payloads, malformed counts/flags/padding/domains, budgets,
wrong concrete child types, missing references and field-name mismatch. During
audit changed the element domain field to u32 (plus four reserved bytes), matching
RecordDomain's width, to prevent invalid code 259 truncating into Token code 3.
Added a regression for that case; no existing test was disabled.

Default rebuild passed. Debug [slcu]: 54 cases / 43,805 assertions. Full CTest:
20/20 passed in 4.80 seconds. Targeted ASan/UBSan: 7 cases / 14,977 assertions,
instrumenting SyntaxRecordTests, SyntaxSnapshotTests, SyntaxRecords,
SyntaxValueCodec and SyntaxSnapshot (generated code included). Linked parser,
token/source/other library and Catch2 objects remain uninstrumented; detect_leaks=0.
Strict warnings with -fno-exceptions -fno-rtti, formatting and git diff --check
passed. Logs under build/slcu: syntax-records-final-build.log,
syntax-records-tests.log, syntax-records-ctest.log, syntax-records-strict.log,
syntax-records-sanitizer-build.log and syntax-records-sanitizer-tests.log.

Next: combine source, syntax, token and trivia records into a fully owning graph
with stable identities, typed index lookup, cycle/parent/containsEnum validation,
global budgets and source extent checks. Reuse existing codecs and source graph
interning rather than building competing formats. Token identity must include
missing/numeric flags in addition to native Token equality; that equality alone
omits these flags. Parser/preprocessor metadata, direct RegisteredUnit AST,
compatibility/dependencies, CLI, merged/mixed and independent-process equivalence,
full sanitizer/fuzz matrix and benchmarks remain mandatory unfinished work.
No objective blocker; full goal remains active.

## Iteration: owning source/syntax/token/trivia graph

Previous goal turn made progress: syntax record codecs and typed native resolution.
Added SyntaxGraph.h/.cpp and SyntaxGraphCapture.cpp. Capture iteratively assigns
one-based syntax/token/trivia IDs, owns strings and integer values, and normalizes
all locations using the existing source closure. Syntax pointer identity and shared
token info are retained; token keys include missing and numeric flags omitted by
native Token equality. Trivia occurrences keep their syntax/skipped-token edges.
Additional location buffers are captured without altering the original ordered
source-root list. SourceLocation::NoLocation is explicitly excluded from buffer
discovery (its native BufferID reports valid, but it is a sentinel).

Validation checks payload shapes, typed reference existence, concrete syntax child
types, reciprocal parent links, enum-flag propagation, root validity, location/file
text extents, native count bounds, and accounted storage/value expansion. An
iterative dependency walk checks every record, rejects cross-domain cycles and
depth excess, and returns a restoration order. Sources retain their separate
component limits. Exact implicit-trivia / macro-spelling provenance and complete
whole-image limits still require further integration; do not claim those gates.

Native restore validates before publishing source buffers, restores sources through
the existing source hooks, then creates tokens/trivia/nodes in one owned receiving
allocator. Dependencies precede users and saved parent links are installed last.
Caller-owned SourceManager and canonical libraries must outlive the restored graph.
No lexer, parser, ParserMetadata::fromSyntax or Compilation::addSyntaxTree runs in
this restore path. This is a normalized owning component graph, not yet a full
byte-image reader or a ready SyntaxTree/semantic RegisteredUnit importer.

Tests destroy original SyntaxTree/SourceManager and normalized graph storage before
using restored nodes. Coverage includes token pasting/stringification, __FILE__,
__LINE__, Unicode filename, comments, enum flags, 130-bit X/Z values, repeated roots,
shared tokens, parser recovery and missing tokens. Invalid parents, references,
source locations/extents, token/trivia cycles and resource limits are rejected
without publishing receiving buffers. Four graph tests were added.

Default rebuild passed. Debug [slcu]: 58 cases / 43,852 assertions. Full CTest:
20/20 passed in 4.47 seconds. Targeted ASan/UBSan: 4 cases / 47 assertions passed,
instrumenting SyntaxGraphTests, graph capture/validation/restore, syntax/token value
and record codecs, generated syntax restoration, TokenSnapshot, SourceGraph,
SourceSnapshot, SourceManager and Token.cpp. Linked parser, integer codec / numeric
and other utility/Catch2 code remained uninstrumented; detect_leaks=0. Strict
warnings with -fno-exceptions -fno-rtti, formatting and git diff --check passed.
Logs under build/slcu: syntax-graph-build.log, syntax-graph-tests.log,
syntax-graph-ctest.log, syntax-graph-strict.log, syntax-graph-sanitizer-build.log
and syntax-graph-sanitizer-tests.log.

Next: assemble this graph into registered records with common string/location ID
mapping and decode arbitrary wire IDs back into normalized graph references.
Integrate parser/preprocessor metadata and the ready SyntaxTree ownership path;
metadata references must be collected through the same identity maps, not matched
by text. Direct early AST RegisteredUnit, compiler compatibility/dependencies, CLI,
merged/mixed and independent-process equivalence, full sanitizer/fuzz gates and
benchmarks remain mandatory unfinished work. No blocker; full goal active.

## Iteration: shared binary syntax image and metadata capture identities

Added SyntaxGraphCodec.h/.cpp and SyntaxGraphReader.cpp. SourceGraphReader now
accepts RecordTableView, which validates the production registry, envelope,
checksum and record index once and supplies typed binary-search lookup and
payload slices. The view borrows immutable bytes; decoded graphs own all values.
The existing custom-schema record-table API remains supported. Source decoding
also returns library-ID normalization for later enclosing metadata fixups.

Syntax encoding shares the existing source string/location tables and writes
integer, syntax, token and trivia records through RecordWriter. Decoding remaps
arbitrary wire IDs through domain-specific maps, including forward references and
UINT64_MAX, before full component graph validation. Returned root IDs must be
persisted by real enclosing tree/unit metadata. These partial-schema images are
not complete .slcu artifacts; no substitute root service record was introduced.

Capture now accepts extra metadata nodes/tokens through its existing identity
maps and returns exporter-only syntax/source maps plus ordered extra token IDs.
Additional nodes do not become roots. This supports metadata-only macro nodes,
EOF and shared references without matching text or repeating parsing. The legacy
capture API delegates to this implementation. Tests cover detached nodes, parent
links, shared/absent tokens, extra source closure, null references and edge limits.

Three image tests cover producer/image/normalized-storage destruction, exact
byte-identical re-encoding, sparse/max IDs, bad root/string references, checksum
corruption and resource limits. A fourth new test covers metadata capture.
Default rebuild passed. Final Debug [slcu]: 62 cases / 43,924 assertions. Final
full CTest: 20/20 passed in 4.55 seconds. Earlier image-only CTest also passed
20/20 in 4.52 seconds before the metadata capture extension.

Targeted image ASan/UBSan: 7 cases / 260 assertions. Instrumented image/source
codecs, record reader/writer, primitive records and envelope plus the two codec
test files. Native graph capture/validation/restore, source restoration, parser,
numeric and other linked library/Catch2 code were not instrumented in that run.
Additional capture ASan/UBSan: 5 cases / 60 assertions, instrumenting graph capture
and SyntaxGraphTests only; remaining linked code uninstrumented. Both runs used
detect_leaks=0. Strict -Wall -Wextra -Wconversion -Werror -fno-exceptions -fno-rtti
checks passed for changed reader/view/codecs and capture. Formatting and diff
checks passed. Logs: build/slcu/syntax-image-{build,tests,ctest,strict,
sanitizer-build,sanitizer-tests}.log and metadata-capture equivalents.

Next: implement parser/preprocessor metadata records using shared graph IDs;
persist roots and tree/library associations, restore metadata directly and add
ready-state SyntaxTree ownership. Inspect all metadata consumers before choosing
validation categories; do not invoke ParserMetadata::fromSyntax. Restore the
semantic RegisteredUnit directly after that, including deferred scopes, symbols,
types, compiler compatibility/dependencies and cloned compilations. CLI emit,
import, inspect, merging/mixed compilation, fresh-process no-source equivalence,
full sanitizers/fuzzing and performance measurements remain mandatory unfinished
requirements. No objective blocker. The full goal remains active.

## Iteration: direct parser and preprocessor metadata payloads

Previous goal turn made progress: common binary syntax image and shared metadata
capture identities. Added ParserMetadataCodec.h/.cpp and
PreprocessorMetadataCodec.h/.cpp, registered in the existing library target, and
two focused integration tests alongside the serialization tests.

Parser payloads retain nodeMeta state, ordered declarations/dependencies/enums,
EOF and defparam/bind flags. Capture uses shared syntax/token callbacks. Restore
assigns the saved fields directly and does not invoke ParserMetadata::fromSyntax.
Validators accept concrete kinds supported by metadata consumers before any typed
cast; enum codes, time scale units/magnitudes, missing references and item budgets
are checked. Native TimeScale is a logical value here, not a byte layout.

Preprocessor payloads retain active macros, includes, historical macro definitions,
and ordered source occurrences. Include paths own strings; restore copies them
into the receiving arena. Include buffers are remapped via canonical restored
file buffers, including library association. Failed/skipped includes retain absent
buffers; ordered source IDs cannot be absent or macro expansions. Historical
macro usages and undef references retain their shared old definition identity.
Validation bounds item counts/path bytes before allocation and checks target kinds.
Callbacks must provide stable graph lookups throughout validation/restoration.

Tests build real parser/preprocessor baselines, destroy producer storage and use
restored metadata with the existing declared/referenced-symbol consumers. They
cover timescale/default-nettype/unconnected-drive/celldefine/resetall, classes,
imports/dependencies, enum, bind/defparam, EOF, repeated include occurrences, missing
include, macro usage/undef/redefinition, ownership after payload destruction,
malformed references/kinds and limits. Debug [slcu]: 64 cases / 43,992 assertions.
Full CTest: 20/20 passed in 4.79 seconds. Strict warnings with -fno-exceptions
-fno-rtti and formatting/diff checks passed. Targeted ASan/UBSan passed 2 cases / 68 assertions: both metadata codecs and
their tests plus Test.cpp/main.cpp were instrumented. Linked syntax/source graph,
parser, numeric and other library/Catch2 code remained uninstrumented;
detect_leaks=0. The first manual sanitizer link lacked Test.cpp globals; linking
the existing unit-test main fixed the harness without changing production code. Logs under build/slcu: parser-metadata-build.log,
preprocessor-metadata-build.log, tree-metadata-tests.log, tree-metadata-ctest.log,
tree-metadata-strict.log and tree-metadata-sanitizer-{build,tests}.log.

Remaining next work: these are owning logical metadata payloads, not registered
binary metadata records. Add explicit binary fields (including TimeScale), persist
root/tree/library associations in real enclosing metadata, and import the saved
structures via ready SyntaxTree arena ownership. Preserve diagnostics/options and
validate all metadata before publishing receiving buffers. The private SyntaxTree
constructor currently calls markEnums; avoid re-deriving already validated flags.
Direct semantic AST/RegisteredUnit, scopes/types/deferred states, compatibility,
dependencies, CLI, merged/mixed and fresh-process equivalence, full sanitizer/fuzz
matrix and performance gates all remain mandatory unfinished work. No objective
blocker; goal active.

## Iteration: binary parser/preprocessor metadata payloads

Previous turn made progress: owning logical metadata capture and direct restoration.
Added MetadataRecords.h/.cpp with explicit little-endian nested codecs. Parser
metadata persists flags, EOF, node state with explicit wire TokenKind/TimeUnit
codes and magnitude values, and ordered declaration/reference/enum IDs. Absent
time scales require zero inactive fields. Preprocessor metadata persists active
macro IDs, includes with shared StringID paths and nullable file occurrence IDs,
historical macro refs and ordered source IDs. Unknown flags/codes, malformed
booleans, reserved bytes, required zero IDs, overflowed counts, truncation and
trailing bytes are rejected. No raw native TimeScale/object layouts are written.

Allocation-free structural readers validate complete payloads and item budgets
before array construction. Include strings resolve through the shared table and
are copied under a cumulative text budget. Existing graph validators still check
reference existence and concrete target categories before native restoration;
full-unit aggregate allocation accounting remains pending. Nested schemas and
fixed entry layouts were added to slcu-schema.json; generator validation now
checks payload schemas and includes them in the digest. These are nested payloads,
not invented standalone metadata record kinds or a complete compiled-unit image.

Two new record tests exercise fixed byte positions, all truncated prefixes,
maximum/sparse IDs, repeated IDs, embedded NUL include paths, absent includes,
invalid codes/inactive values and item/text limits. Both prior metadata integration
tests now perform binary encode/decode before restoring native structures and
discard producer bytes/string tables. Three generator tests cover payload digest
sensitivity and invalid counts/domains.

Rebuild passed. Debug [slcu]: 66 cases / 44,316 assertions. Full CTest: 20/20 passed
in 4.56 seconds. Schema generator: 20 tests passed. Targeted ASan/UBSan: 2 cases /
320 assertions, instrumenting MetadataRecords.cpp and MetadataRecordTests only;
linked graph/native metadata/parser/numeric and remaining library/Catch2 code
were uninstrumented, detect_leaks=0. Strict warning flags including -fno-exceptions
-fno-rtti, formatting and git diff --check passed. Logs under build/slcu:
metadata-records-{build,tests,ctest,strict,schema-tests,sanitizer-build,
sanitizer-tests}.log.

Next: enclosing tree/unit metadata records must persist roots, library association
and nested payloads. Add controlled ready SyntaxTree construction with ownership
of the restored arena and imported metadata, diagnostics and options; preserve
validated enum flags instead of recomputing them. Multiple trees sharing restored
syntax need an explicit shared arena lifetime, not repeated allocation or dangling
views. Continue direct semantic RegisteredUnit restoration, scope/type/deferred
state, compiler compatibility/dependencies, CLI emit/import/inspect, merged/mixed
compilation, fresh-process no-source semantic equivalence, full sanitizer/fuzz
matrix and performance gates. All remain mandatory; no objective blocker and
full goal remains active.

## Iteration: ready SyntaxTree construction and shared arena ownership

Previous turn made progress: explicit binary metadata payloads and schema entries.
Added SyntaxTreeSnapshotAccess in source/serialization/SyntaxTreeSnapshot.h/.cpp
and a narrow friend declaration/private constructor in native SyntaxTree. The
ready constructor installs restored root/library/manager, diagnostics, options
and both metadata structures without ParserMetadata::fromSyntax, parsing or
markEnums. The hook rejects null root/arena and a root with a parent; its caller
must validate/remap all graph, metadata, diagnostics and options before invoking it.
The hook preserves isLibraryUnit separately. It is not an untrusted byte reader.

SyntaxTree's existing allocator field is now shared_ptr<BumpAllocator>; ordinary
parser/rewriter construction moves the same native arena into a shared owner and
keeps its previous metadata and markEnums behavior. allocator() still returns a
BumpAllocator reference. Imported trees can retain a common restored graph arena,
including metadata references to objects associated with another tree. Unique
graph arenas transfer to the shared owner without moving objects. Manager and
canonical library lifetimes remain caller-owned. Ordinary trees incur a shared
owner allocation; its performance effect remains to be measured with the final
benchmarks. No competing allocator infrastructure was introduced.

Two factory tests verify supplied metadata/diagnostics/options/library state,
shared node/arena lifetimes, release on last owner, allocation through the unchanged
public accessor and invalid root/arena rejection. Existing parser and preprocessor
binary metadata integration tests now construct ready SyntaxTrees, then release
the intermediate graph, payload and allocator owners before checking tree APIs.

Full header-dependent rebuild and incremental test registration build passed.
Debug [slcu]: 68 cases / 44,351 assertions. Full CTest: 20/20 passed in 4.44 seconds.
Targeted ASan/UBSan: 2 cases / 24 assertions, instrumenting SyntaxTreeSnapshotTests,
SyntaxTreeSnapshot.cpp, SyntaxTree.cpp and BumpAllocator.cpp; linked parser,
metadata/graph/numeric and remaining library/Catch2 code was not instrumented.
detect_leaks=0. Strict warning flags including -fno-exceptions -fno-rtti,
formatting and git diff --check passed. Logs under build/slcu:
syntax-tree-restore-{build,tests-build,tests,ctest,strict,sanitizer-build,
sanitizer-tests}.log.

Next: persist enclosing tree/unit records with root/library association and the
nested parser/preprocessor payloads, and integrate their typed ID remapping with
the existing image reader. Diagnostics and options are accepted by the ready-tree
hook but their codecs are not implemented. Direct semantic RegisteredUnit,
scopes/types/deferred states, compatibility/dependencies, CLI, merged/mixed and
fresh-process no-source semantic equivalence, full sanitizer/fuzz gates and
performance measurements remain mandatory unfinished work. No objective blocker;
full goal remains active.

## Iteration: enclosing tree records and image metadata remapping

Previous turn made progress: ready SyntaxTree factory and shared native arena.
Added TreeMetadataRecords.h/.cpp and SyntaxTreeGraph.h/.cpp. Registered kind 12
SyntaxTreeMetadata (METADATA) and kind 13 PreprocessorMetadata (PREPROCESSOR),
both singleton service records with zero recordId. Section placement follows the
specification; preprocessing metadata was not folded into METADATA. Tree payloads
persist required root SyntaxID, nullable LibraryID, isLibraryUnit and a bounded
nested parser payload. The generic component registry permits omission, while
decodeSyntaxTreeGraph requires both records. These records are not the pending
UnitMetadata compatibility/checkpoint descriptor or UnitState; component images
remain incomplete compiled units until semantic objects and those records exist.

The reader shares RecordTableView, extracts the root from the image and invokes
the existing graph decoder. It remaps every parser/preprocessor syntax/token/source
and library reference through the same domain-specific maps; include StringIDs
resolve through the common owning string table. Concrete metadata kinds and
file-only source references are checked against the normalized graph before native
publication. Both metadata records and graph have resource budgets; a full combined
unit memory/edge budget remains to be integrated.

Two integration tests create real producer trees, record graph and metadata,
destroy producers, read the image without out-of-band root IDs, restore native
objects/metadata and create a ready SyntaxTree. The root is deliberately renamed
to UINT64_MAX, changing normalized order, and saved parent links are remapped.
Tests discard image and normalized graph storage before checking tree APIs,
library flags, declared names and historical macro references. Missing metadata
records, dangling libraries, wrong metadata target kinds, truncation, invalid
booleans/reserved bytes and limits are rejected. The registry count assertion was
updated from 11 to 13 to cover the added service kinds.

Rebuild passed. Debug [slcu]: 70 cases / 44,603 assertions. Full CTest: 20/20 passed
in 4.66 seconds. Targeted ASan/UBSan: 2 cases / 252 assertions. Instrumented tree
image tests, SyntaxTreeGraph, TreeMetadataRecords, MetadataRecords, both native
metadata codecs, SyntaxTreeSnapshot, SyntaxTree.cpp, BumpAllocator.cpp and
SyntaxGraph.cpp. Linked capture, source restoration, source/syntax image codecs,
parser/numeric and remaining library/Catch2 code remained uninstrumented;
detect_leaks=0. Strict warning flags including -fno-exceptions -fno-rtti,
formatting and git diff --check passed. Logs under build/slcu:
tree-image-{build,tests-build,tests,ctest,strict,sanitizer-build,sanitizer-tests}.log.

Next: consolidate the test's capture/record assembly and restore sequence into
library orchestration using existing identity maps and shared strings. Capture
must include metadata-only nodes/tokens, source/library associations and ownership.
Diagnostics/options and complete unit descriptors remain absent, so do not expose
this as a completed .slcu importer. Direct semantic RegisteredUnit restoration,
scopes/types/deferred states, compatibility/dependencies, external identities,
CLI emit/import/inspect, merged/mixed and fresh-process no-source semantic
equivalence, full sanitizer/fuzz gates and performance measurements all remain
mandatory unfinished work. No objective blocker; full goal active.

## Iteration: library tree capture/write/restore orchestration

Previous turn made progress: tree service records and typed image metadata remapping.
Renamed the owning decoded representation to SyntaxTreeGraph and added shared
captureSyntaxTreeGraph, validateSyntaxTreeGraph, encodeSyntaxTreeGraph and
restoreSyntaxTreeGraph APIs. New implementation files are SyntaxTreeGraphCapture.cpp
and SyntaxTreeGraphCodec.cpp; existing reader validation was consolidated.

Capture collects metadata-only syntax nodes, EOF and extra include buffers using
the established graph identity maps. Extra buffer closure preserves the original
ordered preprocessing source list. Library association is captured even for a
synthetic source-free tree; conflicting metadata under the same library name is
rejected. All graph/root/library/source-order and typed metadata validation runs
before native source publication on restore. Native graph, metadata and ready-tree
hooks are reused; diagnostics/options are explicit caller-supplied restored values
and remain outside this component's codecs.

The existing SyntaxGraphCodec string interner now accepts bounded extra strings.
Tree encoding supplies include paths to that interner and writes their returned
StringIDs, rather than introducing a second string table. Existing graph API
calls remain valid through the default empty extra-string argument. The common
reader/writer uses normalized syntax/token/source/library IDs and preserves all
metadata order. Component limits remain separate from full-unit aggregate budgets.

Tree image tests now call the library orchestration instead of manually duplicating
capture and restoration. Added real repeated-include coverage checking shared path
strings but distinct source occurrences, payload/image ownership, prepublication
rejection of inconsistent source order, and a synthetic tree whose library survives
without source occurrences. The existing maximum-wire-root and malformed-record
cases still run through the consolidated path.

Rebuild passed. Debug [slcu]: 72 cases / 44,622 assertions. Full CTest: 20/20 passed
in 4.60 seconds. Targeted ASan/UBSan: 4 cases / 271 assertions, instrumenting tree
image tests, Test.cpp/main.cpp, SyntaxTreeGraph, SyntaxTreeGraphCapture,
SyntaxTreeGraphCodec and SyntaxGraphCodec. Native graph/capture/source restore,
metadata codecs, parser/numeric and remaining linked library/Catch2 code remained
uninstrumented; detect_leaks=0. Strict warning flags including -fno-exceptions
-fno-rtti, formatting and git diff --check passed. Logs under build/slcu:
tree-codec-{build,tests-build,tests,ctest,strict,sanitizer-build,sanitizer-tests}.log.

Next: implement diagnostics and configuration persistence and real unit descriptors;
do not default away these fields when exposing the complete importer. Then build
direct semantic RegisteredUnit serialization/restoration, including scopes/types,
deferred jobs and internal cloned compilations. Compiler compatibility, provider
and external-object identities, dependencies, CLI emit/import/inspect, merged/mixed
compilation, fresh-process no-source semantic equivalence, full sanitizer/fuzz
matrix and performance gates all remain mandatory unfinished work. No objective
blocker; full goal remains active.

## Iteration: owning syntax option snapshots and diagnostic field audit

Previous turn made progress: consolidated tree capture/write/restore. Added
SyntaxOptions.h/.cpp to capture/validate/restore the LexerOptions,
PreprocessorOptions and ParserOptions entries of Bag. Snapshot presence is
preserved independently of default values. Borrowed comment-handler and ignored
preprocessor directive text becomes owning strings; restoration copies view-backed
strings into the receiving arena. Ordered predefines, undefines, include paths
and keyword mappings remain ordered, including repeated patterns. Only unordered
maps/sets are sorted for deterministic snapshots, including empty handler groups.

All declarative fields of the current three syntax option structs are represented.
PreprocessorOptions::bufferChangeCB is outside-checkpoint: a process-local observer
of completed source notifications is neither stored nor replayed. Restored source
provenance and ordered buffer metadata carry completed preprocessing state; observers
for new inputs belong to the receiving driver. No callback-presence marker changes
semantic options. Unrelated/custom Bag entries and CompilationOptions are not
silently claimed as covered by this syntax-specific snapshot API.

The schema now defines explicit LanguageVersion (3), KeywordVersion (9), and
CommentHandler::Kind (7) mappings, including correct Default alias handling.
Total explicit mapped runtime values are now 1,210 across nine categories.
Validation rejects unknown codes, duplicate/unsorted keys and count/text/path
budget excess before arena allocation. UBSan exposed an invalid unscoped native
CommentHandler enum load in the malformed-value test. Fixed the snapshot field to
store uint32 wire code and decode only after validation; the test remains enabled.
No native invalid-enum load is used to validate artifact data.

Two tests destroy producer strings and the owning snapshot before checking restored
options, preserve all option fields, ensure callbacks are not invoked, preserve
empty Bag entries, validate aliases and reject malformed snapshots. Rejected input
checks both arena block totals and exact bump-cursor continuity. WireEnumTests now
cover all added mappings. Initial compilation also revealed missing direct includes;
expected.hpp and Preprocessor.h were added rather than relying on transitive includes.

Final rebuild passed. Debug [slcu]: 74 cases / 44,762 assertions. Full CTest: 20/20
passed in 4.60 seconds. Final targeted ASan/UBSan: 2 cases / 58 assertions,
instrumenting SyntaxOptionsTests, SyntaxOptions.cpp and BumpAllocator.cpp; other
linked library/Catch2 code remained uninstrumented, detect_leaks=0. Strict warning
flags including -fno-exceptions -fno-rtti, formatting and git diff --check passed.
Logs under build/slcu: syntax-options-{build,tests,ctest,strict,sanitizer-build,
sanitizer-tests}.log.

Diagnostics audit: native fields are code/location/symbol, ordered args/ranges,
nested notes and optional coalesceCount. Args include owned string, signed/unsigned
integer, char, ConstantValue and custom args; the core custom producer stores a
const Type*. KnownCodes/toString provide checked names, not unchecked runtime
ordinal codes. Diagnostic::operator== omits fields and cannot prove complete
round trips. Native values and semantic references must be preserved structurally,
never flattened through formatting or lazy type evaluation.

Next: binary syntax-options payload/service record and tree-image integration,
then full structural diagnostics with value/object references and unit descriptors.
The current options snapshot is logical, not yet persisted in image records.
Direct semantic RegisteredUnit, types/scopes/deferred jobs, cloned compilations,
compatibility/dependencies/external identities, CLI, merged/mixed and fresh-process
no-source equivalence, full sanitizer/fuzz gates and performance measurements
remain mandatory unfinished work. No objective blocker; full goal active.

## Iteration: binary syntax options integrated into tree images

Previous turn made progress: owning syntax options snapshots and enum validation.
Added SyntaxOptionsRecords.h/.cpp and singleton kind 14 SyntaxOptions in METADATA,
with zero recordId and explicit presence bits. All lexer/preprocessor/parser fields
use little-endian scalar codes and required shared StringIDs. Optional blocks
preserve absent versus explicit defaults. Ordered arrays and duplicate keyword
patterns retain order; unordered comment/ignored-directive maps remain canonical.
Include paths are encoded as UTF-8 and reconstructed without opening files.

The structural validator does not allocate counted arrays. Decode preflights the
complete payload/count budgets, then resolves strings with cumulative text/path
budgets and validates sorted unique keys. Unknown presence/flag/enum values,
nonzero reserved fields, missing strings, truncations and trailing bytes fail.
Nested layouts, repetitions and conditions are recorded in slcu-schema.json;
the generator now checks nested payload names, preceding unsigned repetition
counters and valid flag conditions. Three added schema tests bring that suite
to 23 cases. The registry count assertion now requires 14 registered kinds.

Extracted existing record string interning into RecordStringTable and reused it
for graph and tree records. No separate options string table was introduced.
SyntaxTreeGraph captures the options snapshot, writes its service record, requires
it on read and validates it before native publication. restoreSyntaxTreeGraph now
restores Bag into the common syntax arena and no longer accepts a caller replacement
Bag; diagnostics remain explicit separately restored input. Full-unit aggregate
allocation accounting and compatibility are still unfinished.

The prior native option test now passes every field through binary encode/decode
before destroying all producer storage. Added all-eight-presence-combination tests,
every truncated prefix, invalid flags/codes/reserved data, unresolved strings and
limits. Tree integration uses nondefault options and predefined macros, destroys
producer/image/normalized storage and checks restored APIs. Re-encoding the decoded
tree produces byte-identical image data. Missing-options records are rejected.

Final rebuild passed. Debug [slcu]: 76 cases / 45,328 assertions. Full CTest: 20/20
passed in 4.64 seconds. Schema tests: 23 passed. Targeted ASan/UBSan: 8 cases /
895 assertions, instrumenting options/tree tests, Test.cpp/main.cpp, SyntaxOptions,
SyntaxOptionsRecords, RecordStringTable, SyntaxGraphCodec, SyntaxTreeGraph,
SyntaxTreeGraphCapture and SyntaxTreeGraphCodec. Native graph/source restoration,
metadata codecs, parser/numeric and other linked library/Catch2 code remained
uninstrumented; detect_leaks=0. Strict warning flags including -fno-exceptions
-fno-rtti, formatting and git diff --check passed. Logs under build/slcu:
options-image-{build,tests-build,tests,ctest,schema-tests,strict,sanitizer-build,
sanitizer-tests}.log.

Next: structural diagnostics with all argument alternatives, ranges, notes,
coalescing, stable diagnostic codes and remapped source/object/value references.
Then real unit descriptors and direct semantic RegisteredUnit restoration, including
scopes/types/deferred states and cloned compilations. Compiler compatibility,
provider dependencies/external identities, CLI emit/import/inspect, merged/mixed
compilation, fresh-process no-source semantic equivalence, full sanitizer/fuzz
matrix and performance gates all remain mandatory unfinished work. No objective
blocker; full goal remains active.

## Iteration: typed references and structural diagnostic graph

Added References.h/.cpp implementing the specified 16-byte reference framing:
NULL/LOCAL/BUILTIN/EXTERNAL, explicit one-byte target domain, six zero reserved
bytes and full-width identity. Nullability/domain/tag/zero-ID checks are explicit;
LOCAL and EXTERNAL accept UINT64_MAX. BUILTIN validation requires a caller-supplied
trusted code catalogue. This is the wire primitive, not yet the complete builtin
registry, external provider resolution, or native target-kind validation. The
Reference layout is included in slcu-schema.json.

Added DiagnosticCodec.h/.cpp with owning diagnostic nodes and ordered roots/notes.
Generated diagnostic names identify codes without serializing native subsystem
ordinals. Capture preserves primitive arguments, embedded NUL strings, ValueIDs,
typed Type/Symbol references, location/range IDs, nested notes and optional
coalescing counts. The only core custom argument producer stores const Type*;
other custom arguments and unregistered diagnostic codes fail explicitly.
Restoration calls typed resolvers and reconstructs native Diagnostic objects,
without formatting types, evaluating constants or walking semantic diagnostics.
Unique note ownership, reachability, cycle/depth, text and edge budgets are checked
before restore callbacks. Capture checks text/edge budgets before copying arrays.

Tests cover exact reference bytes, every truncated prefix, all supported target
domains, MAX identities, reserved bytes, tags, builtin catalogue and nullability.
Diagnostic tests destroy the producer Compilation and bind type/symbol arguments
to the consumer Compilation, inspecting fields omitted by Diagnostic::operator==.
They also cover native argument variants, nested notes, explicit zero coalescing,
unregistered codes/custom arguments, unresolved types, ownership cycles, duplicate
notes and validation before resolver calls. The initial fixture incorrectly used
addNote with a non-Note diagnostic code; corrected the fixture to construct its
native note values directly. No production assertion or test was disabled.

Build passed. Debug [slcu]: 79 cases / 47,665 assertions. Full CTest: 20/20 passed
in 4.75 seconds. Strict warnings with -fno-exceptions/-fno-rtti, clang-format and
git diff --check passed. Targeted sanitizer verification is in progress; results
will be recorded below. Logs: build/slcu/diagnostic-{tests-build,tests,ctest,strict,
schema-tests,sanitizer-build}.log.

This diagnostic graph is not yet a DIAGNOSTICS binary service record. Phase
encoding, integration with tree/unit images, all ConstantValue binary variants,
non-finalizing early semantic diagnostic capture and warning policy replay remain
required. Callbacks exercised by these tests are not a substitute for object/value
restoration. Next: persist the diagnostic graph and phase in DIAGNOSTICS using
shared string/location/value/object tables; implement all value variants and wire
it into ready-tree restoration. Direct semantic RegisteredUnit, unit descriptors,
compatibility/providers, emit/import/inspect and CLI, mixed/merged compilation,
fresh-process no-source equivalence, full sanitizer/fuzz and performance acceptance
remain unfinished. No objective blocker; full goal remains active.

Targeted ASan/UBSan passed: 3 cases / 2,337 assertions. Instrumented References,
DiagnosticCodec, their two test files and Test.cpp/main.cpp; linked Compilation,
numeric, native diagnostics and remaining library/Catch2 code stayed uninstrumented.
ASAN_OPTIONS=detect_leaks=0. Schema tests: 23 passed. Sanitizer result log:
build/slcu/diagnostic-sanitizer-tests.log. These checks do not constitute the
required complete sanitized compiler/import matrix.

## Iteration: binary DIAGNOSTICS service record

Previous turn was progress: tested typed references and a structured diagnostic
graph. Added DiagnosticRecords.h/.cpp and singleton kind 15 in DIAGNOSTICS
(section 12). Shared StringIDs identify generated diagnostic names and string
arguments. Typed ValueIDs and 16-byte references retain values, symbols and types;
locations/ranges retain LocationIDs. Ordered roots and uniquely owned notes use
local one-based node indices. Primitive argument tags are explicit and preserve
signed bits, char bytes, embedded NULs and uint64 maxima. Coalescing absence is
canonical and distinct from a present zero count.

DiagnosticNode now records Syntax or RegisteredUnit checkpoint phase. The capture
context selects the completed phase; native diagnostics themselves do not encode
one. Syntax covers lexical/preprocessing/parsing work. There is no severity
inference or semantic diagnostic walk.

Read performs a complete allocation-free framing/count-budget preflight before
constructing arrays or invoking string callbacks. Owning decode enforces text
budgets, registered diagnostic names, the trusted builtin catalogue, unique note
ownership/reachability/depth. Structural validation intentionally cannot establish
native symbol/type kinds, target existence or the builtin catalogue from file
contents; enclosing unit validation remains necessary. The registry includes the
new payload validator and schema digest includes explicit nested layouts.

Existing native round-trip tests now pass through binary encoding/decoding and
destroy input string/payload storage before restoration. Added every truncated
prefix, invalid tags/phases/reserved/inactive data, trailing bytes, absent strings,
unknown builtin codes and limits. A container-level test uses RecordStringTable,
writeRecordTables and RecordTableView and verifies shared string interning and
singleton cardinality. Build passed; Debug [slcu]: 81 cases / 48,435 assertions.
Schema tests: 23 passed. Strict warnings passed. CTest and targeted sanitizer
results will be recorded after completion. Logs use build/slcu/diagnostic-records-*.

Next: full ConstantValue representation and shared value table, then persist and
restore diagnostics in the tree/unit path without caller-supplied replacement
Diagnostics. Phase records alone do not implement non-finalizing semantic capture
or warning policy replay. Direct semantic RegisteredUnit restoration, unit state
and compiler compatibility, external providers, CLI, merged/mixed compilation,
fresh-process no-source equivalence, full sanitizer/fuzz/performance acceptance
remain mandatory unfinished work. No objective blocker; full goal active.

Final verification: full CTest 20/20 passed in 4.67 seconds; targeted ASan/UBSan
5 cases / 3,107 assertions passed. Instrumented DiagnosticRecords, DiagnosticCodec,
References and their tests plus Test.cpp/main.cpp. Container/string/native numeric,
Compilation and remaining library/Catch2 code linked uninstrumented; detect_leaks=0.
Formatting and git diff --check passed. Logs: diagnostic-records-ctest.log and
diagnostic-records-sanitizer-tests.log under build/slcu. No claim of full sanitized
compiler/import validation or complete SLCU acceptance is made.

## Iteration: ConstantValue variants and native union ordering

Previous turn was progress: binary DIAGNOSTICS service registration and tests.
Added ConstantValueCodec.h/.cpp and kind 16 ConstantValue in VALUES, sharing the
Value domain. Integer constants reuse kind 2 and the existing SVInt codec. Explicit
tags cover all other current native variants: invalid, real, shortreal, null,
elements, string, associative map, queue, union and unbounded. IEEE754 bits and
embedded NUL strings are preserved. Maps retain defaultValue and ordered key/value
children; queues retain maxBound; unions retain their value and optional active
member, including present zero. Child identities are required ValueIDs. Empty
CopyPtr storage is rejected explicitly instead of being mistaken for a null handle.

The payload codec preflights the entire framing and count limit before allocating
children. Scalar inactive fields, reserved bytes, tags, widths, nullable state and
child cardinalities are checked. Typed callbacks bind child values and strings;
missing references, wrong record kinds, duplicate/out-of-order map keys and local
resource limits fail. The complete reader still needs graph cycle/depth checks and
aggregate accounting for expanded native copies before invoking these callbacks.
This component is not a standalone unit reader or a completed value-table manager.

Tests exercise every native variant, signed 129-bit X/Z values, exact negative-zero
and NaN payload bits for both floating widths, aggregate metadata, source lifetime,
all truncated prefixes, corrupt fields and unresolved links. Initial test compile
needed Catch2 parentheses around conjunctions; the X/Z equality check was corrected
to native exactlyEqual because SVInt::operator== returns four-state logic. Neither
failure required disabling tests or changing the integer codec.

Audit of map key comparison found an existing native union ordering defect:
ConstantValue::operator<=> compared SVUnion directly, implicitly converting both
operands back to ConstantValue and recursively repeating itself. Fixed the native
numeric implementation to compare optional activeMember first, then contained
value. Added numeric regression coverage and an SLCU map round trip with multiple
union keys. This fix keeps ordering consistent with union equality and is required
for safe reconstruction of these associative values.

Next: production value graph/table with forward/sparse ID resolution, iterative
cycle/depth validation and expanded allocation budgets; then integrate diagnostic
values/source locations into tree/unit capture and restoration. Direct semantic
RegisteredUnit, complete unit metadata/compatibility, provider binding, CLI,
merged/mixed and fresh-process no-source semantic equivalence, full sanitizer/fuzz
and performance acceptance remain unfinished. No objective blocker; full goal active.

Final verification: rebuild passed; [slcu] 85 cases / 48,668 assertions; complete
CTest 20/20 passed in 4.55 seconds (including the independent NumericTests union
ordering regression); schema tests 23 passed. Targeted ASan/UBSan 4 cases / 233
assertions passed, instrumenting ConstantValueCodec, its tests and native
numeric/ConstantValue.cpp. SVInt implementation, remaining library and Catch2 were
linked uninstrumented; ASAN_OPTIONS=detect_leaks=0. Strict warnings with
-fno-exceptions/-fno-rtti, clang-format and git diff --check passed. Logs under
build/slcu: constant-{union-build,tests,ctest,schema-tests,strict,sanitizer-build,
sanitizer-tests}.log. Full compiler/import sanitizer coverage remains outstanding.

## Iteration: validated value graph restoration

Previous turn was progress: all ConstantValue payload variants plus native union
ordering fix and tests. Added ValueGraph.h/.cpp. decodeValueGraph consumes the shared
validated RecordTableView, scans all Value-domain records, normalizes arbitrary IDs
through a map and owns restored ConstantValues. Forward, sparse and UINT64_MAX IDs
are accepted without allocating by ID magnitude. Missing/wrong-domain child/string
references and unsupported Value kinds fail. Input image storage can be destroyed
after successful decoding.

Before native allocation, iterative three-state traversal checks every subgraph
for cycles and computes children-first order and longest depth. Bottom-up costs
include every repeated child edge and total copies retained in all decoded values.
Limits bound record/edge counts, integer width, depth, expanded value count and
conservative storage estimates including descriptors, identity/traversal capacity,
child arrays, native string/container storage and reconstruction scratch arrays.
This is not an exact RSS guarantee. The caller must additionally budget copies
published into diagnostics/AST fields; full-unit aggregate accounting remains open.

Tests cover forward/sparse/MAX identities, shared children, destruction of producer
records/images, absent links, disconnected cycles, depth limits, exponential DAG
expansion, aggregate string copies, integer widths, descriptor limits and an empty
graph under zero budgets. First Debug run passed 88 cases / 48,776 assertions and
CTest 20/20. Final verification after storage-budget refinements is in progress.

Next: writer-side shared value table using existing String/Integer records, then
integrate saved diagnostics/value/location state into SyntaxTree and unit capture
and restoration. Full semantic RegisteredUnit, unit metadata/compatibility,
providers, CLI, merged/mixed and fresh-process no-source semantic equivalence,
complete sanitizer/fuzz/performance acceptance remain unfinished. No objective
blocker; full goal remains active.

Final verification after budget refinements: rebuild passed; Debug [slcu] 88 cases /
48,776 assertions; full CTest 20/20 passed in 4.55 seconds; targeted ASan/UBSan
3 cases / 108 assertions passed. Instrumented ValueGraph, ConstantValueCodec,
native numeric/ConstantValue.cpp and graph tests; container, SVInt, other library
code and Catch2 linked uninstrumented, detect_leaks=0. Strict warning flags including
-fno-exceptions/-fno-rtti, formatting and git diff --check passed. Logs under
build/slcu: value-graph-{tests-build,tests,ctest,strict,sanitizer-build,
sanitizer-tests}.log. Complete SLCU acceptance remains unproven and unfinished.

## Iteration: shared value table for writing

Previous turn was progress: production ValueGraph decoding with graph/expansion
validation. Added RecordValueTable.h/.cpp. It seeds the shared Value domain from
existing integer/constant records, validates payloads/identities/limits, interns
canonical record-kind/payload bytes and allocates unused identities. Existing
sparse and UINT64_MAX values are supported. Integer constants reuse token integer
records; strings reuse the caller's RecordStringTable. Numeric bits, widths,
signedness and all special variant distinctions remain part of the content key.

Native values are traversed iteratively children-first with per-call pointer
identity maps, cycle detection and node/edge/depth/integer-width/storage limits.
No native pointers survive the call. Temporary traversal storage and retained
payload/key storage are bounded. Failure can leave complete child/string records
appended; the enclosing emitter must abort rather than publish that unit. Existing
seeded cross-record references remain trusted writer input; untrusted input must
use RecordTableView and ValueGraph validation.

Tests round-trip a root through the real container and ValueGraph, destroy native
input values, reuse a token integer with ID UINT64_MAX, share StringID storage,
deduplicate repeated composite values, distinguish signedness/width/NaN payloads/
negative zero/special variants, reject malformed or duplicate seeds and exercise
traversal/resource limits. Build and strict warnings passed. Debug [slcu]: 91 cases /
48,856 assertions. Full CTest: 20/20 passed in 4.71 seconds. Targeted sanitizer
verification passed; exact assertion count and scope are recorded below.

Integration audit: tree capture must also collect diagnostic-only SourceLocations
(including macro expansions) into SyntaxGraph capture before source normalization.
SyntaxGraphReader currently filters IntegerValue separately, so general diagnostic
values can share the Value domain without treating composite constants as token
integers. Tree decoding must remap diagnostic ValueIDs using the production value
graph map; tree encoding must intern those values through the new shared table.
Then remove caller-supplied Diagnostics from restoreSyntaxTreeGraph. Current tree
images still omit saved diagnostics; this is the next required implementation.

Full semantic RegisteredUnit, metadata/compatibility, provider binding, CLI,
merged/mixed and fresh-process no-source semantic equivalence, complete sanitizer/
fuzz/performance acceptance remain unfinished. No objective blocker; goal active.

Targeted ASan/UBSan: 3 cases / 80 assertions. Instrumented RecordValueTable,
RecordStringTable, ValueGraph, ConstantValueCodec, native numeric/ConstantValue.cpp
and writer tests. Container/SVInt and remaining library/Catch2 code linked
uninstrumented; detect_leaks=0. Formatting and git diff --check passed. Logs under
build/slcu: value-table-{tests-build,tests,ctest,strict,sanitizer-build,
sanitizer-tests}.log. This is not the complete sanitized compiler/import matrix.

## Iteration: diagnostics included in SyntaxTree images

Previous turn was progress: shared RecordValueTable and reuse of token integers and
strings. SyntaxTreeGraph now owns its syntax-stage DiagnosticGraph and constant
arguments. Added read-only raw diagnostics access to the existing internal
SyntaxTreeSnapshotAccess. No semantic diagnostic walk or parser metadata rebuild is
called. SyntaxGraph capture accepts extra diagnostic locations and records their
IDs, including macro/source provenance reachable only through diagnostics.
Preprocessor source roots retain their original order.

Capture checks constant arguments with the shared value writer before copying
native values. Encoding shares string/value tables with existing syntax records,
remaps diagnostic ValueIDs/LocationIDs and emits the Diagnostics service record.
Tree reader requires that record, decodes/validates the shared Value graph, remaps
locations/arguments and retains only values used by diagnostics. Syntax-stage
validation rejects semantic object/type references, wrong phases and dangling
locations/ranges/value IDs. restoreSyntaxTreeGraph no longer accepts a replacement
Diagnostics argument; it restores saved raw diagnostics after source restoration
and installs them in the ready tree. Semantic diagnostics still require the future
RegisteredUnit import path. Full-unit aggregate accounting across syntax, value,
diagnostic and publication copies remains outstanding.

Added tests for diagnostic-only buffers and macro expansion provenance, embedded
NUL and aggregate constant arguments, ranges/notes/coalescing, producer/image
lifetime destruction, real lexer/parser report equality and missing diagnostic
records. Receiving DiagnosticEngine warning-as-error/global-ignore policies and
saved source pragma suppression are tested on actual raw lexer warnings. Component
serialization can retain error diagnostics; the unit emitter must separately reject
erroneous completed stages before publication. CLI exit status and duplicate replay
across multi-unit import are still unimplemented.

A compile error exposed the missing const public diagnostics accessor; used the
already authorized internal snapshot friend for read-only access. Another test
compile error required its direct DiagnosticEngine header include. No tests were
disabled. Build passed. Debug [slcu]: 94 cases / 48,930 assertions. Full CTest:
20/20 passed in 4.72 seconds. Targeted sanitizer verification is in progress.

Next: unit descriptors and direct semantic RegisteredUnit capture/restore, including
CompilationUnitSymbol/Scope and registered definition/package state, followed by
all reachable symbol/type/deferred-state variants and provider identities. Existing
syntax restoration is a component, not a substitute for semantic AST restoration.
Compiler compatibility, CLI emit/import/inspect, mixed/merged and fresh-process
no-source equivalence, full sanitizer/fuzz/performance acceptance remain mandatory
unfinished requirements. No objective blocker; full goal remains active.

Final targeted ASan/UBSan: 8 cases / 367 assertions passed. Instrumented tree tests,
Test.cpp/main.cpp, SyntaxGraphCapture, SyntaxTreeGraph, SyntaxTreeGraphCapture,
SyntaxTreeGraphCodec, SyntaxTreeSnapshot, DiagnosticCodec and DiagnosticRecords.
Value/source/native syntax restoration, numeric code and remaining library/Catch2
were linked uninstrumented; detect_leaks=0. Strict warning flags including
-fno-exceptions/-fno-rtti, formatting and git diff --check passed. Logs under
build/slcu: tree-diagnostics-{tests-build,tests,ctest,strict,sanitizer-build,
sanitizer-tests}.log. Full compiler/import sanitizer coverage remains unfinished.

## Iteration: native Scope checkpoint and compilation registration split

Previous turn was progress: diagnostics/value/source integration into tree images.
Extracted Compilation::registerCompilationUnit from addSyntaxTree. Ordinary root
linkage, syntax metadata and global instantiations retain their existing ordering
before addMembers; tree retention remains afterward. The helper does not construct
members and is intended for future ready-object import. No incomplete CLI/import
API has been exposed.

Added ScopeSnapshot.h/.cpp and narrowly scoped friend access in Scope and Symbol.
Capture reads exact linked member order/indices, name maps, optional wildcard import
state and needsElaboration/needsPrepass/isUncacheable/hasModportExports without
triggering elaboration. Restore validates empty mutable destination, member
ownership and logical maps before publishing any links; destination map names are
arena-owned. It bypasses insertion routines that renumber/check semantics. Zero and
equal indices are preserved after verifying native linkMember/inheritance paths;
only decreasing indices and duplicate member objects are rejected.

Tests exercise cross-Compilation references/builtin import rebinding, destruction
of producer and snapshot string storage, index gaps/zero/equality, ordinary name
lookup after restore, imported names/flags, invalid snapshots with no publication,
and observing real deferred members without elaboration. Initial fixture used
builtin int declarations, which are eagerly built; corrected it to named-type
variables to exercise actual deferred prepass state. Snapshot header needed a
direct expected.hpp include and explicit nested Imports initialization. Full rebuild
is ongoing because AST public headers changed; targeted sanitizer object builds
are complete / being refreshed for the corrected fixture.

Ran a live non-finalizing inventory from /tmp/slcu-registered-inventory.cpp; output
is build/slcu/registered-inventory.log. It confirms early variables, transparent
enum members, aliases, packages, parameters, class properties, implicit class
methods, formal arguments and separately registered module Definition objects.
Initial ad-hoc binary used missing SLANG_DEBUG/SLANG_USE_THREADS ABI defines and
crashed; rebuilt with the same defines as the library and the inventory succeeded.
No compiler source was changed in response to that harness error.

This scope adapter is native, not a wire semantic AST codec. Next: controlled raw
CompilationUnitSymbol/DefinitionSymbol factories and state snapshots, symbol/type
kind registry, typed wire links and registration of restored definitions/packages.
Full direct semantic AST, compatibility/providers, CLI, merged/mixed and no-source
fresh-process equivalence, complete sanitizer/fuzz/performance acceptance remain
unfinished. No objective blocker; full goal active.

Final verification: full rebuild passed, including all tools and test targets after
AST header changes. Debug [slcu]: 97 cases / 48,979 assertions. Full CTest: 20/20
passed in 4.66 seconds. Targeted ASan/UBSan: 3 cases / 49 assertions passed,
instrumenting ScopeSnapshot and its tests and linking the newly rebuilt library;
Compilation/Scope/native symbol implementations and Catch2 remained uninstrumented,
detect_leaks=0. Strict warning flags including -fno-exceptions/-fno-rtti for the
adapter, formatting and git diff --check passed. Logs under build/slcu:
scope-snapshot-{tests-build,tests,ctest,strict,sanitizer-build,sanitizer-tests}.log.
The full semantic codec and complete sanitized compiler/import matrix are still
unfinished; no goal completion claim is made.

## Iteration: native compilation unit and definition restore factories

Added CompilationUnitSnapshot.h/.cpp and narrow private RestoreTag constructors
for CompilationUnitSymbol and DefinitionSymbol. Normal source compilation paths
remain unchanged. Unit restoration preserves time scale, usesTimeScale, private
anyMembers and directive ranges without generating the implicit std import.
Definition restoration preserves scalar flags, parent/index, syntax edges, ports,
extern header, sorted modport names, bind metadata and all four parameter variants.
The explicit parameter variant avoids reading inactive union members (the normal
given-type constructor does not initialize its unused second union). Strings,
attribute spans and bind library lists are copied into destination arena storage.
Instantiated definitions are rejected during capture. Invalid context, parameter
edges, enums, time magnitudes and modport ordering are rejected before restore.

Three tests cover actual parsed unit state, native definition snapshots surviving
producer destruction, syntax and given value/type parameter alternatives, saved
names differing from syntax, no implicit members/definition registration, and
invalid restoration context/state. Debug [slcu]: 100 cases / 49,029 assertions
passed. Strict warning/no-exceptions/no-rtti compilation and git diff --check passed.
Logs: build/slcu/unit-snapshot-{build,tests-build,strict,tests,ctest}.log.
Full rebuild and CTest results are being collected. New factory sanitizer coverage
is still pending; prior scope sanitizer results do not cover these constructors.

These are native adapters only: native edges must already be remapped. Common
symbol attributes, wire semantic records, definition ownership adoption into normal
Compilation storage and import indexes remain outstanding. Next: finish validation
of these factories, then common symbol/Compilation snapshot registration and typed
semantic graph records. Full CLI, multi-unit, mixed/source-free new-process
acceptance, complete sanitizer matrix and performance measurements remain mandatory
and unfinished. Goal active, no objective blocker.

Validation follow-up: both full build invocations completed successfully. Initial
CTest overlapped final tidy executable linkage and reported tidy_unittests as
BAD_COMMAND (19/20); this was a validation sequencing error, not a failing test.
After all builds exited, repeated CTest passed 20/20 in 4.79 seconds; log
build/slcu/unit-snapshot-ctest-final.log. No tests were disabled. Avoid overlapping
build invocations and wait for executable linkage before running the full suite.

## Iteration: exact native definition registry restoration

Added DefinitionRegistrySnapshot.h/.cpp, Compilation friend access and two tests.
Capture reads definitionMemory in allocation order, definitionMap lists and nested
flags, and definitionFromSyntax mappings without finalization. Root scope is an
explicit null sentinel in this native snapshot, avoiding getRoot side effects.
Restore validates ownership and destination scope links, names/kinds, duplicate
keys, parent/index consistency and syntax edges before publishing prepared maps
and transferring unique_ptr ownership. Name keys are copied to the destination
arena. The operation targets an empty registry; it does not replay insertDefinition
(which checks extern declarations and can produce duplicate diagnostics).
Cross-unit conflict validation/merging is still mandatory and is NOT supplied by
this exact single-registry restore adapter.

Tests exercise duplicate definition ordering, owned definition and syntax mapping
preservation after producer destruction, invalid-edge rejection without ownership
transfer, populated-destination rejection, and finalized capture rejection.
Strict adapter warning compilation passed. Full rebuild is running in session
45594, log build/slcu/definition-registry-build.log; do not start a second build.
Targeted sanitizer harness initially used wrong library paths (corrected to
build/slcu/lib), then exposed a missing AllSyntax.h test include (fixed). The
sanitizer compile currently running is session 10528 and will fail for that old
include; collect its exit and rebuild after it finishes. Instrumented sources are
DefinitionRegistrySnapshot, CompilationUnitSnapshot and their tests; linked native
compiler/Catch2 code is uninstrumented. No new runtime results claimed yet.

Remaining: collect build/test results, sanitizer coverage; common symbol attributes,
unit/metadata/Compilation state adoption, semantic wire schema and complete graph,
provider resolution and merged/mixed import, CLI, whole acceptance/performance.
Goal remains active without external blocker.

Validation follow-up: corrected sanitizer harness build exited successfully;
ASan/UBSan ran five cases / 89 assertions successfully with detect_leaks=0.
Logs: definition-registry-sanitizer-{build,tests}.log in build/slcu.
This instruments the two snapshot adapters and their tests, but not the native
Compilation/symbol implementation or Catch2. Additional invalid-key/syntax/ownership
checks were added to the registry test while the harness was compiling; full Debug
build will compile the latest file. Full build session 45594 remains running;
collect completion before running [slcu] and CTest. Formatting/diff checks passed.

## Iteration: native compilation registration state

Added CompilationRegistrationSnapshot.h/.cpp and two integration tests. Capture
reads root ScopeSnapshot, ordered compilation units and retained syntax trees,
module syntax metadata (including resolved net type), library identities, sorted
global instantiation names and anyElemsWithTimescales without getRoot/finalization.
Restore validates unit/root edges, shared SourceManager, library identities,
metadata/tree references and unique names before restoring root linkage and
publishing prepared containers. It does not call addSyntaxTree or regenerate
metadata from parser state. SyntaxTree shared ownership is retained normally.
This is a subset of Compilation checkpoint state; package/config/attribute/type
maps, counters, deferred jobs, diagnostics and remaining indexes still need codecs.

The integration test captures a parameterized module before elaboration, restores
its native unit/scope/definition/registries into another Compilation, destroys the
producer and snapshots, then verifies definition lookup and ordinary elaboration
using the identical restored DefinitionSymbol pointer. Diagnostic result is empty.
The syntax tree is shared in this native adapter test, not yet read from wire;
this is not a new-process/no-source acceptance claim. Another test checks foreign
units, duplicate metadata and names, no partial root publication, and retained
global instantiation names.

Strict compilation and git diff --check passed. Targeted ASan/UBSan passed two
cases / 39 assertions (detect_leaks=0). Instrumented ScopeSnapshot,
CompilationUnitSnapshot, DefinitionRegistrySnapshot, CompilationRegistrationSnapshot
and registration tests; linked native library and Catch2 remain uninstrumented.
Logs: build/slcu/registration-{strict,sanitizer-build,sanitizer-tests}.log.

Original full build session 45594 is still running from the previous iteration;
no second build launched. New CMake source entries and Compilation friend access
were added while it ran, so after its exit perform a new sequential build to
ensure all current sources are included, then run [slcu] and CTest. New registration
adapter uses no changed object layouts; standalone sanitizer test linked the
existing native library safely. Full validation remains pending.

Next: finish current build/test validation; common symbol/attribute and declared
type snapshots, remaining native kind factories, typed semantic wire records and
Compilation state. Cross-unit merging must run new-context conflict validation
without replaying local diagnostics. Full goal remains active, no external blocker.

## Iteration: common symbol and deferred attribute snapshots

Previous definition-registry full build session 45594 completed successfully.
Debug [slcu]: 102 cases / 49,074 assertions passed. CTest: 20/20 passed in 4.78s.
Logs: build/slcu/definition-registry-{build,tests,ctest}.log. That build predates
registration/attribute CMake additions; it does not validate those new objects.

Added AttributeSnapshot.h/.cpp, a narrow AttributeSymbol friend/raw constructor,
and SymbolSnapshot.h/.cpp. Attribute capture reads private cached value, deferred
expression and symbol/scope/lookup location without getValue(). Restore preserves
all those states and copies names into destination storage, using already-remapped
constant and native edges. No fromSyntax/binding/evaluation occurs. Common symbol
snapshot preserves kind/name/location/syntax and attribute edges through existing
Compilation::getAttributes/setAttributes. Parent/index/sibling ownership remains
with ScopeSnapshot or the definition factory. Restore is for freshly allocated,
unpublished symbols; it rejects mismatched kinds, linked members and invalid
attribute edges before changing common state.

Three tests cover deferred and constant attributes, producer destruction, lookup
indices, retaining cached values after later evaluation, invalid contexts, common
name ownership and destination attribute-map publication. Initial harness compile
found a const ConstantValue copy passed to allocConstant and enum/int comparison;
fixed with explicit value copy and SymbolIndex conversion. Strict warnings and
git diff --check pass. ASan/UBSan: 3 cases / 36 assertions passed, detect_leaks=0.
Only AttributeSnapshot, SymbolSnapshot and these tests are instrumented; native
compiler/Catch2 code remain uninstrumented. Logs: build/slcu/attribute-{strict,
sanitizer-build,sanitizer-tests}.log.

After the old build and CTest exited, started one sequential full build containing
all current registration/attribute sources: session 49837, log
build/slcu/registration-attribute-build.log. It is running; poll this handle and
wait for completion before [slcu]/CTest, do not restart on observation timeout.

Remaining/next: full build validation, declared type/deferred state and other early
symbol factories, typed semantic wire records with graph references, complete
Compilation state and builtin/provider resolution. No public import/CLI exists;
whole unit ownership, merged/mixed/source-free new-process equivalence, complete
sanitizer coverage and performance acceptance remain mandatory and incomplete.
Goal active, no external blocker.

## Iteration: declared type deferred and cached state

Added DeclaredTypeSnapshot.h/.cpp and three tests. Capture reads private cached
type, the active syntax/link union, dimensions, initializer state and syntax,
location, flags, owner and override index without getters that resolve/bind.
In-progress type evaluation or initializer binding is outside the checkpoint and
is rejected. NoInitializer and BindingInitializer were moved from file-local
constants to private static DeclaredType members with unchanged pointer values and
ordinary behavior; snapshots represent absent/unresolved/bound state explicitly,
never serialize sentinel pointer bits. Restore validates owner, 30-bit index,
known flags, union choice and initializer state before assigning an empty embedded
DeclaredType. Full link graph cycle/depth checks remain a graph-layer obligation.

Tests cover deferred array syntax surviving producer destruction, later ordinary
resolution, cached type/initializer identity, absent initializer marker, alias
links and invalid-state rejection without mutation. Initial sanitizer test compile
needed Type.h for the type query; fixed. Strict warning compilation and diff check
passed. Targeted sanitizer compile session 97569 is running; runtime result pending.
It instruments DeclaredType.cpp itself, DeclaredTypeSnapshot and their tests;
other native compiler/Catch2 code remains uninstrumented.

Full build session 49837 remains live, log registration-attribute-build.log. It
started before declared type CMake additions; after its exit validate that build,
then perform one sequential rebuild to include current declared type sources.
Do not launch overlapping builds. The extra cached-identity assertions were added
while the standalone sanitizer harness was compiling; ensure latest tests run in
the final Debug build and refresh sanitizer harness if needed.

Next: complete current validation, value-symbol/port backreferences and remaining
early symbol factories, then typed semantic wire records and complete Compilation
state. Native adapters are not yet a full binary semantic graph/importer. All
provider, multi-unit, CLI, fresh-process source-free equivalence, complete sanitizer
and performance acceptance remain mandatory. Goal active, no external blocker.

Validation follow-up: sanitizer compile exited successfully. Targeted ASan/UBSan
passed 3 cases / 45 assertions with detect_leaks=0, including native DeclaredType
implementation instrumentation. Log: build/slcu/declared-type-sanitizer-tests.log.
Full registration/attribute build 49837 is still running; declared type Debug and
whole-suite validation remain pending.
The sanitizer binary does not contain the three subsequently added cached-object
identity assertions (confirmed by absent Catch expression string). Its 45 checks
cover the earlier three-case version; refresh the sanitizer harness for the final
cached-identity assertions after the current build, or include them in the broader
semantic sanitizer run. Do not claim those three assertions were sanitizer-tested.

## Iteration: declared type semantic wire record

Added DeclaredTypeRecords.h/.cpp and kind17 DeclaredType in AST_OBJECTS section7,
using shared ObjectID namespace. Fixed 112-byte payload preserves explicit flags,
30-bit override index, active link choice, initializer state, typed owner/type/link/
expression references and syntax/location IDs. Required owner must be local;
builtin type references need trusted catalogue validation; link/expression builtin
references are rejected. Inactive fields, flags, padding, reference domains and
state combinations are checked. Schema lists the stable meaning of flag bits;
native flag conversion and graph-reference remapping are still to be connected.
No native pointers/sentinels are stored by this codec.

Moved reference-shape reader into RecordIO and reused it from DiagnosticRecords,
keeping framing checks separate from registered-builtin validation. Added schema
entry and PrimitiveRecords validator registration; container registry test expects
17 kinds. Schema generation and all 23 Python generator tests passed. Strict
warnings and git diff --check passed. Targeted ASan/UBSan: 3 cases / 152 assertions,
detect_leaks=0, instrumenting DeclaredTypeRecords, References and new tests. Tests
cover every truncated prefix, invalid padding/flags/domains/states, maximum IDs,
trusted builtins, inactive fields and exact logical roundtrip. Logs under build/slcu:
declared-records-{strict,schema-tests,sanitizer-build,sanitizer-tests}.log.

Previous full build session 49837 exited successfully. Its [slcu] run passed
107 cases / 49,149 assertions (registration/attribute tests included; new declared
type source entries not yet included). CTest session is currently running; log
registration-attribute-ctest.log. After it exits, start one sequential full build
for current declared type/native wire changes; do not overlap builds.

Next: bridge native DeclaredTypeSnapshot to stable wire flags and typed graph IDs,
record-table integration tests, then common semantic symbol/scope/definition wire
records and remaining native early kinds. Direct complete importer, providers,
multi-unit/mixed CLI, source-free fresh-process acceptance, full sanitizers and
performance measurements remain mandatory and unfinished. Goal active, no blocker.

Validation follow-up: previous build CTest passed 20/20 in 4.62 seconds. Started
sequential current rebuild (session 53130), log
build/slcu/declared-type-full-build.log; collect the live build handle before any
new full test runs. Native declared type sanitizer cached-identity refresh remains
pending from the previous iteration.

## Iteration: declared type native/wire bridge and dimension identity correction

Code inspection found SyntaxList is not a SyntaxNode. Corrected the new declared
record before importer use: dimensions is an Object Reference, representing a
container or embedded syntax field anchor, not a SyntaxID. Payload is now 120 bytes
(five typed references and three syntax/location IDs). Updated schema, tests and
format docs. Actual container/field-anchor record allocation and identity fixups
remain to implement; the bridge uses typed callbacks so that aliasing is retained
rather than silently cloning a dimension list.

Added DeclaredTypeCodec.h/.cpp. Native flag bits map through an explicit 20-entry
wire table, initializer states via explicit switches; native integers/enums are
not memcpy'd. Capture obtains the non-forcing snapshot and interns semantic,
syntax and source-location edges. Present edges cannot be silently replaced by
null IDs. Decode checks payload/builtin validity, owner presence, native type and
syntax kinds, and typed link/expression/dimension resolution. It returns a ready
snapshot for the existing restore adapter, without building semantic state.

Integration test serializes a deferred array declared type, decodes it into a
second owner with remapped edges and then uses ordinary lazy type/initializer
resolution. Tests reject wrong syntax kinds, a non-type symbol in a type reference,
missing dimensions and missing interned syntax identities. This remains a component
test sharing immutable syntax, not full fresh-process import acceptance.

Targeted ASan/UBSan passed 7 cases / 237 assertions, detect_leaks=0. Includes codec,
120-byte records, native snapshots and DeclaredType.cpp plus tests, including the
previously pending cached type/initializer identity assertions. Other compiler
components/Catch2 remain uninstrumented. Logs: declared-codec-{sanitizer-build,
sanitizer-tests,strict,schema-tests}.log under build/slcu. Generator tests: 23 pass.
A final added guard rejects hasLink without a link in both native and wire state;
that guard was added after the sanitizer compile and needs current-build validation.

Full build 53130 completed; subsequent current build session 48976 is running,
log declared-codec-build.log. Last guard and schema constraint edits occurred after
its relevant objects compiled; after exit run one sequential incremental rebuild
before full [slcu]/CTest. Do not start overlapping builds. Strict checks/diff passed
before the last small guard; rerun strict check for final sources.

Next: complete validation; dimension container/field anchors and common symbol,
attribute/scope/definition wire records, full semantic graph and Compilation state.
Full importer, providers, mixed/multi-unit CLI, no-source new-process equivalence,
complete sanitizer/fuzz/performance acceptance remain mandatory and unfinished.
Goal active, no external blocker.

Follow-up: build 48976 exited successfully. Started the required sequential
incremental rebuild for final guard/schema edits, log declared-codec-final-build.log.
Collect its live handle before testing. Final strict warning check is running in
session 59123, output declared-codec-strict.log.

## Iteration: dimension container identities and syntax field anchors

Added VariableDimensions kind18 in section7/Object domain, DimensionRecords and
DimensionCodec. Payload stores either a syntax owner/field ordinal or an owned
ordered list of dimension SyntaxIDs. Field anchors resolve to the exact embedded
SyntaxList object in the restored syntax node, rather than a copied list. Owned
containers allocate independent arena storage after validating all element kinds.
Null/non-dimension elements, missing/wrong fields, invalid storage flags, inactive
fields and element budgets are rejected.

Extended existing slcu_syntax_gen descriptors with native field type spelling and
generated container address accessors. No offsetof/pointer arithmetic or native
address serialization is used. Native type spelling participates in syntax schema
digest so container layout changes affect compatibility. findSyntaxContainer
supports capture-time address indexing; getDimensionField checks the exact native
list type before casting. Future semantic graph collection must enumerate these
accessors before assigning container identities so embedded-list aliases are found.
The APIs do not themselves collect the complete semantic graph.

Two C++ tests cover exact restored field address, separate owned containers,
ordered child identities, empty containers, wrong field/element kinds, missing
owners, every truncated prefix, invalid padding/storage and collection limits.
Initial strict compile found missing direct SyntaxFwd/Function includes; fixed.
Strict warnings and git diff --check passed. Generator suites: 3 syntax tests and
23 record schema tests passed. Runtime tests are still building.

Previous declared-codec final full build 38548 completed. Debug [slcu]: 114 cases /
49,386 assertions passed. CTest: 20/20 passed in 4.65 seconds. This validates the
last declared-type guard and native cached-identity tests. Logs:
declared-codec-final-{build,tests,ctest}.log.

Current dimensions full build: session 35106, build/slcu/dimensions-build.log.
Targeted sanitizer build: session 94006, dimensions-sanitizer-build.log. It compiles
the updated generated SyntaxSnapshot (generated into /tmp/slcu-dimension-generated)
alongside DimensionRecords/Codec and tests so descriptor layout matches. Other
compiler/Catch2 code remains uninstrumented. Poll these handles before tests; do
not restart a live build on timeout. No dimension runtime result claimed yet.

Next: finish validation, connect container and declared-type IDs in the semantic
graph, add remaining symbol/scope/definition/Compilation wire state and factories.
Full importer, providers, mixed/multi-unit CLI, fresh-process no-source equivalence,
complete sanitizers/fuzz/performance and specification audit remain mandatory and
unfinished. Goal active, no objective blocker.

Validation follow-up: both dimension builds found a test-only conditional expression
with two unrelated derived pointer types. Replaced it with explicit returns to
SyntaxNode*. Full build 35106 exited with that compile error; restarted only after
confirmed exit. Corrected full build log: dimensions-fixed-build.log. Sanitizer
build restarted after exit as session 20744 with the same instrumentation scope.

Final dimension verification: corrected full build 59531 passed. Debug [slcu]:
116 cases / 49,461 assertions passed. CTest: 20/20 passed in 4.70 seconds.
Targeted ASan/UBSan: 2 cases / 75 assertions passed, instrumenting generated
SyntaxSnapshot, DimensionCodec/Records and tests, detect_leaks=0. Other native
compiler/Catch2 code remained uninstrumented. Logs: dimensions-{fixed-build,tests,
ctest,sanitizer-build,sanitizer-tests}.log. No build/test sessions remain active for
this iteration. Full semantic graph integration and final acceptance remain open.

## Iteration: common symbol binary payload and stable SymbolKind codes

Added SymbolRecords.h/.cpp and SymbolCodec.h/.cpp. The common payload contains
explicit SymbolKind wire code, required interned name (including empty names),
location/syntax IDs and ordered required local/external Attribute object references.
Unknown kinds, builtin/null/wrong-domain attribute references, malformed framing,
reserved bytes, truncation and count budgets are rejected. Native bridge resolves
attribute targets with kind checks, owns decoded names, propagates ID errors and
checks name/attribute budgets before copying. It uses existing SymbolSnapshot and
Compilation attribute-map APIs; it performs no syntax or semantic construction.

This is an embedded CommonSymbol payload for future concrete symbol records, NOT
a standalone catch-all symbol record or proof that all native kinds have factories.
Added explicit SymbolKind values to the wire schema and expanded runtime enum
coverage test. Kind-specific state, scope ownership and native restore factories
remain mandatory. Initial schema declaration incorrectly used fixed 'structures'
for a variable-length reference list; generator rejected it before compilation.
Moved CommonSymbol to the existing nested 'payloads' category. No generator rules
were relaxed. Corrected schema tests: all 23 pass; strict warnings/diff check pass.

Targeted ASan/UBSan: 2 cases / 103 assertions passed, detect_leaks=0. Instrumented
SymbolRecords, SymbolCodec, SymbolSnapshot and new tests; other native compiler and
Catch2 code remain uninstrumented. Logs: build/slcu/symbol-codec-{strict,schema-tests,
sanitizer-build,sanitizer-tests}.log.

Current full build session 64212 is running, log symbol-codec-fixed-build.log.
Initial symbol-codec-build.log records the schema rejection and exited before the
corrected build started. Wait for 64212 before [slcu]/CTest; do not overlap builds.

Next: embed common symbol payload into attribute/definition/unit/other concrete
records, complete typed graph identity collection and restore passes including
scope/deferred/Compilation state. Full library importer/CLI, provider matching,
multi-unit/mixed/source-free process equivalence and complete sanitizer/performance
acceptance remain mandatory and unfinished. Goal active, no external blocker.

Final common-symbol verification: full build 64212 passed. Debug [slcu]: 118 cases /
49,970 assertions passed, including all current SymbolKind enum values. CTest:
20/20 passed in 4.67 seconds. Logs: symbol-codec-{fixed-build,tests,ctest}.log.
Strict warnings, schema tests, formatting and git diff --check pass. No active
build/test process remains for this iteration. Full acceptance remains open.

## Iteration: concrete Attribute symbol wire record

Added AttributeRecords.h/.cpp and kind19 Attribute in section7/Object domain.
It embeds the validated CommonSymbol payload (kind must be Attribute), followed
by symbol/scope/lookup-scope references, expression SyntaxID, cached ValueID and
lookup index. A deferred expression requires exactly one symbol/scope context;
without an expression a cached value is required and both contexts are absent.
Cached values may coexist with original deferred expression/context after normal
resolution. No value evaluation occurs in this wire layer. Builtin context IDs
must pass the trusted catalogue when decoded, and native target kind checks remain
part of the next native bridge/graph layer.

Tests write an Attribute plus its string/integer through writeRecordTables and
RecordTableView, verify section/index lookup with maximal ObjectID and decode the
payload. Other tests exercise deferred/cached states, external/builtin lookup
references, attribute budgets, every truncated prefix, common-kind mismatch,
invalid context combinations and padding. This tests record container integration,
not full RegisteredUnit validity or a complete semantic importer.

Strict warnings and git diff --check passed. Schema generator: 23 tests pass.
Targeted ASan/UBSan: 3 cases / 153 assertions pass, detect_leaks=0. Instrumented
AttributeRecords, SymbolRecords, PrimitiveRecords and tests; linked container,
numeric/native compiler and Catch2 code remain uninstrumented. Logs under build/slcu:
attribute-records-{strict,schema-tests,sanitizer-build,sanitizer-tests}.log.

Full build session 53057 is running, log attribute-records-build.log. Poll before
running [slcu]/CTest; do not launch a second build. Next: connect native attribute
snapshots/common symbol state to these records and existing value/syntax identity
tables, then concrete unit/definition/scope records and complete semantic graph.
Full importer, provider validation, merged/mixed/source-free CLI acceptance,
complete sanitizers/performance and specification audit remain mandatory and open.
Goal active, no external blocker.

Final Attribute record verification: full build 53057 passed. Debug [slcu]:
121 cases / 50,123 assertions passed. CTest: 20/20 passed in 4.63 seconds.
Logs: attribute-records-{build,tests,ctest}.log. Targeted sanitizer, schema tests,
strict warnings and diff checks also passed as above. No active build/test session
remains for this iteration; native record bridge and complete importer remain open.

## Iteration: native Attribute codec and reusable common symbol conversion

Added AttributeCodec.h/.cpp. Capture uses AttributeSnapshotAccess without getValue,
remaps context symbols/scopes/lookup locations and expression syntax through typed
callbacks, and interns only already-cached values. Restore validates payload and
builtin references, resolves common state and attributes, checks actual scope and
expression syntax kinds, obtains destination-owned cached value pointers, and only
then invokes the existing raw Attribute restore factory. Common symbol attributes
are published through Compilation::setAttributes. Missing identities and wrong
native kinds fail explicitly, without fallback parsing or binding.

Refactored SymbolCodec to expose captureSymbolPayload/restoreSymbolPayload and
added shared logical-state validators. Concrete codecs reuse these directly rather
than encoding a temporary common byte buffer and decoding it again. Existing
byte-facing functions remain wrappers around the same implementation. Added a
capture resource precheck before copying native attribute names/attribute lists.

New integration test captures and binary-roundtrips constant/deferred attributes,
destroys the producer, remaps their owner into another Compilation, then checks
cached value pointer identity and later ordinary evaluation of the still-deferred
expression. Missing values and wrong expression/scope/lookup-scope targets fail.
The test shares immutable syntax and supplies destination cached values via its
resolver; it is not complete new-process SLCU acceptance.

Targeted ASan/UBSan passed 3 cases / 124 assertions, detect_leaks=0, instrumenting
AttributeCodec/Records/Snapshot, SymbolCodec/Records/Snapshot and bridge/common
symbol tests. Other native compiler and Catch2 code remain uninstrumented. The
final early capture-limit precheck was added after this sanitizer compile; final
Debug rebuild includes it. Strict warnings are being rerun for final sources.
Logs: attribute-codec-{build,final-build,strict,sanitizer-build,sanitizer-tests}.log.

Initial full build 83854 passed. Final sequential incremental build for the early
limit precheck is session 38472; strict check session 40275. Poll before full tests.
Next: native graph collection/anchors and concrete unit/definition/scope records,
remaining kinds and Compilation state. Complete importer/providers/mixed and
multi-unit CLI/source-free process tests, full sanitizer/performance acceptance
and final specification audit remain mandatory and unfinished. Goal active.

Final Attribute bridge verification: full build 38472 and final strict check 40275
passed. Debug [slcu]: 122 cases / 50,144 assertions passed. CTest: 20/20 passed in
4.63 seconds. Logs: attribute-codec-{final-build,tests,ctest,strict}.log. No active
build/test process remains for this iteration. Full acceptance is still incomplete.

## Iteration: binary scope state and native graph-reference bridge

Added ScopeRecords.h/.cpp and ScopeCodec.h/.cpp. Kind20 ScopeState is a repeatable
service record in COMPILATION_STATE section11 with ID0, keyed by its required
local/builtin owner symbol reference. It does not duplicate the identity of the
Scope subobject with another ObjectID. Cross-record graph validation must reject
multiple states for one owner and handle root state during multi-unit merging.

Payload preserves ordered local member references and original nondecreasing
indices (including zero/equal values), name StringID/reference pairs, ordered local
wildcard import symbols, imported-name maps and six state bits. Framing validates
padding, tags/domains, collection budgets and inactive import state. Native bridge
uses getUnelaboratedNameMap and direct member/import access; no getter forces scope
elaboration. Capture preflights total entries and name bytes before snapshot copies.
Restore checks owner identity, logical string sorting/uniqueness, required targets
and wildcard-import kinds, then delegates atomic linkage/map publication to the
existing ScopeSnapshot adapter. Destination names are arena-owned.

Tests cover index gaps/zero/equality, builtin root-shaped and external name refs,
service record/index behavior, every truncated prefix, invalid flags/padding/order,
shared entry budgets and local member ownership. The native integration test
remaps members/imports across Compilations, destroys producer and name storage,
verifies native lookup/import caches, and rejects duplicate names/members, wrong
import kinds and budgets without publishing scope links. It is not complete unit
or multi-artifact graph validation.

Both sequential full builds passed (records session45807, bridge session4924).
Debug [slcu]: 126 cases / 50,407 assertions passed. CTest: 20/20 in 4.66 seconds.
Schema generator: 23 tests. Strict warning and diff checks passed. Targeted record
ASan/UBSan: 3 cases / 234 assertions; combined codec ASan/UBSan: 4 cases / 263
assertions, detect_leaks=0. Combined run instruments ScopeRecords/Codec/Snapshot
and tests; other native compiler, registry/container and Catch2 remain uninstrumented.
Logs under build/slcu: scope-records-* and scope-codec-{build,tests,ctest,strict,
sanitizer-build,sanitizer-tests}.log. No active build/test session remains.

Next: concrete unit/definition records and remaining native kinds, full semantic
identity collection/restore passes and Compilation state integration. New-context
multi-unit conflicts/root merging, providers, CLI, fresh-process source-free
acceptance and complete sanitizer/fuzz/performance matrix remain mandatory and
unfinished. Goal active, no objective blocker.

## Iteration: concrete compilation unit record and native bridge

Added CompilationUnitRecords.h/.cpp, CompilationUnitCodec.h/.cpp and two focused
unit test files. Schema kind21 CompilationUnit in section7/Object embeds common
symbol state, required Library Reference, optional time scale, usesTimeScale and
anyMembers flags, and optional source ranges for both time declarations. Optional
present-empty ranges remain distinct from absent ranges. Shared TimeScaleIO.h now
handles the identical explicit unit/magnitude encoding used by parser metadata
and validates native unit/definition snapshots; no wire bytes or enum ordinals
were changed for existing metadata records.

The bridge captures without forcing elaboration, resolves receiving library and
common symbol edges, then uses CompilationUnitSnapshotAccess's raw constructor
and SymbolSnapshotAccess. No std import, syntax scan, member insertion or unit
registration occurs. ScopeState and Compilation registration remain separate
phases. Tests retain immutable syntax/source ownership while destroying the
producer Compilation; this is a component round trip, not fresh-process complete
SLCU import. Whole-graph library canonicalization and edge closure remain pending.

Record tests cover every truncated prefix, invalid flags/padding/kinds/library
references, inactive fields, optional ranges, time magnitude rejection, trusted
builtin catalogs, attribute budgets and ObjectID index integration. Native bridge
test covers canonical library remapping, missing library/location failure, and
preservation of declaration state without implicit members or registration.

Both sequential full builds passed (21802 and 59311). Debug [slcu]: 130 cases /
50,609 assertions passed. CTest: 20/20 in 4.62 seconds. Strict warnings with
-fno-exceptions/-fno-rtti and diff checks passed. Targeted sanitizer build session
96665 is still running; poll before claiming its results. Logs are
build/slcu/unit-{records-build,codec-build,codec-tests,codec-ctest,codec-strict,
codec-sanitizer-build}.log.

Next: definition records including parameter alternatives and bind state, remaining
semantic kinds, complete identity collection and restore passes, Compilation state,
provider dependencies, CLI, multi-unit/mixed import and source-free process tests.
Complete sanitizer/fuzz/performance acceptance and final specification audit remain
mandatory and unfinished. Goal active, no objective blocker.

Targeted ASan/UBSan build 96665 and run passed: 4 cases / 202 assertions,
detect_leaks=0. Instrumented CompilationUnitRecords/Codec/Snapshot,
MetadataRecords, SymbolCodec/Records/Snapshot and both new tests; other compiler,
record container/registry and Catch2 code remain uninstrumented. Sanitizer run log:
build/slcu/unit-codec-sanitizer-tests.log. No build/test session remains active for
this iteration. This does not satisfy complete whole-pipeline sanitizer acceptance.

## Iteration: definition parameter declaration payload and typed native bridge

Added ParameterRecords.h/.cpp and ParameterCodec.h/.cpp, registered the nested
ParameterDeclaration schema payload, and added ParameterCodecTests.cpp. These
encode the embedded DefinitionSymbol::ParameterDecl, not ParameterSymbol objects.
All four alternatives (syntax value/type, given value/type) have explicit wire
tags and disjoint active fields. Required/optional type and initializer edges
match the native non-local port rules; syntax attributes, names, source locations
and flags are retained. The codec uses existing Symbol context resolvers and
references, rejects unknown/inactive fields, validates trusted builtin type codes
and enforces attribute/name limits. Restoration checks exact syntax classes and
native type referents, owns names and preserves initializer pointer identities.

Tests round-trip alternatives after producer destruction and pass the restored
parameters into the existing raw DefinitionSymbol factory. Tests also cover all
truncated prefixes, invalid tags/padding/active fields, budgets, missing syntax,
wrong syntax kinds, missing types/initializers and null identities from capture
callbacks. Syntax/source ownership and destination expression construction remain
supplied by the test; no fresh-process full-definition import claim is made.

Initial builds 26572/74747 exposed missing complete Type includes in source/test;
fixed by including the existing Type.h. Final build7109 passed. Strict warning
check63939 passed. Debug [slcu]: 134 cases / 50,793 assertions passed. CTest: 20/20
in 4.77 seconds. Diff check passed. Targeted sanitizer build63721 is running;
poll its existing handle. Logs: build/slcu/parameter-{build,final-build,
verified-build,strict,tests,ctest,sanitizer-build}.log.

Next: enclosing definition records with parent/index, native state enums, modports,
bind metadata and syntax-tree identity, followed by full graph identity/restore
passes and remaining semantic kinds. CLI/providers/mixed and multi-unit import,
source-free acceptance, full sanitizer/fuzz/performance matrix and final audit
remain incomplete. Goal active, no objective blocker.

Targeted sanitizer build63721 and run passed: 4 cases / 184 assertions under
ASan/UBSan, detect_leaks=0. Instrumented ParameterRecords/Codec,
CompilationUnitSnapshot and the parameter tests; remaining native compiler,
reference/registry/container and Catch2 code are uninstrumented. Run log:
build/slcu/parameter-sanitizer-tests.log. No build/test session remains active for
this iteration. Whole-pipeline sanitizer acceptance is still outstanding.

## Iteration: enclosing Definition record with bind state

Added DefinitionRecords.h/.cpp and kind22 Definition in section7/Object, using
CommonSymbol and ParameterDeclaration payloads. Captures wire parent/index,
default net type/library, independent SyntaxTree Object identity, explicit
DefinitionKind/VariableLifetime/UnconnectedDrive codes, flags/time scale,
port/extern syntax, parameter list, modport names and complete BindDirectiveInfo
fields including ordered libraries. Shared decoder entry budget covers nested
parameter attributes and bind libraries. Framing validates enums, flags, padding,
required references and inactive fields without native object construction.
Logical modport sorting/native kinds/ownership remain graph-level checks.

DefinitionRecordTests covers enum combinations, timescale/flags/nested state,
trusted builtins, aggregate budgets, every truncated prefix of bind-bearing
records, malformed fields and ObjectID table lookup. Both builds22898/63166 passed.
Debug [slcu]: 137 cases / 51,153 assertions. CTest: 20/20 in 4.65 seconds. Strict
warnings and diff checks passed. Targeted ASan/UBSan build16783/run passed, 3 cases /
360 assertions, detect_leaks=0; instruments DefinitionRecords, ParameterRecords,
SymbolRecords and tests, with remaining compiler/reference/container/Catch2 code
uninstrumented. Logs: build/slcu/definition-records-{build,final-build,strict,tests,
ctest,sanitizer-build,sanitizer-tests}.log. No active build/test session remains.

Next: typed Definition capture/restore bridge and adoption through existing
Compilation registry, followed by full semantic graph collection/restore and
remaining kinds. New-context merging, CLI/providers, source-free full acceptance,
complete sanitizer/fuzz/performance matrix and final audit remain unfinished.

## Iteration: Definition native codec and registry adoption

Added DefinitionCodec.h/.cpp and DefinitionCodecTests.cpp. Capture preflights
aggregate entry/name budgets before copying snapshots, reuses common symbol and
parameter codecs, and interns library/tree/syntax/semantic edges without forcing
elaboration. Restore validates receiving scope ownership and NetType kind, resolves
canonical libraries and independent tree identity, restores parameters, enforces
modport logical ordering, checks module/port/header/bind/configuration/target syntax
classes, then uses DefinitionSnapshotAccess and SymbolSnapshotAccess. Returned
unique ownership is adopted by the existing DefinitionRegistrySnapshotAccess after
index validation, avoiding normal definition insertion and semantic rescans.

The integration test destroys producer Compilation, decodes wire bytes, restores
an interface's parameters/modports/attributes/bind metadata and adopts that exact
pointer in destination registry. It checks failure on wrong scope/net/syntax kinds,
missing libraries/tree, unsorted modports and capture/restore limits. Syntax/source
owners and destination attribute objects are explicitly supplied by the test;
this is not full fresh-process semantic graph import. Native config syntax checks
were derived from getDefinition's bind consumers (which otherwise contain an
unreachable branch for invalid definition syntax). No checks were disabled.

Builds28766/17999/5982/9796 passed. Initial revised test wrongly assumed a single
config declaration had a CompilationUnitSyntax root; debug/CTest exposed this test
fixture assertion. Corrected to its actual ConfigDeclarationSyntax root. Final
build76440 passed. Debug [slcu]: 138 cases / 51,210 assertions. CTest: 20/20 in
4.77 seconds. Strict warnings53415 and diff check passed. Targeted sanitizer build
15399 is running (previous build93118 predates fixture correction); poll 15399.
Logs: build/slcu/definition-codec-{build,final-build,checked-build,verified-build,
fixture-build,strict,tests,ctest,sanitizer-build}.log.

Next: semantic identity collection and restore orchestration, concrete remaining
symbol/type/expression/statement kinds, complete Compilation state and tree identity
records. Provider resolution, CLI/multi-unit/mixed import, source-free fresh-process
acceptance and complete sanitizer/fuzz/performance matrix remain mandatory and
unfinished. Goal active, no objective blocker.

Final targeted ASan/UBSan build15399 and run passed: 1 case / 57 assertions,
detect_leaks=0. Instrumented DefinitionCodec/Records, CompilationUnitSnapshot,
DefinitionRegistrySnapshot, ParameterCodec/Records, SymbolCodec/Snapshot and test;
other native compiler/reference/container/common record/Catch2 code remains
uninstrumented. Log: build/slcu/definition-codec-sanitizer-tests.log. No build/test
session remains active for this iteration. Full acceptance remains incomplete.

## Iteration: shared semantic ObjectID capture queue

Added ObjectTable.h/.cpp and ObjectTableTests.cpp. Capture-only NativeObject keys
cover native semantic categories with typed pointer discrimination; Type uses
Symbol identity and Scope must use its owning Symbol. A first-encounter queue
assigns one-based local ObjectIDs, preserving repeated edges/cycles without new
entries. Nulls do not consume IDs. Trusted builtin and external references can be
bound before first use, but cannot overwrite locals or conflict with another native
object's identity. Shared identity budget includes nonlocals. Queue reads copy
NativeObject so discovery may safely grow storage. No native pointer hash/address
is emitted or used to select serialization order.

Tests verify Type/Symbol unification, DeclaredType distinction, per-artifact local
numbering, invalid/null/out-of-range identities, nonlocal conflicts and budgets.
DefinitionCodec integration discovers parent and tree through this queue while
leaving builtin net type outside it; repeated capture retains all ObjectIDs. This
is not the complete semantic graph walker, unsupported native kinds do not become
supported merely by belonging to the variant, and import-instance identity remains
to be implemented on the receiving side.

Initial build91530 required the existing SyntaxNode.h declaration for SyntaxList;
fixed the include. Full builds11539 and34981 passed. Debug [slcu]: 141 cases /
51,269 assertions. CTest: 20/20 in 4.78 seconds. Strict warnings39242 and diff check
passed. Targeted sanitizer build46904 is running; poll before claiming results.
Logs: build/slcu/object-table-{build,final-build,tests-build,strict,tests,ctest,
sanitizer-build}.log.

Next: production builtin/provider identity classification and graph queue traversal
with concrete records, including independent tree identity, remaining semantic
kinds and full Compilation state. Complete CLI/mixed/multi-unit/source-free import,
full sanitizer/fuzz/performance matrix and final specification audit remain
mandatory and unfinished. Goal active, no objective blocker.

Targeted sanitizer build46904/run passed: 3 cases / 59 assertions, ASan/UBSan with
detect_leaks=0. Instrumented ObjectTable and tests; DefinitionCodec and other
compiler/record/reference/Catch2 code are uninstrumented in this run. Log:
build/slcu/object-table-sanitizer-tests.log. No build/test session remains active
for this iteration. Complete end-to-end acceptance remains unfulfilled.

## Iteration: fixed canonical builtin symbol catalogue

Added public BuiltinSymbol code enum, explicit schema enum mapping, internal
BuiltinSymbols.h/.cpp and two tests. Seventy Object-domain codes cover root/std,
base/shared signed/unsigned types, net types and gates. Lookup uses receiving
Compilation APIs and the existing shared Builtins registry; it never creates a
second Compilation or reconstructs builtin symbols. Added non-finalizing root
access to the existing CompilationRegistrationSnapshotAccess friend adapter.
Catalogue creation checks missing/conflicting identities, resolves only registered
BUILTIN/Object references, and seeds ObjectTable with canonical nonlocals. A failed
binding may leave a prefix; caller must discard that capture.

Tests round-trip every code across two Compilations, check distinct per-Compilation
root/std/net/gate objects, canonical type pointers, unknown tags/domains/codes,
non-finalization via successful registration snapshots, queue seeding/idempotence,
identity limits and rejection without a trusted catalogue. Gate ports explicitly
remain outside this fixed map. Checked addGateType implementation: emplace does
not replace an existing gate name. Nested std objects, gate-port selectors, system
subroutines/methods, extensions and provider contracts remain outstanding; catalogue
membership is not proof of complete builtin coverage. Shared UInt/ULongInt objects
are distinct from dynamic structural vector-type cache materialization.

Initial build24927 exposed missing complete NetType include, fixed. Full build97735
passed. Debug [slcu]: 143 cases / 51,836 assertions. CTest: 20/20 in 4.65 seconds.
Strict warnings30428 and diff checks passed. Targeted ASan/UBSan build88085/run:
2 cases / 567 assertions passed, detect_leaks=0. Instrumented BuiltinSymbols,
CompilationRegistrationSnapshot, ObjectTable and tests; other native compiler,
reference/registry/container/Catch2 code remains uninstrumented. Logs:
build/slcu/builtin-symbols-{build,final-build,strict,tests,ctest,sanitizer-build,
sanitizer-tests}.log. No build/test session remains active.

Next: checked selectors for remaining builtin objects and production semantic
queue traversal/record restoration, independent SyntaxTree identity records,
remaining semantic kinds and full Compilation state. Provider dependencies,
CLI/multi-unit/mixed/source-free fresh-process acceptance, full sanitizer/fuzz/
performance matrix and final specification audit remain mandatory and unfinished.
Goal active, no objective blocker.


## Iteration: checked builtin gate ports and top-level std declarations

Extended BuiltinSymbol/schema and BuiltinSymbols with 66 gate-port codes and five
std declaration codes: process, semaphore, mailbox, randomize and weak_reference.
Catalogue now contains 141 symbols. Each gate-port selector validates owner gate
name/kind, port ordinal/count/direction and parent scope. Std selectors use existing
getUnelaboratedNameMap, expected SymbolKind and package ownership without triggering
lookup elaboration or generic specialization. Generic class callbacks remain on
receiving native objects; no function pointer is serialized.

Expanded catalogue round-trip tests cover every receiving identity, including
per-Compilation ports/classes/generic definitions/subroutines. Added malformed gate
shape rejection and generic callback tests: catalogue creation leaves mailbox and
weak_reference specialization counts at zero; a later ordinary mailbox default
specialization creates the expected methods through its receiving callback.
Already-created specialization identities, deeper std objects and system
subroutines/methods are explicitly not covered by these fixed codes.

Sequential builds86393 (ports) and22429 (ports plus std) passed. Debug [slcu]:
145 cases / 52,426 assertions. Strict warnings82488 and diff checks passed.
Targeted ASan/UBSan build26583/run: 4 cases / 1,157 assertions passed,
detect_leaks=0. Instruments BuiltinSymbols, CompilationRegistrationSnapshot,
ObjectTable and tests; other native compiler/reference/registry/container/Catch2
code remains uninstrumented. Logs: build/slcu/builtin-selectors-{build,strict,
tests,ctest,sanitizer-build,sanitizer-tests}.log.

Next: system subroutine/method identity mappings, deeper builtin selectors and
production graph capture/restore orchestration with remaining semantic kinds.
Full Compilation state, providers, CLI/mixed/multi-unit/source-free import,
full sanitizer/fuzz/performance matrix and final specification audit remain
mandatory and unfinished. Goal active, no objective blocker.

Final CTest: 20/20 passed in 4.72 seconds (session94770). No active build/test
session remains for this iteration; complete acceptance remains unfinished.

## Iteration: canonical builtin system subroutine and method identities

Added BuiltinSubroutine enum/schema, BuiltinSubroutines.h/.cpp and tests. The pinned
353 entries cover 229 global system subroutines plus 124 receiver-specific methods.
Initial inventory came from the actual Builtins registry using existing wire enum
names; committed codes/descriptors are explicit and are never assigned dynamically
from native enum ordinals or map iteration. Creation checks exact native registry
cardinality, canonical receiving/shared pointers, KnownSystemName, spelling and
unique codes/identities. Equal method names on different receiver kinds stay distinct.

Extended NativeObject with SystemSubroutine and allowed builtin bindings for that
category. Unbound non-null callable pointers are rejected by ObjectTable::reference
rather than becoming local objects; custom C++ callbacks need explicit external
provider identities. This does not implement provider manifests/fingerprints.
Builtin callbacks are resolved from the receiving registry, never serialized as
function pointers. Shared symbol/callable code catalogues coexist without overlap.

Tests resolve every callable code across Compilations, preserve method receiver
identity, reject wrong tags/domains/codes, bind combined builtin catalogues, and
evaluate a saved $clog2 reference after producer destruction (clog2(17)=5). A custom
subroutine is omitted from the builtin catalogue, rejected as a local identity,
and accepted only after explicit external binding.

Builds80015/15818 passed. Debug [slcu]: 148 cases / 54,579 assertions. CTest: 20/20
in 4.71 seconds. Strict warnings45288 and diff checks passed. Targeted ASan/UBSan
build64738/run passed: 3 cases / 2,153 assertions, detect_leaks=0. Instrumented
BuiltinSubroutines, ObjectTable and tests; other native compiler/builtin evaluation,
symbol catalogue/reference/registry/container/Catch2 code remains uninstrumented.
Logs: build/slcu/builtin-subroutines-{build,final-build,strict,tests,ctest,
sanitizer-build,sanitizer-tests}.log. No build/test session remains active.

Next: production semantic graph capture/restore orchestration and independent tree
identity, remaining concrete semantic kinds, deeper std and specialization mapping,
full Compilation checkpoint/state integration. Provider contracts, CLI/mixed/
multi-unit/source-free fresh-process acceptance, complete sanitizer/fuzz/performance
matrix and final specification audit remain mandatory and unfinished. Goal active,
no objective blocker.

## Iteration: addressable SyntaxTree records and owner-qualified state

Added SyntaxTreeRecords.h/.cpp and kinds23..27. SyntaxTree has an ObjectID distinct
from its root SyntaxID and stores root/library/library-unit state in section7.
Parser/preprocessor/options/diagnostic states use required local tree owner IDs and
length-framed existing payloads in sections1/5/1/12 respectively. They are repeatable
ID0 services, not duplicate object identities. Reused existing payload validators;
borrowed state views avoid copying bodies and enforce caller byte limits. Moved the
ObjectId strong alias into the common ID declarations for reuse outside capture.

indexSyntaxTrees validates roots/libraries, owner kinds and exactly one of each
state per tree, rejecting incomplete, duplicate, orphan and wrong-owner records.
It returns record indices for later shared-graph decoding. Existing singleton tree
component codecs remain helpers; production shared native tree restoration and
full metadata-edge checks are still required.

Tests build two independent tree ObjectIDs over one syntax root with distinct flags,
check section roles/zero service IDs/sparse maximum owner ID, borrowed body extents,
byte/tree limits, every truncated prefix, invalid flags/padding, missing roots and
libraries, and states owned by an Attribute instead of a tree. No complete native
multi-tree or full semantic import claim is made by these framing/index tests.

Initial build75457 exposed a missing SlcuRecordKind.h include; fixed. Final build
77890 passed. Debug [slcu]: 151 cases / 55,577 assertions. CTest: 20/20 in 4.81 seconds.
Strict warnings31685 and diff checks passed. Targeted ASan/UBSan build23771/run:
3 cases / 998 assertions passed, detect_leaks=0. Instruments SyntaxTreeRecords and
its tests; other native compiler/component graph/metadata/registry/container/Catch2
code remains uninstrumented. Logs: build/slcu/tree-records-{build,final-build,strict,
tests,ctest,sanitizer-build,sanitizer-tests}.log. No build/test session remains active.

Next: decode/restore addressable trees over shared source/syntax storage, integrate
semantic object queue traversal and full Compilation state, then remaining concrete
semantic kinds and builtin specialization/provider mappings. CLI/mixed/multi-unit/
source-free fresh-process acceptance, full sanitizer/fuzz/performance matrix and
final specification audit remain mandatory and unfinished. Goal active, no blocker.

## Iteration: shared native tree state codec

Added SyntaxTreeCodec.h/.cpp with owner-qualified encode/decode and direct native
restore. Reuses existing parser/preprocessor/options/diagnostic codecs and the raw
SyntaxTree constructor. Tree states keep shared wire IDs, metadata strings are owned,
and restored trees retain one shared arena. Checks owner/kind/index mismatches,
aggregate metadata edge/body-byte limits, required root/library and syntax-only
raw diagnostics. Refactored the single-tree component restore to use this adapter.

Integration test restores two tree objects over one source/syntax graph after the
producer has been destroyed. Confirms root and macro pointer identity, source order,
record byte round-trip with shared strings, rejection of wrong owners/indices and
budgets, and final arena release only after the last restored tree is destroyed.
This is not fresh-process semantic AST import; full unit graph validation remains.

Initial build90186 and test build86161 passed; initial Debug152 cases /55,618
assertions and CTest20/20 (5.07s). Initial targeted ASan/UBSan4 cases /1,039 assertions
passed with detect_leaks=0. Encoder added afterward: final build84936, strict1042
and sanitizer build30237 were running at this checkpoint; final results follow.

Final build84936 and strict1042 passed. Debug [slcu]:152 cases /55,654 assertions.
Final targeted ASan/UBSan:4 cases /1,075 assertions, detect_leaks=0. Instruments
SyntaxTreeCodec, SyntaxTreeRecords, SyntaxTreeGraphCodec, SyntaxTreeSnapshot and
this integration test; remaining compiler/component codecs and Catch2 are linked
uninstrumented. Full-program sanitizer acceptance remains outstanding.
Logs: build/slcu/tree-codec-{build,test-build,final-build,strict,tests,ctest,
sanitizer-build,sanitizer-final-build,sanitizer-tests}.log.

Next: integrate shared tree state with production semantic graph collection and
restore dispatch, complete concrete semantic kinds and Compilation registration,
provider/specialization references, CLI and mixed/multi-unit behavior. Source-free
fresh-process acceptance, full regression/sanitizer/fuzz/performance matrix and
final specification audit remain mandatory. Goal active; no objective blocker.
Final CTest:20/20 passed in4.83s; git diff --check passed. No build/test session
from this iteration remains active.

## Iteration: common semantic object capture dispatch

Added SemanticCapture.h/.cpp and connected it to the library build. Dispatches
local queue items through CompilationUnit, Definition, Attribute, DeclaredType,
Dimension and SyntaxTree codecs. Outgoing semantic edges all use ObjectTable;
scopes emit one owner-qualified service record alongside their symbol. Shared
syntax/source/string/value/tree-state collection uses enclosing graph callbacks.
Capturing a copied queue item permits queue growth without invalidation. Unsupported
concrete kinds/categories return errors; no reached object is silently omitted.
Capture failure invalidates the attempt, including any newly interned data.

Integration coverage walks a growing unit/attribute queue, checks repeated attribute
identity, scope owner and service ID, builtin net type preservation, definition tree
identity and five owner-qualified tree records. Capturing a real variable's declared
type discovers its dimension container while preserving unresolved type/initializer
state. Missing IDs, byte budget failure and an unsupported dynamic type are rejected.
The test does not claim that all reachable kinds or a full artifact are supported.

Initial build20586 exposed string_view concatenation and private scopeOrNull usage;
fixed with explicit string conversion and existing Symbol::as_if<Scope>(). Build73684
then exposed an incomplete Type in the test; added the required Type.h include.
Final build65587 passed. Strict warnings19238 passed. Debug [slcu]:153 cases /55,724
assertions. CTest20/20 passed in4.91s. Targeted sanitizer build63696 is pending at this
checkpoint; final result follows. Logs use build/slcu/semantic-capture-*.

Next: shared native tree-state capture, root/Compilation registration record closure,
remaining concrete symbol/type/expression/statement codecs and phased native restore.
Provider mapping, CLI, mixed/multi-unit behavior, source-free fresh-process acceptance,
full sanitizers/fuzz/performance and specification audit remain mandatory. Goal active;
no objective blocker. No full semantic import or completed RegisteredUnit claim.
Final targeted ASan/UBSan build63696/run passed:1 case /70 assertions,
detect_leaks=0. Instruments SemanticCapture, ObjectTable and the integration test;
underlying native/wire codecs, compiler and Catch2 remain uninstrumented in this
executable. git diff --check passed. No build/test session from this iteration remains
active. Whole-program sanitizer acceptance remains unfinished.

## Iteration: plain VariableSymbol record and native restore

Added VariableRecords and VariableCodec; registered kind28 and connected Variable
capture to SemanticCapture's shared object queue. The record persists CommonSymbol,
required local embedded DeclaredType identity, explicit lifetime/flags and ordered
port backreferences. Decoder validates framing without allocating in its registry
validator, checks trusted builtin references and shares an attribute/port entry
budget. Capture follows raw fields and never requests a type or initializer.

Restore allocates the existing VariableSymbol class, applies common fields/flags,
and exposes its embedded DeclaredType for graph identity registration. DeclaredType
and Scope adapters apply their saved state separately. Port fixups validate all native
target kinds and receiving scopes before calling the existing list insertion API in
reverse order. No public AST header changes or parallel variable representation.
Whole-graph uniqueness/parent checks for embedded identities are still required.

Tests cover every truncated prefix, invalid flags/lifetime/kind/identity, missing
trusted builtin catalogue, port count limits, delayed binding after producer
Compilation destruction, exact port order and duplicates, preflight failure without
partial list mutation, and dispatcher discovery of a real variable's embedded type.
The restore test retains syntax in-process; this is not fresh-process/full-import
acceptance or coverage of VariableSymbol subclasses.

Initial build29973 failed for missing generated wire enum includes; fixed. Build66115
and initial sanitizer25447 exposed a const test fixture mutation; corrected the test's
access to the actual mutable producer symbol. Final build12112 passed. Strict26523
passed. Debug [slcu]:156 cases /55,892 assertions. CTest20/20 passed in4.95s. Targeted
sanitizer rebuild92203 pending at this checkpoint; final result follows.

Next: import symbols/deferred members and remaining concrete semantic kinds, shared
native tree capture and root/Compilation registration record closure, phased complete
native restore, provider contracts and CLI. Mixed/multi-unit/source-free fresh-process
acceptance, full sanitizer/fuzz/performance matrix and final specification audit remain
mandatory and unfinished. Goal active, no objective blocker.
Final targeted ASan/UBSan build92203/run passed:3 cases /162 assertions,
detect_leaks=0. Instruments VariableCodec, VariableRecords and VariableTests;
remaining compiler/native/graph codecs and Catch2 are linked uninstrumented.
Whole-program sanitizer acceptance remains unfinished. git diff --check passed.
Logs: build/slcu/variable-{build,test-build,final-build,strict,tests,ctest,
sanitizer-build,sanitizer-final-build,sanitizer-tests}.log. No build/test session
from this iteration remains active.

## Iteration: explicit and wildcard package import state

Added ImportSnapshot, ImportRecords and ImportCodec. Narrow friends in the existing
MemberSymbols classes expose only their raw import caches. PackageImport kind29
preserves common symbol state, names, initialized status and cached package/member
references, including initialized-null failures. No lazy lookup accessor is called
by capture/restore. Restore validates receiving package ownership and common edges,
copies names into Compilation storage and preserves deferred versus completed state.
SemanticCapture now dispatches both import kinds through the shared identity queue.

Tests exercise deferred, resolved, missing-package and missing-member states through
wire records after producer destruction. Cached results are queried before parent
publication, so lookup replay would assert; deferred cases are then attached and
resolve normally. Tests also cover all truncated prefixes, boolean/padding errors,
impossible cache combinations, string limits, missing builtin catalogue and wrong
cached package target kind. A real variable compilation-unit closure now traverses
its implicit std import, variable, declared type, dimensions and scope without type
binding. The dimension fixture now preserves the actual syntax-field anchor.

Build56395 is rebuilding dependents of MemberSymbols.h; tests were added afterward
and require the follow-up build. Strict88885 passed and test syntax27765 passed before
the final dimension-fixture adjustment. Targeted sanitizer build56598 is active at
this checkpoint. Actual final build/test results follow; no acceptance claim yet.

Remaining: other symbol/type/expression/statement codecs, deferred members, complete
shared syntax/source collection, root/Compilation record closure and phased restore,
provider contracts/CLI, mixed/multi-unit/source-free fresh-process acceptance and full
sanitizer/fuzz/performance matrix. Goal active, no objective blocker.
Initial targeted sanitizer run56598 failed fixture assertions: unknown-package/member
lookups were given an empty SourceLocation, which Compilation::addDiag rejects.
Corrected the fixture to use a real SourceManager buffer/location and retain it across
producer/destination checks. Sanitizer rebuild75243 is active; build56395 remains
running. No test was disabled and no lookup diagnostic behavior was changed.
Targeted sanitizer rebuild75243/run passed after fixture correction:2 cases /874
assertions, detect_leaks=0. Instruments ImportSnapshot, ImportCodec, ImportRecords
and ImportTests; other compiler/graph codecs and Catch2 remain uninstrumented.
Full build56395 still active; no overlapping replacement build was started.
Full dependency rebuild56395 completed successfully. Follow-up build96235 adds the
new ImportTests source and picks up final fixture changes; no concurrent full build.
Final build96235 passed. Debug [slcu]:158 cases /56,783 assertions. CTest20/20 passed
in4.78s. Strict88885 and git diff --check passed. Targeted ASan/UBSan result remains
2 cases /874 assertions with the instrumentation limits above. Logs use
build/slcu/import-{build,final-build,strict,test-syntax,tests,ctest,sanitizer-build,
sanitizer-final-build,sanitizer-tests}.log. No build/test session from this iteration
remains active. Next concrete kind: DeferredMemberSymbol with its saved syntax and
ScopeSnapshot's original reserved SymbolIndex intervals; full goal remains unfinished.

## Iteration: deferred member records and native Scope restore hook

Added DeferredMemberSnapshotAccess in Scope.cpp, keeping its internal class private.
A shared accepted-syntax-kind predicate guards ordinary deferred insertion and raw
restore. The adapter preserves the operation node separately from optional common
symbol syntax; it allocates the same native class without addMembers, deferred-member
insertion, countMembers or elaboration. ScopeSnapshot supplies the saved member indices
and flags directly. Added DeferredMemberRecords/Codec and kind30, and connected the
kind to SemanticCapture's shared object queue.

Integration test captures a real deferred continuous assignment between existing
neighbor symbols, destroys the producer, restores the placeholder and original scope
indices, and compares ordinary later expansion order/indices with the original scope.
The trailing member keeps its original index. Syntax remains alive in-process and
neighbor fixture variables are reconstructed for this component test; no complete
semantic graph/new-process acceptance is claimed. Framing tests check all truncated
prefixes, trailing bytes, missing syntax, wrong kind and attribute budgets. Native
restore rejects missing/unsupported syntax and capture rejects non-deferred symbols.

Build28517 and final build33468 passed. Strict72030 passed (including Scope.cpp).
Debug [slcu]:160 cases /56,882 assertions. CTest20/20 passed in4.78s. Targeted sanitizer
build15823 is still active at this checkpoint; final result follows. git diff --check
passed before documentation update.

Next: further concrete symbol/type codecs, complete shared source/syntax collection,
root/Compilation registration record closure, phased graph restore and contextual
validation of deferred operations/index capacity. Providers, CLI/mixed/multi-unit and
source-free fresh-process acceptance, whole-program sanitizers/fuzz/performance and
final specification audit remain mandatory and unfinished. Goal active, no blocker.
Targeted ASan/UBSan build15823/run passed:2 cases /99 assertions, detect_leaks=0.
Instruments Scope.cpp (including the native deferred adapter and ordinary scope
elaboration), DeferredMemberRecords/Codec and DeferredMemberTests. Other compiler/
component code and Catch2 remain uninstrumented; full-program acceptance is pending.
Final git diff --check passed. Logs: build/slcu/deferred-{build,final-build,strict,
tests,ctest,sanitizer-build,sanitizer-tests}.log. No build/test session from this
iteration remains active.

## Iteration: package state, export caches and wire/native bridge

Added PackageSnapshotAccess with narrow PackageSymbol friend access. Preserves
common symbol data, default net type/lifetime, time scale/usage, export-all, ordered
export declaration syntax, optional map presence and resolved status. Reused the
existing ScopeSnapshot logical map capture/validation/restore code by extracting
shared helper functions, preserving sorted logical keys and Compilation-owned key
storage. Pending export maps stay empty/pending; populated caches are copied without
resolveExports/findForImport or member rebuilding.

Added PackageRecords/Codec and kind31, plus SemanticCapture package dispatch followed
by its normal scope-state capture. Wire format validates flags, references, time and
lifetime fields, shared attribute/declaration/map budgets, required IDs, absent versus
empty maps and impossible pending-cache states. Restore checks actual syntax/NetType/
Package targets and receiving ownership, then applies the native package factory.

Tests cover absent, explicit-only, wildcard-only and combined maps; pending and
resolved exports; source-order declarations; timescale/lifetime/flags; cached receiving
std identities after producer destruction; later ordinary resolution of pending
exports; malformed map presence/order/kinds and limits; every truncated wire prefix
and missing builtin catalogue. Syntax remains alive in-process; this is component
coverage, not full source-free semantic import.

Initial build19753 exposed one leftover restoreNames call in the extracted scope map
helper; fixed to restoreSymbolNames. Build64902 is rebuilding header dependents.
Strict4229 (native helpers) and41543 (package native/wire codecs) passed. Test syntax
17517 exposed optional<ScopeSnapshot::Imports>::emplace trait failure; changed fixture
to the existing aggregate assignment idiom. Sanitizer build95549 active at this
checkpoint. Follow-up build must pick up added wire sources/schema and final tests.

Remaining: further concrete semantic kinds, full shared syntax/source collector,
root/Compilation registration record closure, complete phased restore and contextual
graph validation, providers/CLI/mixed/multi-unit behavior, source-free fresh-process
acceptance, full sanitizer/fuzz/performance matrix and final specification audit.
Goal active, no objective blocker.
Dependency build64902 completed. Follow-up build87262 is incorporating kind31,
PackageRecords/Codec, package dispatch and final tests. Added a dispatcher test that
walks a real registered package unit's local closure while leaving exports unresolved.
Targeted ASan/UBSan build95549/run passed:3 cases /402 assertions, detect_leaks=0.
Instruments PackageSnapshot, ScopeSnapshot's shared map helpers, PackageRecords/Codec
and package tests; remaining compiler/component code and Catch2 are uninstrumented.
Final full tests are pending; no full-program sanitizer claim.
A final native-kind audit added rejection of non-PackageDeclaration common syntax
on restored packages (null syntax remains allowed for native synthetic packages).
Added a negative test using module syntax. Sanitizer rebuild31873 and final strict
check are active; build87262 still running and will need one incremental pass for
this late validation change. No full build was restarted or overlapped.
Build87262 passed. Incremental build61480 is incorporating the final package syntax
kind guard and its test. Final strict76132 passed. Final targeted ASan/UBSan
build31873/run passed:3 cases /403 assertions (same instrumentation limits above).
Full Debug/CTest results still pending on the final executable.
Final build61480 passed. Debug [slcu]:163 cases /57,298 assertions. CTest20/20 passed
in4.79s. Final strict and targeted sanitizer results above remain current. git diff
--check passed. Logs use build/slcu/package-snapshot-* and build/slcu/package-*
(build/final-build/checked-build/strict/test-syntax/tests/ctest/sanitizer variants).
No build/test session from this iteration remains active. Package registration in
Compilation and complete semantic graph restoration are still required; kind31 and
these tests do not establish full SLCU acceptance.

## Iteration: variable embedded-type ownership validation

Added indexVariables to VariableRecords. It checks each variable's required local
DeclaredType target, validates its reverse parent edge and rejects any extra type
claiming the same variable. Returned groups retain original sparse ObjectIDs and
record indices for allocation/fixup phases. No native object is allocated or rebound.
Variable count and aggregate attribute/port counts are bounded across the index.
Other declared-type owner kinds and general graph/reference validity remain separate.

Tests build actual record tables with sparse IDs (including UINT64_MAX), then reject
missing targets, wrong record kinds, mismatched parents, shared embedded targets,
extra reverse claims and aggregate/count budget violations. This establishes the
variable relation only, not whole-artifact graph completeness.

Initial build61961 and strict19947 passed. Final test build23654 and targeted sanitizer
build77575 are active at this checkpoint. Actual test results follow. Full graph
collector/restore integration, remaining concrete kinds, Compilation registration,
CLI/provider/mixed-unit behavior and complete acceptance matrix remain mandatory.
Goal active, no objective blocker.
Final build23654 passed. Debug [slcu]:164 cases /57,352 assertions. Targeted ASan/UBSan
build77575/run passed:4 cases /216 assertions, detect_leaks=0. Instruments
VariableRecords and VariableTests; native compiler, other codecs, record container
and Catch2 remain uninstrumented. Final strict and git diff --check passed.
Logs use build/slcu/variable-owners-* (build/final-build/strict/tests/ctest/sanitizer
variants). No build/test session from this iteration remains active.
Final CTest:20/20 passed in4.77s. Whole-program sanitizer and full SLCU acceptance
remain unfinished; goal remains active.

## Iteration: declared-type link graph validation

Added validateDeclaredTypeLinks to DeclaredTypeRecords. Checks sparse local targets,
rejects wrong/missing target kinds and self-links, and uses an iterative traversal
with memoized tail depths to detect cycles and bound active getType dependency chains.
A cached type stops active traversal exactly as native getType does; retained dormant
links still require valid targets. External dependencies remain a provider validation
boundary, not a claim that arbitrary cross-artifact cycles are safe.

Tests use actual record tables for sparse maximum IDs, missing/wrong-kind targets,
uncached cycles, cache-terminated cycles, cached self/missing targets, count/depth
limits and a 4096-record chain in leaf-first order (checking already-visited tails).
No semantic type resolution occurs during validation.

Initial build70944 and strict15362 passed. Final test build32189 and sanitizer
build70819 active at this checkpoint; actual final results follow. Full semantic
collector/restore integration, remaining concrete kinds, Compilation registration,
provider/CLI/mixed-unit paths and all full acceptance gates remain unfinished.
Goal active, no objective blocker.
Final build32189 passed. Debug [slcu]:165 cases /61,498 assertions. Targeted ASan/UBSan
build70819/run passed:4 cases /4,306 assertions, detect_leaks=0. Instruments
DeclaredTypeRecords and DeclaredTypeRecordTests; native compiler, remaining codecs,
container and Catch2 are linked uninstrumented. Strict and git diff --check passed.
Logs use build/slcu/declared-links-* (build/final-build/strict/tests/ctest/sanitizer
variants). No build/test session from this iteration remains active.
Final CTest:20/20 passed in5.24s. Full SLCU acceptance remains unfinished and the goal
remains active.

## Iteration: native value-parameter checkpoint state

Added ParameterSymbolSnapshotAccess and its narrow friendship in ParameterSymbol.
Capture preserves local/port flags, default declarator syntax, cached ConstantValue,
implicit-string and pending-coercion state, and config/genvar provenance without
evaluating values. Active parameter evaluation and DeclaredType binding are rejected.
Restore uses the native ParameterSymbol constructor and common symbol adapter, then
assigns saved private state directly. Embedded DeclaredType, port references and scope
placement remain explicit separate graph phases, not reconstructed from syntax.

Tests destroy the producer before restoring deferred initialization, pending cached
value coercion, implicit strings and failed cached values. Ordinary post-restore
queries verify deferred behavior; malformed cache and syntax combinations reject.
These are native component tests retaining syntax in process, not fresh-process SLCU
acceptance. ParameterSymbol wire records and capture dispatch are the next step;
Definition::ParameterDecl's existing codec is not a substitute.

Build31732 and follow-up17182 passed. Debug [slcu]:168 cases /61,560 assertions.
CTest20/20 passed in5.48s. Strict compilation36030 and git diff --check passed.
Targeted ASan/UBSan build20045/run passed:3 cases /62 assertions, detect_leaks=0.
Instruments ParameterSymbolSnapshot, DeclaredTypeSnapshot and the new tests; native
compiler, other codecs and Catch2 remain linked uninstrumented. Logs use
build/slcu/parameter-symbol-*; no session from this iteration remains active.
Full graph restoration, remaining kinds, Compilation registration, CLI/providers,
mixed-unit behavior and complete sanitizer/performance acceptance remain mandatory.
Goal active, no objective blocker.

## Iteration: binary value-parameter records

Registered ParameterSymbol as kind32 in the AST section. Its payload stores the common
symbol prefix, required embedded DeclaredType ID, nullable default declarator SyntaxID
and cached ValueID, six checkpoint bits and ordered port backreferences. Cached invalid
values remain distinguishable from absent caches. Unknown/reserved flags, malformed
references and cache-dependent bits without a value reject; attribute and port counts
share a decode budget. Uses existing SymbolRecords, RecordIO and Reference validation.

Tests cover all64 flag combinations, cache absence rules, exact identities and repeated
port edges, truncations, trailing/reserved bytes, wrong symbol kinds, zero required IDs,
trusted builtin validation and the production typed-record/index registry with a sparse
maximum ObjectID. This is wire framing coverage, not native-to-wire graph restoration.
ParameterSymbolCodec, shared ValueSymbol port fixups, embedded-owner indexing and
SemanticCapture dispatch remain the next implementation steps.

Strict67398 passed. Targeted ASan/UBSan build13270/run passed:4 cases /919 assertions,
detect_leaks=0. Instruments ParameterSymbolRecords, ParameterSymbolSnapshot,
DeclaredTypeSnapshot and their tests; other linked components remain uninstrumented.
Full build40423 is still active; final Debug/CTest results will be recorded below.
Full SLCU acceptance remains unfinished. Goal active, no objective blocker.
Build40423 and final follow-up1333 passed. Debug [slcu]:169 cases /62,417 assertions.
CTest20/20 passed in5.42s. git diff --check passed; strict and targeted sanitizer
results above remain current. Logs use build/slcu/parameter-record-* (build,
final-build, strict, tests, ctest and sanitizer variants). No build/test session from
this iteration remains active. Next: connect the ParameterSymbol record to native
capture/restore and the shared identity queue, preserving ValueSymbol backreferences
and validating its embedded DeclaredType ownership before allocation/fixup.

## Iteration: parameter native/wire bridge and semantic capture

Added ParameterSymbolCodec with typed syntax/value callbacks and shared SymbolCodec
mapping. It preserves cached/deferred state through ParameterSymbolSnapshotAccess,
requires a local embedded DeclaredType identity, and leaves binding/coercion and
parent/type/port publication to their normal later phases. SemanticCapture now emits
ParameterSymbol records and discovers embedded types through the shared ObjectTable.

Moved variable-specific port fixups into ValueSymbolCodec and added shared bounded
port capture. Both variable and parameter paths use the same implementation; all
port targets are validated before native list mutation and original order/repetitions
are preserved. No parallel parameter-specific list infrastructure was introduced.

New tests restore parameter/DeclaredType bytes after destroying the producer, verify
initially deferred evaluation and the later ordinary value result, preserve cached
integer bytes without coercion, reject missing/nonlocal identities and resource
limits, and verify shared parameter port fixups. SemanticCapture walks a real unit
containing a deferred parameter, including its type/dimensions and implicit std import.
Syntax remains retained in-process in these component fixtures; full source-free
new-process acceptance is still outstanding.

Initial build22666 passed. Test builds3100/2734 failed on fixture pointer syntax and
an incorrect integer decoder call; both were fixed. A run against the older executable
was not used as final evidence. Final build26486 passed. Debug [slcu]:172 cases /
62,502 assertions. Strict59241 and git diff --check passed. Sanitizer build4255 passed;
run and CTest94312 final results follow. Logs use build/slcu/parameter-codec-*.
Next: shared embedded DeclaredType ownership validation covering parameters and
variables, then remaining concrete symbol/type codecs and full restore allocation /
fixup/registration. All CLI/provider/mixed-unit/performance acceptance remains required.
Goal active, no objective blocker.
Final CTest:20/20 passed in5.51s. Targeted ASan/UBSan:7 cases /286 assertions,
detect_leaks=0. Instruments ParameterSymbolCodec, ParameterSymbolSnapshot,
ValueSymbolCodec, VariableCodec and parameter/variable tests; record codecs, native
compiler and Catch2 remain linked uninstrumented. No build/test session from this
iteration remains active. Full SLCU acceptance remains unfinished.

## Iteration: shared embedded declared-type owner validation

Moved the variable-only index into DeclaredTypeRecords as indexDeclaredTypeOwners.
The shared pass handles Variable and ParameterSymbol records, validates required
local DeclaredType targets and reverse parents, and rejects extra types claiming an
indexed owner. Sparse ObjectIDs and owner/type record indices are retained for later
allocation/fixup. Owner count and aggregate attribute/port limits apply across both
kinds. The old variable-specific API and duplicate ownership logic were removed.
Other concrete owner kinds and complete graph edge closure remain separate work.

Existing variable ownership tests now exercise the shared pass. New mixed-owner tests
cover both valid groups, sparse maximum IDs, missing/wrong-kind targets, wrong parents,
extra reverse claims, two owners sharing a target and combined count/edge limits.
No native objects are allocated and no type resolution takes place in this pass.

Build17096 and final55833 passed. Debug [slcu]:173 cases /62,549 assertions.
Strict26273 and git diff --check passed. Sanitizer build20863 passed; sanitizer run
and CTest21327 final results follow. Logs use build/slcu/type-owners-*.
Next concrete coverage: TypeParameterSymbol and TypeAliasType. The native type-parameter
constructor creates and parents an alias and links its target automatically; restoration
must preserve the saved alias identity without creating a replacement. TypeAliasType
also carries Type's canonical cache, forward declarations and interface-based state,
so common Type state must be addressed alongside its concrete codec. Remaining full
semantic graph/import/CLI/provider/mixed-unit/performance gates stay mandatory.
Goal active, no objective blocker.
Final CTest:20/20 passed in5.35s. Targeted ASan/UBSan:9 cases /4,569 assertions,
detect_leaks=0. Instruments DeclaredTypeRecords, VariableRecords,
ParameterSymbolRecords and declared-type/variable tests; native compiler, remaining
codecs, record container and Catch2 remain linked uninstrumented. No build/test
session from this iteration remains active. Full SLCU acceptance remains unfinished.

## Iteration: native type cache and alias state

Added TypeSnapshotAccess for common symbol fields and the raw canonical cache. It
captures without alias resolution, rejects alias-valued canonical caches indicating
in-progress resolution, and requires non-alias self identities to be remapped to the
receiving object. Restore validates constructor cache state and scoped referent
ownership before applying the existing SymbolSnapshot adapter and cache assignment.

Added TypeAliasSnapshotAccess for visibility, first forward declaration and the
interface-based declaration flag. It checks active declared-type binding, allocates
the native alias constructor and restores type/cache fields directly. Embedded
DeclaredType, scope links and forward-chain nodes remain explicit later graph phases.
Only narrow friendships were added to Type and TypeAliasType; no reparsing or alias
resolution is used by these adapters. Wire codecs and TypeParameterSymbol's special
alias-identity factory are still pending.

Tests cover deferred typedef binding after producer destruction, preserved cached
canonical identity without touching the empty embedded type, receiving forward edges,
interface-based flags without dotted lookup, non-alias self remapping, malformed
cache/visibility/kind states and foreign scoped references. Syntax is retained in
process for these native component tests; full new-process acceptance remains open.
Strict75156 passed. Full build30365 and targeted sanitizer build96869 are active;
actual completed results will be recorded below. Goal active, no objective blocker.
Targeted ASan/UBSan build96869/run passed:4 cases /58 assertions, detect_leaks=0.
Instruments TypeSnapshot, TypeAliasSnapshot and their tests; native compiler,
DeclaredTypeSnapshot, other codecs and Catch2 remain linked uninstrumented.
Full build30365 remains live, rebuilding public-Type-header dependents. Do not start
an overlapping build; final test compilation and Debug/CTest results are pending.
Full build30365 and final test build55195 passed. Debug [slcu]:177 cases /62,607
assertions. CTest20/20 passed in5.34s. Strict and targeted sanitizer results above
remain current; git diff --check passed. Logs use build/slcu/type-alias-*.
No build/test session from this iteration remains active. Next: TypeAlias wire codec
and TypeParameter native allocation with an explicit existing alias identity, followed
by allocation/fixup separation for cyclic semantic references. The current native
alias factory expects remapped referents to exist; it is not the full graph allocator.
Full SLCU acceptance remains unfinished and the goal remains active.

## Iteration: alias wire bridge and preallocated-object fixups

TypeAliasSnapshotAccess can now apply state to an already allocated alias, preserving
its address and embedded targetType. The convenience allocating factory delegates to
this path. A test restores two preallocated aliases and their declared-type links in
separate phases before ordinary canonical resolution, with no replacement objects.

Added TypeAlias record kind33, explicit Visibility wire codes and TypeAliasCodec.
The payload includes common symbol state, required embedded targetType ID, nullable
canonical and first-forward references, visibility and the interface-based flag.
Decoder resolves canonical edges only to non-alias Type objects and forward edges to
ForwardingTypedefSymbol. Capture uses raw snapshots and typed callbacks, not semantic
resolution. SemanticCapture now handles TypeAlias and shares all identities with its
normal ObjectTable. indexDeclaredTypeOwners also covers aliases with the same reverse
ownership checks and aggregate budgets used by parameters and variables.

Tests cover deferred typedef bytes and embedded DeclaredType restoration after producer
destruction, cached canonical/forward remapping, malformed native targets, every
visibility code, truncation/padding/boolean violations, trusted references, ownership
and resource limits. A real registered typedef unit's local semantic closure is walked
without resolving its type. Syntax and source storage remain retained in-process in
these component fixtures; full source-free new-process acceptance is still pending.

Build71854 (fixup) and37671 (codec/schema) passed. Initial strict55875 failed on fixture
uses of the ValueSymbol-only getDeclaredType API; tests now use the alias's actual
embedded targetType. Final build6832 and strict6145 passed. Debug [slcu]:181 cases /
62,854 assertions. CTest28265 and sanitizer build78276 are still active; final results
follow. Logs use build/slcu/alias-fixup-* and build/slcu/alias-codec-*.
Next: TypeParameterSymbol factory preserving an existing alias, and ForwardingTypedef
record coverage. Full graph allocation/fixup/registration, other kinds, CLI/providers,
mixed-unit behavior and all performance/full-sanitizer acceptance remain mandatory.
Goal active, no objective blocker.
Final CTest:20/20 passed in5.46s. Targeted ASan/UBSan build78276/run passed:8 cases /
289 assertions, detect_leaks=0. Instruments TypeAliasCodec, TypeAliasRecords,
TypeAliasSnapshot, TypeSnapshot, DeclaredTypeRecords and alias tests; native compiler,
other codecs, container and Catch2 remain linked uninstrumented. git diff --check
passed. No build/test session from this iteration remains active. Full SLCU acceptance
remains unfinished; the goal remains active.

## Iteration: type parameter allocation with preserved alias identity

Added TypeParameterSnapshotAccess and a private TypeParameterSymbol RestoreTag
constructor. Capture preserves the existing alias identity, common symbol state,
local/port flags, type restriction and default data-type syntax, rejecting active
DeclaredType binding. Restore accepts an already allocated receiving alias and does
not construct another alias or alter its name, syntax, parent or target link.
The embedded targetType starts empty; its saved flags and state are applied by the
existing DeclaredType snapshot phase instead of recomputing language-version flags.

Tests restore a real type parameter and its preallocated alias after producer
destruction, then apply both embedded DeclaredTypes and their link before normal
canonical resolution. They cover all six restrictions, local/port flags, name
ownership, untouched supplied alias state, malformed syntax/restriction/kind/null
edges and foreign scoped aliases. These are native in-process component tests with
retained syntax, not source-free new-process SLCU acceptance.

Strict73697 passed. Full build16639 and targeted sanitizer build19920 are active;
final tests and results follow. Logs use build/slcu/type-parameter-*.
Next: TypeParameter wire/native codec and alias/embedded ownership graph validation,
plus ForwardingTypedef record coverage. All remaining concrete kinds, full graph
allocation/fixup/registration, CLI/providers, mixed units and complete acceptance
remain mandatory. Goal active, no objective blocker.
Targeted ASan/UBSan build19920/run passed:3 cases /109 assertions, detect_leaks=0.
Instruments TypeParameterSnapshot and its tests; the new native constructor and
remaining compiler/codecs/Catch2 are linked uninstrumented. Full build16639 is still
live; final Debug/CTest remain pending.
Architectural follow-up: a type parameter's alias has a parent scope but is not a
scope member. Existing ScopeState member restoration cannot recover that non-member
parent/index, and CommonSymbol deliberately omits them. Preserve this state explicitly
in the graph (including wire capture/fixup) before treating TypeParameter wire support
as complete; do not infer it from a new ordinary constructor or silently drop it.
Full build16639 and final17213 passed. Debug [slcu]:184 cases /62,963 assertions.
CTest20/20 passed in5.30s. Strict and targeted sanitizer results above remain current;
git diff --check passed. No build/test session from this iteration remains active.
ScopeSnapshot currently requires members to be unparented before it publishes them.
Any general parent/index fixup must respect that ordering: restore member lists first,
then validate matching member attachments and apply non-member attachments without
adding them to the member list or renumbering indices. Full SLCU acceptance remains
unfinished and the goal remains active.

## Iteration: native symbol parent/index fixups

Added SymbolScopeSnapshot and restoreSymbolScopes alongside ScopeSnapshot. The batch
pass runs after member-list restoration: existing parent/index pairs must match exactly;
unattached symbols receive saved attachments without entering member lists or name maps.
It preserves indices for unparented symbols too. Duplicate/null targets, foreign scopes,
conflicting restored members and malformed sibling ownership reject before mutation.

Proposed scope attachments are validated together with existing ancestry using an
iterative traversal with cached tail depths. Cycles, excessive depth and a combined
fixup/ancestor-entry budget reject the whole batch. No semantic lookup/elaboration
or ordinary addMember path is invoked. The wire metadata and capture dispatch for
these attachments are still required.

Tests cover hidden aliases, unchanged scope members/names, exact member validation,
maximum indices, null-parent indices, all-or-nothing failures, foreign scopes,
duplicate targets, self/multi-node cycles, cached-tail depth and existing ancestry.
The real TypeParameter restore fixture now captures/remaps the hidden alias attachment
and applies it through this shared pass instead of manually calling setParent.

Build8997 and final33527 passed; strict13163 and git diff --check passed. Debug [slcu]
results and final sanitizer/CTest follow. Logs use build/slcu/symbol-scopes-*.
Next: wire parent/index metadata integrated with SemanticCapture and graph validation,
then TypeParameter codec and forward typedef records. Complete graph import/registration,
remaining kinds, CLI/providers, mixed units and full acceptance remain mandatory.
Goal active, no objective blocker.
Final Debug [slcu]:187 cases /63,007 assertions. CTest20/20 passed in5.31s.
Targeted ASan/UBSan build27619/run passed:9 cases /202 assertions, detect_leaks=0.
Instruments ScopeSnapshot, TypeParameterSnapshot and their tests; other codecs,
native compiler and Catch2 remain linked uninstrumented. No build/test session from
this iteration remains active. Full SLCU acceptance remains unfinished.

## Iteration: symbol parent/index wire service and capture integration

Registered SymbolScope service kind34 in the scope section. Its 32-byte payload has
local owner ObjectID, nullable Object parent reference, exact uint32 index and reserved
padding. Framing rejects zero owners, self-parent edges, malformed references and
padding/trailing bytes. Typed decode checks trusted builtin identities. The record
has no independent object identity and does not replace ScopeState membership data.

ScopeCodec captures attachments without semantic queries and decodes them into
SymbolScopeRestore using a mutable local Symbol resolver and a typed Scope parent
resolver. No native mutation happens during decode. SemanticCapture now emits an
attachment beside every local Symbol, including null-parent symbols, and discovers
parent identities through the existing ObjectTable. Its byte budget includes the
additional service record. Existing native batch restoration applies these records
after scope member lists.

Tests cover null/local/builtin/external parents, maximum indices, wire truncations,
padding, self edges and the production service registry. A hidden alias attachment
round-trips through bytes after producer destruction and restores without changing
member lists. Tests reject missing/non-scope referents and invalid capture identities.
SemanticCapture tests verify owner IDs and queued parent scopes for emitted services.
Whole-image owner coverage/uniqueness and agreement with ScopeState records remain
required before allocation; native batch checks do not replace that wire-level pass.

Build3412 and final build passed. Strict90206 and git diff --check passed. Debug [slcu]
results and final sanitizer/CTest follow. Logs use build/slcu/symbol-scope-wire-*.
Next: validate the complete attachment/membership index, then TypeParameter wire codec
and ForwardingTypedef records. Full graph importer/registration, other kinds,
CLI/providers, mixed units and complete acceptance remain mandatory.
Goal active, no objective blocker.
The first Debug/CTest run used stale ScopeRecordTests/ScopeCodecTests objects: compilation
had read those files before the new cases were appended, but completed after their
source mtimes. A test-list check exposed the two missing cases. Both files were
retouched and rebuilt after the active build ended (build1358); the executable now
lists both new cases. Earlier incomplete test counts are not final evidence.
Final Debug [slcu]:189 cases /63,227 assertions. Final CTest20/20 passed in5.24s.
Targeted ASan/UBSan build42101/run passed:7 cases /620 assertions, detect_leaks=0.
Instruments ScopeRecords, ScopeCodec, ScopeSnapshot, SemanticCapture and their record,
codec and capture tests; other codecs, native compiler, container and Catch2 remain
linked uninstrumented. git diff --check passed. No build/test session from this
iteration remains active. Full SLCU acceptance remains unfinished.

## Iteration: local symbol attachment and membership index

Added indexSymbolScopes to ScopeRecords. It requires exactly one SymbolScope service
for each local symbol, validates local parent and ScopeState owner kinds, requires
ScopeState coverage for local scopes, rejects duplicate owners and multiply owned
members, and matches each member's parent/index to its attachment. Hidden symbols
may have parents without appearing in member lists. Sparse IDs and original record
indices are retained for subsequent allocation and fixups.

An iterative traversal rejects cycles and bounds local attachment depth, including
already visited ancestor tails. Symbol counts and aggregate scope-state/list counts
are bounded. Builtin/external referent kinds and cross-provider ancestry remain a
receiving-context validation boundary; unrelated symbol edges are outside this pass.
The schema generator derives symbol classification from CommonSymbol payload fields
and validates explicit scope flags, avoiding another hand-maintained kind switch.

Tests cover valid member/hidden-alias groups, sparse maximum IDs, missing/duplicate
attachments and scope states, wrong owner/parent kinds, parent/index disagreement,
missing and duplicate members, depth/count budgets and multi-scope cycles. A real
SemanticCapture unit closure round-trips through record tables and passes this index.
Generator tests reject non-symbol scope classifications and non-boolean scope flags.

Build50097 and final56721 passed. Strict95169 and git diff --check passed. Generator
suite:25 tests passed. Debug and targeted sanitizer results plus CTest follow. Logs
use build/slcu/scope-index-*. Next: TypeParameter wire/native codec and alias ownership
validation, then forward typedef coverage and remaining concrete kinds. Full importer,
registration, CLI/providers, mixed units and complete acceptance remain mandatory.
Goal active, no objective blocker.

Final scope-index results: Debug [slcu] 190 cases /63,329 assertions passed; CTest20/20 passed in5.29s. Targeted ASan/UBSan 5 cases /516 assertions passed (ScopeRecords and ScopeRecordTests instrumented, other components uninstrumented; detect_leaks=0). Final git diff --check passed.

## Iteration: type parameter wire and native bridge

Added TypeParameter record kind35 with explicit ForwardTypeRestriction codes, common
symbol fields, local target DeclaredType and TypeAlias IDs, nullable default type syntax,
and local/port flags. Record validation rejects missing/colliding local IDs, unknown
restrictions, wrong symbol kinds, noncanonical booleans, padding, truncation and trailing
bytes. The codec uses the existing raw TypeParameterSnapshot factory and a dedicated
mutable local-symbol resolver for the preallocated alias; no replacement alias, type
binding or scope insertion occurs. SemanticCapture now discovers type parameters and
their aliases through ObjectTable. indexDeclaredTypeOwners includes their targetType.

New tests exercise all six restrictions and four flag combinations, malformed framing,
attribute/name limits, byte restoration after producer destruction, preserved alias
identity and invalid typed resolvers. The real unit capture fixture now traverses a
`parameter type T = int;` closure without resolving its type. Syntax is retained by
these component fixtures; these are not fresh-process full-import acceptance tests.

Schema generator tests:25 passed. Full build67808 is running; Debug/CTest and sanitizer
results remain pending. Logs use build/slcu/type-parameter-codec-*. Next: validate the
unique alias ownership and retained target link, add forward typedef closure coverage,
then continue concrete factories and complete importer/registration/CLI/providers.
The goal remains active; complete acceptance and performance measurements are pending.

Initial build67808 and sanitizer42566 failed because the new test lacked the full
CompilationUnitSymbol definition. Added its header after both jobs exited. Final
build41715 passed. Debug [slcu]:192 cases /65,534 assertions passed. CTest20/20 passed
in5.37s. Targeted sanitizer build70683/run passed:2 cases /2,189 assertions, instrumenting
TypeParameterRecords, TypeParameterCodec, TypeParameterSnapshot and their codec tests;
other native compiler, shared codecs and Catch2 remain uninstrumented; detect_leaks=0.
Strict27648 (-Wall -Wextra -Werror -fno-exceptions -fno-rtti) passed, as did git diff
--check. No build/test session from this iteration remains active. All required full
import, multi-unit, CLI, source-free fresh-process and performance acceptance remain
outstanding; these green component tests do not establish full SLCU readiness.

## Iteration: type parameter alias ownership

Extended indexDeclaredTypeOwners to validate each type parameter's alias before native
allocation. Aliases must be distinct local TypeAlias records, and their already indexed
embedded DeclaredTypes must retain a local link to the corresponding parameter target.
Cached types do not excuse lost or redirected dormant links. The existing two-way
owner validation covers both embedded types. The additional map is bounded by the
existing owner count; alias payloads are not decoded or attribute-allocated a second
time. Scope attachments and unrelated graph edges remain separate validation passes.

Added malformed/missing/wrong-kind/shared-alias tests, cached-link cases, sparse maximum
IDs, reordered records, reverse parent mismatch and aggregate attribute/owner budgets.
The real type-parameter SemanticCapture closure now writes/reads record tables and
passes both indexDeclaredTypeOwners and indexSymbolScopes.

Build54276 and targeted sanitizer35927 are running. Final results pending under
build/slcu/type-parameter-ownership-*. Next: forward typedef chain snapshots and codecs,
followed by remaining concrete graph coverage and the complete importer/CLI/provider
path. Complete fresh-process acceptance and performance measurements remain unfinished.

Final build54276 passed. Debug [slcu]:193 cases /65,595 assertions passed. CTest20/20
passed in5.40s. Targeted sanitizer build35927/run passed:6 cases /4,409 assertions;
DeclaredTypeRecords and DeclaredTypeRecordTests are instrumented, other linked codecs,
native compiler and Catch2 are not; detect_leaks=0. Strict3199 and git diff --check
passed. No build/test session from this iteration remains active. Goal active, no
objective blocker. Next concrete work: ForwardingTypedefSymbol next/restriction/optional
visibility snapshot, record and codec, completing the TypeAlias firstForward closure.

## Iteration: forward typedef chain state

Added ForwardingTypedefSnapshotAccess to capture common state, restriction, optional
visibility and next identity. Restore allocates or fixes up an unpublished native symbol
and assigns its next pointer directly, preserving preallocated identity without calling
fromSyntax/addForwardDecl/checkType. It rejects bad enum/syntax state, self-links,
preexisting next state and scoped foreign successors; full chain validation is separate.
Added kind36 ForwardingTypedef, binary record validation and typed codec, and integrated
capture into SemanticCapture. TypeAlias firstForward edges now have a concrete codec.

Tests cover every restriction and optional visibility, malformed record framing,
local/external/null edge shapes, limits, producer-destroy byte roundtrip, preallocated
chain identity, typed resolver failures and native ownership checks. A real repeated
forward typedef + concrete alias closure was added to SemanticCapture tests.

Also authored ForwardingTypedefGraph and its tests: local alias heads / successors,
iterative cycle and depth checks including visited tails, node/attribute budgets and a
4096-node chain. These new files will be registered in CMake after active build53405
finishes, avoiding modification of active build inputs. Provider validation remains
mandatory at the complete importer boundary.

Generator tests25 passed. Targeted codec sanitizer60962 built and ran successfully;
final assertion counts, full Debug/CTest and graph sanitizer results pending. Strict95348
and full build53405 running. Logs use build/slcu/forward-typedef-*. Full importer,
remaining concrete kinds, providers/CLI/mixed units and complete acceptance remain open.

Targeted codec ASan/UBSan passed:3 cases /2,012 assertions, instrumenting the new native
snapshot, record codec, native bridge and tests. Targeted graph sanitizer2896 passed:
1 case /48 assertions, including a4096-node chain, instrumenting PrimitiveRecords,
ForwardingTypedefRecords, ForwardingTypedefGraph and its tests. Other linked compiler,
codec and Catch2 components remain uninstrumented; detect_leaks=0. Strict95348 passed
for all four new implementation files and both test files. Full build53405 still live.
Prepared /tmp/slcu-forward-register-graph.py to register the graph files in CMake and
run its validator plus indexSymbolScopes on the real captured typedef closure after
that build exits; the script has not run yet.

Build53405 and graph-registration build29770 passed. Initial full Debug/CTest failed
in the new native restore test: default-constructed SymbolSnapshot left syntax and kind
uninitialized. ASan/UBSan did not detect the uninitialized pointer; a nonnull stack
value reached the syntax-kind check in the Debug suite. Fixed the shared snapshot's
member defaults (Unknown kind, null syntax), covering other snapshot wrappers too.
Initialization rebuild99946 is running and targeted codec sanitizer is rebuilding with
SymbolSnapshot.cpp additionally instrumented. Earlier failing full-suite counts are not
final evidence. Graph registration script has run; its files are now in both CMake
lists and real SemanticCapture closure checks both graph and scope indices.

Initialization rebuild99946 passed. Final Debug [slcu]:197 cases /67,677 assertions
passed. Final CTest20/20 passed in6.10s. Final codec sanitizer build53144/run passed:
3 cases /2,012 assertions, now additionally instrumenting SymbolSnapshot. Graph
sanitizer remains1 case /48 assertions passed (unchanged graph code). Strict53739 and
git diff --check passed. All new graph/codec files are registered in CMake. No build/test
session from this iteration remains active. Goal active, no objective blocker.

Next: NetSymbol native state (netType, expansion hint, implicit flag, tri-state cached
delay), record/codec and shared ValueSymbol declared-type/port ownership integration.
Remaining class/generic/other symbol and type coverage, full allocation/fixup dispatcher,
Compilation registration, emit/import/inspect/CLI/provider/mixed-unit paths and all
fresh-process/performance acceptance remain mandatory and incomplete.

## Iteration: NetSymbol state and codec

Added NetSnapshotAccess and private RestoreTag constructor. Ordinary NetSymbol creates
an embedded type link and derives flags; the restore constructor leaves DeclaredType
empty so its saved record can be applied exactly. Snapshot preserves netType, expansion
hint, implicit flag and optional delay (unresolved / resolved absent / cached control)
without calling getDelay or getType. Kind37 Net and explicit NetExpansionHint codes
preserve those fields plus common symbol, embedded type identity and ordered ports.
NetCodec reuses common symbol and ValueSymbol port helpers and typed timing callbacks.
SemanticCapture now dispatches Net through ObjectTable, and indexDeclaredTypeOwners
covers Net via the shared value-symbol owner path.

New component tests cover all expansion/implicit/delay states, empty constructor state,
malformed framing/references/codes/padding, aggregate attribute+port budgets, duplicate
ordered ports and producer-destroy byte restoration with receiving type/delay identities.
Build34746 and targeted sanitizer37359 are running (net-*.log). Tests and validation
results are pending. Still need a real source net closure test and final Debug/CTest.

Identified follow-up: implicit/user-defined nets can retain a link to a builtin NetType's
embedded DeclaredType. Existing ObjectTable builtin binding permits only Symbol and
SystemSubroutine, and DeclaredTypeRecords forbids builtin links; this needs explicit
builtin embedded identity coverage, not local cloning of builtin state. Current codecs
fail rather than silently supporting that full closure. Concrete TimingControl graph
serialization is also still pending. Full importer/CLI/providers/mixed units, remaining
kind coverage and complete acceptance remain mandatory. Goal active, no objective blocker.

Generator25 tests passed. Targeted sanitizer37359 built; its initial run completed
3 cases /1,237 assertions but emitted UBSan for the negative test constructing the
unscoped NetSymbol::ExpansionHint with255. This is not a clean sanitizer pass. Use
native value3 (representable by this enum but not a declared enumerator) for the native
negative test; keep invalid wire codes tested as integers. Apply after build34746
finishes along with /tmp/slcu-net-capture-test.py, then rebuild and rerun with
UBSAN_OPTIONS=halt_on_error=1. The source net closure test script is prepared but not
executed yet. Strict80249 is running / pending collection.

At62% of build34746, process inspection confirmed neither NetTests.cpp nor
SemanticCaptureTests.cpp was being compiled. Applied the prepared real source closure
fixture and the native enum negative-test correction before their compilation starts.
The build will consume the updated sources; no second full build was started. Verify
final executable's real-closure assertions and final test counts before accepting it.

Corrected sanitizer build52853/run passed cleanly:3 cases /1,237 assertions with
ASAN_OPTIONS=detect_leaks=0 and UBSAN_OPTIONS=halt_on_error=1. Instruments NetSnapshot,
NetRecords, NetCodec and NetTests; other linked compiler/codecs/Catch2 uninstrumented.
Strict80249 passed before the test-only enum correction. Full build34746 still active.

Build34746 passed. Log confirms SemanticCaptureTests compiled at76% and NetTests at88%,
after their edits at62%. Final Debug [slcu]:200 cases /68,935 assertions passed, including
the real net closure and both owner/scope indices. Final CTest20/20 passed in6.12s.
Clean targeted sanitizer results remain3 cases /1,237 assertions (halt_on_error=1);
generator25 tests, strict80249 and git diff --check passed. No build/test session from
this iteration remains active. Goal active, no objective blocker.

Next: explicit builtin DeclaredType identities. Inspect the existing BuiltinSymbols
catalogue and Symbol::getDeclaredType without forcing semantics; bind each supported
builtin embedded identity as a builtin, permit trusted builtin links in DeclaredType
records and resolve them into the receiving compilation. Cover implicit nets that retain
both a cached scalar type and a dormant builtin type link. Do not serialize a local
clone of builtin state. Also update indexDeclaredTypeOwners documentation to list Net.
Full native TimingControl and user-defined NetType coverage, other concrete kinds,
complete importer/registration, CLI/providers/mixed units, independent-process acceptance
and performance measurements remain unfinished and mandatory.

## Iteration: builtin embedded DeclaredType identities

Added the explicit81-entry BuiltinDeclaredType wire enum and BuiltinDeclaredTypes
catalogue:14 net-type declarations,66 primitive-port declarations and std::randomize's
return declaration. It reuses the checked BuiltinSymbols owners and native DeclaredType
snapshot adapter, verifies owner identity and complete declared-type coverage of that
symbol catalogue, and returns receiving objects without semantic getters. ObjectTable
now permits trusted builtin DeclaredType bindings, and DeclaredType records accept
trusted builtin links. Existing Symbol/Type and SystemSubroutine catalogues stay typed;
callers merge their code spans before capture and use typed resolvers during restoration.

Tests exercise all81 identities across compilations, no local enqueuing, repeat/limited/
untrusted/conflicting bindings, empty catalogues, and producer-destroy byte restoration
of both unresolved net links and cached implicit-net types with dormant builtin links.
Normal type resolution after attaching the restored net uses the receiving builtin
DeclaredType. Wrong builtin category and unknown codes reject at typed resolution.

Initial build9557 and sanitizer29633 failed on direct access to private DeclaredType
parent. Replaced that access with DeclaredTypeSnapshotAccess in catalogue and tests.
Final build31725 and corrected sanitizer are running; generator25 tests passed.
Logs use build/slcu/builtin-declared-*. Complete graph/importer/CLI/provider/mixed-unit
acceptance and performance results remain unfinished; goal active, no objective blocker.

Build31725 and integration build21249 passed. Expanded the producer fixture through
SemanticCapture, record-table write/read, declared-type link validation and owner
indexing: only the net and its embedded declaration enter the local queue, with three
records including SymbolScope. Corrected initial sanitizer69890 passed before this
extension; final sanitizer build11025/run passed2 cases /1,240 assertions, additionally
instrumenting SemanticCapture alongside BuiltinDeclaredTypes, ObjectTable,
DeclaredTypeRecords, DeclaredTypeCodec and tests. Other linked components remain
uninstrumented; detect_leaks=0, UBSAN halt_on_error=1.
Final Debug [slcu]:202 cases /70,175 assertions passed. CTest20/20 passed in6.00s.
Generator25 tests, strict9998 and git diff --check passed. No build/test session from
this iteration remains active. Goal active, no objective blocker.

Next: user-defined NetType native state and wire codec (embedded declaredType,
resolver and aliasTarget optional caches), with ordinary semantic lookup deferred when
those caches are unresolved. Inspect native alias-cycle behavior before imposing graph
constraints. Then continue concrete timing controls / other early AST kinds and full
importer, registration, CLI/providers/mixed units, independent-process and performance
acceptance. The builtin catalogue component does not complete those requirements.

## Iteration: user-defined NetType native state

Added NetTypeSnapshotAccess for common symbol state and independent optional resolver
and aliasTarget caches. Capture rejects builtin net types (canonical builtin identity
is required) and active DeclaredType evaluation. Allocation uses the existing empty
user-defined NetType constructor; fixup supports preallocated identities before scope
publication and leaves DeclaredType restoration separate. Restore checks syntax/kind,
self alias, foreign scoped referents and previously initialized target caches, then
assigns saved caches directly without getAliasTarget/getCanonicalNetType/getResolutionFunction.

Native NetType.cpp documents and enforces acyclic resolved aliases: data-type errors,
including circular alias declarations, leave aliasTarget resolved absent. A future wire
graph validator must reject cycles among saved resolved targets while permitting pending
syntax to reach the ordinary diagnostic path. Do not blanket-reject source alias syntax.

Tests cover producer-destroy restoration of `nettype int data; nettype data alias;`,
raw pending caches and DeclaredTypes, later normal canonical/type/resolver results,
all optional cache combinations, cached lookups before scope publication, builtin/self/
foreign/initialized-target rejection and invalid common syntax/kind. Syntax storage is
retained in these component fixtures; no fresh-process full import is claimed.
Build2424 and targeted sanitizer are running (net-type-snapshot-*.log). Wire records,
codec/dispatcher, embedded ownership and alias graph validation are next, then remaining
AST coverage and complete importer/CLI/providers/mixed-unit/performance acceptance.

Build2424 and strict28626 passed. Initial targeted sanitizer21431 compiled, but its
functional run failed because the fixture used reserved SystemVerilog keyword `alias`
as an identifier. Renamed it to `alias_t` and updated its scope name entry; no production
code change was needed. Final build4936 and sanitizer62032 are running. Initial failed
sanitizer assertion counts are not acceptance evidence.

Final build4936 passed. Debug [slcu]:205 cases /70,299 assertions passed. CTest20/20
passed in5.95s. Corrected targeted sanitizer build62032/run passed3 cases /124 assertions,
instrumenting NetTypeSnapshot, DeclaredTypeSnapshot, native NetType.cpp and the new tests;
other linked compiler/codecs/Catch2 uninstrumented, detect_leaks=0, halt_on_error=1.
Strict28626 passed before the test-only identifier correction; git diff --check passed.
No build/test session from this iteration remains active. Goal active, no objective blocker.

Next implementation: NetType wire record (next kind38; registry currently37), common
symbol plus local embedded declaredType, optional resolver and aliasTarget references
with separate initialized flags; only UserDefined native netKind is local, builtins
must remain canonical references. Add typed codec, SemanticCapture case, embedded owner
index coverage and iterative cached-alias graph validation. Test byte restoration with
receiving references and pending ordinary lookup. Remaining AST coverage and complete
CompiledUnit import/registration/CLI/providers/mixed units, independent-process and
performance acceptance stay mandatory.

## Iteration: NetType binary records and alias graph

Added kind38 NetType for user-defined net types: common symbol, local embedded
DeclaredType identity, resolver/alias references and separate initialized flags for
both caches. Framing validates symbol kind, required IDs, canonical booleans, padding,
truncation and inactive-reference rules; logical decoding checks trusted builtin codes
and attribute budgets. NetTypeCodec uses the existing raw snapshot factory and typed
Symbol contexts, requiring Subroutine / NetType referents without semantic getters.
SemanticCapture now dispatches NetType and indexDeclaredTypeOwners covers its embedded
identity. Builtin net types continue to use builtin references, never local records.

Added NetTypeGraph for saved local alias target kinds, iterative cycle/depth checks
including visited tails, and node/attribute budgets. Pending syntax remains outside this
pass; provider / builtin referent types require receiving resolution. Resolver-kind
checking is in the typed codec, with local Subroutine record coverage still pending.
Tests cover all nine cache-state combinations, malformed fields, ownership/limits,
producer-destroy byte restoration with receiving cache identities, typed referent errors,
a real two-nettype unit closure, and malformed/cyclic/4096-node alias graphs.

Build96223 passed. Registered the graph files in CMake after that build exited; final
build is running and real SemanticCapture now also runs alias graph validation. Targeted
codec sanitizer83527 is building; generator results and final Debug/CTest/graph sanitizer
results pending under net-type-codec-*. Full importer/CLI/providers/mixed units, remaining
AST coverage, independent-process and performance acceptance remain unfinished.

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

## Iteration: Formal argument native snapshots

Added FormalArgumentSnapshotAccess beside VariableSymbols implementation so capture
can reuse the existing EvaluatingPlaceholder identity without introducing a second
sentinel convention. Snapshot preserves common state, variable lifetime/flags,
direction, merged variable, default expression syntax and cached default expression.
Capture rejects active default evaluation and active DeclaredType work. Restore uses
the ordinary allocation-only FormalArgument constructor, copies common fields through
the shared adapter and assigns raw fields directly; it does not merge variables, bind
defaults, clone declared types or publish scope membership. DeclaredType and port edges
remain separate graph objects/fixups. Invalid enums/flags, foreign scoped merged targets
and the evaluating sentinel reject. Both default syntax and cached expression may be
present after native binding and are retained together.

Added tests for producer-destroy deferred default restoration, later ordinary binding,
all direction/lifetime/cache combinations, exact merged identity and malformed states.
Syntax storage is retained by these component tests, not full fresh-process import.
Strict compile4580 passed. Full build29890 and targeted sanitizer51287 are running;
functional results pending in formal-argument-snapshot-*.log. Formal argument wire
record/codec/owner index and SemanticCapture dispatch are still to implement, followed
by Subroutine / MethodPrototype scope and deferred body state, remaining graph coverage,
full importer and all goal acceptance checks.

Confirmed NetType strict compile7860 exited0. Formal argument sanitizer31623 and its
run passed3 cases /226 assertions after adding an actual old-style merged declaration
fixture. Instrumentation covers native VariableSymbols.cpp and tests, remaining static
library components uninstrumented; detect_leaks=0, halt_on_error=1. The test edit happened
while the full build was still in source targets (~35%), before test compilation; no
active compiler was compiling that test. Main build29890 is still running in test/tool
sources; wait for its result before final Debug/CTest validation. Do not start a second
full build concurrently. Formal argument wire integration remains next.

Final strict80628 passed all three formal argument tests. Applied clang-format-only
changes to VariableSymbols.cpp after its object had already compiled and the main build
was at~69% in tests/tools. Once build29890 ends, run one incremental build to refresh
that source object before collecting the final Debug and CTest results. Do not overlap
builds. Sanitizer functional results above apply to identical code modulo formatting.

Final build29890 and incremental94776 passed. Debug [slcu]:211 cases /71,724 assertions
passed. CTest20/20 passed in6.92s. Targeted ASan/UBSan:3 cases /226 assertions passed
with native VariableSymbols.cpp and tests instrumented, remaining static dependencies
uninstrumented; detect_leaks=0, halt_on_error=1. Final strict80628, clang-format dry-run
and git diff --check passed. No session from this iteration remains active.

Next implementation: add FormalArgument record39 (registry currently38), carrying the
shared Variable fields (common/embedded DeclaredType/lifetime/flags/ordered port refs),
explicit ArgumentDirection enum, nullable merged Variable reference, default expression
SyntaxID and nullable cached Expression reference. Both syntax and cached expression
may coexist. Extract shared Variable field IO / capture helpers instead of duplicating
flag mapping, ownership and port handling; keep ordinary Variable factory restricted
to SymbolKind::Variable. Add typed decoding via the raw snapshot, embedded owner index,
SemanticCapture dispatch, schema/framing/byte round-trip and real early-function closure
tests as supported kinds permit. Subroutine, MethodPrototype, other reachable kinds,
complete importer/CLI/provider/multiunit merging, fresh-process no-source acceptance,
full sanitizers/fuzzing and performance measurements remain unfinished. Goal active,
no objective blocker; do not mark complete after these component checks.

## Iteration: Formal argument binary records and typed codec

Added record39 FormalArgument and pinned ArgumentDirection codes1..4. The record extends
the shared Variable wire prefix with direction, merged variable reference, default syntax
ID and cached default expression reference. Both default fields may coexist. Extracted
Variable field framing / encoding / decoding and native field capture / decode helpers;
ordinary Variable record and factory entry points remain strictly SymbolKind::Variable.
Shared field validation accepts only VariableSymbol kinds. No duplicate flag mapping or
port-list handling was introduced. FormalArgumentCodec reuses the native raw snapshot,
shared fields and typed contexts; it checks actual merged VariableSymbol and ExpressionSyntax
referents and nonnull expression resolution without binding defaults or merging declarations.

SemanticCapture dispatches FormalArgument through the same object queue, emitting its
SymbolScope attachment; embedded DeclaredType owner indexing covers record39. Tests cover
all directions/lifetimes, flags, duplicate ordered port references, budgets, truncation,
padding, unknown direction, missing IDs, wrong symbol kinds, builtin trust / expression
builtin rejection, embedded ownership and typed missing/wrong referents. Byte restore
preserves all syntax/cache combinations and receiving merged identities after producer
destruction. A separate byte fixture restores argument plus DeclaredType and later binds
the saved default normally. Syntax storage remains retained; no full process import claim.
Real early-function argument capture verifies pending type/default states and discovers
its owning Subroutine, whose concrete codec still remains to implement.

Build27265 passed; after it ended, registered new tests and updated SemanticCaptureTests.
Final build5376 passed. Debug [slcu]:214 cases /73,375 assertions passed. CTest20/20 passed
in7.14s. Schema generator25 tests and strict19389 passed. Initial strict86574 found only
missing test includes / conditional pointer typing, corrected before final build. Targeted
sanitizer92173 is compiling; run with detect_leaks=0, halt_on_error=1 and inspect its log.
Remaining Subroutine / MethodPrototype and other reachable graph coverage, full importer,
CLI/provider/multiunit merging, fresh-process source-free acceptance and performance
measurements remain mandatory. Goal active, no objective blocker.

Targeted sanitizer92173 compiled and ran cleanly:3 cases /1,629 assertions. Instrumented
FormalArgumentRecords/Codec, VariableRecords/Codec, DeclaredTypeRecords and new tests;
other linked compiler components uninstrumented. detect_leaks=0, halt_on_error=1. Final
formatting and diff checks passed. Updated the owner-index header comment to list the
implemented FormalArgument and NetType kinds; no semantic edits after successful tests.
No iteration session remains running.

Next: SubroutineSnapshotAccess must preserve common symbol, raw Scope state separately,
embedded declaredReturnType identity, defaultLifetime/subroutineKind/visibility/MethodFlags,
outOfBlockIndex, returnValVar/thisVar, ordered arguments and StatementBlock spans, cached
stmt, overrides/prototype and optional cachedHasOutputArgs. Reject isConstructing / active
DeclaredType state. Do not call getArguments (ensures scope elaboration), getBody,
hasOutputArgs, fromSyntax, buildArguments, clone or setArguments (resets the cache) during
snapshot restore. Existing allocation-only SubroutineSymbol constructor is suitable;
copy argument/block spans into receiving Compilation and defer member/index publication
through ScopeSnapshot. Follow with wire records, embedded owner and Scope classification,
MethodPrototype / StatementBlock / remaining kinds, and full importer/CLI/provider and
all specification acceptance criteria. No complete-SLCU or fresh-process claim is made.

## Iteration: Native subroutine snapshot

Added SubroutineSnapshotAccess with allocate and preallocated-fixup overloads, using the
existing allocation-only SubroutineSymbol constructor. Captures common symbol state,
default lifetime, function/task kind, visibility, all17 MethodFlags, out-of-block index,
return / this variables, ordered argument and statement-block spans, cached statement,
override / prototype references and optional cachedHasOutputArgs. Scope and embedded
return DeclaredType restoration stay separate. Capture rejects isConstructing and active
DeclaredType state without getArguments/getBody/hasOutputArgs; no fromSyntax/buildArguments/
setArguments/clone during restoration. Receiving span storage is copied into Compilation.
Prevalidation covers bounds, enums/flags, null list entries, self override, foreign scoped
references and already-populated targets before common fields or lists are published.

Tests exercise producer-destroy empty-function body deferral then ordinary binding,
independent output/body cache states, ordered duplicate references, receiving span ownership,
preallocated fixups, malformed/foreign/budget cases and real early function argument,
return-variable and named-block capture without scope elaboration. Syntax remains retained
in component fixtures; native factory is not a full importer. Tests were completed before
main build entered test compilation. Initial strict83370/75083 passed; initial targeted
sanitizer13498 ran3 cases /173 assertions successfully. After that session exited, strengthened
span ownership assertions and added the real early-function case; targeted sanitizer15208
is compiling. Main build32790 remains running. Inspect subroutine-snapshot-*.log and wait
on those handles, never overlap main builds. Next: wire record40 / codec / scope and
embedded-owner integration, then MethodPrototype / StatementBlock and remaining graph
coverage, complete importer / CLI / provider merging / all goal acceptance criteria.

Sanitizer15208 built and ran4 cases /192 assertions cleanly. Instrumented
SubroutineSnapshot.cpp and new tests; other linked compiler objects uninstrumented,
detect_leaks=0, halt_on_error=1. Final strict99048 passed. Formatting/diff checks passed.
Main build32790 remains live in test/tool compilation; final Debug/CTest pending.
No production changes after that build started. Test strengthening happened at~30%
in source compilation, after the first sanitizer session ended and before test compilation.

Final main build32790 passed. Debug [slcu]:218 cases /73,567 assertions passed. CTest20/20
passed in6.48s (session23306). Final targeted ASan/UBSan4 cases /192 assertions, strict99048,
formatting and diff checks passed. No session from this iteration remains live. These
checks validate the native adapter only; record40 and full importer remain unimplemented.

Next record40 Subroutine should have scope:true in the generated registry; shared common
symbol plus required local embedded declaredReturnType ID, explicit lifetime/function-task/
visibility codes and17-bit MethodFlags mapping, outOfBlockIndex, nullable returnVar/thisVar,
ordered required FormalArgument and StatementBlock references, nullable body/override/
prototype and optional hasOutputArgs encoding. Use the existing Symbol / Scope / SymbolScope
and typed ObjectTable paths, bounded aggregate attributes+argument+block counts, typed
receiving resolvers, no semantic getters. Add owner indexing and real early-function closure
including arguments and implicit return variable; named blocks need their own codec next.
Do not replace saved blocks/body with syntax reconstruction. MethodPrototype, classes,
remaining graph kinds and complete CompiledUnit import/registration/CLI/provider/multiunit,
independent-process source-free correctness and performance checks remain mandatory.
Goal active, no objective blocker.

## Iteration: Subroutine binary records and typed codec

Added record40 Subroutine, marked scope:true in the generated registry, with common
symbol, embedded declaredReturnType identity, explicit lifetime/function-task/visibility
codes,17 MethodFlags bits, out-of-block index, nullable return/this/body/override/prototype
references, ordered argument/block lists and three-state output-argument cache. Framing
checks exact kind, enum codes, reserved bytes, required IDs, nonnull lists, body builtin
rejection and aggregate entry budgets. Codec reuses native SubroutineSnapshotAccess,
common Symbol contexts and typed receiving resolvers; no semantic getters or body binding.

SemanticCapture uses the same object queue for statement and symbol edges, emits existing
ScopeState and SymbolScope services, and owner indexing validates both directions of the
embedded return declaration. Tests preserve all cache combinations after producer destruction
with receiving argument/block/variable/override/prototype identities; test all17 flags,
malformed references/fields/truncation/budgets, wrong native target kinds and embedded ownership.
The real early-function fixture now walks its complete supported semantic closure, including
argument, implicit result variable and their three DeclaredTypes, then validates scopes and
links. This component table does not include complete source/syntax records; no full artifact
or fresh-process importer acceptance is claimed. Named statement blocks and method prototypes
still need concrete codecs.

Build34594 passed. After it ended, registered new tests and updated SemanticCaptureTests;
final build1398 passed. Debug [slcu]:220 cases /74,624 assertions; CTest20/20 passed in6.88s
(session55347). Strict21561 and schema generator25 tests passed. Targeted sanitizer49667
compiled and its run log is subroutine-codec-sanitizer-tests.log; inspect it for final counts.
Remaining AST coverage, full importer/CLI/provider/multiunit merging, fresh-process source-free
elaboration, full sanitizer/fuzz acceptance and performance measurements remain unfinished.
Goal active, no objective blocker.

Final targeted ASan/UBSan passed3 cases /1,323 assertions. Instrumented SubroutineRecords,
SubroutineCodec, SubroutineSnapshot, DeclaredTypeRecords, SemanticCapture and both new
codec / existing semantic-capture tests; other linked components uninstrumented.
detect_leaks=0, halt_on_error=1. Formatting/diff checks passed. No session from this
iteration remains live. Registry now has40 kinds; full goal is not complete.

Next implement StatementBlockSymbol native snapshot and wire record41 (scope:true).
Actual private fields are ordered nested `blocks` span and cached `stmt`; public fields
are StatementBlockKind and defaultLifetime. Its existing constructor is allocation-only.
Capture/restore must not call getStatement/ensureElaborated/elaborateVariables/fromSyntax/
Statement::createAndAddBlockItems. Preserve common syntax for all native block construction
paths (BlockStatement, For/Foreach, conditional patterns, pattern cases, randsequence rules/
code and labeled statements), raw Scope flags/members via the existing Scope adapter, and
exact nested block identities. Pending variable elaboration belongs to saved Scope state;
it must not be forced during capture. There is no isConstructing field on StatementBlock
itself (ProceduralBlock has one). Verify enum cases and getStatement behavior in source,
add native and wire tests including nested real-function closure and later ordinary body
binding. Then MethodPrototype, ProceduralBlock, classes and remaining reachable kinds,
complete importer/registration/CLI/provider/multiunit, all spec acceptance and benchmarks.

## Iteration: StatementBlock native and wire state

Added StatementBlockSnapshotAccess with allocate / preallocated-fixup overloads, using
the existing allocation-only constructor. Preserves common syntax, block kind, default
lifetime, ordered nested block identities and cached statement; copies span storage into
receiving Compilation. Validates bounds, supported enum values, foreign/self/null children,
occupied targets and native syntax families (StatementSyntax, ConditionalPattern,
PatternCaseItem, RsRule, RsCodeBlock). Does not call getStatement/ensureElaborated/
elaborateVariables/fromSyntax/createAndAddBlockItems. Scope flags and members remain
separate, preserving deferred foreach / pattern / randsequence variable work.

Added record41 StatementBlock with scope:true, explicit Sequential/JoinAll/JoinAny/JoinNone
codes, shared common symbol, lifetime, nullable non-builtin Statement reference and ordered
required nested block references. Framing/logical checks include kind/enums/padding/truncation,
builtin trust and aggregate attributes+blocks budget. Typed codec uses raw native snapshots,
Symbol contexts and receiving Statement resolver. SemanticCapture dispatches blocks and
uses existing ScopeState / SymbolScope output; complete imported graph validation remains
future work, including nested-block edge consistency beyond parent-cycle checks.

New StatementBlockTests cover four block kinds, both lifetimes and cache states, ordered
identity/span ownership, malformed/foreign/self/budget cases and producer-destroy byte
restoration of outer/inner blocks followed by normal function body binding. Function Scope
and return declaration use existing native adapters in that fixture; syntax remains retained,
not full independent-process import. Added a semantic closure fixture for a function with
an array, named blocks and foreach, verifying iterator variables remain uncreated and
needsElaboration remains set. Existing SemanticCaptureTests was edited while main build
was at~69% in AST tests, before its compiler started. New StatementBlockTests is not yet
registered in CMake; register after build30231 exits, then do final incremental build.

Strict90845 passed. Targeted sanitizer90300 compiled and ran3 cases /1,457 assertions cleanly
with StatementBlockSnapshot/Records/Codec and new tests instrumented, remaining static
compiler objects uninstrumented; detect_leaks=0, halt_on_error=1. Main build30231 remains
live; final Debug/CTest and sanitizer coverage of updated SemanticCapture fixture pending.
Goal active, no objective blocker. Remaining MethodPrototype, ProceduralBlock, classes and
other reachable kinds, full importer/CLI/provider/multiunit merging, fresh-process source-free
correctness, full sanitizer/fuzz acceptance and performance measurements remain mandatory.

Main build30231 and closure sanitizer15097 exited with test-only errors: the new
SemanticCapture fixture used ScopeSnapshotAccess without including ScopeSnapshot.h.
Added the explicit include after both compilers exited. Registered StatementBlockTests
in CMake. Final build42379 and closure sanitizer40557 are running; strict79746 covers both
test files. Do not treat the initial failed builds as completed verification. Production
sources were unchanged by this correction. Schema generator25 tests passed.

Final build42379 passed. Debug [slcu]:223 cases /76,118 assertions passed; CTest20/20
passed in7.14s (session35303). Final closure sanitizer40557 compiled and ran4 cases
/1,783 assertions cleanly, instrumenting StatementBlockSnapshot/Records/Codec,
SemanticCapture and both block / semantic-capture tests. Other linked compiler objects
uninstrumented; detect_leaks=0, halt_on_error=1. Strict79746, schema25 tests, formatting and
diff checks passed. No session from this iteration remains live. Registry now41 kinds.

Next implement MethodPrototypeSymbol snapshot and wire record42 (scope:true) to complete
the other side of Subroutine.prototype edges and cover early method declarations. Native
fields: common, embedded declaredReturnType, subroutineKind/visibility/MethodFlags, ordered
arguments, optional<const SubroutineSymbol*> subroutine (unresolved/resolved-null/resolved
value), overrides Symbol reference, needsMatchCheck and linked ExternImpl list. Read current
native construction/getSubroutine paths before deciding cache invariants; do not call
getSubroutine or checkMethodMatch during capture/restore. getSubroutine has contextual
parent preconditions even for cached lookups. addExternImpl only arena-allocates a list node
and prepends it (no binding/validation); reuse in reverse order after prevalidation to retain
saved list order, unless field audit finds external identity requirements on list nodes.
Reuse/extract the existing17-bit MethodFlags mapping from SubroutineCodec, not a second map.
Then ProceduralBlock, classes and remaining reachable kinds, full importer/registration/CLI,
provider/multiunit merging, fresh-process source-free correctness, sanitizer/fuzz acceptance
and performance measurements. Goal active, no objective blocker; no full-SLCU claim.

## Iteration: Native method prototype snapshot and shared method flags

Audited native construction / getSubroutine / external-list consumers. needsMatchCheck
is set only after a nonnull cached method is found and cleared before checking; restore
rejects pending/null cache with that flag. ExternImpl nodes are internal list storage;
compiler consumers traverse their Subroutine targets and do not retain node identities.
addExternImpl only allocates and prepends, so restore reuses it in reverse saved order.

Added MethodPrototypeSnapshotAccess with allocate and preallocated-fixup overloads,
preserving common state, function/task kind, visibility/MethodFlags, ordered arguments,
three-state cached subroutine, override Symbol, needsMatchCheck and ordered external
implementations. Copies argument spans into receiving Compilation, bounds aggregate
attributes+arguments+external list traversal before capture allocation and validates
receiving ownership, cache invariant, override kind/self, syntax family, enums and flags.
Embedded declaredReturnType / Scope / parent-index fixups remain separate. No getSubroutine,
checkMethodMatch, fromSyntax, buildArguments or clone during capture/restore.

Extracted MethodFlagsCodec.h with the existing pinned17-bit mapping; SubroutineCodec and
SubroutineSnapshot now reuse it, and MethodPrototypeSnapshot uses it to reject unknown
native flags. Added native tests for producer-destroy cache states, duplicate/order-retained
external implementations, receiving span ownership, actual early pure task prototype and
later normal stub creation, deferred successful signature checking, and invalid/foreign/
budget cases. Class context in the pure fixture is a manually allocated receiving ClassType;
this is not full class import. Syntax remains retained in component fixtures.

Build4163 and strict63731 passed. Registered MethodPrototypeSnapshotTests only after that
main build exited; final incremental build / Debug / CTest command is running. Targeted
sanitizer97178 is compiling MethodPrototypeSnapshot, SubroutineSnapshot/Codec and all three
relevant test files; final results pending in method-prototype-snapshot-*.log. Wire record42
and MethodPrototype codec / owner index / SemanticCapture remain next. Registry is still41.
Remaining AST coverage, full importer/CLI/provider/multiunit, fresh-process source-free
correctness, full sanitizer/fuzz acceptance and performance measurements remain unfinished.
Goal active, no objective blocker.

Final incremental build/Debug/CTest session47941 passed. Debug [slcu]:226 cases /76,284
assertions; CTest20/20 passed in6.60s. Targeted sanitizer97178 compiled and ran9 cases
/1,392 assertions cleanly, covering new prototype snapshots and existing Subroutine
snapshot/codec regressions with shared MethodFlagsCodec. Instrumented MethodPrototypeSnapshot,
SubroutineSnapshot, SubroutineCodec and three test files; other linked compiler objects
uninstrumented, detect_leaks=0, halt_on_error=1. Strict63731, formatting and diff checks passed.
No iteration session remains live. Native prototype support is not yet a wire/import feature.

Next add record42 MethodPrototype (scope:true): common, required local embedded
 declaredReturnType identity, SubroutineKind/Visibility codes, shared17-bit MethodFlags,
subroutineInitialized + needsMatchCheck canonical booleans, nullable cached Subroutine and
override Object references, ordered required FormalArgument and external Subroutine lists.
Uninitialized cache requires null reference; needsMatchCheck requires initialized nonnull
cache. Typed override targets are Subroutine or MethodPrototype; preserve both forms.
Use MethodFlagsCodec.h and raw MethodPrototypeSnapshotAccess, extend embedded owner index
and SemanticCapture, add framing/ownership/budget/byte restoration/preallocated pair tests.
A prototype -> cached subroutine -> prototype cycle is legitimate; do not blanket-reject
reference cycles. Scope parent cycles and override/context invariants are separate.
Real class-prototype closure still discovers ClassType and its other early members, whose
codecs remain pending; do not mask them with fake external bindings or claim full class import.
Proceed with remaining kinds, full importer/registration/CLI/provider/multiunit merging,
fresh-process source-free correctness, full sanitizers/fuzzing and performance acceptance.
Goal active, no objective blocker.

## Method prototype wire and graph integration (2026-12-06)

Implemented record42 MethodPrototype (scope:true), MethodPrototypeRecords / Codec, registry
validation, embedded declared-type ownership indexing, and SemanticCapture dispatch. Reused
CommonSymbol, MethodFlagsCodec, existing enum mappings and native snapshot restore. Preserves
pending / cached-null / cached-value states, deferred signature checking, typed override
edges, ordered duplicate arguments and external implementations. Generic ScopeState and
SymbolScope services are emitted through the existing dispatcher. Registry now has42 kinds.

Added MethodPrototypeCodecTests for framing/truncation/canonical bools/padding, enum/flag/
reference validation, aggregate budgets, sparse declared-type ownership, producer destruction
and preallocated prototype <-> subroutine cycles. The cycle fixture tests symbol-edge fixups;
it does not restore the embedded declared-type records or claim a full artifact import.
SemanticCaptureTests now exercises a real pure virtual class task, retains pending cache
state and discovers the local ClassType normally; unsupported class capture remains explicit.

Production build45458 passed. Initial test build84237 found one stale test field name
(blocks); fixed it. Rebuild45596 and final integration build53364 passed. Preliminary Debug
before the added class fixture:228 cases /77,230 assertions. Targeted sanitizer89299 passed
2 cases /946 assertions, instrumenting MethodPrototypeRecords/Codec/Snapshot,
DeclaredTypeRecords and new codec tests; other linked compiler objects remain uninstrumented.
ASAN_OPTIONS=detect_leaks=0 and UBSAN_OPTIONS=halt_on_error=1. Final Debug/CTest and strict
compiler checks are running; results will be appended after completion.

Remaining mandatory work includes full semantic-kind coverage and two-phase importer,
Compilation registration/maps, provider identity and configuration contracts, CLI emit/import/
inspect, multiunit and mixed input merging, source-free fresh-process acceptance, full
sanitizer/fuzz/regression acceptance and performance measurements. No full implementation
claim. Next extend early class/member graph coverage and the common restoration path.
Goal remains active, no objective blocker.

Final integration Debug initially failed at decoding the task's DeclaredType because the
new test omitted the trusted builtin catalogue (the native return type is already Void).
Corrected the test to pass builtins->getCodes(); production code unchanged. Session58823 is
rebuilding and rerunning Debug/CTest. Strict39644 passed with -Wall -Wextra -Werror,
-fno-exceptions and -fno-rtti. Targeted sanitizer89299 is complete and clean as above.

Final session58823 passed: Debug [slcu]228 cases /77,250 assertions; CTest20/20 in6.67s.
Strict39644, clang-format --dry-run --Werror on changed prototype codec/test sources, and
 git diff --check passed. No current iteration process remains live. ASan/UBSan result is
component-only2 cases /946 assertions, not a fully instrumented compiler acceptance run.

Next implement ClassProperty via shared VariableFields / ValueSymbol port helpers (public
visibility and RandMode plus inherited fields; its constructor only initializes fields),
then ClassType's native caches and type/scope identity. ClassType private state includes
baseClass, baseConstructor, firstForward, implementsIfaces / declaredIfaces, optional
baseConstructorCall / bitstream width / cycles, specializationDepth, resolvingBaseClass and
headerIndex. Capture must reject active resolution and avoid getters that ensureElaborated.
Generic class specializations/callbacks require separate provider-aware treatment. Preserve
all prior working changes and continue toward the full importer and acceptance criteria.

## Class property records and shared variable restoration (2026-12-06)

Previous goal turn made verified progress (MethodPrototype wire/integration/tests). This
iteration adds record43 ClassProperty, ClassPropertyRecords / Codec, pinned RandMode codes
None1/Rand2/RandC3, and visibility. Reuses VariableFields for common symbol, embedded
DeclaredType identity, lifetime, flags and ordered port backreferences. Allocation uses the
existing ClassPropertySymbol constructor; common state and flags are restored directly,
without fromSyntax, member insertion or binding. Added PrimitiveRecords registry dispatch,
SemanticCapture support and declared-type owner validation. No public AST header changes.

Added ClassPropertyTests for framing/enums/budgets, all visibility/rand wire combinations,
producer-destroy deferred type and initializer byte restoration, ordinary later binding,
and bidirectional sparse embedded ownership checks. Receiving ClassType in this component
fixture is manually allocated; syntax is retained. It is not complete class import.
SemanticCaptureTests now captures a real randc protected property and verifies its
unresolved type/initializer and parent identity. Local ClassType remains unsupported.

Strict70093 passed. Build79702 and targeted sanitizer56278 are still running; new test file
has not yet been registered in CMake pending completion of that build. Sanitizer compiles
ClassPropertyRecords/Codec, DeclaredTypeRecords and new tests; other linked compiler objects
remain uninstrumented. Registration, final build, Debug/CTest and actual sanitizer results
remain to be collected. Next ClassType snapshot/codec must preserve all private caches,
header/specialization state and Type/Scope identity without forcing getters. Full graph
importer, CLI/provider/multiunit, source-free fresh-process and final sanitizer/performance
acceptance remain mandatory and unfinished. Goal active, no objective blocker.

Targeted sanitizer56278 passed3 cases /253 assertions; strict compiler70093 and formatting /
diff checks passed. Main build79702 reached unit-test linking; final CMake registration and
all-suite validation remain next. ClassType audit: populate creates a hidden thisVar parented
to the class (not in the member list), so preserve its edge via ordinary SymbolScope fixups.
baseConstructor is stored as Symbol* but native paths assign a Subroutine or null, including
resolution from MethodPrototype; no restoration getter should resolve it again.
computeSize / computeCycles use cached0 / true as recursion sentinels, indistinguishable from
completed values by field alone; controlled checkpoint phase validity must cover active
calls globally in addition to the explicit resolvingBaseClass guard.

Build79702 passed. Registered ClassPropertyTests after it exited; final build/Debug/CTest
session46225 passed. Debug [slcu]:231 cases /77,516 assertions. CTest20/20 passed in6.78s.
Targeted ASan/UBSan56278:3 cases /253 assertions; strict70093 and formatting/diff checks
passed. Registry43, no iteration process remains live. This completes the ClassProperty
component, not class import or full SLCU acceptance.

Next implement ClassTypeSnapshotAccess using TypeSnapshotAccess and ScopeSnapshotAccess;
add a narrow friend rather than expose private caches publicly. Capture canonical self and
common symbol, genericClass/genericParameters/thisVar, four public booleans, baseClass,
baseConstructor, firstForward, both interface spans, optional baseConstructorCall/width/cycles,
specializationDepth/headerIndex. Reject resolvingBaseClass and non-quiescent checkpoint use.
Use allocation-only ClassType constructor, separate preallocated fixup for self/cyclic edges,
owned receiving spans, direct cache assignment, no populate/addBuiltInMethods/inheritMembers
or lazy getters. Preserve cached Error base as well as ClassType base; genericParameters are
Symbol pointers, not necessarily all one concrete parameter kind. Scope/body/context graph
validation and generic-specialization provider contracts remain separate required work.
Continue through wire/dispatch/full importer and remaining acceptance criteria; goal active.

## ClassType native checkpoint adapter (2026-12-06)

Previous turn made verified ClassProperty implementation/test progress. Added
ClassTypeSnapshotAccess and narrow ClassType friend access, using TypeSnapshotAccess for
canonical self/common metadata. Captures/restores genericClass / ordered genericParameters,
hidden thisVar, public flags, baseClass / baseConstructor / firstForward, both ordered
interface spans, optional baseConstructorCall / bitstream width / cycles, specializationDepth
and headerIndex. Explicit resolvingBaseClass is rejected on capture. Restore requires a fresh
preallocated receiving ClassType with canonical self remapped; validates lists/budgets,
receiving scope ownership, base and constructor kinds, syntax, self edges and empty target,
then copies receiving spans and assigns raw caches. Scope/parent and generic registry remain
separate. No getters, populate, built-in-method creation or inheritance replay.

Initialized native headerIndex{0}: previously raw ClassType construction left this field
indeterminate until populate, while built-in/manually allocated classes may skip populate.
Ordinary populated classes still receive their existing computed header index. Added native
tests for all optional cache states including cached0/false/null, producer destruction and
preallocated destination remapping, duplicate span order/ownership, forward declaration,
real pending inheritance capture and hidden-this parent fixup, invalid/foreign references
and cached Error base. Native syntax remains retained; no full class import claim.

Main build61902 is running after the public header change. Initial strict57908 rejected a
test allocation of nontrivially destructible GenericClassDefSymbol in the bump arena; corrected
the test to own it with unique_ptr, matching its lifetime requirements. Strict38377 then
passed. Targeted sanitizer88729 compiling ClassTypeSnapshot and native tests; final results
pending. Tests not yet registered in CMake pending completion of main build. Wire record44,
ClassType codec/dispatch/graph validation and full importer/CLI/provider/multiunit acceptance
remain unfinished. Goal active, no objective blocker.

Targeted sanitizer88729 passed3 cases /130 assertions, instrumenting ClassTypeSnapshot and
its tests (other compiler objects linked uninstrumented); detect_leaks=0, halt_on_error=1.
Formatting and diff checks passed. Native class built-in methods audit: addBuiltInMethods
uses ordinary MethodBuilder Subroutine/FormalArgument allocations with BuiltIn/Randomize
flags and canonical primitive types, so those local members must be serialized through
existing concrete records rather than regenerated on class restore. The next ClassType wire
closure test should retain them and hidden thisVar exactly, then expose any remaining
concrete-kind gaps honestly. Main build61902 still running after header rebuild.

Main build61902 passed; registered new tests afterward. Final build/Debug/CTest12698 passed:
234 cases /77,650 assertions, CTest20/20 in6.67s. Expanded strict40315 and sanitizer12872
passed (3 cases /134 assertions). Further audit found the existing Compilation::allocGenericClass
API for typed destruction; changed the fixture from temporary unique_ptr ownership to that
native allocator, as required by reuse/lifecycle conventions. Final rebuild/rerun48660 and
refreshed targeted sanitizer are now running for this test-only lifetime adjustment.

Next wire design: record44 ClassType as a Symbol+Scope owner (not a DeclaredType owner),
common symbol plus required local canonical-self Reference; nullable genericClass, thisVar,
baseClass, baseConstructor, firstForward and optional-cache Expression edges; explicit public
flags and cache presence/value bits, cached width, specializationDepth/headerIndex; ordered
required generic-parameter and implemented/declared-interface reference arrays. Preserve
null-vs-uninitialized constructor call and zero/false cache values. Reuse typed TypeSnapshot
and existing symbol/scope machinery, include bounded counts and precise target-kind validation.
Canonical self and inheritance/interface cycle validation must be specific edge checks, not
blanket rejection of ordinary class/property/method graph cycles. Built-in class methods are
local Subroutine objects with flags, not callbacks to recreate. Registry remains43 until wire
work lands. Complete emitter/importer/API/CLI/provider/multiunit and all original acceptance
criteria remain pending; this native adapter is only another component toward the full goal.

Final native-allocator fixture validation passed: session48660 Debug234 cases /77,650
assertions and CTest20/20 in6.89s; targeted sanitizer69625 passed3 cases /134 assertions.
Formatting and diff checks passed. No iteration process remains live. Final code uses
Compilation::allocGenericClass in tests; no temporary generic ownership workaround remains.
ClassTypeSnapshot work is verified; record44/codec and broader full-implementation work remain
next. Goal active, no objective blocker.

## ClassType wire records and graph capture (2026-12-06)

Previous turn made verified native ClassType snapshot progress. Added record44 ClassType
(scope:true), ClassTypeRecords/Codec and SemanticCapture dispatch. Common symbol plus required
local canonical-self edge, nullable genericClass/thisVar/baseClass/baseConstructor/firstForward/
constructor-expression edges,8 explicit class/cache bits, cached width, specialization depth,
header index and three ordered reference arrays. Canonical flags preserve absence vs null/0/
false; inactive width/call and cycle-value inconsistencies rejected. Typed restore resolves
receiving classes/types, generic classes, variables, subroutines, forwards and expressions,
then delegates native fixup to ClassTypeSnapshotAccess. No semantic getters or member creation.

Added ClassTypeGraph iterative validation of canonical self and local base/interface targets,
cycles and memoized longest depth (shared DAGs and4096-node chains); ordinary member/generic
reference cycles are outside this inheritance pass. Nonlocal provider/builtin target types
and cross-provider cycles still require receiving-context validation. Added framing/budget/
cache/typed byte-restore and graph tests; SemanticCapture now attempts the real class closure,
including built-in methods, prototype/property and hidden thisVar rather than expecting the
class dispatcher to fail. Registry44. Full class artifact restore is still not implemented.

Build4035 passed. Initial strict90339 found missing test SlcuRecordKind include; fixed.
Strict58657 passed production codec/graph and initial new tests. Registered graph/test after
build4035 exited. Final build/Debug/CTest53646 is running; targeted sanitizer compiles class
records/codec/graph/native snapshot, SemanticCapture and two corresponding tests. Actual
results pending. Full emitter/importer/API/CLI/provider/multiunit, source-free fresh-process,
full sanitizers/fuzzing/performance and remaining required kind coverage remain unfinished.
Goal active, no objective blocker.

Final build53646 failed in the newly added SemanticCapture test's INFO ternary expression:
Catch's stream macro requires parentheses around the conditional. This is test-only; strict
production/new codec sources already passed. Sanitizer5752 is still compiling the same test
revision; wait for its terminal result before editing the active test source, then parenthesize
that expression and rerun. No production workaround or disabled test is appropriate.

After parenthesizing the test macro, build/Debug/CTest68311 passed. Debug [slcu]:237 cases
/95,196 assertions. The real class semantic closure now passes: ClassType plus built-in
Subroutine/FormalArgument members, pure prototype, property, hidden thisVar and their declared
types; generic scope/attachment/declared-type and class-inheritance checks all pass. Shared
fixture syntax/source IDs still use component callbacks, so this is not full artifact or
fresh-process acceptance. Sanitizer93336 is still running; collect before declaring its result.

Next prioritize a common two-phase semantic restore pipeline for implemented kinds: allocate
receiving identities before reference fixup, then restore embedded DeclaredTypes and publish
scopes/attachments/Compilation registration. Use existing native constructors/snapshot accessors
and extend missing preallocated fixup overloads rather than replaying semantic builders. This
must connect existing record codecs to actual source/syntax graph restoration and the eventual
CompiledUnit API, while remaining kind coverage (GenericClassDef, constraints, further types/
expressions/statements etc.) remains mandatory. Do not equate covered simple-class closure
with full SLCU or replace missing classes with external placeholders. Provider contracts,
CLI/multiunit/mixed/source-free/ASan/UBSan/performance acceptance still remain unfinished.

Targeted sanitizer93336 passed4 cases /17,905 assertions (ClassTypeRecords/Codec/Graph/
Snapshot, SemanticCapture and two tests instrumented; other compiler objects uninstrumented,
detect_leaks=0, halt_on_error=1). CTest68311 final20/20 in8.32s. Formatting/diff checks passed.
Final strict compile of completed tests/graph is running; previous strict58657 passed before
additional graph cases. Registry44 and real class capture closure are now verified components;
full restore orchestration and all original acceptance criteria remain active work.

Final strict69211 passed completed class records/codec/graph and both tests with -Wall
-Wextra -Werror -fno-exceptions -fno-rtti. No iteration process remains live. Next restore
orchestration must not reuse capture-only ObjectTable as an allocator: retain its NativeObject
category vocabulary where useful, but add an explicit receiving identity table / staged fixups.
CompilationUnitCodec currently allocates after resolving common edges; AttributeSnapshotAccess
currently only offers allocate-and-restore. These need preallocated/direct fixup paths to
support attribute-context cycles before common symbol publication. Native class/member caches
already provide preallocated fixups for several kinds. Preserve all working changes and
continue toward complete importer/API rather than treating component checks as final success.

## Preallocated unit and attribute context fixups (2026-12-06)

Previous turn made verified ClassType wire/graph progress. Added inert allocate and
preallocated restore overloads to AttributeSnapshotAccess and CompilationUnitSnapshotAccess;
existing allocate-and-restore APIs delegate to the same fixup logic. Added matching codec
overloads, sharing reference/string/syntax/value/library decoding through one internal path.
This removes the requirement to resolve common attribute edges before allocating a unit and
allows the same native identity to be referenced by an attribute's scope/context before its
fields are populated. No new public AST fields, semantic constructors, implicit std insertion,
getValue, parsing or scope publication in these operations.

Preallocated unit restore rejects foreign/nonempty/published/occupied metadata targets and
codec restore checks exact library identity. Attribute restore rejects populated private state,
parent/sibling/syntax/attributes and foreign scope or symbol contexts. The symbol-context check
now also checks a scope symbol's own Compilation even when it has no parent; this matters for
fresh receiving objects. Added byte fixtures with producer destroyed before restoring a
unit<->attribute cycle in both fixup orders, deferred value retained until explicit ordinary
getValue(), and foreign/occupied rejection. Syntax is retained in component fixtures; no full
artifact import claim. Existing convenience-codec tests continue covering their callers.

Initial build95007 passed. Registered PreallocatedContextTests after it exited, added the
unparented-foreign-scope guard and unit attribute occupancy guard. Final build/Debug/CTest69762
ran successfully through Debug239 cases /95,249 assertions; CTest result still to collect.
Strict45075 and targeted sanitizer15771 running (AttributeSnapshot/Codec,
CompilationUnitSnapshot/Codec, new tests and existing AttributeCodecTests instrumented;
other linked compiler objects uninstrumented). Registry remains44. Next receiving identity
registry and staged dispatcher must wire these existing paths into full graph restoration.
Remaining kinds, full API/CLI/provider/multiunit/source-free/fuzz/sanitizer/performance gates
remain mandatory and unfinished. Goal active, no objective blocker.

Final results: build/Debug/CTest69762 passed239 cases /95,249 assertions and CTest20/20
in8.09s. Strict45075 passed -Wall -Wextra -Werror -fno-exceptions -fno-rtti. Targeted
sanitizer15771 passed3 cases /74 assertions with the four modified snapshot/codec sources and
two test files instrumented; other compiler objects uninstrumented, detect_leaks=0,
halt_on_error=1. Formatting/diff checks passed. No iteration process remains live.

Next implement a receiving object identity registry tied to validated RecordTableView IDs,
with mutable local Symbol/DeclaredType access for fixup and const typed nonlocal resolution.
Validate record/native category and duplicate/alias binding before publication; do not cast
away const from capture-only NativeObject or use producer addresses. Connect allocation and
fixup dispatch incrementally across existing concrete codecs, extending remaining native
preallocation paths where cycles require them. Attribute/unit cycle fixtures now demonstrate
the required identity discipline. Full graph/source/syntax restoration and Compilation
registration must ultimately operate from artifact records alone in a new process; these
component fixtures retain syntax and do not yet meet that acceptance criterion. Goal active.

## Receiving symbol identity registry (2026-12-06)

Previous turn made verified preallocated context-fixup progress. Added RestoredSymbolTable,
created from validated RecordTableView metadata before native allocation. Indexes local
Symbol records and embedded DeclaredType records, preserves sparse64-bit IDs / record indices,
uses generated concrete-symbol recognition and pinned common SymbolKind, reuses
indexDeclaredTypeOwners for bidirectional ownership. Table owns metadata, not native objects
or producer addresses. Mutable local access is explicit and does not cast away const; nonlocal
builtin/provider references stay in existing typed receiving resolvers.

Binding validates native kind, known ID, receiving scope/parent ownership and one-to-one
symbol identity; repeated identical binding is idempotent and replacement/aliasing fails.
DeclaredType binding requires its symbol to be bound first and the exact native embedded
field returned by Symbol::getDeclaredType(), without evaluation. Unowned unsupported declared
types fail table creation rather than being allocated independently. allBound reports phase
readiness. Registry is move-only, tied to one receiving Compilation. A defaulted move-assignment
warning due to its reference member was fixed by deleting assignment explicitly.

Added sparse/max-ID, wrong-kind, duplicate/replacement/alias, foreign parent, missing owner,
embedded field, limits and move tests. Existing producer-destroy unit<->attribute byte fixture
now resolves both cycle directions through this table instead of manually selecting pointers.
Build73886 passed, then final build/Debug/CTest58106 passed241 cases /95,304 assertions and
CTest20/20 in8.32s. Strict68621 and targeted sanitizer88622 results pending collection.
Sanitizer instruments RestoredSymbolTable, DeclaredTypeRecords and new registry/context tests;
other linked compiler objects uninstrumented. Registry wire kinds remain44. Staged allocator /
fixup dispatcher, full source/syntax record orchestration, Compilation registration and all
remaining kinds/API/CLI/provider/multiunit/source-free/performance gates remain unfinished.
Goal active, no objective blocker.

Targeted sanitizer88622 passed4 cases /108 assertions. Strict68621 found a missing explicit
aggregate owner initializer in Entry; changed to Entry{} plus recordIndex assignment. Audit
of generic symbol-prefix reading found the schema generator classified CommonSymbol anywhere
in a record, while all current concrete codecs use it as the first length-prefixed payload.
Generator now enforces this prefix contract (u64 length, bytes/CommonSymbol with matching count,
exactly one common payload). Added offset/width/count/duplicate negative schema tests;
26 generator cases passed. No wire schema/digest change. Final build/Debug/CTest64188 running
after generator timestamp regeneration; strict and targeted sanitizer refreshed for final code.

Refreshed strict14484 passed. Refreshed sanitizer89839 passed4 cases /108 assertions after
explicit Entry initialization. Formatting/diff checks passed; schema generator26 cases passed.
Final rebuild64188 remains running due regenerated header timestamps. Next allocation-dispatch
audit: ordinary ParameterSymbol constructor accepts immutable local/port flags from its payload;
TypeParameter raw RestoreTag requires an already-allocated TypeAlias, so allocate aliases before
type parameters without calling the ordinary alias-creating constructor. FormalArgument, Net,
Package and imports still need preallocated snapshot/codec fixups; reuse their current decoding
and validation rather than duplicating field semantics. Unit/Attribute and several method/type
adapters already support the required identity-preserving path. Definition unique ownership
must still transfer through Compilation's existing registry adoption, not an unrelated store.

Final build/Debug/CTest64188 passed:241 cases /95,304 assertions; CTest20/20 in8.53s.
Strict14484 and targeted sanitizer89839 passed (4 cases /108 assertions); generator26 cases
and formatting/diff checks passed. No iteration process remains live. Receiving identity
registry is now exercised through byte-driven cyclic context restoration; full staged
allocation/fixup dispatch and original whole-artifact acceptance are still unfinished.
Goal remains active, no objective blocker.

## Staged semantic allocation and fixup dispatcher (2026-12-06)

Previous turn made verified receiving-registry progress. Added SemanticRestore context and
three operations: allocateSemanticSymbol, restoreSemanticSymbol, restoreSemanticDeclaredType.
Allocation uses existing constructors/raw unit+attribute allocation and registers embedded
DeclaredTypes alongside owners. Reverse owner->DeclaredType identity comes from the already
validated RestoredSymbolTable map; no repeated whole-table scan or const_cast. Fixup requires
all local symbol/type identities bound, resolves local refs from that table and nonlocal refs
through typed receiving callbacks, reuses existing record/snapshot codecs, and never publishes
scopes or root registration. Allocation/fixup enforce object and per-record byte limits;
unit decoding receives the caller's edge budget. Failed attempts must be discarded.

Current dispatch covers12 concrete symbol records: CompilationUnit, Attribute, Variable,
ClassProperty, FormalArgument, ClassType, Subroutine, MethodPrototype, StatementBlock,
TypeAlias, ForwardingTypedef and NetType. Other existing records return explicit unsupported
errors; this is incomplete coverage, not a reduced acceptance scope. DeclaredType restoration
uses exact embedded allocation plus existing typed decoder/native direct fixup.

Added preallocated Variable/ClassProperty codec overloads through shared restoreVariableFields,
including native lifetime/flags validation, and preallocated FormalArgumentSnapshotAccess using
its existing private-cache validator and evaluating sentinel. Convenience factories delegate
to the same fixups. Tests now drive the unit<->attribute producer-destroy byte fixture entirely
through generic allocation/fixup dispatch. New multi-kind record fixture allocates and fixes
class/property, method/prototype cycle, argument, block, variable, alias/forward and user net
type in both orders, then restores declared types and checks receiving builtin/class identities.
It intentionally has no ScopeState/publication or source graph and is not full artifact import.

Build18036 passed. First Debug23796 failed only because new fixture encoded Static but expected
Automatic; corrected using WireEnum mapping. Added allocation limits; build34196 found the
implementation signature missing the new limits parameter (header updated), then fixed it.
Final build/Debug/CTest9962 and strict20760 are running. Targeted sanitizer still to run.
Registry remains44. Next extend remaining allocation/fixup kinds and add generic scope / port /
parent publication, then connect source/syntax, Compilation registration and full API/CLI.
All original provider/multiunit/source-free/fuzz/sanitizer/performance gates remain unfinished.
Goal active, no objective blocker.

Build/Debug/CTest9962 passed242 cases /95,440 assertions, CTest20/20 in8.00s. Strict20760
and formatting/diff checks passed. First sanitizer command had an incorrect Catch2 archive
path and exited before compilation; corrected path, actual sanitizer96637 running. It
instruments SemanticRestore, VariableCodec, ClassPropertyCodec, RestoredSymbolTable,
ast/symbols/VariableSymbols.cpp and dispatcher/context/formal snapshot tests. Other compiler
objects remain uninstrumented.

Ownership audit found the dispatcher must explicitly compare its Compilation argument with
the receiving table's Compilation before allocating non-scope symbols (unparented plain
variables do not intrinsically identify their allocator). Add that accessor/check and negative
cross-Compilation allocation/fixup tests after sanitizer96637 finishes, avoiding edits while
its compiler is active. DeclaredType fixup should also reject a frozen receiving Compilation
through the table. These are boundary checks needed before further dispatcher integration.


### Semantic dispatcher ownership boundary and parameter fixup

Completed explicit receiving Compilation identity checks before allocation / symbol fixup,
and frozen Compilation rejection for declared-type fixup. Cross-Compilation tests include
unparented ordinary variables. Final ownership-boundary build passed; Debug242 cases /95,446
assertions, CTest20/20 in8.51s, targeted ASan/UBSan6 cases /431 assertions. Sanitizer scope is
SemanticRestore, VariableCodec, ClassPropertyCodec, RestoredSymbolTable, VariableSymbols.cpp
and dispatcher/context/formal snapshot tests; remaining static compiler code uninstrumented.

Extended staged dispatcher to ParameterSymbol (13 supported symbol records). Allocation reads
immutable local/port flags from its validated payload and binds its exact embedded DeclaredType.
Shared decodeParameterSymbolSnapshot resolves receiving cached values without evaluation;
preallocated native fixup rejects incompatible local/port flags and occupied caches / scope /
port state. Existing convenience factory uses the same native fixup. Expanded both-order graph
test with a cached parameter and incompatible-target / repeat-fixup checks. Initial build39340
caught an incorrect port accessor spelling; corrected to existing getFirstPortBackref. Build /
Debug / CTest57538 running. No full import or checkpoint acceptance claim.

Next: complete remaining concrete allocation/fixups, scope / parent / port publication and
Compilation registration, then complete graph/API/CLI/provider/multiunit integration. All
mandatory source-free process, full coverage, sanitizer/fuzz and performance gates remain.


Parameter-dispatch build/Debug/CTest57538 passed:242 cases /95,470 assertions and CTest20/20
in8.11s. Strict compiler62451 passed (-Wall -Wextra -Werror -fno-exceptions -fno-rtti);
git diff --check passed. Targeted sanitizer47537 passed8 cases /1,153 assertions with no sanitizer report. Instrumentation covers SemanticRestore,
ParameterSymbolCodec, ParameterSymbolSnapshot, RestoredSymbolTable and dispatcher / parameter
snapshot / parameter codec tests, with the remaining compiler archive uninstrumented.
ASAN_OPTIONS=detect_leaks=0, UBSAN_OPTIONS=halt_on_error=1.

Next allocation dependency: NetSymbol stores a const NetType reference, so local NetType
identities must be allocated before NetSymbol. TypeParameter raw construction similarly
requires the existing hidden TypeAlias. The whole-graph allocator must schedule these
prerequisites without replaying ordinary alias construction or declared-type linking.
Existing generic dispatcher rejects repeated allocation; design orchestration around bound
identities rather than treating dependency order as wire record order. Goal remains active.


### Net allocation dependencies and staged fixup

Added raw NetSnapshotAccess allocation with the exact receiving NetType and an empty embedded
DeclaredType. Native preallocated fixup verifies immutable NetType identity and rejects occupied
delay / implicit / expansion / parent / port state. The factory shares this path. SemanticRestore
now supports Net (14 symbol record kinds), with a typed timing callback preserving unresolved,
cached-null and cached-nonnull delay states through the existing NetCodec.

Added allocateSemanticSymbols: two linear passes allocate independent symbols first, then nets,
so a NetType record can appear after its net. Unsupported kinds still fail and failed attempts
are discarded; this is not yet a complete graph allocator. The graph fixture reverses wire input
order and exercises early missing-prerequisite rejection, immutable receiving NetType identity,
cached-null delay, implicit/vectored flags and repeat fixup rejection. Port and scope publication
remain separate and unfinished. Build/Debug/CTest82033 and strict compiler checks running.
Next prerequisites include hidden type aliases for TypeParameter; root/scope publication must
preserve the existing member-before-parent ordering. Full specification acceptance remains open.


Build/Debug/CTest82033 passed242 cases /95,482 assertions, CTest20/20 in8.66s;
strict19786 passed. Test audit caught that RecordWriter sorts records by ID, so reversing
input alone does not establish a reversed allocation dependency. Strengthened fixture by
assigning net ID10 (NetType ID17) and explicitly checking record offsets: net precedes its
required type in the actual receiving table. Both fixup orders remain exercised. Revalidation
and targeted sanitizer follow this test correction.


Net final build/Debug/CTest5392 passed242 cases /95,488 assertions, CTest20/20 in8.39s.
Targeted ASan/UBSan13615 passed6 cases /1,484 assertions without reports. Instrumented
SemanticRestore, NetCodec, NetSnapshot, RestoredSymbolTable and dispatcher/net/context tests;
other linked compiler objects uninstrumented; detect_leaks=0, halt_on_error=1.

Extended prerequisite allocation to TypeParameter (15 symbol kinds). Raw native allocation
receives the existing mutable TypeAlias and immutable local/port flags without creating or
linking an alias. Preallocated fixup verifies those identities/flags and assigns raw default
syntax / restriction. Existing factory shares this path. Dispatcher allocates TypeAlias before
TypeParameter regardless of record ID and resolves native state through the existing typed
codec. Added parameter ID23 before alias ID25, exact alias and embedded link assertions,
unresolved alias target preservation, Class restriction and incompatible repeated fixup checks.
Build/Debug/CTest16789 running. Scope/registration publication and all end-to-end gates remain
unfinished; no goal completion claim.


Type-parameter build/Debug/CTest16789 passed242 cases /95,524 assertions, CTest20/20 in8.33s.
Strict52543 and git diff --check passed. Targeted sanitizer12011 running with SemanticRestore,
TypeParameterCodec, TypeParameterSnapshot, RestoredSymbolTable and dispatcher/type-parameter
snapshot/type-parameter codec tests instrumented. Other compiler archive code uninstrumented.

Next implementation details from native audit: PackageSymbol has a required default NetType
and belongs in the dependent allocation pass; ExplicitImport/WildcardImport names are mutable
string_views and can be copied during preallocated fixup; DeferredMemberSymbol has a const
syntax node reference and must allocate from the already-restored syntax identity. Its private
class and restoration adapter are in Scope.cpp. Root registration must precede SymbolScope
attachment for root members, while local member lists must precede their attachment batch.


Targeted type-parameter sanitizer12011 passed6 cases /2,518 assertions without reports,
with the instrumentation scope above (detect_leaks=0, halt_on_error=1). All sessions started
in this iteration are terminal and collected. Next: package/import/deferred-member staged
allocation and fixup, then scope/registration integration. Goal active, no objective blocker;
full artifact APIs/CLI, provider/multiunit integration, all remaining AST kinds, source-free
new-process acceptance, full sanitizer/fuzz and performance gates remain mandatory and open.


### Package / import / deferred-member staged restoration

Extended the generic allocator/fixup dispatcher to Package, PackageImport and DeferredMember
(18 supported symbol record kinds, with explicit/wildcard imports sharing one wire kind).
Packages join the dependent allocation pass because their default NetType is immutable.
Preallocated package fixup validates receiving Compilation/default NetType and empty scope,
exports and timing state, then restores saved metadata/maps via the existing native adapter.
Import fixup copies names into receiving storage and restores initialized/package/target caches
without lookup; pristine explicit/wildcard targets and concrete kinds are checked. Deferred
members allocate against their exact restored syntax node and fix common state without
Scope::addMembers, expansion or member counting. Its adapter remains with the private class
in Scope.cpp. Convenience factories now share these native fixups and typed payload decoders.

The both-order dispatcher fixture adds package flags/default lifetime, explicit and wildcard
cached imports to the same receiving package, exact imported parameter identity, and a deferred
continuous-assignment syntax anchor. Syntax is retained component fixture storage, not evidence
of full source-free artifact restoration. Native component tests still cover cache variants,
export maps and later deferred expansion. Build/Debug/CTest56125 running; sanitizer pending.
Scope/parent/port/root publication, Definition allocation/adoption, full graph/API/CLI/provider
integration and all original end-to-end gates remain unfinished. Goal active, no blocker.


Initial build/Debug/CTest56125 passed242 cases /95,579 assertions, CTest20/20 in8.68s;
strict17475 passed. Native import ownership audit added a check for imported Scope's own
Compilation, including unparented scopes, before any mutation. A negative fixture verifies
foreign ClassType rejection and pristine target caches. Rebuild12255 failed because that test
included types/AllTypes.h but ClassType's full definition is in symbols/ClassSymbols.h.
Sanitizer10228 was already compiling the same test; wait for its terminal result before
correcting the include and rerunning, preserving stable compiler inputs. No production failure
was observed in this build. Final validation remains pending.

Next Definition integration requires retained unique_ptr ownership before registry adoption:
DefinitionSnapshotAccess currently allocates and fills in one call in CompilationUnitSnapshot.cpp;
DefinitionCodec restores common state afterwards. Its immutable defaultNetType/sourceLibrary
must be available at allocation, while parent/index and parameter/bind/common references need
separate fixup. Do not arena-emplace this nontrivial object or publish parent links before scope
member lists. DefinitionRegistrySnapshotAccess::restore already validates then transfers a vector
of unique_ptrs into Compilation; preserve that lifecycle for the staged importer.


Sanitizer10228 terminated with the same test include compilation failure (no test execution).
After it was terminal, changed the test include to symbols/ClassSymbols.h. Refreshed final
build/Debug/CTest64607 and targeted sanitizer32764 are running. Sanitizer compiles
SemanticRestore, ImportCodec/Snapshot, PackageCodec/Snapshot, DeferredMemberCodec, Scope.cpp,
and dispatcher/import/package snapshot/package codec/deferred tests; other compiler archive
objects remain uninstrumented. Logs: build/slcu/package-dispatch-final-{build,debug,ctest,asan}.log.
Do not treat the earlier green pre-ownership-check run as final validation for this change.


Final build/Debug/CTest64607 passed243 cases /95,587 assertions and CTest20/20 in8.93s.
The new test confirms foreign unparented imported scopes fail before names/caches mutate.
Targeted sanitizer32764 remains running; do not restart on observation timeout. The final strict
check77388 covers the added ownership guard and corrected import test. Earlier strict17475
covered the other changed production sources and dispatcher fixture. Design documentation now
states the current 18-kind dispatcher and allocation dependencies without superseded counts.


Final strict77388 passed. Targeted sanitizer32764 passed9 cases /1,657 assertions without
reports, instrumenting the dispatcher, import/package codecs and snapshots, deferred codec,
Scope.cpp and dispatcher/import/package/deferred tests as listed above. Remaining compiler
objects uninstrumented; ASAN_OPTIONS=detect_leaks=0, UBSAN_OPTIONS=halt_on_error=1.
Final git diff --check passed. All sessions started in this iteration are terminal and collected.
Next: Definition allocation/fixup with unique ownership, and scope/member/parent publication
using existing validated ScopeState/SymbolScope records and native adapters. Keep root member
publication ahead of root-parent attachment; do not silently omit builtin/provider scope state.
Full source graph / registration / API / CLI / provider / multiunit and remaining-kind coverage,
source-free new-process acceptance, full sanitizer/fuzz and performance remain mandatory.
Goal remains active with no objective blocker.


### Staged Definition allocation and ownership adoption

Added DefinitionSnapshotAccess::allocate and preallocated field restoration without parent/index
publication. Existing factory delegates and retains its prior explicit parent attachment contract.
DefinitionCodec now shares decoded common/native state between factory and preallocated overload.
Initial build12546 found the newly used NetType ownership accessor needed types/NetType.h;
added the complete type include before rebuilding.

RestoredSymbolTable retains unique_ptr definitions until adoption (other symbols remain arena
owned). ownDefinition validates/binds identity; adoptDefinitions validates saved ownership
bijection, reorders into saved registration order, delegates to existing registry restoration,
and restores its original unique_ptr vector on validation failure. Successful adoption transfers
ownership to Compilation. The dispatcher allocates Definition after its NetType and library,
then fixes saved fields using receiving graph callbacks; scope publication remains separate.
SemanticRestoreContext now includes a receiving SyntaxTree resolver. Dispatch covers19 symbol
record kinds; no new schema kind was needed (registry44).

Extended both-order fixture with two definitions and a receiving unit, checking raw allocation,
exact NetType, initially absent parents, failed adoption before parent publication, duplicate
ownership rejection, member-list publication and successful adoption in the reverse of allocation
order. Existing parameter/bind/native registry tests continue to exercise complete definition
state. Build/Debug99585 passed243 cases /95,625 assertions; CTest and strict84329 pending.
Targeted sanitizer pending. Next verify duplicated Definition parent/index versus SymbolScope
service state, then integrate scope and root publication and the remaining full graph pipeline.
All original source-free process / CLI / provider / multiunit / coverage / sanitizer / performance
gates remain open. Goal active, no objective blocker.


Build/Debug/CTest99585 passed243 cases /95,625 assertions, CTest20/20 in8.44s; strict84329
passed. Added cross-record validation in indexSymbolScopes: Definition's duplicated parent/index
must equal its SymbolScope service attachment. Tests cover consistent metadata, mismatched index
and mismatched parent. Final build/Debug/CTest20748 and targeted sanitizer38934 are running.
Sanitizer instruments SemanticRestore, CompilationUnitSnapshot, DefinitionCodec,
DefinitionRegistrySnapshot, RestoredSymbolTable, ScopeRecords and dispatcher/unit snapshot/
definition codec/table/scope-record tests. Other compiler objects remain uninstrumented.
All logs use build/slcu/definition-dispatch-*; do not restart live sessions on observation timeout.


Final build/Debug/CTest20748 passed243 cases /95,643 assertions, CTest20/20 in8.47s.
Strict4093 passed the new ScopeRecords validation and its tests; strict84329 covered other
changed dispatcher/definition/ownership code and fixtures. git diff --check passed.
Sanitizer38934 remains live; its result must be collected before claiming sanitizer validation.


Sanitizer38934 terminated during compilation with Disk quota exceeded for a temporary object;
no sanitizer tests ran. Removed only five known generated /tmp/slcu-{semantic-restore,
parameter-dispatch,net-dispatch,type-parameter-dispatch,package-dispatch}-asan binaries from
these iterations (about640MiB); retained all validation logs and repository files. Restarted
the same definition sanitizer after this verified terminal failure and cleanup, writing
build/slcu/definition-dispatch-final-asan.log. This is a resource issue, not an objective blocker.


Live continuation handle after quota cleanup: sanitizer47580, output
build/slcu/definition-dispatch-final-asan.log, binary /tmp/slcu-definition-dispatch-asan.
/tmp now reports2.1GiB available after cleanup. All other builds/tests/strict checks started
in this iteration are terminal and collected. Preserve the running handle and poll it; do not
restart on a timeout. Next code work is general scope/member/parent publication using
indexSymbolScopes + ScopeCodec + restoreSymbolScopes, with root registration between local
member publication and parent attachment. Then integrate shared source/syntax collection and
Compilation registration records / APIs, retaining all original acceptance requirements.


Definition sanitizer47580 passed12 cases /997 assertions after temporary artifact cleanup,
without reports. All Definition iteration sessions are terminal and collected.

### Generic scope/member/parent publication

Added restoreSemanticScopes and restoreSemanticParents. Both validate receiving Compilation,
allocation completion, object/byte/edge/depth limits and full SymbolScope/ScopeState coverage.
Local scope publication resolves exact receiving owners and reuses ScopeCodec/ScopeSnapshot
for raw member links, indexes, names, flags and wildcard caches. It rejects nonlocal ScopeState
owners explicitly for separate registration/provider handling, and preflights occupied local
scopes before mutation. Parent publication verifies every saved member list is already present,
then resolves all attachments and calls existing batched restoreSymbolScopes. Root-bound units
must already be attached by Compilation registration; hidden nonmember aliases are attached
without adding members or names.

Expanded the dispatcher fixture with ScopeState/SymbolScope services for all symbols, nested
class/method/package memberships, pending unit flags, wildcard import caches, hidden alias
attachments and builtin root parent. Tests exercise local scopes -> native root registration ->
parents -> Definition adoption, reject early parent publication and foreign/limited publication,
and preserve hidden aliases outside members. These are component records and native registration,
not full source-free artifact acceptance.

First build42525 caught that Symbol::as_if<Scope> returns const Scope even from a mutable symbol.
Added ScopeSnapshotAccess::getScope using the existing native Symbol visitor and typed mutable
owner.as<T>() casts, without const_cast or a parallel kind list. Rebuild/Debug/CTest73601 running.
Next complete remaining publication edges and integrate source/syntax/registration record graph,
public APIs/CLI/provider/multiunit plus all original full-coverage and validation gates.


Scope build/Debug/CTest73601 passed243 cases /95,713 assertions, CTest20/20 in8.27s.
Targeted sanitizer54534 and strict40278 are running. Sanitizer instruments SemanticRestore,
ScopeSnapshot (including mutable visitor), ScopeCodec, ScopeRecords, RestoredSymbolTable,
CompilationRegistrationSnapshot and dispatcher/scope snapshot/scope codec/scope record/
Compilation registration tests. Other compiler objects remain uninstrumented, leak detection
off, UBSan halt-on-error enabled. Logs build/slcu/scope-publication-{asan,strict}.log.

Next publication edge: persisted ValueSymbol port backreferences in Variable, ClassProperty,
FormalArgument, ParameterSymbol and Net payloads. Reuse restoreValuePortBackrefs after scope
parents exist; it already validates receiving PortSymbol ownership and preserves list order.
Local Port concrete allocation remains missing, while predefined builtin primitive ports can
exercise this phase without inventing a substitute Port implementation. This is not permission
to omit local ports or other remaining concrete AST kinds from final coverage.


Strict40278 and diff checks passed. Targeted sanitizer54534 passed16 cases /1,094 assertions
without reports. All sessions from this scope-publication iteration are terminal and collected.
The generic publication phases are implemented for the current supported symbol records;
nonlocal scope registration and full artifact orchestration remain incomplete.

Correction to the port follow-up assumption: predefined gate ports are PrimitivePortSymbol,
not PortSymbol, so they cannot serve as valid ValueSymbol port-backreference targets. Do not
relax ValueSymbolCodec's native Port kind check. Next implement the real PortSymbol snapshot /
wire kind / capture / allocation / fixup path, then use it to test nonempty generic backreference
publication. PortSymbol constructor is allocation-only; private raw fields are type, initializer,
internalExpr, initializerSyntax and initializerLoc; public fields include internalSymbol,
externalLoc, direction, isNullPort and isAnsiPort. getType/getInitializer/getInternalExpr perform
binding and must never be used during capture/restore. Quiescent checkpoint validation must
exclude active binding because there is no dedicated private in-progress flag. MultiPort,
InterfacePort and all remaining concrete AST categories remain mandatory coverage work.
Goal active, no objective blocker.


### PortSymbol native/wire/capture/restore support

Added PortSnapshotAccess via a private friend in PortSymbols.h. It preserves internalSymbol,
externalLoc, direction, null/ANSI flags and raw type/initializer/internalExpr/initializerSyntax/
initializerLoc fields without calling lazy getters. Preallocated native fixup checks receiving
symbol/type ownership and pristine private caches, while parent/index and value backreferences
remain separate. Cached expressions require a cached type; internalSymbol must be a ValueSymbol.
A quiescent checkpoint is required because native port binding has no in-progress flag.

Added explicit Port record kind45 (section7 Object, registry now45), schema descriptors,
shape/reference validation, framing and typed codec. CommonSymbol is followed by four Object
references, three source/syntax IDs, direction and flags. Expression refs cannot be builtin.
Capture/restore dispatch uses the existing ObjectTable and RestoredSymbolTable identities;
Port has no embedded DeclaredType. Updated registry count assertion. Added PortTests.cpp with
pending/cached state, malformed framing/reference cases and producer-destroy typed-reference
restoration; it is not yet registered in CMake pending the current build.

Build27544 running after schema/public-header changes; compiler library and tools have compiled,
remaining broad test rebuild ongoing. Strict checks for new code/tests are running separately.
Next register tests after build terminates, connect real Port records to dispatcher graph tests
and implement generic ValueSymbol backreference publication through existing ValueSymbolCodec.
All original full artifact / fresh-process / CLI / provider / multiunit / remaining-kind / full
sanitizer / fuzz / performance gates remain mandatory and open. Goal active, no blocker.


Strict87923 found an incomplete Type in the new PortTests pointer-conversion checks; added
ast/types/Type.h. Corrected strict56412 passed for all three new implementation files and
PortTests. New tests are still unregistered until build27544 completes, to avoid changing the
active CMake build graph. Source/compiler targets have passed; broad public-header rebuild is
still compiling test/tool targets. No test execution or sanitizer claim for Port yet.


Build27544 completed successfully. Registered PortTests and added two real local Port records
to the generic restoration fixture. Added restoreSemanticPortBackrefs for Variable,
ClassProperty, FormalArgument, ParameterSymbol and Net records, reusing ValueSymbolCodec.
It requires all saved parent/index attachments already applied, validates aggregate reverse-edge
limits and pristine targets, then restores ordered lists without Port::getType. The fixture
checks early/repeated application rejection, exact two-port ordering and reciprocal internal
symbol identity; ports remain hidden from scope members and acquire parents in the parent phase.

Build/Debug/CTest14309 passed246 cases /96,365 assertions, CTest20/20 in8.37s. Extended the real
capture queue fixture with a cached native Port/Variable backreference cycle and typed graph
validation. Moved byte-limit checks before payload decoding in the reverse-edge collector.
Build74387 caught three wrapped call sites still passing decoded results instead of decoder
functions; corrected them. Final build/Debug/CTest13047 running. New tests and native codecs
passed strict56412 before this latest integration change; full targeted sanitizer pending.


Port final build/Debug/CTest13047 passed246 cases /96,386 assertions and CTest20/20
in8.13s. Strict37177 passed. Targeted ASan/UBSan19544 passed5 cases /1,462 assertions,
without reports. Instrumented PortSnapshot/Records/Codec, SemanticCapture/Restore,
ValueSymbolCodec, native ValueSymbol.cpp and Port/capture/restore tests; remaining compiler
objects uninstrumented, leak detection disabled. All Port sessions terminal and collected.

### Shared tree metadata capture

Added captureSyntaxTreeState and SyntaxTreeCaptureContext to the existing SyntaxTreeCodec.
Root, metadata-only syntax nodes, EOF token, source buffers, source library, diagnostic locations
and values now use caller-owned artifact identity callbacks. It reuses existing parser,
preprocessor, options and diagnostic codecs without per-tree ID allocation or semantic getters.
Metadata edge limits are checked before discovery and copying. Tests exercise two native trees
with shared identity maps, macro definition identity, distinct source occurrences, sparse IDs,
early budget rejection and discovery error propagation. Build66791 running; results pending.
This is the metadata discovery bridge for a shared collector, not complete artifact export.
Next connect shared source/syntax collection with semantic queue discovery and registration
records. All full artifact/new-process/CLI/provider/multiunit/coverage/performance gates remain
open; goal active, no objective blocker.


Build66791 passed. Initial tests46276 caught an incorrect new test assumption: native
PreprocessorMetadata includes18 predefined macros in addition to the user macro. Replaced
that assertion with exact native-count comparison and user-definition identity membership.
Corrected build/Debug/CTest11064 passed247 cases /96,408 assertions and CTest20/20 in8.89s.
Strict97921 passed. Targeted ASan/UBSan61494 passed5 cases /1,097 assertions with SyntaxTreeCodec
and SyntaxTreeRecordTests instrumented; other linked objects uninstrumented, leak detection
disabled, UBSan halt-on-error enabled, no reports. git diff --check passed. All sessions from
this iteration terminal and collected. Shared tree capture is currently a tested bridge API;
production shared source/syntax/semantic collection remains the immediate next implementation.

Collector integration notes: captureSyntaxGraph already accepts multiple roots, extra metadata
nodes/tokens/locations and returns native syntax/source identity maps plus extra token/location
IDs. encodeSyntaxGraph preserves syntax/token/source IDs but remaps location and string IDs;
its EncodedSyntaxGraph.locations is the required normalized-to-wire map. RecordStringTable and
RecordValueTable must continue the emitted table (integer token values already occupy Value
IDs). captureSyntaxTreeState allows metadata discovery through shared callbacks, including
nodes absent from root child traversal. Avoid per-tree captureSyntaxTreeGraph calls for a
multi-tree artifact: they allocate independent IDs. Registration capture supplies ordered units,
retained trees, syntax metadata, libraries and global instantiations; it still needs wire records.
Goal remains active. No acceptance or whole-artifact success claim.


### Shared source/syntax/tree artifact capture

Added SyntaxTreeCapture.h/.cpp and CMake registration. captureSyntaxTrees accepts tree ObjectIds
assigned by the enclosing semantic ObjectTable, captures metadata-only nodes/tokens/source
occurrences/locations into one syntax/source graph, then appends addressable tree records via
SyntaxTreeCodec and shared RecordStringTable/RecordValueTable. Diagnostic values are interned
after token integer records, preserving the common Value domain. It returns native-to-wire
syntax/source/location/library maps for AST capture; location IDs use encodeSyntaxGraph's
normalized-to-wire map. Extra AST-discovered syntax and locations join the same closure.
It rejects duplicate owner/native-tree identities, null inputs, foreign source managers,
conflicting library metadata and discovery limits. Two metadata traversals discover then encode;
neither parses or builds semantic objects. Semantic queue and registration records still need
integration, so this is not yet a complete artifact exporter.

Extended the receiving tree lifetime test with two distinct native trees from one producer
SourceManager and identical source paths with different contents. Producer objects are destroyed
before record decoding; ready trees restore with distinct roots, source occurrences and macro
metadata through one shared arena. Added AST-only syntax/source locations (including NoLocation),
source-library mapping and negative input tests. Initial build20499 caught a missing Catch2
GENERATE header; added the explicit generator header. Corrected build/Debug/CTest60157 passed
248 cases /96,500 assertions, CTest20/20 in8.11s. Targeted sanitizer39502 and strict60428 running.
Next join this collector with semantic discovery and root/Compilation registration wire state.
All remaining concrete-kind, checkpoint, provider, multiunit, CLI, fresh-process, full-sanitizer
and performance acceptance requirements remain mandatory and open. Goal active, no blocker.


Initial shared-tree strict60428 and targeted ASan/UBSan39502 passed (6 cases /1,189 assertions),
without reports. Extended the collector to accept additional registration-only SourceLibrary
objects, necessary for the default compilation-unit library when no SyntaxTree/source occurrence
points at it. Tests cover its serialized metadata and native-to-wire mapping, conflicting names
and null extra libraries. Final build/Debug/CTest35573 passed248 cases /96,504 assertions and
CTest20/20 in8.22s; strict51038 passed. Final targeted sanitizer76459 running; same instrumentation
as39502 (SyntaxTreeCapture, SyntaxTreeCodec and SyntaxTreeRecordTests; other objects uninstrumented,
leak detection disabled, UBSan halt-on-error enabled).

Next implementation can drain SemanticCapture's ObjectTable once for non-forcing discovery,
collect extra syntax/locations/libraries and tree IDs, invoke captureSyntaxTrees, then emit AST
records with its final maps and shared string/value tables. Skip queued SyntaxTree objects in
the final semantic pass because their five records are already emitted by captureSyntaxTrees.
DimensionList identities need anchors from generated syntax container accessors before final
encoding; findSyntaxContainer/getDimensionField already expose these. Root/definition registry
state must be serialized next, not synthesized by replaying addSyntaxTree or symbol insertion.

Final sanitizer76459 passed6 cases /1,193 assertions without reports. All sessions from this
iteration are terminal and collected. Diff check passed. Goal active, no objective blocker.


### Combined semantic/source/syntax record capture

Added SemanticGraphCapture.h/.cpp and CMake registration. captureSemanticGraph drains a seeded
ObjectTable through existing typed SemanticCapture codecs to discover the materialized closure,
collects real syntax/location/library identities, then invokes captureSyntaxTrees once for all
queued trees and additional AST edges. Final encoding continues shared string/value tables;
queued trees are skipped because their addressable records already exist. Generated syntax
container accessors build a DimensionList-to-field anchor index, preserving embedded syntax
storage rather than duplicating it. Discovery payloads are discarded and never published.
A changed semantic queue during final encoding is rejected; finalized/elaborated compilations,
foreign source managers, missing edges and limits fail explicitly. Caller binds builtin/provider
identities and seeds registration roots; registration wire records and controlled RegisteredUnit
preparation remain unfinished. This is not a public complete emit operation.

New test captures native early state produced by addSyntaxTree for a package, parameterized
module with ports/nets, and a separate initialized array variable. It seeds actual unit/tree/
definition registration roots, includes a cached shared Attribute value, destroys the producer,
then validates the common record image, typed scope/declared-type graphs, addressable trees,
source/syntax graph, cached constant and syntax-field dimension anchor. It compares deferred
type/initializer state and registration roots before/after capture and verifies one record per
queued ObjectID. The fixture does not yet restore the whole Compilation or prove fresh-process
elaboration. Build26003 and focused test passed; expanded build/Debug/CTest25457 passed249 cases /
96,558 assertions and CTest20/20 in8.27s. Strict16120 and targeted sanitizer88013 running.
Next implement registration wire state and receiving graph orchestration to replace retained
native registration snapshots in end-to-end restoration. All mandatory full-kind, provider,
multiunit, CLI, source-free new-process, regression/full-sanitizer and performance gates remain
open. Goal active, no objective blocker.


Strict16120 passed. Sanitizer88013 failed during linking because /tmp had insufficient space;
no sanitizer test ran in that attempt. Removed only known completed generated binaries
slcu-tree-capture-asan, slcu-shared-trees-asan, slcu-port-dispatch-asan,
slcu-scope-publication-asan and slcu-definition-dispatch-asan (logs retained). Rerun8541 is active.
It instruments SemanticGraphCapture, SemanticCapture, SyntaxTreeCapture and SemanticCaptureTests;
other linked compiler objects remain uninstrumented, leak detection disabled, halt-on-error enabled.

Registration audit for the next step: CompilationRegistrationSnapshot currently covers root,
units, trees, syntax metadata, libraries and globalInstantiations only. packageMap is a separate
native registration table and MUST be restored (including the receiving builtin std identity)
for getPackage and package imports to work; it is not reconstructed by restoring PackageSymbol.
Other native state in Compilation.h still requires classification/persistence: externDefMap,
outOfBlockDecls, config registries, defaultLiblist, referenceStatusMap, enum declarations,
vectorTypeCache, diagnostic maps/counters, pending conflicts/directives, clocking/default-disable
maps and allocation/system-ID counters. Do not equate root/definition adoption with complete
Compilation restoration. Registration wire records should retain these actual indices/state;
no addSyntaxTree or createPackage replay is allowed for saved objects.


Sanitizer8541 passed2 cases /483 assertions without reports after generated temporary-binary
cleanup. Strict16120 and diff checks passed; all combined graph capture sessions are collected.

Extended CompilationRegistrationSnapshot with sorted user package bindings. Capture excludes
the builtin std entry; native restore retains the receiving canonical std package and publishes
validated local package bindings directly, without createPackage or package lookup replay.
It rejects foreign/null/builtin/duplicate/unsorted bindings and a nonempty receiving user registry
before root publication. New test remaps a real producer package to a preallocated receiving
PackageSymbol, checks pre-publication failures leave root/package state unchanged, destroys the
producer, and verifies exact getPackage identity plus the receiving std binding. This is native
registration integration; serialized UnitState and full Compilation state remain open.
Build/Debug/CTest45555 running. Next wire the registration state, including package bindings,
into the common captured/restored graph. Goal active, no objective blocker.


Package registration build/Debug/CTest45555 passed250 cases /96,578 assertions and CTest20/20
in8.38s. Strict88210 passed; git diff --check passed. Targeted sanitizer95846 running with
CompilationRegistrationSnapshot, PackageSnapshot and CompilationRegistrationSnapshotTests
instrumented (other compiler objects uninstrumented, leak detection disabled, halt-on-error).

Package registration sanitizer95846 completed successfully; see package-registration-asan.log
for the final assertion count. All sessions from this iteration are terminal and collected.
Next: registration wire records and receiving graph orchestration. Goal remains active.

Final package registration sanitizer result: 3 cases /59 assertions, no reports.


### Compilation registration wire record

Added RegistrationRecords.h/.cpp and CompilationRegistration service kind46 in section11,
cardinality0..1 for component images (complete-unit required-record policy is still pending).
The explicit payload contains length-prefixed root ScopePayload, flags, ordered unique unit /
tree / package / library / global-instantiation IDs and fixed64-byte syntax metadata entries
(syntax, local retained-tree reference, net-type reference, flags, unconnected drive, time scale).
Root member references must match unit order; metadata syntax IDs are unique; metadata trees
must belong to the retained list. Shape validation performs no metadata-vector allocations;
decode preflights counts/bytes, shares aggregate entry limits with nested root scope, validates
trusted builtin references and duplicates. Tree membership validation uses a hash set, avoiding
quadratic metadata-by-tree scans. Updated schema descriptors, PrimitiveRecords registration,
CMake and registry count46. Other mandatory UnitMetadata/checkpoint/global state remains open.

Added RegistrationRecordTests for ordered roundtrip, optional metadata states, all drive values,
shared root/outer budgets, record cardinality, all-byte truncation, trailing data, invalid lengths,
foreign tree tags/IDs, duplicate IDs and root/unit mismatch. Initial build93186 found a missing
TokenRecords.h include for SyntaxId; corrected. Full schema rebuild/Debug/CTest75841 and
strict19738 are active. Next typed codec must resolve this record into the native registration
snapshot and publish via CompilationRegistrationSnapshotAccess, with no frontend replay.
ScopeCodec currently exposes only restoreScope (decodes and immediately publishes); factor its
existing decode body into decodeScopeSnapshot so root registration can reuse it without premature
root publication or duplicated name/import decoding. Goal active, no objective blocker.


Strict19738 passed. Targeted sanitizer75756 passed2 cases /339 assertions without reports,
with RegistrationRecords, ScopeRecords and RegistrationRecordTests instrumented; other objects
uninstrumented, leak detection disabled, halt-on-error enabled. Full schema rebuild/Debug/CTest
75841 remains active (last observed compiling serialization test objects). Do not restart it.


Registration record schema rebuild/Debug/CTest75841 completed successfully:252 cases /96,917
assertions, CTest20/20 in8.38s. All prior record sessions terminal and collected.

### Typed registration codec and deferred root publication

Factored existing ScopeCodec resolution into decodeScopeSnapshot, preserving restoreScope as
its publication wrapper. Added RegistrationCodec.h/.cpp: captureRegistration uses native
registration snapshots and shared graph ID callbacks; metadata ordering follows SyntaxIDs rather
than native pointer-hash order. decodeRegistrationSnapshot resolves local units/packages, shared
owned trees, libraries, global names and typed module/net metadata into receiving native state,
reusing decodeScopeSnapshot without publishing root members. It validates aggregate entry/name
budgets, receiving unit/package ownership, name ordering, tree membership and target categories.
Publication remains CompilationRegistrationSnapshotAccess::restore, after all graph phases.
Exposed validateRegistrationState to share wire validation without re-encoding temporary bytes.

New RegistrationCodecTests serialize real registration state, destroy the producer, remap to
receiving native unit/package/builtin objects, decode without attaching the root, reject invalid
categories/names/IDs/limits, then publish exact package/tree/root identities. Syntax is retained
in this component fixture, so it does not prove complete source-free artifact restoration.
Build75324 passed. Initial tests56652 found a test assumption: native syntaxMetadata also contains
the package declaration, not just the module. Corrected to compare all native metadata entries.
Build/Debug/CTest38693 passed253 cases /96,956 assertions and CTest20/20 in8.55s. Strict46513 and
targeted sanitizer51592 are active. Next integrate the typed registration record into common
capture/receiving orchestration and add definition-registry records; other native checkpoint
state identified in the preceding audit remains mandatory. Goal active, no objective blocker.


Strict46513 passed. Targeted sanitizer51592 passed3 cases /88 assertions without reports,
with RegistrationCodec, RegistrationRecords, ScopeCodec, CompilationRegistrationSnapshot and
RegistrationCodec/ScopeCodec tests instrumented; other linked compiler objects uninstrumented,
leak detection disabled, halt-on-error enabled. All sessions from this iteration terminal and
collected. git diff --check passed. Next common-graph integration should append kind46 using
RecordStringTable continued from captureSemanticGraph output and the same ObjectTable IDs/maps;
include registration-only libraries in the initial source graph. The receiver can decode root
state through decodeRegistrationSnapshot before publishing it. Goal active, no blocker.


### Registration-aware common graph capture

Added captureRegisteredGraph in SemanticGraphCapture. It requires a fresh local ObjectTable
with builtin/provider bindings, discovers native root/unit/tree/package/metadata/library edges
through RegistrationCodec, seeds owned definitions, captures their common semantic/source/syntax
closure, continues the shared string table and appends CompilationRegistration kind46 using the
same ObjectIDs and wire maps. It rejects a reused local table, missing final edges, changed graph
identity counts and oversized registration records. SemanticGraphRoots now passes registration
syntax, locations and registration-only libraries into the existing common collector. No native
registration replay occurs during capture. Definition index records and remaining checkpoint
state are still required; this internal operation is not complete emit or unit validation.

The real early-state test now uses automatic root discovery instead of hand-seeding units/trees/
definitions and validates every registration target against the same record view. Build/Debug/
CTest96995 passed253 cases /96,976 assertions and CTest20/20 in8.20s. Added a determinism test
with two simultaneously alive independent producers containing two packages and six modules;
their complete current record images compare byte-identical despite distinct native addresses.
This is in-process evidence only; separate-process determinism remains mandatory.
Final build/Debug/CTest86978 passed254 cases /96,989 assertions, CTest20/20 in8.15s.
Strict54675 and targeted sanitizer48787 are running. Removed only completed generated binaries
slcu-semantic-graph-asan and slcu-registration-record-asan to retain temporary compilation space;
logs and validation results remain. Next: definition-registry wire records and common receiving
orchestration. Full checkpoint/global state, public API/CLI, provider partition/merging, multiunit,
source-free new-process, full sanitizer/regression/fuzz and performance acceptance remain open.
Goal active, no objective blocker.


Strict54675 passed. Targeted sanitizer48787 passed3 cases /516 assertions without reports,
with SemanticGraphCapture, SemanticCapture, SyntaxTreeCapture, RegistrationCodec and
SemanticCaptureTests instrumented; other linked compiler objects uninstrumented, leak detection
disabled, halt-on-error enabled. All sessions from this iteration terminal and collected.
Diff check passed. Goal active, no objective blocker.


### Definition registry wire and typed codec

Added DefinitionRegistryRecords and DefinitionRegistryCodec. Kind47 is a section8 service record,
recordId0, cardinality0..1 for component images. Payload preserves ordered owned Definition IDs,
scoped name index vectors (including nested-definition markers and Primitive targets), and scoped
syntax-to-definition entries. Null scope is the canonical root-index sentinel. Framing validates
counts, references, bool/padding and truncation without allocating output vectors; decode preflights
aggregate ownership/name/target/syntax counts and bytes, then checks duplicate keys and ownership.
The typed codec resolves existing local definitions/primitive symbols and receiving scopes, checks
names and exact syntax identities, and returns a native snapshot without transferring ownership.
Native adoption remains the existing DefinitionRegistrySnapshotAccess / RestoredSymbolTable phase.

Capture sorts hashed name/syntax indexes using native names and shared wire IDs, interning name
strings only after sorting. captureRegisteredGraph now appends this record after kind46 and checks
that encoding discovers no new semantic object IDs. Updated schema, PrimitiveRecords, source CMake
and registry count47. Added DefinitionRegistryWireTests.cpp with wire corruption/limits/cardinality
and producer-destroy typed identity/adoption checks; it is not registered in CMake until the current
schema rebuild terminates. Strict62916 passed for both new implementation files and the new tests.
Build99193 is active (last observed near final test compilation). Next register and run tests,
validate the integrated image's definition index targets, then implement the common receiving
source/syntax/semantic/registration orchestration. Goal active, no objective blocker.


Schema build99193 completed successfully. Registered DefinitionRegistryWireTests and extended
the common graph test to validate kind47 ownership/name/syntax targets in the same record view.
Build/tests28327 found a fixture lifecycle omission: getDefinition(scope,syntax) ascends parent
scopes, so an unattached receiving compilation unit cannot find the root index. Added native
CompilationRegistrationSnapshot root publication before definition adoption, preserving the
expected lookup assertions. Corrected build/Debug/CTest80012 passed256 cases /97,284 assertions
and CTest20/20 in8.23s. Final strict20651 passed. Targeted sanitizer91777 is active with new records,
typed codec, native definition registry adapter and wire/native registry tests instrumented.
Other objects remain uninstrumented, leak detection disabled, halt-on-error enabled.

Receiving orchestration notes: Compilation derives publicly from BumpAllocator, so owned
VariableDimension lists can be restored directly into Compilation; syntax-field lists must use
shared restored syntax storage. Retained SyntaxTrees share the restored syntax arena. Imported
SourceLibrary pointers need receiving ownership (Compilation currently owns only its default
library and borrows other SourceLoader libraries); do not return a graph with dangling temporary
library vectors. Canonicalize compatible existing libraries and retain newly allocated imported
libraries in native Compilation storage before any imported object can outlive the reader.
Root publication precedes SymbolScope parent fixups and final Definition ownership adoption.
Remaining full checkpoint, provider/multiunit, API/CLI, independent-process and performance gates
are still mandatory. Goal active, no objective blocker.

Definition-registry targeted sanitizer91777 completed: 4 cases /328 assertions, no reports.
The session handle was no longer available on continuation; the retained log confirms success.

### Receiving library ownership and shared tree restoration

Compilation now retains imported SourceLibrary objects. The registration snapshot adapter
canonicalizes compatible existing/default/previously imported libraries, rejects metadata/name
conflicts before retaining any new objects, and leaves name-map publication to registration.
Tests cover source metadata lifetime, repeat identity, publication, all metadata conflict fields,
duplicate names, failed-batch rollback, frozen and finalized destinations.
Full rebuild79465 is running after the Compilation layout change.

Added (not yet CMake-registered during the active build) SyntaxTreeRestore.h/.cpp and
SyntaxTreeRestoreTests.cpp. RestoredSyntaxTrees composes existing record indexing, syntax/source
restoration, value decoding and ready-tree construction. Shared wire-ID resolvers remain available
for semantic fixups; the result owns decoded strings/values and an arena shared by all restored
trees, while Compilation owns imported libraries. The test destroys the producer before reading
and image/reader state before using retained trees, includes AST-only syntax and semantic-only
string/value records, sparse tree IDs, macros and library identity. Strict checking caught a
getSource declaration/definition mismatch during editing; corrected and rerunning.
Next register and validate this component, then join semantic allocation/fixups, root publication,
parent/backref fixups and definition adoption in the common receiving pipeline. Full checkpoint,
all concrete kinds, public API/CLI, provider/merging, independent-process semantic validation,
full sanitizers/fuzz/regressions/performance remain mandatory. Goal active, no objective blocker.

Syntax-tree restore strict38962 passed after the declaration fix. Added unregistered
SemanticGraphRestore.h/.cpp and SemanticGraphRestoreTests.cpp. The common receiver composes
ready shared trees, preallocated symbol identities, dimensions, symbol fields, embedded declared
types, native scope/root publication, parent/backref fixups and definition adoption. It requires
both registration services and retained-tree coverage; unsupported materialized categories fail.
Nonlocal symbol/DeclaredType resolvers are caller supplied. This is still an internal partial-kind
receiver, not complete RegisteredUnit or public API acceptance. On failure discard the attempt.
The new test captures two real early units (package parameter, parameterized module, global array),
destroys the producer, restores normal/reversed record order, releases image/reader state and
checks deferred array type plus elaborated parameter value. Strict22972 passed after correcting
Scope::find<T>'s reference-return usage in the test. Targeted sanitizer55546 is compiling/running
with both new receivers, registration snapshot and their three test files instrumented; other
linked compiler objects uninstrumented. Full build79465 remains running. New files are not yet
registered in CMake to avoid changing configuration during the active build.

Sanitizer55546 failed at linking with no space left in /tmp, before any test execution.
Removed only four completed generated sanitizer binaries (package-registration,
registration-codec, registered-graph, definition-registry-wire); retained their successful logs.
Sanitizer94993 retries the current sources. The common receiver now also rejects legacy singleton
syntax-state records in registered images and enforces per-payload byte limits before mutation.

Full rebuild79465 completed. Registered both new implementation and test files in CMake.
Build/Debug/CTest38604 passed260 SLCU cases /97,459 assertions and CTest20/20 in8.90s.
Final strict86868 passed for both receiving components, registration snapshot and all three
affected test files. Diff check passed. Targeted sanitizer94993 passed7 cases /202 assertions
without reports after temporary-space cleanup; both receiving components and registration snapshot
were instrumented, other linked compiler objects uninstrumented, leak detection disabled.
The later negative fixture additions ran in the full Debug suite (not that earlier sanitizer run).
All sessions started in this iteration are terminal and collected.

The receiving pipeline now passes an in-process producer-destroy / image-release / elaboration
check with two real early compilation units: package parameter N=3, a module whose W=p::N, and a
unit-level array with deferred declared type. Both original and reversed record order restore;
the receiving graph remains unfinalized until explicitly elaborated, resolves W to3, and reports
no diagnostics. Missing registration, missing definition registry, omitted retained trees and
zero byte budget reject before publishing any units/trees. This is not yet a new-process test,
forbidden-entry-point instrumentation, full semantic equivalence corpus, or complete unit import.

Current new components:
- Compilation::importedLibraries plus CompilationRegistrationSnapshotAccess::restoreLibraries
  own/canonicalize restored libraries without premature name-map publication.
- RestoredSyntaxTrees::restore(compilation, manager, view, limits) owns temporary decoded graphs,
  values and wire resolvers, restores libraries into Compilation, and creates ready trees sharing
  one arena. getString/getLocation/getSyntax/getToken/getSource/getLibrary/getValue/getTree resolve
  wire identities. getSource uses the original receiving manager; that manager must outlive usage.
- restoreRegisteredGraph(compilation, manager, view, NonlocalRestoreContext, limits) composes those
  trees with RestoredSymbolTable, dimensions, symbol fields, embedded DTs, scopes, registration,
  parent/port fixups and definition adoption. NonlocalRestoreContext supplies symbol/DeclaredType
  callbacks and trusted builtin codes. Expression/Statement/TimingControl concrete records remain
  unsupported and non-null references are rejected, never rebuilt. Rejects legacy singleton tree
  metadata in registered images. Internal component guarantee: discard destination on failure.

Next implementation: remaining early Compilation checkpoint tables and complete kind coverage,
then public compatibility-checked emit/read/import/inspect and CLI/provider/multiunit integration.
Useful next audit sites: Compilation.cpp1230..1298 (enumDeclarations/outOfBlockDecls),1530..1598
(externDefMap/referenceStatusMap), Compilation.h1009,1049,1114,1188. Out-of-block entries store
(className,declName,Scope*) -> (SyntaxNode*,ScopedNameSyntax*,SymbolIndex,used). Extern definition
keys normalize unit scopes to RootSymbol. Native note/add APIs perform checks or bookkeeping;
restore their saved containers directly after validating receiving identities, without replay.
Still mandatory: options/diagnostic/cache/system-ID state, all reachable concrete categories,
provider partition/registry merging, SourceLoader/depfile/DefParamResolver integration, separate
process/source-free/instrumented equivalence, full sanitizers/fuzz/regressions/performance and
whole-spec acceptance audit. Goal active, no objective blocker. No final acceptance claim.

### Early compilation syntax indexes

Previous iteration classified as progress: receiving orchestration and validated lifetime behavior.
Added CompilationSyntaxSnapshot for externDefMap, outOfBlockDecls and referenceStatusMap. Native
capture/restore methods reuse CompilationRegistrationSnapshotAccess's existing narrow friendship.
Their implementation lives in Compilation.cpp so extern-name validation reuses getExternNameToken.
Restore validates receiving scopes, actual syntax/name identities, saved nonzero SymbolIndex,
read/write flags and duplicate keys before publishing tables; it preserves out-of-block used flags
and copies name storage into Compilation. No note/add declaration APIs are replayed.
Native tests cover extern module, out-of-block function and constraint, producer destruction,
mutable used flags and twelve corruption/foreign-scope cases. Build/Debug/CTest38274 passed262
cases /97,618 assertions and CTest20/20 in8.46s. Strict51579 passed.

Added CompilationSyntaxRecords/Codec and schema kind48 (section11, None domain, cardinality0..1
for component images). Three counted arrays preserve extern definitions, out-of-block declarations
and reference usage. Fixed entries are32/56/16bytes; count/byte limits are preflighted before output
allocation. Codec sorts hashed state using names and shared scope/syntax IDs before name interning.
Common capture discovers syntax-only roots alongside existing roots, assigns semantic scope IDs
through the normal unit closure, and appends the new service. Common restore requires the service,
resolves its identities and directly publishes tables after parent fixups. Other Compilation state
and concrete object categories remain outstanding.

Schema build43741 is running; records strict38664 and codec strict67358 passed. New unregistered
CompilationSyntaxWireTests.cpp checks roundtrip/framing/truncation/flags/padding/count/byte limits,
duplicate indexes, builtin code validation, singleton cardinality, and common-graph restoration
of all three tables after producer/image destruction. It compares two independently captured byte
images in-process; this is not separate-process determinism or full semantic acceptance. Strict98613
is running. Next register/run the tests after the current build terminates, then full checks and
sanitizers. Goal active, no objective blocker.

Schema build43741 completed; wire-test strict98613 passed. Targeted sanitizer55042 passed4 cases
/362 assertions without reports. Instrumented Compilation.cpp (including the native syntax-table
adapter), CompilationSyntaxRecords/Codec, SemanticGraphCapture/Restore and both new test files;
other linked compiler objects uninstrumented, leak detection disabled, halt-on-error enabled,
-g1 used to limit temporary debug storage. No space failure on this run. Registered wire tests in
CMake; final build/Debug/CTest99044 is running. Final strict check also started.

Final build/Debug/CTest99044 passed264 SLCU cases /97,831 assertions and CTest20/20 in8.90s.
Final strict59557 passed for records, codec, both graph orchestration files and both test files.
Diff check passed. All sessions started in this iteration are terminal and collected. Common
producer-destroy/image-release tests now exercise kind48 through production capture and restore;
existing package-parameter elaboration and reverse-record-order coverage remain green.

Remaining next work includes independent-process lifetime/equivalence tests and forbidden-entry
instrumentation, then the remaining concrete AST/checkpoint tables and public API/CLI/provider
merging. EnumDeclaration (AllTypes.h116) is a non-Symbol descriptor holding EnumTypeSyntax&,
Scope& and a span of EnumValueSymbol pointers; Compilation.enumDeclarations indexes these by
syntax/scope. It needs actual identity/ownership restoration alongside EnumValueSymbol and its
shared DeclaredType links, not replay of enum registration or construction. Compilation's nominal
system-ID counters must be handled consistently with eventual multiunit remapping. Options,
diagnostics and other early state are still required. Goal active, no objective blocker.

### Independent-process roundtrip and early diagnostics

Previous turn classified as progress (kind48 integration plus validated native/wire behavior).
Added test-only ProcessRoundTrip.cpp / test_process_roundtrip.py and CTest target. Separate OS
processes perform ordinary compilation, two emits for byte determinism, then import after deletion
of both .sv and included .svh and relocation of the artifact. Reports compare detailed AST with
source information and diagnostics, after temporary image/reader state has been released.
This helper exercises internal graph APIs, not the unfinished public SLCU CLI.

Initial build/test67427 exposed a real omission: the ordinary file compilation emits the package
PreferLocalparam warning, while imported state had no warning. The test retains the parameter and
requires that warning; it was not suppressed or changed to localparam. Exact report comparison then
confirmed imported diagnosticCount0 versus baseline1. This drove early diagnostic implementation.

Added CompilationDiagnosticState.h/.cpp, schema kind49(section12 service), and a narrow friend on
ASTDiagMap for CompilationRegistrationSnapshotAccess. Native capture reads raw groups without
coalesce (which can mutate notes), preserves order within each code/location group, and retains
numErrors, typoCorrections, diagsDisabled and sawFatalError. Native restore builds a new raw map,
checks receiving symbols / intrinsic unique-error count, and publishes only after validation.
Wire framing carries24byte state/header plus the existing DiagnosticState payload; all graph nodes
must have RegisteredUnit phase. Common capture discovers diagnostic source locations, symbols,
types and values using the shared identity domains, and common restore resolves raw diagnostics
then publishes them after graph/definition adoption. Other checkpoint fields remain outstanding.

Full header/schema rebuild71152 is running. New CompilationDiagnosticTests.cpp is intentionally
unregistered until that build ends; covers raw duplicate groups/notes/error counts and wire
phase/flags/padding/truncation/limits/service cardinality. Strict38294 caught test API mistakes
(private Compilation::addDiag and ambiguous string literal); fixed to public Scope::addDiag with
string_view, strict2272 is running. Native/record/helper implementation strict had no errors.
After build: register tests, rerun subprocess comparison, update existing restore tests to compare
ordinary diagnostics where their earlier empty-diagnostic assertion masked this omission, run
full checks and sanitizers. Root/notes symbol ownership validation deserves a final pass. Goal
active, no objective blocker. Independent-process acceptance is not yet claimed.

Strict2272 passed after fixing the test fixture API. Added unregistered negative coverage for
foreign root/note diagnostic symbols, active DiagnosticCapture, frozen destinations and wire
phase mismatch. The current native helper checks root symbol ownership only; extend that check
to non-null note symbols once build71152 terminates (do not edit files being compiled). The new
note test intentionally requires this validation before registration. Also review phase2 root
invariants (required symbol/location) when strengthening typed diagnostic-state validation.

The rebuilt subprocess helper (target completed while the wider build continues) now passes the
independent-process comparison with kind49. Two separate emits are byte-identical; after deleting
both source and include and relocating the image, imported detailed AST/source info/diagnostics
match ordinary compilation. Added a second scenario with a late unknown-module error; it also
matches while retaining the early package warning. Direct Python run completed successfully for
both scenarios (process-roundtrip-diagnostics-test.log). Forbidden-entry counters are still missing;
source deletion and equality alone are not proof of no embedded-text reparsing. Build71152 remains
active for the wider suite. The test driver is not the public CLI and does not establish API,
provider, multiunit-merging, full-kind or full compatibility acceptance.

Full rebuild71152 completed. Strengthened native diagnostic validation for foreign note symbols
and non-pristine counters/flags, and typed phase2 root validation requires symbol/location. Added
new diagnostic tests to CMake. Updated SemanticGraphRestoreTests to compare diagnostics against
ordinary producer elaboration after capture, replacing the incorrect empty-diagnostic assumption.
Process reports now use native DiagnosticEngine with saved source pragmas and optional warning
promotion. Four subprocess scenarios cover late error on/off and pragma suppression on/off, each
comparing default and warnings-as-errors reports, with two independent emits and deleted source /
include. Public CLI exit-code behavior and forbidden-entry instrumentation are not proven by this
helper.

Build/Debug/CTest90987 passed266 SLCU cases /98,134 assertions and CTest21/21 in9.18s, including
all four subprocess scenarios. Strict43275 passed. Diff check passed. Targeted sanitizer70906 is
running: CompilationDiagnosticState, SemanticGraphCapture/Restore, DiagnosticCodec/Records are
instrumented into shared objects under build/slcu/diagnostic-asan; first links native/graph tests,
then the process helper and reruns the Python scenarios. Other linked compiler objects remain
uninstrumented, leak detection disabled, halt-on-error enabled, -g1. Do not edit these files until
that live handle completes. Goal active, no objective blocker.

Sanitizer70906 completed successfully: native/graph tests passed3 cases /395 assertions without
reports, and all four independent-process source-free/determinism/diagnostic-policy scenarios
passed using the instrumented helper. Other linked compiler objects were uninstrumented; this is
targeted coverage, not the required whole-library sanitizer gate. All sessions from this iteration
are terminal and collected. Diff check passed.

Next: test-only instrumentation on actual source-file open, lexer/preprocessor/parser and early
semantic construction entry points, with positive ordinary-compilation controls and zero calls
during import. Existing TimeTrace only covers later scope elaboration in these files and cannot
by itself prove the prohibited stages were not invoked. Keep the new subprocess fixtures as an
end-to-end consumer of those counters; classify import separately from allowed later materialization.
Then continue remaining kind/checkpoint coverage (EnumDeclaration/EnumValueSymbol/shared declared
types, nominal counters, options and remaining maps), owned-unit/provider partition, public
API/CLI/SourceLoader/depfile/DefParamResolver integration, full sanitizer/fuzz/regression/performance
and whole-spec audit. Do not equate this fixture's process roundtrip with full SLCU acceptance.
Goal active, no objective blocker.

Iteration: native construction instrumentation (in progress). Added test-build-only,
thread-safe counters at SourceManager's actual file-read attempt, Lexer::lex,
Preprocessor::nextProcessed, Parser construction, ParserMetadata::fromSyntax,
Compilation::addSyntaxTree, Scope::addMembers, ordinary CompilationUnit/Definition
constructors and Variable/Parameter fromSyntax factories. The process helper checks
positive ordinary construction and zero observed forbidden calls during import;
later materialization has a separate sample. Production builds omit hooks.
Build61600 is running (CMake regenerated and triggered a broad rebuild). A separate
strict compilation found an unqualified size_t in the new self-contained counter
header; fix after the running build reaches a terminal state, then rerun checks.
No test results claimed for this iteration yet. Restore/registration observations,
ParserMetadata positive control, broader factory/origin coverage and all previously
listed acceptance gaps remain. Goal active, no objective blocker.
Build61600 was intentionally interrupted after the standalone header check exposed
the size_t error; terminal exit130 collected. Fixed to std::size_t and passed strict
standalone compilation. Added observations after common SymbolSnapshot restoration
and native compilation-unit registration, plus a real ParserMetadata::fromSyntax
positive control. Build53566 is now the sole active build. No updated suite results
yet. Enum follow-up audit confirmed EnumType::declareValues allocates a separate
shared DeclaredType parented to the first EnumValueSymbol, while each value's embedded
DeclaredType links to it; RestoredSymbolTable currently requires every declared type
to be embedded. Preserve both identities when extending that owner model.
Strict helper check91835 exposed unsupported formatted OS::print/E calls; corrected
with fmt::format, then strict check34012 passed. Build53566 wrapper was interrupted
(exit130), and current build95651 is active. IMPORTANT: the shared build log shows
repeated compile lines after those interruptions, so child compiler/build processes
may have survived the exited wrappers. Do not start another build or edit registered
sources until they finish. ps from a different sandbox cannot see those processes.
Prefer a TTY / process-group-aware cancellation if cancellation is needed later.
The helper also checks zero observed construction during export and zero source /
lex / preprocess / parse / metadata / addSyntaxTree calls after checkpoint.

Prepared NEW, UNREGISTERED files EnumSnapshot.h/.cpp and EnumSnapshotTests.cpp while
waiting. They are NOT compiled or validated yet. They capture/restore native enum
value cache and descriptor identities separately from embedded/shared DeclaredType;
new tests retain unresolved shared links across producer destruction, reject foreign
scopes and preserve cached Invalid. Before enabling: add EnumValueSnapshotAccess
forward declaration and narrow friend to EnumValueSymbol in AllTypes.h, register
source and tests in CMake, compile/fix/test. Then add ObjectTable/record/owner-index
support for EnumDeclaration and standalone shared DeclaredType, compiler enum index,
wire codecs and whole-graph subprocess coverage. Do not claim enum wire support.
Construction iteration validation: build91464 passed after removing fmt from the
helper (its target intentionally does not depend on fmt). The process test then
correctly rejected zero restored-symbol observations: nm showed stale SymbolSnapshot
object code without the new hook after the interrupted builds. Forced recompilation
of SymbolSnapshot, CompilationRegistrationSnapshot and ConstructionCounters; clean
incremental build98007 passed and nm confirms the native restore hook reference.
Four subprocess scenarios now pass all positive controls, zero import forbidden
calls, nonzero restore/registration, zero export construction and no post-checkpoint
reparsing, alongside exact image/report comparisons. CTest48910 passed21/21 in9.24s.
Debug SLCU suite41680 passed266 cases /98,134 assertions. Logs construction-counters-*
under build/slcu. Targeted sanitizer build27633 is active (counter / common symbol /
registration / process helper instrumented, other compiler objects not instrumented).
Enum test standalone strict check95977 is active; enum files remain unregistered.
No full acceptance claim. Continue enum graph/owner/index integration and all earlier
public API, partition/merge, remaining kinds, full sanitizers/performance requirements.
Targeted construction sanitizer60411 passed all four process fixtures without reports
(counter/common SymbolSnapshot/CompilationRegistrationSnapshot/helper instrumented;
remaining linked compiler objects uninstrumented, detect_leaks=0, halt_on_error=1).
Initial link27633 exhausted /tmp; output under build/slcu succeeded, no dependency
or test disabled. Prefer build/slcu output for further sanitizer binaries.

Enum adapters are NOW registered in source/tests CMake, and AllTypes.h grants the
narrow EnumValueSnapshotAccess friend. Strict native+test compilation56809 passed.
Initial native runtime tests exposed two fixture assumptions: Scope stores enum
values behind TransparentMemberSymbol, and a standalone shared DeclaredType must be
constructed with EnumValues (the native constructor asserts this). Tests now follow
the transparent edge directly and allocate with EnumValues, without name lookup or
materialization. Latest targeted enum sanitizer build49497 is running; execute its
binary and resolve any remaining failures before starting the full build. Prior
run had48 assertions /47 passed, with the shared-type constructor assertion failure;
no sanitizer findings. TransparentMember also needs a concrete graph codec for the
upcoming enum end-to-end fixture. No enum wire/registry support exists yet.
Enum sanitizer49497 completed; the corrected run passed2 cases /59 assertions without
reports (EnumSnapshot and its tests instrumented, linked native compiler objects
uninstrumented). Diff check passed. Starting full CMake build with enum source/tests
and AllTypes friend registered; inspect enum-snapshot-build.log and collect its live
handle before editing any headers/registered sources. After build: run SLCU suite,
CTest, then extend wire records/ObjectTable/standalone-DT owner model/enum registry/
TransparentMember and shared graph receiver. Goal remains active, no objective blocker.

Iteration: enum wire payloads and native identity codecs. Previous turn made concrete
progress (native construction observations and enum adapters). Build49671 completed;
SLCU suite99740 passed268 cases /98,193 assertions, CTest63558 passed21/21 in9.42s.
New unregistered EnumRecords.h/.cpp define EnumValue common+embedded DT+declaration+
cache+ordered port references, and EnumDeclaration syntax+scope+distinct shared DT+
ordered local values. Empty descriptors require no shared type; duplicate value IDs,
shared-type/value collisions, malformed references, bounds and limits are rejected.
New EnumCodec.h/.cpp reuse Symbol/Value/DeclaredType adapters. Shared enum type is
validated against first value parent, EnumValues flag, exact EnumTypeSyntax and all
value link targets; no lazy type/value queries. New EnumRecordTests.cpp and
EnumCodecTests.cpp cover framing, identities, builtin/external references, receiving
Compilation remapping, missing/wrong-type targets and unresolved caches. Standalone
strict checks67594/95353/54957 passed. Current targeted sanitizer build15275 is active;
run build/slcu/slcu-enum-codec-asan after collecting it. The new files are NOT YET in
CMake/schema/semantic graph; do not claim wire import support. Next register kinds50/51
and validators, then extend ObjectTable, shared-DT ownership, EnumDeclaration receiver
allocation/fixup/index and TransparentMember. Goal active, no objective blocker.
Enum wire sanitizer15275 passed4 cases /423 assertions without reports (new record /
codec / test translation units instrumented; other linked objects uninstrumented).
Registered EnumValue50 / EnumDeclaration51 in scripts/slcu-schema.json, common
validators and CMake; schema generator tests passed. ObjectTable now includes a
separate EnumDeclaration pointer alternative, and the typed codec fixture uses
that real interning path. Added common container roundtrip coverage for both kinds.
Full build57216 is live, log enum-wire-build.log; collect it and run suites before
editing registered files. Shared graph capture/restore has NOT yet gained enum kinds.

While that build runs, prepared UNREGISTERED TransparentMemberCodec.h/.cpp and
TransparentMemberTests.cpp. These preserve common fields plus the immutable wrapped
Symbol reference; typed restore checks that preallocated target matches and does
not insert scopes or resolve names. Strict source7365/test55409 passed. Targeted
sanitizer build is running; inspect transparent-member-asan-build.log, then run its
binary. Next register TransparentMember52 and add graph allocation/fixups, alongside
enum descriptor + standalone shared DT + compilation enum index support. Goal active.
TransparentMember targeted sanitizer39829 passed2 cases /110 assertions without
reports; source/test translation units instrumented, linked native library not fully
instrumented. Still unregistered. Enum wire build57216 remains live (currently
compiling unit tests); no restart. Updated format/validation docs with actual scope
and pending graph integration. Do not equate typed receiving-Compilation fixture with
public source-free enum import.

Enum graph ownership and staged native integration:
- EnumGraph.h/.cpp validates declaration/value/embedded/shared-type reciprocity,
  scope record kind, unique owners, EnumValues wire flag, syntax and parent identity,
  missing values and reverse local ownership before allocation. Targeted graph
  sanitizer15439 passed125 assertions /1 case without reports.
- RestoredSymbolTable now indexes EnumDeclaration shells and distinct shared types.
  The initial binding test exposed indexDeclaredTypeOwners' blanket rejection of
  any second DeclaredType parent. That rule now admits only a validated enum shared
  type, with EnumDeclaration identity carried by DeclaredTypeOwnerGroup. The index
  optionally returns the decoded enum groups so the table does not repeat the scan.
  Exact rebindings remain idempotent; different pointers/owners are rejected.
  Targeted table sanitizer64046 passed163 assertions /2 cases without reports.
- Registered TransparentMember52, EnumGraph and all component tests in CMake.
  Updated ContainerTests expected registry size to52 and checked all three new
  kinds. The preceding wire build57216 passed, but suites36855/1237 had one failure
  solely from the old size49 assertion (272/273 SLCU cases passed). Do not report
  those suite runs as green; rerun after the registry expectation correction.
- SemanticCapture now handles EnumValue, EnumDeclaration and TransparentMember.
  Staged SemanticRestore allocates enum value symbols, distinct shared types and
  descriptor shells before fields; transparent immutable inputs use a linear
  topological pass with cycle/depth/missing-target failures. Added enum field and
  backreference fixups; optional nonlocal enum resolver is appended to the context.
  restoreSemanticEnums fills ordered native value spans after declared-type fixup.
  Added staged enum identity tests, transparent dependency/cycle tests and capture
  from a real early enum scope without value/type materialization.
- Strict semantic checks91941 and tests87161 passed after adding the required
  AllSyntax include; schema tests and diff checks passed. These latest staged paths
  still need runtime/full-suite validation.

IMPORTANT remaining integration: restoreRegisteredGraph still rejects the non-Symbol
EnumDeclaration category and does not call restoreSemanticEnums; this deliberately
prevents claiming successful import without Compilation.enumDeclarations publication.
Need capture/restore the complete native enum index (including empty descriptors not
reachable from values), deterministic root seeding, common reader integration, then
source-free subprocess enum coverage and real EnumType::declareValues / EnumValue
fromSyntax instrumentation. Also retain all earlier full-spec/API/CLI/provider/merge/
remaining-kind/sanitizer/performance requirements. Goal active, no objective blocker.
Full build47619 is the only live build, log build/slcu/enum-semantic-build.log (TTY).
Poll/collect that handle; do not restart on observation timeout or edit registered
sources/headers while its compilers may read them. After completion run '[slcu]' and
CTest, fix any failures, then continue enum registry publication and source-free test.

Iteration: native enum index publication and source-free coverage.
Previous turn was progress; build47619 collected successfully. SLCU22658 passed280
cases /99,009 assertions and CTest80282 passed21/21 in9.22s. Added
CompilationEnumState.h/.cpp and singleton53 (section11) holding sorted unique local
descriptor IDs. Native capture orders roots using retained parser enum metadata,
source coordinates and non-forcing scope ancestry, with bounded traversal; identical
otherwise-indistinguishable discovery keys fail explicitly rather than use addresses.
This synthetic/unpublished-scope ambiguity remains a completeness limitation to audit.
Native restore validates all keys/ownership then directly replaces the empty
Compilation.enumDeclarations map, with no noteEnumDeclaration or local checking replay.

Registered graph capture seeds all native enum descriptors, including empty ones,
and requires exact coverage. Common receiver now admits descriptor objects, decodes
and validates registry coverage, restores enum fields after DT fixups, and publishes
the native enum index after parent restoration. Nonlocal enum resolver is forwarded.
Added real EnumType::declareValues / EnumValueSymbol::fromSyntax counters and a global
enum to subprocess source. Both import and subsequent elaboration must have zero enum
builders in these fixtures; ordinary parsing/building remains the positive control.
New CompilationEnumTests cover framing/cardinality/order/limits, native publication,
atomic duplicate/null/foreign rejection, frozen state and zero-value descriptors.
Strict native88022/graph98712 passed; test96638 found a const-span deduction issue,
now fixed and rerunning. All files registered. Full build/runtime checks not yet run
for this iteration. Preserve full goal; remaining public API/CLI/provider/merge and
other-kind/checkpoint/full-sanitizer/performance requirements are unchanged.

Iteration: enum index integration validation and graph lifetime tests.
Build64456 completed successfully. Independent-process CTest slcu_process_roundtrip
passed (0.89s), including enum source-free import and zero enum-builder observations
both on import and subsequent elaboration. Added CompilationEnumGraphTests to the
normal unit-test target with per-source observation hooks: ordinary parsing is the
positive control; root/package enums and an empty descriptor survive producer and
image release, with identical detailed AST and formatted diagnostics. Missing,
incomplete and dangling-descriptor registry records must fail import. No fallback
builder is permitted. Strict syntax compilation79930 passed before the additional
dangling-index case. Targeted ASan/UBSan instruments CompilationEnumState and both
enum-index test files; the remaining library objects are uninstrumented. The initial
run passed4 cases /173 assertions; rerun70897 compiled the dangling-index addition
and its execution succeeded (see enum-index-asan-tests.log for final count).

Added the native index and shared enum ownership architecture to slcu-design.md.
Build15850 is active (enum-index-coverage-build.log); no other full build is running.
Suite60614 is using the completed prior binary while the new test is registered.
Collect both, run the final updated SLCU suite and CTest, then continue missing native
type state and remaining full-spec work. Do not mark the goal complete from these
component results. Public API/CLI, provider/multiunit merging, remaining concrete
kinds and Compilation state, full sanitizer matrix and performance are still open.

Build15850 completed successfully. Updated SLCU94258 passed284 cases /99,195
assertions; CTest39323 passed21/21 in10.35s. Enum-index targeted ASan/UBSan final
result is4 cases /185 assertions. Schema generator26 tests and git diff --check pass.

Started materialized EnumType support: EnumTypeSnapshot, EnumTypeRecords and
EnumTypeCodec plus three test files. AllTypes.h adds a narrow friend and private
RestoreTag constructor; its implementation constructs raw IntegralType/Scope with
an already allocated base reference, no lazy getters, no parent publication and no
nominal-ID counter increment. Snapshot preserves raw canonical/base identity, signed
and four-state bits, width and positive native systemId. Wire payload has common
symbol prefix, required canonical/base references and bounded fixed-width fields.
Common record registry/capture/restore integration and nominal counter publication
are NOT yet done. These files are registered in source/test CMake, but no full build
has run since the AllTypes header change.

Strict EnumType snapshot/codec/record compilation86464 and record-only88045 passed;
snapshot tests41052 passed strict compilation. Sanitizer build49066 exposed missing
RootSymbol include and a mixed-pointer conditional in the codec test, fixed. Build
31554 then succeeded; run found2 failing fixtures (missing required StringId for an
empty symbol name), fixed to intern the empty string as ID1. Sanitizer rebuild76339
is currently active; poll it and run slcu-enum-type-asan '[slcu]' with ASAN leak
checks off and UBSan halt-on-error. Do not claim this latest component green yet.
Next: finish component validation, add EnumType to schema and semantic capture /
staged allocation and scope fixups, preserve compilation nominal IDs, and test actual
materialized types through the common source-free receiver. No objective blocker;
the complete original goal remains active with all outstanding requirements above.

EnumType component validation continued: the second run found the codec fixture
incorrectly treating SystemVerilog int as four-state; corrected to two-state.
Sanitizer rebuild98708 and execution passed4 cases /762 assertions with the three
EnumType translation units instrumented (remaining library uninstrumented).
Added EnumType kind54 in TYPES(section9), a Scope-bearing concrete Symbol record,
and connected common capture, typed field restoration and raw allocation.
The existing immutable-constructor topological pass now handles both enum base
types and transparent wrappers. Descriptor shells are allocated after this pass,
so enum scopes are available. Self canonical reference is checked at allocation.
Added EnumTypeGraphTests for out-of-order bases/wrappers, cycles, missing bases,
depth budgets, nominal IDs and no allocation-counter advancement. These tests are
registered, but runtime results are pending. Full schema generator26 tests and
strict integration43023 passed; strict new graph test is currently running.

Started the sole full build for these changes: enum-type-integration-build.log.
Collect its session handle from the turn tools; do not overlap builds or edit
registered sources/headers while compilation is active. Run new graph tests, all
SLCU and CTest after completion, fixing any failures. Still required next: native
nominal-ID counter state (restored EnumType systemId alone must not permit later
collisions), common graph materialized-type coverage, then remaining kinds and all
original public/API/CLI/provider/merge/checkpoint/validation/performance work.

Current build handle10645 (TTY) remains active; new graph test strict compilation
93007 passed. No other active compiler command is pending from this iteration.

Iteration: nominal allocation-state preservation.
Previous goal turn was progress. Build10645 was polled and is still active; no
restart or overlapping full build. Added currently unregistered CompilationTypeState
wire/native snapshot files and two tests. The fixed16-byte payload preserves three
independent next-ID counters plus zero padding; bounds match native positive int.
validateNominalTypeIds rejects duplicates, zero IDs and IDs reaching the saved next
counter. Native snapshot routines are prepared but still await declarations in the
existing friend adapter after the active build finishes. They preserve unreachable
allocation gaps and publish all counters only to an unused mutable receiver.

Strict initial wire check49650 passed. Targeted sanitizer build83977 and run passed
6 cases /271 assertions, instrumenting CompilationTypeState and SemanticRestore
along with wire, EnumTypeGraph and TransparentMember tests; linked remaining library
objects are uninstrumented. Leak checking off; UBSan halt-on-error. The updated
source-free subprocess test also passed (0.88s). Fixed stale format/design wording
and documented kind53/54 and immutable enum base allocation. Native counter state,
schema kind55 and common capture/restore publication still need integration; no full
test results for build10645 yet. Next inspect/collect build10645, run all SLCU/CTest,
then integrate counter state and add common materialized-enum/collision regressions.

Build10645 completed. SLCU11402 passed289 cases /100,001 assertions; CTest33817
passed21/21 in9.46s. Added MaterializedEnumGraphTests and ran it against that build:
it exposed both the expected lost nominal counters and an additional lifetime bug
(std::visit variant-is-valueless during AST dump after releasing the reader).
Investigation confirmed EnumValue, Parameter and Attribute cached values referenced
RestoredSyntaxTrees' temporary DecodedValueGraph vector. Fixed the shared resolver
to move decoded values once into Compilation::allocConstant and retain only the
ValueID-to-native-pointer map. Added a pointer-retention check after reader release
to SyntaxTreeRestoreTests; native cache adapters continue using resolved identities.

Integrated CompilationTypeState kind55 (section11 singleton), native capture/restore
through the existing friend adapter, early receiver counter-state and enum nominal
uniqueness/bounds validation, and common publication after parent fixups. Capture
also validates its enum IDs and retains all native allocation gaps. Registered all
new source/test files. Materialized enum integration test compares AST/diagnostics
after producer/image release, checks all3 next counters and rejects duplicate or
colliding nominal identities before receiver publication. Strict source95138 and
tests51919 passed before those last malformed-image cases; generator26 and diff
checks passed. Targeted sanitizer build21787 is active (nominal-state-asan-build.log),
covering counter state, shared value lifetime and common graph capture/restore;
remaining linked library objects are uninstrumented. No full build is active now.
Collect21787, run slcu-nominal-state-asan '[slcu]' with ASan leak checks disabled and
UBSan halt-on-error, fix findings, then full build/SLCU/CTest. Do not mark the new
state green until those checks finish. Full original goal remains active.

Sanitizer build21787 and execution succeeded. The materialized enum lifetime and
counter/collision regressions are now green (nominal-state-asan-tests.log contains
the aggregate count). Started the sole full build, nominal-state-build.log (TTY);
collect its new handle and run all SLCU/CTest after completion. This does not close
the remaining public checkpoint, kind coverage, merging and CLI work.

Further robustness audit item: native getNext*SystemId still increments signed int
without an exhaustion guard. Wire counters currently preserve the native positive
int range; a near-INT_MAX artifact can reach that existing native overflow during
later type creation. Resolve exhaustion behavior / import limits before claiming
the malformed-input or complete sanitizer acceptance gate; do not silently discard
legitimate allocation gaps or treat the component sanitizer tests as proof here.

Current sole full build handle58532 is active (nominal-state-build.log). Exact latest
targeted sanitizer total:6 cases /206 assertions. No other active compiler handle
remains from this iteration. Preserve this build and collect it on continuation.

Iteration: nominal allocation exhaustion and resource limits.
Previous goal turn was progress. Build58532 was polled until successful completion,
then SLCU98104 passed294 cases /100,166 assertions and CTest60535 passed21/21 in9.58s.
Resolved the recorded signed-overflow concern by moving the three native ID getters
to Compilation.cpp and using one checked allocator. At INT_MAX it raises the
project-standard length_error without incrementing; ordinary CLI exception handling
already reports std::exception. No-exception builds use the established SLANG_THROW
failure path rather than signed overflow. Added exception-enabled tests (following
existing repository conventions) for repeat exhaustion and all5 real nominal-type
constructors. No previous test was disabled.

Added SyntaxGraphLimits.maxNominalIds (default1,000,000, appended field) to independently
bound historical allocation counts, retaining gaps. Common capture/import reject
nextId-1 exceeding that limit before graph reconstruction. Wire codecs continue to
represent the full positive native int range; explicit raised limits remain possible.
Added zero/exact/over-limit tests and a materialized-graph import limit regression.
All changes registered. Strict no-exception source check28568 is pending collection;
targeted sanitizer build24327 is active in nominal-limit-asan-build.log, compiling
Compilation.cpp, AllTypes.cpp, counter state and common capture/restore plus the
exhaustion/history-limit tests. No full build is active. Collect24327 and run
slcu-nominal-limit-asan '[slcu]' with ASan leak checks disabled and UBSan halt-on-error;
then full rebuild/SLCU/CTest. Further required work remains unchanged; do not mark
the original goal complete from these component fixes.

Strict no-exception source check28568 passed. Targeted sanitizer build24327 and
execution passed (nominal-limit-asan-tests.log has the exact aggregate). This covers
the checked native ID allocation in Compilation.cpp and all5 actual nominal type
constructors compiled from AllTypes.cpp, not only the wrapper getters, plus the
shared receiver history limit and materialized enum equality. Started the sole full
rebuild in nominal-limit-build.log; collect its new handle and run SLCU/CTest after
completion. Next coverage gap to implement is array types (packed/fixed/dynamic/DPI
open/associative/queue) using existing TypeSnapshot and immutable-prerequisite
ordering. PackedArrayType's ordinary constructor calls element-type getters and
needs a raw restore constructor; the other5 constructors only assign fields.

Current sole full build handle28699 is active (TTY, nominal-limit-build.log).
Exact latest targeted sanitizer count is4 cases /146 assertions. No other compiler
session from this iteration remains active. Goal stays active, no objective blocker.

Iteration: six native array type families.
Previous goal turn was progress. Build28699 remains active and was polled; no restart
or overlapping full build. Added currently unregistered ArrayTypeSnapshot.h/.cpp,
ArrayTypeRecords.h/.cpp, ArrayTypeCodec.h/.cpp and three test files. Snapshot reuses
TypeSnapshot, holds an explicit native state variant for packed/fixed/dynamic/DPI
open/associative/queue kinds, and preserves raw element/index identities and cached
range/width/flags/bounds without lazy type getters. Five constructors are already
allocation-only; PackedArrayType needs its planned private RestoreTag declaration
after the active build finishes. Its raw constructor implementation is prepared in
ArrayTypeSnapshot.cpp but cannot compile until that declaration is added.

Wire payloads encode kind-specific tails after CommonSymbol and canonical/element
references; six distinct validators require the correct native kind. All unused
fields must be zero, signed range endpoints use explicit bit-casts, and malformed
flags/padding/references/truncation reject. Schema entries and common semantic
capture/allocation/restore integration are NOT yet added. Snapshot tests exercise
unresolved element aliases, remapping after producer release and foreign/mismatched
states. Typed codec tests cover native constructors for all6 kinds and wrong typed
referents. Strict snapshot tests92260, record code98592, codec code64519 and codec
tests51258 passed. Targeted record ASan/UBSan66973 and execution passed1 generated
test case /842 assertions; only ArrayTypeRecords and its test were instrumented,
other library objects uninstrumented, leaks off / UBSan halt-on-error. Native snapshot
and typed codec runtime checks are still pending. Collect build28699 and run full
SLCU/CTest; then add PackedArray RestoreTag, validate components, register all6 kinds
and reuse existing immutable-prerequisite ordering for element references.

Build28699 completed successfully. SLCU71189 passed295 cases /100,194 assertions;
CTest73343 passed21/21 in10.02s. Added PackedArrayType's private raw RestoreTag
constructor declaration and narrow snapshot friendship. Strict native snapshot24784
passed. Registered ArrayType snapshot/record/codec files and tests in CMake. No schema
array kinds or semantic integration yet. Targeted sanitizer build58236 is active in
array-codec-asan-build.log, covering all3 array components and their tests. Collect
it and execute slcu-array-codec-asan '[slcu]' (leaks off, UBSan halt-on-error). No full
build is active now. After component validation, add six concrete TYPES records and
integrate shared capture/restore/immutable allocation, then test actual cached arrays
and packed enum bases through the common source-free graph receiver. Goal active.

Array component sanitizer58236 and execution passed4 cases /1,041 assertions.
Added concrete TYPES records56..61 for PackedArrayType, FixedSizeUnpackedArrayType,
DynamicArrayType, DPIOpenArrayType, AssociativeArrayType and QueueType. Shared native /
record kind mapping drives common capture and restoration. The existing topological
pass now includes immutable array-element prerequisites; mutable associative index
references are applied after all identities are allocated. Canonical self is checked
before allocation. Added ArrayTypeGraphTests (all6 kinds, forward dependencies,
cycles, missing targets and depth budget) and extended MaterializedEnumGraphTests
with real cached typedef arrays and a DPI open-array argument, producer/image release,
AST/diagnostic equality and native counter checks. All files registered.

Strict integration28190 passed sources and graph tests but found a missing full
FormalArgumentSymbol definition in the materialized test; added VariableSymbols.h
and reran strict check85362. Generator26 tests and diff checks pass. Targeted sanitizer
integration build is active in array-integration-asan-build.log: ArrayType components,
SemanticCapture/Restore/GraphRestore, RestoredSymbolTable, ScopeRecords and
PrimitiveRecords plus graph/materialized tests. Remaining linked objects are not
instrumented. No full build active yet. Collect the new sanitizer handle and run
slcu-array-integration-asan '[slcu]' with leaks off and UBSan halt-on-error; fix failures
before full rebuild/SLCU/CTest. Full original goal and remaining requirements persist.

Array integration sanitizer build29628 and execution passed; see
array-integration-asan-tests.log for exact aggregate. Materialized typedef arrays
and the real DPI open-array argument restored successfully, with identical AST and
diagnostics after producer/image release, in addition to all6 staged allocation
cases. Strict materialized test85362 passed after the include fix. Started the sole
full rebuild in array-integration-build.log (TTY); preserve and collect its handle,
then run all SLCU and CTest. New array record tests do not imply full cross-type
semantic/resource validation or complete DPI compilation-table state coverage.

Next significant integration requirement: Compilation.vectorTypeCache must preserve
its native identities now that packed array types can be restored. An empty cache
could create a duplicate equivalent type for a previously saved vector, even though
the present AST comparison succeeds. Capture its raw keys/targets as graph roots and
restore the cache without calling type-building getters; also retain the full list
of outstanding types, expressions/statements, options/checkpoint state, providers,
multiunit merge, public API/CLI, full sanitizers, performance and completion audit.

Current sole full build handle6715 is active (TTY, array-integration-build.log).
Exact integration sanitizer aggregate:2 cases /368 assertions. No other compiler
session remains active. Goal remains active with no objective blocker.

Vector cache work in progress while full array build6715 remains active (88%).
Added unregistered CompilationVectorState.h/.cpp, CompilationVectorSnapshot.cpp,
CompilationVectorStateTests.cpp, CompilationVectorSnapshotTests.cpp and
CompilationVectorGraphTests.cpp. The wire component validates sorted width/flag
keys, local target IDs, reserved bytes and limits. Strict test compile29569 found
mixed enum/integer initializer list deduction; fixed the list with explicit uint32.
Targeted ASan/UBSan build75672 and execution passed1 case /354 assertions; only the
new wire component/test instrumented, remaining linked library uninstrumented.
Native methods are not declared/registered yet, and common graph integration and
schema kind62 are pending. Do not compile native new files until adding the
captureVectors/restoreVectors declarations after build6715 has completed. Then
register the new cache state, seed capture roots and publish restored cache only
once all native types are fixed up. Validate native/graph tests and malformed
cross-record cases. Existing full goal remains active; no blocker.

Full array build6715 succeeded. SLCU4889 ran300 cases /101,176 assertions with one
failure; CTest96083 passed20/21, failing only unittests for the same assertion.
SemanticCaptureTests still expected getUnsignedIntType (a packed array) to have no
codec. Updated the negative case to a standalone ScalarType outside the builtin
catalogue, retaining the explicit unsupported-local-kind assertion. No test disabled.
Registered vector cache kind62, native adapters and3 tests. Common capture seeds
cache targets; common receiver requires empty cache/state, checks local packed-array
references and publishes exact native identities after type/parent fixups. Strict
no-exception compile38602 passed native adapter, common capture/restore and native/
graph tests; wire strict23404 passed, schema26 tests passed, diff check clean.
Targeted vector sanitizer build96090 active, output vector-integration-asan-build.log;
instruments state/snapshot/common graph capture+restore/PrimitiveRecords plus3tests.
Collect and run slcu-vector-integration-asan '[slcu]' (leaks off, UBSan halt-on-error).
Then run the sole full rebuild, complete SLCU and CTest. No full build active now.

Vector sanitizer96090 succeeded and execution passed4 cases /408 assertions.
Added two corrupt graph variants (missing local target, key/type disagreement)
after that sanitizer run; they await full validation. Sole full build25641 is
active, TTY, vector-integration-build.log (last observed80%). Do not edit registered
sources while it builds. Collect build, then run all SLCU and CTest.

Started the next concrete family with unregistered FieldRecords.h/.cpp,
FieldCodec.h/.cpp and FieldTests.cpp. Reuses VariablePayload/captureVariableFields/
restoreVariableFields and shared DeclaredType/port fixups, adding only bitOffset,
fieldIndex and RandMode. Native and wire strict check48217 passed. Field ASan/UBSan
build currently active in field-asan-build.log; collect handle and run
slcu-field-asan '[slcu]' with leaks off and UBSan halt-on-error. Field files are NOT
in CMake/schema/common graph yet. After validation and current full build completion,
register Field kind63 and integrate owners/allocation/capture/restore/port backrefs.
Then implement four struct/union types with raw constructors avoiding nominal-ID
allocation, restoring Scope and unpacked field arrays via common fixups. Their
ordinary constructors consume IDs and set parents and must not be used by reader.
Keep all broader goal requirements pending (API/CLI/providers/multiunit/options,
remaining graph kinds, full sanitizers, performance and final completeness audit).

Vector full build25641 succeeded. SLCU45934 passed304 cases /102,008 assertions,
including both corrupt-vector graph variants. CTest31142 passed21/21 in9.92s.
This is the latest full green baseline (registry62). Field component sanitizer99303
and execution passed2 cases /306 assertions; FieldRecords/FieldCodec/tests were
instrumented, remaining library uninstrumented, leaks off / UBSan halt-on-error.

Registered Field kind63 in schema, CMake, PrimitiveRecords, common semantic capture,
allocation/restore, declared-type ownership index and port backrefs. Container schema
count now63. Corrected copied schema ownership text to Field. Shared integration
strict14443 passed. Schema26 tests and diff checks pass. No full build active.

Added StructUnionTypeSnapshot.h/.cpp and tests, native raw RestoreTag constructors
for all4 aggregate types in AllTypes.h, with narrow snapshot friendship. Component
uses TypeSnapshot and existing Scope fixups, retains nominal IDs, integral/cache
fields and unpacked field arrays, and avoids builders/counter increments. Initial
strict2279 found a nonexistent SyntaxKind::StructUnionType (syntax uses concrete
struct/union kinds); changed validation to as_if<StructUnionTypeSyntax>, and strict
integration14443 passed. Snapshot .cpp is registered in CMake; its test is not yet
registered. Sanitizer build96001 succeeded; collect/run the resulting
slcu-struct-union-snapshot-asan '[slcu]' and record exact result. Four aggregate wire
records/codecs and shared graph/nominal counter integration are NOT implemented yet.
Field shared-graph allocation tests and a full rebuild remain needed. Continue with
aggregate records/codecs, corresponding registry entries, native capture/restore
cases, field identity/scopes validation and struct/union nominal-ID validation.

Native aggregate snapshot ASan/UBSan96001 and execution passed1 generated case /
74 assertions (all4 kinds), instrumenting StructUnionTypeSnapshot and its tests;
other linked library uninstrumented, leaks off / UBSan halt-on-error. Registered
snapshot test in CMake. Added unregistered StructUnionTypeRecords.h/.cpp,
StructUnionTypeCodec.h/.cpp and StructUnionTypeRecordTests.cpp. Wire tails preserve
nominal IDs, integral/tagged/soft state or unpacked widths and ordered unique field
references; concrete kind checks and total attribute/field limits are enforced.
Strict records/typed codec85221 passed. Targeted record ASan build is active in
struct-union-record-asan-build.log; collect new handle, run corresponding executable
with '[slcu]' and record exact result. Typed codec runtime tests not yet present.
Do not claim these4 types integrated: no schema kinds64..67 or common semantic
cases yet. Current registry remains63 (Field added). No full build active yet.
Next: complete typed codec/graph tests and register four aggregate kinds, update
struct/union ID uniqueness and counter checks in common capture/import, validate
unpacked field lists against restored Scope/field indices, then full rebuild/tests.
Latest full green baseline remains registry62:304 cases/102,008 assertions,21/21.

Aggregate record sanitizer32942 and execution passed1 generated case /492 assertions
(all4 concrete kinds), instrumenting StructUnionTypeRecords and its tests only.
Registered aggregate kinds64..67, record/codec files, snapshot and record tests, common
capture/allocation/restore cases, and struct/union nominal-ID uniqueness/counter
checks. Container registry count67. MaterializedEnumGraphTests now includes an
independent aggregates boolean with4 real typedef types; normal counter expectations
account for their consumed IDs. This exercises Field declarations via shared graph.
Integration strict46375 passed; schema26 tests and diff checks pass.

Targeted integration sanitizer build63895 is active in
struct-union-integration-asan-build.log. It instruments native/record/typed aggregate
components, FieldRecords/FieldCodec, DeclaredTypeRecords, common semantic capture/
restore + registered capture/restore, RestoredSymbolTable, ScopeRecords and
PrimitiveRecords, plus snapshot/record/field/materialized tests. Other library objects
are uninstrumented. Collect and run slcu-struct-union-integration-asan '[slcu]' with
leaks off, UBSan halt-on-error; fix failures before the next full build. EnumGraph
in the old library has stale generated scope classification for aggregate-local
nested enums; current fixture uses no nested enums, so add EnumGraph.cpp to a future
instrumented run when testing nested enum members. Full rebuild will refresh it.

Remaining immediately: aggregate field-list vs Scope/fieldIndex consistency checks,
malformed aggregate nominal-ID cases and source-free full graph validation. No full
build currently active. Latest full green registry62 baseline304/102008 and21/21
remains unchanged; new registry67 is not yet a full green baseline. Full original
SLCU goal remains active, with public API/CLI, owned-unit/provider partition, merge,
options/checkpoint policy, remaining graph kinds, full sanitizers, performance and
final audit outstanding. No objective blocker.

Aggregate integration sanitizer63895 failed to compile only at a Catch2 CHECK with
unparenthesized operator|| in MaterializedEnumGraphTests. Added parentheses.
Added StructUnionTypeGraph.h/.cpp and registered it: validation compares unpacked
field vectors with actual non-elaborating Scope member traversal and checks field
indices and parents for all4 aggregate kinds. Capture runs it before encoding;
registered import runs it after parent fixups. Native snapshot tests now verify
missing Scope fields, member budget and corrupt fieldIndex. Strict2660 passed helper
and modified tests. Error-state aggregate partial member lists remain a checkpoint
policy/completeness audit issue (current validator requires full agreement).

Replacement aggregate sanitizer build is active in
struct-union-integration-asan-rebuild.log (new handle, not63895). It adds
StructUnionTypeGraph and EnumGraph to the prior instrumented source list. Collect
and run executable '[slcu]' with ASAN_OPTIONS=detect_leaks=0 and
UBSAN_OPTIONS=halt_on_error=1. No full build active. Preserve goal and continue from
actual diagnostics; do not treat successful component tests as full completion.

Current replacement sanitizer handle68812 remains active (not63895); strict2660
passed all new graph checks/tests. No full build or other compiler session active.
After aggregate validation, the next missing graph domain is Expression: existing
Expression::getConstant() exposes the raw cached pointer without evaluation, while
restoration needs narrow private access to Expression::constant. Preserve null
(deferred) versus pointer-to-invalid ConstantValue (materialized error). Literal
getValue/getScale/getRawValue accessors are non-building; use native constructors
and Compilation-owned constant storage, not bind/fromSyntax. This is future work,
not an implemented expression checkpoint. All earlier remaining requirements persist.

Replacement aggregate sanitizer68812 completed successfully. Execution passed5
cases /1,102 assertions (struct-union-integration-asan-tests.log), including all
four aggregate native snapshots/records, Field state, scope/fieldIndex checks and
real typedef aggregate graphs compared after producer/image release. Instrumented
source list is recorded above; other library objects remain uninstrumented.
Started the sole full rebuild, TTY, struct-union-integration-build.log. Collect its
new handle, then run all '[slcu]' and CTest. Do not edit registered source/header/test
files while this build can read them. Pending malformed aggregate counter/field
cross-record tests and partial error-state aggregate acceptance audit remain noted.
Latest completed full baseline is still registry62; registry67 full validation now
in progress. Goal stays active with no objective blocker.
Current sole full build handle24064 is active (TTY,
struct-union-integration-build.log). All sanitizer/strict handles from this iteration
have been collected. Resume by collecting24064; do not start an overlapping build.

Continuation: build24064 revalidated live, currently44%; no overlapping full build.
Started unregistered ExpressionSnapshot.h/.cpp and ExpressionSnapshotTests.cpp.
Common native snapshot retains kind/type/syntax/range, shared attributes and nullable
cached ConstantValue pointer, distinguishing unevaluated from materialized error.
Capture uses existing getConstant without evaluation. Restore requires a new narrow
ExpressionSnapshotAccess friendship for Expression::constant; this header edit is
NOT made yet because build24064 still reads registered headers. Do not register or
compile the snapshot .cpp until that friendship is added after build completion.
Tests cover native cached successful/error values and deferred state, producer release,
remapped destination constants, frozen evaluation and shared attributes. First test
strict98562 found missing AttributeSymbol forward declaration and RootSymbol full
definition; added forward declaration and CompilationUnitSymbols include. Rerun is
active in expression-snapshot-test-strict.log (new handle). No runtime validation of
ExpressionSnapshot yet. No concrete expression wire records/factories yet. Full
remaining goal requirements unchanged; collect24064 and run suites before modifying
registered sources.

Expression snapshot test strict99216 passed after missing type includes were fixed.
Added unregistered LiteralSnapshot.h/.cpp and LiteralSnapshotTests.cpp for integer,
real, time, unbased unsized integer, null and unbounded literal native state. Reuses
existing constructors, TimeScaleIO validation and public non-building literal value
accessors; common cache/attributes flow through ExpressionSnapshot. String literal
and other expression kinds remain pending. Literal source strict50817 passed;
test strict24096 found incomplete IntegralFlags and was fixed with Type.h include.
Rerun active in literal-snapshot-test-strict.log. Native tests cover131-bit unknown
integer storage, NaN payload bits, time scale, Z bit, producer release and frozen
rejection; runtime tests await Expression friend declaration after full build24064.
Current full build74%; no other full build. Do not edit registered headers yet.

Literal test strict39740 passed after Type.h include. Common ExpressionSnapshot.cpp
has NOT been compiled yet (friend access intentionally pending); only its test and
LiteralSnapshot.cpp/tests have passed strict checks. Full build24064 now80%.
Expression-domain integration should extend the existing receiving identity table
and allocation orchestration, not introduce a parallel graph: ObjectTable already
has Expression identity alternatives, SemanticRestoreContext already has an expression
resolver. The current registered receiver supplies a null resolver and rejects
expression object records. Generated schema classification will need CommonExpression
support; allocation's final allBound check must include the newly allocated concrete
expression identities. Preserve the existing shared value pool for expression caches.
StringLiteral currently stores mutable ConstantValue* but only reads it; assess a
const-correct constructor/storage adjustment to reuse resolved constant identities
rather than duplicating values or reparsing text. These are integration notes, not
implemented functionality. Full goal remains active.

Full aggregate build24064 completed successfully. SLCU56530 passed308 cases /
103,012 assertions; CTest99972 passed21/21 in10.87s. This is the latest full green
baseline, registry67. Added ExpressionSnapshotAccess forward declaration/friend in
Expression.h only after build completion. Common source strict52974 passed.
Expression/literal native files/tests remain unregistered in CMake and schema.
Targeted native sanitizer build72723 is active in expression-snapshot-asan-build.log;
instruments ExpressionSnapshot.cpp, LiteralSnapshot.cpp, native Expression.cpp and
LiteralExpressions.cpp, plus their2 snapshot test files. Other linked library
objects uninstrumented. Collect and run slcu-expression-snapshot-asan '[slcu]' with
leaks off, UBSan halt-on-error. No full build active. Avoid modifying these source/
header dependencies while72723 is compiling. All full-suite handles collected.

Native expression sanitizer72723 passed3 cases /89 assertions. Extended
LiteralSnapshot with String state (processed/raw text + exact constant pointer) and
combined text budget. StringLiteral now stores const ConstantValue* and has a const
constructor overload; retained the existing mutable-reference constructor delegating
to it, preserving the old signature. No duplicate constant is allocated by restore.
String tests include embedded NUL, empty literal, text limit, remapped shared cache/
integer identity and released snapshot string buffers. Strict2222 passed native
LiteralExpressions/LiteralSnapshot and tests. Extended native sanitizer96496 passed
4 cases /113 assertions with ExpressionSnapshot, LiteralSnapshot, native Expression
and LiteralExpressions plus tests instrumented; other library uninstrumented.

Registered ExpressionSnapshot, LiteralSnapshot, ExpressionRecords and their3 test
files in CMake. Added explicit41 ExpressionKind wire codes and CommonExpression
payload schema, retaining registry67 (no concrete expression records yet). Shared
validateAttributeReference moved out of SymbolRecords' anonymous namespace and is
reused by ExpressionRecords. Common expression prefix carries kind/reserved, typed
Object reference, optional syntax/start/end/value IDs, ordered attributes; nullable
value distinguishes unevaluated from a saved invalid value. Source strict83252 passed;
schema26 and diff checks pass. New common expression wire ASan build is active in
expression-record-asan-build.log; collect new handle and run
slcu-expression-record-asan '[slcu]' with leaks off and UBSan halt-on-error. No full
build active. Latest full baseline remains308/103012 and21/21 registry67 before these
expression changes. Next: common expression typed codec, concrete literal records,
generated expression classification and receiving identity/allocation integration,
then source-free materialized initializer tests and full rebuild. Continue all
remaining original SLCU requirements; no objective blocker.

Common expression record sanitizer60684 and execution passed2 cases /9,358
assertions, instrumenting ExpressionRecords, SymbolRecords and expression record
tests; remaining library uninstrumented, leaks off / UBSan halt-on-error. Added
ExpressionCodec.h/.cpp and ExpressionCodecTests.cpp, registered in CMake. Reused
SymbolCaptureContext/SymbolRestoreContext and factored shared attribute capture /
restore into SymbolCodec rather than duplicating attribute edge validation.
SymbolCodec now uses those same helpers. Strict sources83911 and test42662 passed.
Typed tests verify type/syntax/attribute targets, location remapping, duplicate
attribute identity/order, cached invalid ConstantValue vs absent cache, producer
release and missing/wrong-kind referents. The syntax tree is supplied/retained by
the test resolver; this is component coverage, not complete source-free import.

New typed codec sanitizer build is active in expression-codec-asan-build.log;
instruments SymbolRecords/SymbolCodec and ExpressionRecords/ExpressionCodec plus
existing SymbolCodecTests and new ExpressionCodecTests. Collect its new handle and
run slcu-expression-codec-asan '[slcu]' with leaks off and UBSan halt-on-error. No
full build active. Next implementation remains concrete literal record kinds and
factory/receiving-table integration; no expression graph restore is exposed yet.
Keep latest full baseline308/103012 and21/21 separate from these newer components.

Typed expression/Symbol codec sanitizer66811 and execution passed3 cases /161
assertions, preserving existing SymbolCodec behavior after shared attribute helpers.
Added unregistered LiteralRecords.h/.cpp with concrete payload tails for integer,
real, time, unbased unsized integer, null, unbounded and string literals. All include
a length-prefixed CommonExpression; integer/string reference ConstantValue IDs,
real/time preserve u64 double bits, TimeScaleIO handles time metadata, unbased bits
use0/1/2/3 for zero/one/X/Z, string text/raw text have required StringIDs. Inapplicable
superset fields, wrong concrete kind, unknown flags and padding reject. Strict25395
passed; these wire components have no tests/registration yet. No compiler or test
process is currently active; all new handles collected. No full build active.

Next concrete work: LiteralRecordTests and typed LiteralCodec with shared
RecordValueTable/strings, then add literal records68..74 and generated
isExpressionRecordKind classification (CommonExpression prefix, Object domain,
not Scope). Extend the existing RestoredSymbolTable with typed Expression IDs /
bind/resolve and allocation orchestration; do not make a parallel identity system.
Replace registered receiver's always-null expression resolver with those restored
identities; preserve two-phase symbol/DeclaredType fixups. Add source-free real
materialized initializer tests (including cached values) and forbidden-builder
instrumentation. Then full rebuild/SLCU/CTest for all expression changes. Registry
currently67, latest full green308 cases/103012 assertions and21/21 from before
expression components. Remaining original API/CLI, provider/multiunit, options and
checkpoint contract, graph families, full sanitizers, performance and final audit
remain mandatory; goal active, no objective blocker.

Literal integration iteration: added LiteralCodec and LiteralRecordTests, extending
LiteralSnapshotTests with native-to-wire-to-native restoration after producer
release. Fixed test ConstantValue copying into the receiving allocator. Targeted
ASan/UBSan build77817 and execution passed3 cases /1046 assertions, instrumenting
LiteralRecords/Codec/Snapshot, ExpressionSnapshot/Records/Codec, SymbolRecords/Codec,
native LiteralExpressions and the two literal test files; remaining library objects
uninstrumented, leaks off / UBSan halt-on-error. Registered new source/test files.

Schema now has literal records68..74 (Integer, Real, Time, Unbased, Null, Unbounded,
String). Generator classifies CommonExpression separately from CommonSymbol and
rejects wrong prefix, duplicate/mixed category, scope and section. Schema27 tests
pass. PrimitiveRecords imports validators; ContainerTests expects74 entries.
RestoredSymbolTable now indexes/binds/resolves expressions alongside existing
symbol/DeclaredType/enum identities, with exact kind/rebinding/alias checks.
SemanticCapture emits literal payloads through existing shared string/value pools.
SemanticRestore allocates literal expressions after type/symbol shells, before
DeclaredType fixups; registered restore resolves their local references rather than
always returning null. Unsupported expression families still reject explicitly.
Strict no-exceptions/no-RTTI source check12911 passed all six changed integration
units. Added LiteralGraphTests for real/int cached and uncached materialized native
initializers; producer and image destroyed before receiving state inspection/eval.

Full build65280 is active (TTY), log literal-integration-build.log. Do not edit
registered source/header/test files while it runs. Collect completion, fix failures,
run new graph tests, all [slcu], CTest, then targeted integration sanitizers and
malformed expression/reference/identity tests. This new full build has no result
yet; previous full green remains308 cases /103012 assertions and21/21 registry67.
Expression-construction origin counters, other expression families, statements,
public API/CLI, provider/multiunit merge, options/checkpoint and remaining original
spec gates are still outstanding. Goal remains active; no objective blocker.

Follow-up evidence: LiteralGraphTests strict62344 passed. Added unregistered
ExpressionIdentityTests.cpp; strict90806 passed. Standalone build70135 and execution
passed2 cases /91 assertions for LiteralGraphTests + ExpressionIdentityTests with
test translation units instrumented; library then uninstrumented. Native real/int
initializers retain materialized state/cache across producer/image destruction.
Expanded sanitizer build46997 is active (literal-integration-asan-build.log), with
LiteralRecords/Codec/Snapshot, ExpressionSnapshot/Records/Codec, RestoredSymbolTable,
SemanticCapture/Restore/GraphCapture/GraphRestore, native LiteralExpressions and both
tests instrumented. Collect and run slcu-literal-integration-asan '[slcu]'. Full
build65280 remains active. After both finish, register ExpressionIdentityTests in
CMake, add malformed graph cases and actual literal builder/restore counters.

Registry74 full build65280 passed; [slcu]9757 passed317 cases /113577 assertions;
CTest90131 passed21/21 (10.79s). Expanded integration ASan/UBSan46997 passed2 cases
/91 assertions with the twelve implementation units and two tests listed above
instrumented; remaining compiler objects uninstrumented. All these handles collected.

Next validation iteration now in build55365 (TTY), literal-counters-build.log.
Registered ExpressionIdentityTests in CMake. LiteralGraphTests now corrupts the
literal type to an expression target, integer ValueID to a missing target, or an
attribute target to an expression, requiring import rejection before unit publication.
Added actual test-only LiteralFromSyntax hooks at all8 native literal syntax
factories and RestoredExpression at successful common-expression restoration.
CMake instruments those source units and LiteralGraphTests. New positive controls
require2 native literal builders in producer, none during export/import or cached
initializer reuse, and2 restored expressions. Process helper names/optional positive
controls updated for new events; it still rejects builder calls during import.
Do not edit registered files during build55365. Collect build, run [slcu]/CTest,
then rerun integration sanitizers with SLANG_SLCU_TEST_HOOKS and new tests. Previous
full green317/113577 +21/21 precedes these final counter/corruption changes.

While full build55365 runs, added unregistered InvalidExpressionCodec.h/.cpp and
InvalidExpressionTests.cpp. Payload is length-prefixed CommonExpression plus nullable
child Expression reference; concrete kind must be Invalid. Typed capture/decode reuse
existing common-expression callbacks, preserve optional child and cached invalid
ConstantValue, reject missing child/value targets and wrong categories/framing.
No schema kind or graph factory added yet. Strict source75894 and test50707 passed.
Sanitizer build79938 active in invalid-expression-asan-build.log; instruments this
codec, ExpressionSnapshot/Records/Codec and its test. Run slcu-invalid-expression-asan
'[slcu]' after collection; other library units remain uninstrumented. Integration
will need preallocated InvalidExpression shells and a later child fixup pass so
record order and shared expression identities are preserved, plus explicit child
cycle/depth validation consistent with native expression ownership. Do not silently
rebuild invalid child expressions. Latest full green remains317/113577 and21/21;
new counters/malformed graph and InvalidExpression component evidence still pending.

InvalidExpression component sanitizer79938 build and execution passed1 case /438
assertions; all new component handles
collected. Full build55365 remains active. Before future sanitizer linkage using
SLANG_SLCU_TEST_HOOKS, wait for the updated library: ConstructionEvent changed from15
to17 entries and old/new instrumented event layouts must not be mixed. Then collect
[slcu]/CTest and instrumented literal graph/corruption results. New InvalidExpression
component remains unregistered pending graph integration and allocation/fixup tests.

Current continuation adds unregistered ExpressionGraph.h/.cpp and
ExpressionGraphTests.cpp for child-before-parent expression allocation. They refer
to planned RecordKind::InvalidExpression (75), not yet added to schema; do not compile
until current full build55365 finishes and the schema is extended/regenerated. The
helper uses existing receiving IDs, indexes only expression records, checks local
child targets, aggregate child edges, object/byte/depth limits and cycles, and orders
shared children once. Tests cover a shared leaf, reverse wire order, cycles, self
links, dangling references and budgets. This is separate allocation ordering, not a
parallel runtime identity table. Use it at the start of allocateSemanticSymbols,
then allocate literal/Invalid expressions after types in that order; Invalid's native
constructor can take its already-restored child, avoiding a separate fixup mechanism.

InvalidExpressionCodec now also rejects a successful cached ConstantValue for an
Invalid expression (native evaluation can only cache failure); added negative test.
This final change is not yet revalidated after the earlier438-assertion sanitizer run.
Register codec/graph/tests and kind75 only after active build55365 completes. Then
integrate capture dispatch, PrimitiveRecords validator and general expression
allocation. Add a real erroneous initializer graph test (e.g. int value = null or
missing identifier), with producer/source/image release and raw diagnostics retained.

Counter iteration verified: full build55365 passed; SLCU70322 passed318 cases /
113774 assertions; CTest81059 passed21/21 (11.92s). Expanded sanitizer22918 passed
3 cases /701 assertions, including malformed literal graph references, builder
counter positive/negative controls and InvalidExpression successful-cache rejection.
Instrumented13 implementation units: LiteralRecords/Codec/Snapshot,
ExpressionSnapshot/Records/Codec, InvalidExpressionCodec, RestoredSymbolTable,
SemanticCapture/Restore/GraphCapture/GraphRestore, native LiteralExpressions, plus
LiteralGraphTests/ExpressionIdentityTests/InvalidExpressionTests; remaining library
uninstrumented. SLANG_SLCU_TEST_HOOKS enabled, leaks off, UBSan halt-on-error.

Registered InvalidExpressionCodec, ExpressionGraph and3 new tests in CMake. Added
schema kind75 InvalidExpression / CommonExpression + nullable child reference;
PrimitiveRecords imports its validator; ContainerTests expects75. Capture dispatch
now emits InvalidExpression records and discovers child references. SemanticRestore
prevalidates/orders all expression records before semantic allocation; after symbol/
type identities exist it creates child expressions before parents using the common
receiving table. Literal allocation shares this order; InvalidExpression native ctor
takes restored child/type, then common snapshot restores metadata/cache/attributes.
This replaces the earlier planned shell/fixup path with simpler ordered allocation.
Cycles/dangling expression children/depth and child-edge budgets reject explicitly.

Added InvalidExpressionGraphTests for native `int value = missing` and `int value =
null`, retaining invalid initializer/optional NullLiteral child and diagnostics after
producer/source/image release. Strict73454 passed all changed sources and all3 new
tests; schema27 and diff checks passed. Full registry75 build started, log
invalid-expression-integration-build.log (collect new handle). It has no test result
yet. Keep previous full green318/113774 and21/21 distinct. Next: collect build, run
new graph/ordering cases then all SLCU/CTest; fix any behavior mismatch. Run targeted
registry75 ASan including ExpressionGraph, InvalidCodec, PrimitiveRecords,
RestoredSymbolTable, SemanticCapture/Restore/GraphRestore (old static classification
would otherwise omit kind75), common codecs and new tests. Continue remaining
expression families and original whole-spec requirements; goal remains active.

Registry75 targeted sanitizer92273 build and execution passed3 cases /522 assertions:
InvalidExpressionTests, ExpressionGraphTests and InvalidExpressionGraphTests.
Instrumented InvalidExpressionCodec, ExpressionGraph, ExpressionSnapshot/Records/Codec,
PrimitiveRecords, RestoredSymbolTable, SemanticCapture/Restore/GraphCapture/GraphRestore
and all3 tests; other linked compiler objects uninstrumented. Test hooks enabled,
leaks off, UBSan halt-on-error. Native erroneous initializers with null/non-null
children restore after producer/source/image release; formatted diagnostics match.
Child sharing, reverse wire order, cycles/self-links/missing references and depth/
object/byte/edge budgets pass targeted checks. Full build45368 remains active in
invalid-expression-integration-build.log; collect it, run [slcu]/CTest, and preserve
actual separate results. New format75 documented in docs/slcu-format.md.

Next family identified: NamedValueExpression in MiscExpressions.h. Its existing
ValueExpressionBase constructor calls symbol.getType(), so restoration must add a
narrow raw constructor accepting the already-restored Type and ValueSymbol and use
an appropriate private RestoreTag/friend adapter (as existing EnumType restore),
not call the normal constructor before DeclaredType caches are restored. Preserve
common expression state and symbol identity; add a concrete typed reference record
and test real enum/parameter references without lookup or getType during import.
HierarchicalValueExpression additionally owns HierarchicalReference (target, expr,
path selectors, upwardCount), so do not equate it with NamedValue or drop those fields.
No code for NamedValue has been added yet. Other original full-goal gates remain
mandatory; no objective blocker and goal active.

Registry75 full build45368 passed; SLCU37781 passed321 cases /114297 assertions;
CTest51363 passed21/21 (10.86s). All integration handles collected. No full build
currently active. This verifies the completed InvalidExpression integration iteration.

Next implementation started: unregistered NamedValueSnapshot.h/.cpp and
NamedValueSnapshotTests.cpp. Added narrow friend/private RestoreTag constructor to
NamedValueExpression in MiscExpressions.h, and protected ValueExpressionBase overload
accepting an explicit restored Type. The ordinary constructor remains unchanged and
still resolves symbol.getType normally. Native restore allocates the same expression
class directly, then restores common expression fields; it never queries the target
DeclaredType. Test destroys producer, supplies receiving VariableSymbol with unresolved
DeclaredType, restores the expression and verifies type cache/initializer state/flags
remain untouched, symbol/type identities match, invalid/frozen targets reject.
Strict44029 passed both new source/test and diff check passed. New sanitizer build
is active in named-value-snapshot-asan-build.log; collect its new handle and run
slcu-named-value-snapshot-asan '[slcu]'. It instruments NamedValueSnapshot,
ExpressionSnapshot, DeclaredTypeSnapshot and the new test; remaining library objects
uninstrumented. No wire record/typed codec/graph integration for NamedValue yet.

Next: verify native snapshot sanitizer, add NamedValue typed common-expression+
ValueSymbol-reference codec (required target), record76/schema/classification,
PrimitiveRecords/CMake, capture and expression allocation ordering as a leaf, then
source-free materialized enum/parameter named-reference tests and builder counters.
Keep hierarchical references separate until all HierarchicalReference fields have
codecs. Full current result321/114297 +21/21 precedes the latest native header/snapshot
changes. Preserve all remaining mandatory whole-spec tasks; goal active, no blocker.

NamedValue snapshot sanitizer17546 build and execution passed1 case /14 assertions
with NamedValueSnapshot, ExpressionSnapshot, DeclaredTypeSnapshot and its test
instrumented; other library objects uninstrumented, leaks off / UBSan halt-on-error.
All new handles collected; no compiler/test process is currently active. Native
NamedValue changes remain unregistered in CMake and have no wire codec yet. Latest
full baseline321/114297 +21/21 predates this native constructor/header addition.
Next implementation remains typed NamedValue codec/record76, shared identity and
leaf allocation integration, native enum/parameter reference graph tests and hooks.

NamedValue integration iteration: added NamedValueCodec.h/.cpp with length-prefixed
CommonExpression plus required ValueSymbol reference. Typed decoding rejects missing
or non-ValueSymbol targets; native restore uses the explicit saved Type constructor
without querying DeclaredType. Registered snapshot/codec and snapshot/codec/graph
tests in CMake. Added record76 NamedValue in AST_OBJECTS, generated expression
classification, PrimitiveRecords validator and ContainerTests registry76 check.
Capture discovers referenced symbol; ExpressionGraph treats NamedValue as a childless
expression (symbol links are not expression ownership edges); semantic allocation
uses the existing receiving identities before DeclaredType field fixups.

Added ValueFromSymbol test hook at the existing ValueExpressionBase::fromSymbol
entry point and instrumented MiscExpressions.cpp / NamedValueGraphTests through
CMake. ConstructionEvent now18 entries; ProcessRoundTrip labels/optional positive
controls updated. Do not mix old17-entry instrumented library objects with new18
entry counters in standalone tests. Graph tests cover real enum/parameter named
initializers, cached/uncached, producer/source/image release, receiving symbol identity,
full AST comparison, no fromSymbol during export/import/saved reuse, and malformed
Type/missing symbol targets rejected before unit publication. Native codec tests
also check exact framing, typed referents and deferred target DeclaredType remaining
unresolved during native restore.

Strict source77704 passed codec. Strict85464 passed all changed integration units,
native MiscExpressions and new tests/ProcessRoundTrip with no-exceptions/no-RTTI and
hooks enabled. Schema27 and diff checks pass. Full build started in
named-value-integration-build.log (collect new handle); no runtime result yet. Latest
full green remains registry75:321 cases /114297 assertions and21/21. Next collect
build, run named graph first then full SLCU/CTest; fix any mismatch. After library
has18-entry counters, run targeted NamedValue ASan/UBSan including new codec/snapshot,
ExpressionGraph, PrimitiveRecords, RestoredSymbolTable, SemanticCapture/Restore/
GraphRestore, native MiscExpressions, shared expression codecs and new tests.
Keep full original specification scope active; remaining families, API/CLI,
provider/multiunit, checkpoint options/metadata, complete sanitizers/performance
and final completeness audit still mandatory. No objective blocker.

NamedValue ASan build73777 is active in named-value-integration-asan-build.log,
parallel with full build8627. It explicitly recompiles ConstructionCounters and ALL
shifted counter sites (SymbolSnapshot, CompilationRegistrationSnapshot,
ExpressionSnapshot, native MiscExpressions), so old17-entry hook objects are not
mixed with new18-entry events. Other native hook sites retain unchanged enum codes.
It also instruments NamedValueSnapshot/Codec, ExpressionGraph/Records/Codec,
PrimitiveRecords, RestoredSymbolTable, SemanticCapture/Restore/GraphCapture/GraphRestore
and3 named tests. Collect and run slcu-named-value-integration-asan '[slcu]'.

During builds, added unregistered TypeExpressionSnapshot.h/.cpp and
TypeExpressionSnapshotTests.cpp for DataTypeExpression and TypeReferenceExpression.
Their existing native constructors accept ready types without semantic queries.
Snapshots preserve common type separately from TypeReference's required targetType;
DataType disallows an extraneous target. Cached successful values reject because
both native evalImpl paths return invalid. Native restore checks target ownership,
uses ordinary nonbuilding constructors and common snapshot restoration. Tests retain
identities after producer release, cached failure vs unevaluated, malformed state,
and frozen-compilation rejection. Strict48579 passed new source/test. No wire records,
codec, CMake registration or graph integration for these2 kinds yet; NamedValue full
and sanitizer builds remain the current verification priority. Do not edit registered
files until both active compilers finish.

NamedValue ASan73777 built, but execution failed: snapshot/codec cases passed;
NamedValueGraphTests threw unordered_flat_map missing-key exceptions in6 enum
variants before checkpoint capture. Do NOT report this run as green. Diagnosed with
standalone native probe90346 (build/slcu/slcu-named-probe, /tmp/slcu-named-probe.cpp):
`typedef enum ... State; State value = Busy` leaves value deferred; initial raw name
map contains(value)=0. `unit->find<VariableSymbol>("value")` materializes the producer
member, gives NamedValue initializer, and leaves Compilation.isFinalized/isElaborated
both0. Probe output: before0, after1, named1, finalized0, elaborated0. Required fix:
replace ONLY producer access in NamedValueGraphTests.cpp around line50 with
`auto& variable = unit->find<VariableSymbol>("value");`. Receiver must still inspect
raw restored name map, never invoke lookup. Full build8627 remains active; wait for
completion before editing registered test, rebuild incrementally, then run named
cases + full SLCU/CTest and updated sanitizer. The6 parameter variants did not have
this fixture failure, but enum graph correctness remains unverified until rerun.

New unregistered TypeExpression snapshot sanitizer build is active in
type-expression-snapshot-asan-build.log; collect new handle and run
slcu-type-expression-snapshot-asan '[slcu]'. It instruments TypeExpressionSnapshot,
ExpressionSnapshot and its test only; no test-hook macro, other library objects
uninstrumented. No source/header edits while active compilers can read them.

TypeExpression snapshot sanitizer60066 initially failed2 assertions: normal
DataType/TypeReference evalImpl returns invalid but Expression::EvalVisitor caches
only successful evalImpl results or the earlier bad-type/bit-count failure path.
Corrected the unregistered native test's cached variant to construct with ErrorType
and exercise the actual common bad-type cache path. No implementation relaxation
or disabled checks. Repeat sanitizer build38634 active; collect then run
slcu-type-expression-snapshot-asan '[slcu]' and inspect its log. Native snapshot source
unchanged. Full NamedValue build8627 still active; pending producer `find` fixture
fix remains mandatory after it completes. Neither failure is a user blocker.

Corrected TypeExpression native snapshot sanitizer38634 passed1 case /48 assertions.
It preserves both normal uncached type expressions and cached bad-type failures;
normal evalImpl returning invalid is not assumed to cache. New source/test remain
unregistered, with no wire codec or graph records. Full NamedValue build8627 remains
active near final test compilation; after completion fix producer fixture access,
rebuild that test, then execute named/full suites. No new runtime compiler failure
has been shown yet; the diagnosed named test fixture has not been corrected in its
registered source while the build is reading inputs. Latest full green still321 /
114297 +21/21 registry75.

Full build8627 completed successfully. Corrected ONLY producer fixture access in
NamedValueGraphTests to unit->find<VariableSymbol>("value"), documenting deferred
producer resolution; receiver continues using raw restored maps. Incremental build
61548 passed. Named graph run passed1 case /356 assertions, including all enum /
parameter, cached / uncached and corruption combinations with full AST equivalence
and zero import fromSymbol calls. Full SLCU79484 passed324 cases /114776 assertions.
CTest15109 completed successfully; record exact elapsed time from its log. Updated
NamedValue sanitizer build27005 is active with the same16 implementation units and
3 tests as the earlier run, now including corrected producer fixture; collect and
run slcu-named-value-integration-asan '[slcu]'. Do not report earlier failed73777 as
success. No full build active, but do not modify instrumented source/test files while
27005 compiles. Unregistered TypeExpression snapshot component is strict/sanitizer
verified (48 assertions), but its wire codec, concrete kinds and integration remain
next work. All original API/CLI/multiunit/checkpoint/completeness gates still pending.

NamedValue verification now green: full SLCU324 cases /114776 assertions and
CTest21/21 (11.26s). Corrected-fixture sanitizer27005 passed3 cases /478 assertions
with the16 implementation units and3 named tests listed above instrumented, other
library objects uninstrumented, hooks enabled, leaks off / UBSan halt-on-error.
This replaces the earlier failed fixture run. All NamedValue handles collected.

Added unregistered TypeExpressionCodec.h/.cpp. DataType payload has only the
length-prefixed CommonExpression; TypeReference adds a required Type reference.
Concrete kind/tail, unused target, required target and typed target categories
validate; cached successful ConstantValue is rejected. Capture/decode reuse common
expression callbacks and native TypeExpression snapshots. Strict59361 passed codec;
strict53719 passed expanded native-to-wire-to-native tests. Tests now exercise both
wire/native paths across producer release, truncation, wrong concrete kinds, trailing
bytes, missing/extraneous target fields, ValueSymbol-as-Type target rejection and
successful-value-as-cached-error rejection. Last four framing assertions were added
after strict53719 and are included in active sanitizer build (new handle), log
type-expression-codec-asan-build.log. Collect and run slcu-type-expression-codec-asan
'[slcu]'. It instruments TypeExpressionSnapshot/Codec and common ExpressionSnapshot/
Records/Codec plus the expanded test; other library uninstrumented. No full build
active. No records77/78, CMake registration or graph integration for these2 kinds yet.

Next: verify TypeExpression sanitizer, register records77 DataTypeExpression and78
TypeReferenceExpression with CommonExpression prefixes, validators/CMake, capture and
leaf allocation integration, semantic graph tests and forbidden-builder controls as
appropriate. Preserve current registry76 full green as distinct from these new
unregistered components. Continue all original mandatory SLCU goals; active, no blocker.

TypeExpression codec sanitizer80169 build/execution passed1 case /466 assertions:
TypeExpressionSnapshot/Codec, common ExpressionSnapshot/Records/Codec and expanded
native/wire test instrumented; other library uninstrumented, leaks off / UBSan
halt-on-error. All new handles collected; no compiler/test process is active.
Unregistered TypeExpression components are now tested; registry remains76.
Latest complete full result324/114776 +21/21 (11.26s); NamedValue targeted478 passed.

For meaningful type-expression graph coverage, note that normal materialized
`type(int) == type(int)` initializers also require BinaryExpression. Its public
constructor in OperatorExpressions.h accepts ready type, mutable left/right,
BinaryOperator and source/op ranges and performs no semantic queries. Add explicit
BinaryOperator wire codes and preserve opRange; extend ExpressionGraph from a
single optional child to bounded multiple-child Kahn ordering, counting duplicate
edges when a shared node occupies both operands and computing longest depth.
Use mutable expressions from the existing receiving table for this constructor;
do not call fromSyntax/fromComponents or introduce a parallel identity system.
DataTypeExpression commonly occurs under CallExpression (e.g. $bits(int)); graph
coverage for that parent requires its own codec, not a fake source fixture or a
claim that type-expression support proves call support. These are next integration
choices within the unchanged full original objective, not replacements of remaining
GenericClassDef / other symbols, providers, public API/CLI, multiunit, options,
checkpoint/metadata, complete instrumentation, full sanitizer/performance/audit gates.

## Binary and type-expression integration (registry79, verification in progress)

Registered DataTypeExpression77, TypeReferenceExpression78 and BinaryExpression79,
including explicit28 BinaryOperator wire codes. Added common capture/restore and
primitive validation dispatch, CMake registration and ContainerTests registry checks.
BinaryExpressionCodec preserves operator, mutable operand identities, operator source
range and common expression state; native ready-operand constructor only, no binding.
ExpressionGraph now uses bounded multi-child topological ordering with reverse edges,
counts duplicate operand edges, computes longest depth and rejects missing/cyclic
children. Added duplicate/diamond/reverse-order/depth/edge-budget cases.

Added BinaryExpressionTests (all operator codes, truncation/framing, shared operands,
cache/source-range lifetime) and BinaryExpressionGraphTests (ordinary integer addition
and type(int) comparison, cached/uncached, malformed references, producer/image release,
AST comparison). Added actual native BinaryFromSyntax/BinaryFromComponents observation
hooks, source CMake hook registration, process helper event labels and fixture-specific
positive-control exemptions. Counter enum now20 entries; do not link old18-event
instrumented objects with new hooks. Whole-compiler instrumentation still incomplete.

Strict implementation compiler57318 passed BinaryExpressionCodec, ExpressionGraph,
SemanticCapture/Restore and PrimitiveRecords, no exceptions/RTTI, warnings as errors.
Schema generator27 tests passed. git diff --check passed. Strict tests59720 found only
missing VariableSymbols include in new graph test; corrected after stopping build7839
with Ctrl-C (terminal handle collected). Strict graph retry94938 is running; inspect
binary-expression-graph-strict.log. Other two strict test files had no errors.
Full build restarted as TTY67582, binary-expression-integration-build.log. Do not edit
registered source/header/test inputs until compiler finishes or is stopped/collected.
No runtime results for registry79 yet. Latest complete green remains registry76:
324 SLCU cases /114776 assertions, CTest21/21, targeted NamedValue sanitizer478 assertions.

Next collect94938/67582, fix actual failures, run new graph/codec cases then allSLCU
and CTest. New type comparison fixture may expose additional native expression kinds;
inspect actual producer tree rather than masking failures. Add BinaryFromComponents
positive control if ordinary syntax does not invoke it; verify both import counters.
Run targeted ASan/UBSan with updated registry classification consumers and20-event
instrumentation. Continue original full specification, including remaining AST kinds,
public API/CLI, provider/multiunit/mixed compilation, metadata/checkpoint/options,
whole-suite sanitizers, performance and final completeness audit. Goal active, no blocker.

Strict graph retry94938 completed successfully; handle collected. Full build67582
remains active. UnaryExpression next candidate has existing ready-operand constructor
(op,type,mutable operand,sourceRange,opRange), no semantic getters; reuse common records
and multi-child ordering when extending it, after current verification is complete.

## Unary expression component development during registry79 build

Previous turn made implementation/test changes; this continuation confirmed full
build67582 is live. It is still compiling serialization sources; do not start a
second build or edit registered inputs. Build log shows duplicate compilation lines;
a separate sandbox ps cannot observe the build namespace, so no claim about hidden
process exit is made. Continue polling67582 and inspect terminal result/logs.

Created unregistered UnaryExpressionCodec.h/.cpp using existing common expression
payload, references, value/source callbacks and native UnaryExpression constructor.
It preserves operator, mutable operand, opRange, cached state and attributes without
fromSyntax or type propagation. Tests cover all14 operators, truncation/padding/trailing
bytes, wrong/null references and native capture/restore across producer release,
cached/uncached negation, missing locations/operands and frozen destination.

Main schema/build files remain registry79 while build is active. For strict component
compilation only, /tmp/slcu-unary-schema.json copies current schema and adds explicit
UnaryOperator codes1..14 (Plus through Postdecrement in existing native declaration
order); generated /tmp/slcu-unary-schema headers are isolated from active build.
Strict75959 passed codec and framing test (warnings-as-errors, no exceptions/RTTI).
Expanded native test strict6932 is running, unary-expression-native-strict.log.
No unary runtime/sanitizer result or graph integration claimed yet.

Next collect6932 and67582; run registry79 tests and fix failures. Integrate unary
schema/record/graph dispatch and CMake after the active build is terminal, add graph
roundtrip and actual forbidden-entry controls, then verify. Remaining full original
specification requirements from preceding entries remain mandatory; goal active.

Strict6932 expanded unary native/wire tests passed, handle collected. Build67582
confirmed live again at33%, compiling enum/array codecs; await same handle.

## Conversion record component and unary sanitizer verification

Added unregistered ConversionExpressionRecords.h/.cpp and corresponding record tests.
Wire preserves CommonExpression, explicit ConversionKind code, isConstCast flag,
required mutable-operand identity and private implicitOpRange endpoints. Native audit:
ConversionExpression::makeImplicit assigns implicitOpRange and evalImpl/applyTo passes
it to convert for diagnostics. A narrow friend snapshot adapter is therefore required;
do not silently drop this field or call makeImplicit during restore. Registered
ConversionExpression.h remains untouched while build67582 reads it.

Strict5796 passed new conversion records/tests, all5 conversion kinds, both flag states,
truncation, unknown flags/codes, malformed operand refs and trailing bytes. Temporary
/tmp/slcu-conversion-schema adds UnaryOperator14 and ConversionKind5 only for component
verification; authoritative scripts/slcu-schema.json is still registry79.

Started targeted unary/conversion ASan/UBSan compile (new handle in session listing),
log unary-conversion-asan-build.log, output build/slcu/slcu-unary-conversion-asan.
Instruments UnaryExpressionCodec, ConversionExpressionRecords, ExpressionSnapshot,
ExpressionRecords, ExpressionCodec and two new test files. Other linked library units
are uninstrumented; construction hooks off in explicitly compiled units. No sanitizer
result yet. Run '[slcu]' with ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1
once compilation is terminal. Do not equate this with whole-project sanitizer coverage.

Full build67582 confirmed still live at42% (parsing sources); no second full build.
Next collect both builds, run new/full tests, add actual conversion native adapter and
unary/conversion graph integration after registered files are safe to edit. All public
API/CLI/provider/multiunit and remaining original mandatory gates remain open.

Native producer probe3022 compiled/executed successfully against current linked
library: `bit value = type(int) == type(int)` yields BinaryOp with two TypeReference
children; `int value = 6 + 3` yields BinaryOp with two IntegerLiteral children.
Thus these registry79 graph fixtures require no hidden Conversion support. Probe
source /tmp/slcu-binary-probe.cpp, executable build/slcu/slcu-binary-probe.
Sanitizer compile handle58461 still active (unary-conversion-asan-build.log); full
build67582 still active at47% compiling operator expressions. Continue these handles.

## Conversion native adapter preparation and component sanitizer result

Targeted sanitizer58461 completed successfully; execution with leaks off and UBSan
halt-on-error passed3 cases /3025 assertions (unary record/native codec tests and
conversion record tests). Logs unary-conversion-asan-build.log and
unary-conversion-asan-test.log. Instrumentation scope exactly5 implementation units
listed above; other library objects uninstrumented. Handle collected.

Added unregistered ConversionExpressionSnapshot.h/.cpp and ConversionExpressionCodec.h/
.cpp. Snapshot captures common state, conversion kind, operand, isConstCast and private
implicitOpRange. Restore accepts mutable operand from existing receiving table, requires
identity equality with snapshot, invokes ready constructor and restores raw private range
plus common metadata/cache. Codec reuses shared expression/reference/location/value
mapping and record structs; no makeImplicit/fromSyntax/propagateType. Snapshot source
requires forthcoming narrow friend declaration in native ConversionExpression.h; NOT
compiled/registered yet while full build67582 reads native headers. Do not claim this
adapter verified until friend integration/native tests/graph tests pass. Codec-only
strict compiler active (new handle), conversion-expression-codec-strict.log, temporary
ConversionKind schema headers.

Full build67582 still in progress (last observed52%); continue same handle. Next run
registry79 test suites when build finishes, then integrate unary/conversion registry,
friend access and graph ordering/capture/restore/CMake; test real conversion diagnostics,
cache/operand lifetimes and forbidden builders. All original full SLCU gates remain.

Conversion codec-only strict12894 passed; handle collected. git diff --check passed.
Full build67582 advanced to69%, library linked and unit tests compiling. Added
unregistered UnaryExpressionGraphTests.cpp, adapted shared registered-graph workflow:
negation and reduction-and, cached/uncached, corrupt operand references, source/image
release, full AST comparison. It references planned UnaryFromSyntax hook, not yet in
counter enum; add actual prefix/postfix native hooks and CMake definitions at integration.
No runtime claim for this graph test. Preserve latest registry79 build before editing
registered headers or schema. No active sanitizer build remains.

## Conversion native and graph test preparation

Added unregistered ConversionExpressionTests.cpp: all5 kinds x constCast flag x
cached state, producer release, explicit private-range snapshot/restore roundtrip,
wire decode, receiving operand identity, missing operand/location and frozen guards.
Strict73116 passed this test source with temporary schema headers; native snapshot
implementation still awaits friend declaration after full build. Runtime not yet run.

Added unregistered ConversionExpressionGraphTests.cpp for `int value = 6.0` and
`int value = int'(7.0)`, common capture/restoration with corrupted operand cases and
AST equivalence. Planned actual hooks ConversionFromSyntax and ImplicitConversion
must be added at native entry points before CMake registration; test uses those new
events and is not yet compilable against current counter enum. Probe11222 compiling
/tmp/slcu-conversion-probe.cpp against current library to verify native fixture
expression/child/conversion kinds. Collect and run build/slcu/slcu-conversion-probe.

Full build67582 remains live at79%, serialization tests compiling. Preserve registered
inputs. BinaryFromComponents is called by BinaryExpression::fromSyntax (line639);
after build completes, extend binary graph assertions to require positive producer
and zero export/import/reuse counts for BOTH BinaryFromSyntax and BinaryFromComponents.
Current graph test only checks first; whole-path control remains incomplete until fixed.
Goal remains full original SLCU specification, active/no blocker.

Probe11222 built and ran successfully: explicit fixture yields Conversion/RealLiteral/
Explicit; implicit fixture yields Conversion/RealLiteral/Implicit. Handle collected.
Only full build67582 remains active from this iteration.

## Registry79 full-build and sanitizer verification in progress

This continuation confirmed67582 live, currently85% compiling serialization tests.
Started targeted registry79 ASan/UBSan compiler44831, log binary-type-asan-build.log,
output build/slcu/slcu-binary-type-asan. Instruments16 implementation units:
BinaryExpressionCodec, TypeExpressionSnapshot/Codec, ExpressionGraph, SemanticCapture/
Restore, ExpressionSnapshot/Records/Codec, PrimitiveRecords, RestoredSymbolTable,
SemanticGraphRestore, ConstructionCounters, SymbolSnapshot, CompilationRegistrationSnapshot,
native OperatorExpressions; tests BinaryExpressionTests/GraphTests,
TypeExpressionSnapshotTests, ExpressionGraphTests. SLANG_SLCU_TEST_HOOKS enabled,
20-entry counter enum matches current library. Other linked units uninstrumented.
Run '[slcu]' with leaks off and UBSan halt-on-error after compiler exits; no runtime
result yet. Do not edit registered inputs until BOTH67582 and44831 are terminal.

Prepared unregistered unary/conversion sources/tests remain unchanged, awaiting friend,
schema, CMake and graph integration after registry79 verification. This is a verified
wait plus new sanitizer run, not completion of any whole-SLCU acceptance criterion.

## Build race diagnosis (do not report current full build as clean)

Full log lines550-567 confirm TWO overlapping make processes, not duplicate cosmetic
output: one linked libsvlang.a while the other removed/recreated that archive, causing
slang/slang-hier links to fail with `cannot find ../../lib/libsvlang.a`. The earlier
Ctrl-C terminal handle7839 returning exit1 did NOT prove its child build stopped.
Both continued and duplicated compilation output. Current67582 is still live (90%).
Do not restart or interrupt again; let both finish, inspect terminal log (including
both unittests completions), then run ONE incremental full build with a new log to
establish clean result. A future wrapper exit after Ctrl-C must not be used as proof
all descendants are gone. Cross-sandbox ps cannot see those processes.

No registered inputs changed after67582 start. New standalone probe/sanitizer linking
started after both archive-link steps completed; unary/conversion sanitizer3025 passed
and binary/type44831 is still compiling. Runtime sanitizer result remains pending.
Goal active, no user-action blocker; recover locally after live builds complete.

## Registry79 verification complete; registry81 integration underway

Build67582 finished exit2 (earlier archive race); log contains BOTH unittests completions.
One subsequent incremental full build70570 passed cleanly, binary-expression-clean-build.log.
Targeted6 cases /4865 assertions passed. Full SLCU92521 passed329 cases /119644 assertions,
binary-expression-full-tests.log. CTest32770 passed21/21,11.28s, binary-expression-ctest.log.
Binary/type targeted ASan44831 build and execution passed6 cases /4903 assertions,
binary-type-asan-test.log;16 implementation units listed above instrumented, others
uninstrumented, hooks enabled, leaks off / UBSan halt-on-error. All handles collected.
This is the latest full green baseline, registry79 /20 construction events.

Integrated prepared UnaryExpression80 and ConversionExpression81 into authoritative
schema, with explicit14 UnaryOperator and5 ConversionKind codes. Added native narrow
ConversionExpressionSnapshotAccess friendship, CMake sources/tests, PrimitiveRecords
validators, ContainerTests count81, capture/restore dispatch and operand topological
edges. Restore uses receiving mutable operand table, preserves private implicitOpRange,
no semantic builder calls. Added actual UnaryFromSyntax hooks at both prefix/postfix
factories, ConversionFromSyntax hooks at both conversion syntax factories, and
ImplicitConversion at makeImplicit. Counter enum now23 entries; ProcessRoundTrip labels
and optional fixture positive checks updated. New graph tests provide positive controls.
Native Conversion source now built with hook macro. Binary graph additionally checks
BinaryFromComponents producer-positive/export-import-reuse-zero alongside fromSyntax.

Schema27 tests and git diff --check pass. Strict compiler72548 running on new snapshot/
codec, unary, graph/capture/restore/primitive implementation and graph/native tests;
log unary-conversion-integration-strict.log. No full build active. Collect strict before
edits; fix errors, then start ONE TTY full build (do NOT interrupt/restart children).
Do not use old20-event instrumented library with new23-event compiled hooks in standalone
sanitizer; await complete rebuilt library or recompile all affected event sites.

Next run focused unary/conversion graph/native/record and strengthened binary cases,
fullSLCU/CTest; targeted ASan for conversion private range/graphs. Continue full original
specification; remaining AST kinds, provider/multiunit, public API/CLI, options/checkpoint,
full sanitizer/performance/audit requirements remain open. No blocker, goal active.

Strict72548 passed all listed registry81 implementation/test units; handle collected.
Started single full TTY build (new handle), unary-conversion-integration-build.log.
No other compiler/build was active at launch. Await it without interrupt/restart.

## Conditional expression record component during registry81 build

Full build32073 confirmed live, single nonduplicated log,31% serialization sources.
No registered source/header/schema/test inputs changed during this build.

Added unregistered ConditionalExpressionRecords.h/.cpp and record tests. Payload:
u64 commonLength + CommonExpression, required left/right expression refs, opLocation,
flags bits0 isConst/1 isTrue, reserved0, u64 conditionCount, ordered pairs of required
expression/nullable pattern refs. Empty condition lists retained (raw/error states),
repeated/shared condition identities retained. Predicate-count budget checked against
available bytes before allocation; shape validator allocates no condition vector.
Pattern with isConst rejected, matching native builder's unconditional isConst=false
when a pattern exists. BOTH raw bool flags retained, including isTrue when !isConst;
knownSide() alone cannot reconstruct complete private state. Future native adapter needs
narrow friend access; no fake re-evaluation to recover flags.

Strict19254 passed implementation/test, warnings-as-errors/no exceptions/RTTI.
Tests cover all flag combinations/patterns, order/shared refs, count budgets, truncated
prefixes, reserved/unknown flags, oversized count, trailing bytes, missing condition
expression, wrong kind and empty list. Started targeted ASan compile (new handle),
conditional-records-asan-build.log, output build/slcu/slcu-conditional-records-asan.
Only ConditionalExpressionRecords and common ExpressionRecords plus test instrumented;
other linked library units uninstrumented, hooks off. Await and run '[slcu]' with
leaks off / UBSan halt-on-error. No runtime result yet. Current authoritative registry81;
conditional not registered yet. Continue registry81 verification and all original gates.

Conditional record sanitizer11735 compiled/executed successfully:1 case /1484 assertions,
conditional-records-asan-test.log;2 implementation units instrumented, other library
uninstrumented, leaks off / UBSan halt-on-error. Handle collected.

Added unregistered ConditionalExpressionSnapshot.h/.cpp. Captures common state, both
branches, opLocation, ordered native Condition vector and BOTH raw private flags.
Restores with ready mutable branches from identity table (must match snapshot pointers),
Compilation-owned copy of conditions, native ready constructor and common state adapter;
no evaluation/name lookup. Conditions retain nullable Pattern identities. Requires future
narrow friend declaration in OperatorExpressions.h; native snapshot not compiled yet.
Current build32073 confirmed live at39% compiling newly integrated unary/conversion
code; keep native header unchanged until it finishes. Next conditional work is codec
with typed Pattern callbacks, native tests/private friendship, bounded graph edges and
Pattern support; do not silently omit patterns or substitute knownSide() for flags.
Original mandatory SLCU scope unchanged, goal active/no blocker.

## Conditional codec and native Pattern adapter preparation

Added unregistered ConditionalExpressionCodec.h/.cpp. Capture/restore uses shared
common expression callbacks and distinct typed Pattern callback; null capture result
for a nonnull native pattern and unresolved receiving pattern reject explicitly.
Restores ordered predicates and branches without binding/evaluation. Promoted existing
conditional state validation to validateConditionalExpressionState for codec reuse.
Strict85530 passed record/codec sources. Previous record sanitizer1484 precedes this
validator visibility refactor (behavior unchanged); rerun with later native integration.
Conditional native snapshot still requires private-friend integration after current build.

Audited Patterns.h: six native kinds Invalid/Wildcard/Constant/Variable/Tagged/Structure,
all ready-reference constructors. Added unregistered PatternSnapshot.h/.cpp preserving
common syntax/range, variant-specific typed references and ordered structure field list,
Compilation-owned receiving list, bounded field count, foreign parent-scope symbol guard.
No fromSyntax/bind/createPatternVars. Native snapshot source strict61293 exposed nested
variant default-constructor issue; fixed by monostate-first plus explicit Invalid{}
initial value. Strict retry now active (new handle), pattern-snapshot-strict.log.
No native Pattern tests/runtime yet; symbol PatternVar codec and mixed expression-pattern
topological ordering/receiving table still required for actual graph support. Pattern
records/schema/bind instrumentation likewise pending; do not claim pattern support from
this adapter alone.

Full build32073 still live at64%, unit tests compiling; no duplicate builds started.
All original SLCU acceptance requirements remain mandatory, active/no blocker.

PatternSnapshot strict retry43140 passed; handle collected. Added unregistered native
PatternSnapshotTests.cpp for all6 kinds, exact expression/variable/field/child references,
source range, ordered shared structure fields after snapshot vectors are cleared,
field-count budget, missing required pointer, wrong variant and frozen guard. Test-only
strict69933 active, pattern-snapshot-tests-strict.log. No Pattern runtime/sanitizer yet.
Full build32073 remains live at69%; do not change registered inputs while compiling.
Pattern native test strict69933 passed; handle collected. Only full build32073 active.

## Pattern component verification and wire records

PatternSnapshot targeted ASan51303 build/execution passed1 case /67 assertions,
pattern-snapshot-asan-test.log. Instrumented PatternSnapshot implementation/test only;
other library units uninstrumented, hooks off, leaks off / UBSan halt-on-error.

Added unregistered PatternRecords.h/.cpp: fixed32-byte CommonPattern (kind+reserved,
syntax/start/end IDs) under u64 length prefix; concrete Invalid nullable child,
Wildcard empty, Constant required Expression, Variable required PatternVar symbol,
Tagged required Field + nullable child, Structure bounded ordered Field/Pattern pairs.
Unused superset fields rejected, required/null/reference domains validated, exact
framing and count bounds before allocation; shape validators allocate no field vector.
Explicit PatternKind codes1..6 in temporary /tmp/slcu-pattern-schema.json and generated
/tmp/slcu-pattern-schema for component compilation only. Main schema remains81 while
full build32073 active. Strict87438 passed PatternRecords, handle collected.

Added PatternRecordsTests.cpp all6 kinds x optional/populated state: exact payload,
all truncations, malformed length/kind/reserved bits, wrong concrete decoder, count
limits/overflow, trailing bytes, unused fields, missing required references/domains.
Targeted ASan compiler76706 active, pattern-records-asan-build.log, output
build/slcu/slcu-pattern-records-asan. Only new record implementation/test instrumented;
run '[slcu]' with leaks off / UBSan halt-on-error after build. No result yet.

Full build32073 last observed84%, tests compiling, no registered input edits. Next
collect it, run registry81 focused/full suites, then integrate conditional/private
friend and mixed Pattern/Expression dependencies with native pattern codecs/table;
PatternVar symbol codec still needed. Full original SLCU gates unchanged, goal active.

## Pattern codec and record sanitizer result

PatternRecords ASan76706 build/execution passed1 case /915 assertions,
pattern-records-asan-test.log; record implementation/test instrumented, others not,
leaks off / UBSan halt-on-error. Handle collected.

Added unregistered PatternCodec.h/.cpp. Capture uses raw native snapshot and shared
syntax/location/symbol callbacks plus typed expression/pattern reference callbacks;
nonnull native syntax/child cannot encode as absent. Decoder checks actual PatternVar
and Field symbol kinds, expression/pattern identity existence, bounded fields and
common metadata, preserving null tagged/invalid child and ordered/shared fields.
Strict99118 passed (temporary PatternKind schema headers), handle collected. Codec
native-to-wire roundtrip tests still needed; existing native/record tests do not prove
that bridge or complete graph support.

PatternVar audit: it derives TempVarSymbol/VariableSymbol and adds no own fields, but
TempVarSymbol::nextTemp must be preserved. PatternVar ctor sets Automatic lifetime,
Const flag and cached type. Need raw receiving ctor to avoid pre-populating DeclaredType
before normal snapshot fixup. TempVarSymbol::isKind currently accepts Iterator only;
do not use as_if<TempVarSymbol> to decode a PatternVar edge. Explicitly support both
actual temporary symbol kinds, and preserve nextTemp links through existing identities.

Full build32073 still live at98%, last core test sources compiling. No registered
input edits. Next collect and run focused unary/conversion + strengthened binary tests,
fullSLCU/CTest; fix actual failures before claiming registry81 green. All original gates
remain open, goal active/no blocker.

## Registry81 build and cache-fixture correction

Single full build32073 passed, unary-conversion-integration-build.log, handle collected.
Focused8 tests had7 passes/1 failure (4542/4543 assertions): implicit conversion graph
fixture assumed `preEvaluate=false` implied no cached value, but ordinary implicit
conversion diagnostics already cache that expression. Corrected ONLY test to record
actual producer checkpoint cache presence immediately before capture, compare receiving
presence and cached integer value. Optional explicit evaluation still covered. No
implementation/test disabling or fallback. Incremental full build60432 passed, collected.

Full SLCU5924 and CTest10959 running, unary-conversion-full-tests.log and
unary-conversion-ctest.log. Collect actual results before claiming registry81 green.
Started targeted ASan compiler87708, unary-conversion-integration-asan-build.log,
output build/slcu/slcu-unary-conversion-integration-asan. Instruments16 implementation
units: UnaryExpressionCodec, ConversionExpressionSnapshot/Records/Codec, ExpressionGraph,
SemanticCapture/Restore, ExpressionSnapshot, SemanticGraphRestore, RestoredSymbolTable,
PrimitiveRecords, ConstructionCounters, SymbolSnapshot, CompilationRegistrationSnapshot,
native OperatorExpressions and ConversionExpression;5 unary/conversion test files.
Current23-event hooks enabled and rebuilt library matches; other units uninstrumented.
Run '[slcu]' with leaks off / UBSan halt-on-error after build. No sanitizer result yet.
Do not edit registered inputs while87708 active. No full CMake build active now.

Pattern codec strict99118 already passed; native/wire bridge tests pending alongside
conditional/private-friend/mixed graph/PatternVar integration. Full original objective
unchanged, active/no blocker.

Registry81 full verification green: SLCU5924 passed335 cases /123828 assertions;
CTest10959 passed21/21 in11.63s. Both handles collected. Latest complete baseline now81,
23 construction events. Targeted integration sanitizer87708 still compiling; await it.

## Native-to-wire Pattern bridge tests

Added unregistered PatternCodecTests.cpp covering all6 native kinds through capture,
wire encode/decode, typed receiving snapshot and native reconstruction. Checks exact
symbol/expression/pattern identities, source ranges, shared ordered fields after buffers
are cleared, wrong PatternVar-vs-Field targets, missing child/syntax/location and limits.
These are component identity tests in one Compilation; separate-process/multiunit proof
still requires actual registered graph integration. Strict31783 passed; collected.
Started targeted ASan compiler (new handle), pattern-codec-asan-build.log, output
build/slcu/slcu-pattern-codec-asan. Instruments PatternSnapshot/Records/Codec and bridge
test only; other library uninstrumented, hooks off. Temporary PatternKind schema headers.
Run '[slcu]' with leaks off / UBSan halt-on-error after build. No result yet.

Registry81 integration ASan87708 still confirmed live. No full CMake build active.
Do not modify registered headers/implementation while that compiler reads them.
Latest full green335/123828 +21/21,11.63s unchanged. Original goal active/no blocker.

Registry81 targeted integration ASan87708 build/execution passed6 cases /4142 assertions,
unary-conversion-integration-asan-test.log. Instrumentation16 units listed above; other
library objects uninstrumented,23-event hooks on, leaks off / UBSan halt-on-error.
Handle collected. Only Pattern bridge ASan61832 remains active from this iteration;
it includes OperatorExpressions/VariableSymbols headers, so wait before private friend
or native PatternVar header edits. Registry81 baseline full and targeted checks green.

## PatternVar component and conditional native access

Pattern bridge ASan61832 built/executed successfully:1 case /122 assertions,
pattern-codec-asan-test.log; PatternSnapshot/Records/Codec and test instrumented,
other library uninstrumented, hooks off, leaks off / UBSan halt-on-error. Collected.

With all compilers terminal, added narrow ConditionalExpressionSnapshotAccess friendship
in OperatorExpressions.h and PatternVarSnapshotAccess friendship/private RestoreTag
ctor declaration in VariableSymbols.h. No normal constructors changed. Added unregistered
PatternVarRecords/Codec.h/.cpp: reuse complete VariablePayload prefix + nullable nextTemp
reference. Raw factory constructs empty embedded DeclaredType/flags for normal fixups,
not ordinary PatternVar ctor's cached type. Capture retains nextTemp; restore explicitly
accepts PatternVar or Iterator and rejects wrong symbol/self link, then shared variable
fields. Graph-level longer nextTemp cycle validation remains required at integration.
Strict97241 passed conditional native snapshot and PatternVar record/codec, collected.

Added unregistered PatternVarTests.cpp across producer destruction, nullable/nonnull
nextTemp, wrong/self references, raw embedded type initially empty and still empty after
common fields restore, then normal DeclaredType snapshot fixup to receiving int type;
name/Const/identity retention and occupied-target rejection. Targeted ASan29933 compiling,
pattern-var-asan-build.log, output build/slcu/slcu-pattern-var-asan. Instruments new
PatternVar record/codec/test only, other library uninstrumented, hooks off. Await and run
'[slcu]' with leaks off / UBSan halt-on-error. No runtime result yet.

No full CMake build active. Main registry remains81; conditional/Pattern/PatternVar new
sources/tests not registered yet. Next complete native/wire component tests, integrate
records82+ and mixed Expression/Pattern dependency order/receiving identities plus
PatternVar declared-type ownership/field fixups. Latest full baseline335/123828 +21/21;
unary/conversion targeted6/4142. Full original objective still active, no blocker.

PatternVar ASan29933 build/execution passed1 case /48 assertions,
pattern-var-asan-test.log;2 implementation units/test instrumented, others not,
leaks off / UBSan halt-on-error. Handle collected. git diff --check passed.
No compiler/build/test process remains active from this iteration.

## Registry89 and mixed expression-pattern integration in progress

Main schema now89:82 ConditionalExpression,83 InvalidPattern,84 WildcardPattern,
85 ConstantPattern,86 VariablePattern,87 TaggedPattern,88 StructurePattern,89 PatternVar.
Added CommonPattern prefix and explicit6 PatternKind codes. Composite predicate/field
structures describe16-byte Reference slots (schema structures allow primitive field
layouts, not nested structure types). Generator now emits isPatternRecordKind and
rejects mixed symbol/expression/pattern/scope classifications and malformed common
prefixes. New generator test; all28 tests passed after correcting initial nested
Reference schema declaration error.

RestoredSymbolTable now indexes/binds/reversely maps native Pattern identities and
keeps them distinct from expressions/symbols/DeclaredType; allBound includes patterns.
Strict73677 passed receiver and PrimitiveRecords, collected. PatternRecords exposes
bidirectional record/native kind mapping. Existing ExpressionGraph Kahn pass now includes
both categories with typed child edges and rejects Expression-vs-Pattern target swaps;
conditional predicate expressions/patterns, constant-pattern expressions and nested
patterns participate in one bounded order, retaining duplicates/longest depth/cycle checks.
Strict83908 passed mapping/mixed graph, collected. Function name orderExpressionRecords
currently retained; header describes both categories.

Integrated capture dispatch for Conditional/Pattern/PatternVar; receiving allocation
restores interleaved Patterns/Expressions in that shared order, allocates PatternVar raw,
then existing variable/DeclaredType/port fixups. SemanticGraphRestore accepts pattern
records. DeclaredTypeRecords indexes PatternVar embedded owner. PrimitiveRecords and
CMake source/test lists registered new8 implementations and5 component tests; Container
registry89 checks updated. No full build started yet. Strict96957 active on semantic
capture/restore, declared owner indexing and registered receiver, log
conditional-pattern-integration-strict.log. Collect before modifying those inputs.

Still required before next full verification: conditional native/wire and actual graph
fixtures (including PatternVar), mixed graph adversarial tests, PatternVar nextTemp
long-cycle/depth validation, actual conditional/pattern forbidden-entry counters and
receiving table tests. Pattern component tests alone do not prove registered graph.
Latest complete green remains registry81/23 events,335/123828 +21/21, targeted4142.
Goal remains full original SLCU specification, active/no blocker.
Strict96957 passed all four integration units; collected. git diff --check passed.
No compiler/build/test process active now. Continue required graph tests/validation/hooks
before next full build; do not treat compilation-only registry89 as green acceptance.

## Registry89 adversarial graph tests and forbidden-builder controls

Added shared iterative LinkedListGraph cycle/longest-depth validator, extracted from
existing ForwardingTypedefGraph and reused by it, NetTypeGraph and new PatternVarGraph.
PatternVar local nextTemp targets must be supported temporary records (currently PatternVar;
Iterator native callback is typed but its wire record remains future work). Aggregate
node/byte/edge budgets and shared tails checked; local cycles/missing/wrong-kind successors
reject before native allocation. Strict71218 initially found missing SlcuRecordKind include
in PatternVarGraph; fixed. Mixed PatternGraphTests cover reverse wire order, conditional
->Pattern->Expression edges, cross-category swaps, cycles, missing IDs, duplicate operands,
depth/edge limits and PatternVar shared-tail/cycle/missing/depth cases.

Added actual native ConditionalFromSyntax, PatternBind and PatternVars (both create-vars
overloads) counters. Counter enum now26; native Patterns.cpp hook-enabled, process helper
labels/optional positive fixture handling updated. ConditionalExpressionGraphTests has
five ordinary sources: ternary, constant pattern, wildcard, .v binding and .v/.w multi-
predicate with named-value/binary branches; producer/import counters, actual saved cache
state, source/image release, full AST comparison, corrupt branch refs. Native probe57662
built and ran: all5 sources produce ConditionalOp, condition counts1,1,1,1,2. No fixture
kind assumptions left unverified. Graph/hooks strict14856 passed; collected.

Audit discovered earlier validateForwardingTypedefLinks, validateClassTypeLinks and
validateNetTypeAliases were component-only (no production caller). Wired all3 into
allocateSemanticSymbols before native allocation, alongside new temporary chain validation.
Strict62445 passed linked-list reuse and integration; collected. All28 schema tests and
git diff --check pass. Existing class/net/forward graph suites must validate this broader
path in next full run, not merely standalone validators.

Started ONE full TTY build (new handle), conditional-pattern-integration-build.log.
No other compiler active at launch. Await without interrupt/restart; do not edit inputs.
Run focused conditional/mixed/PatternVar tests first, then allSLCU/CTest; fix genuine
failures including temporary-scope ownership. Targeted sanitizer must use rebuilt26-event
library or explicitly rebuild affected sites. No runtime registry89 result yet; previous
full baseline81 remains335/123828 +21/21, targeted4142. Conditional native/wire adapter
component-specific tests and full receiving table adversarial coverage still desirable;
actual registered graph tests now exercise these adapters. Original full goal active.

## Conditional adapter and pattern identity checks during registry89 build

Added ConditionalExpressionTests.cpp (not yet registered while full build23623 is
running): native-to-wire-to-native coverage of private isConst/isTrue combinations,
shared branches, patterned predicates, cached values, missing typed targets and
destination-owned predicate spans after producer and intermediate buffers are freed.
Targeted ASan/UBSan build40764 completed; execution passed 1 case /508 assertions.
Instrumented ConditionalExpressionRecords, ConditionalExpressionSnapshot,
ConditionalExpressionCodec and this test; remaining linked library is uninstrumented,
leaks disabled, UBSan halt-on-error. This is not a full-compiler sanitizer result.

Added unregistered PatternIdentityTests.cpp: distinct expression/pattern/DeclaredType
categories, exact pattern kinds, duplicate IDs and reverse-pointer uniqueness,
idempotent rebinding and complete-binding detection. Strict compilation is being
checked. Register both new tests after build23623 finishes, then run the mixed graph
and ordinary full suites. Build23623 remains the sole full build, currently past65%.
No registry89 integrated runtime result yet. Full original acceptance remains open.

PatternIdentity strict2486 passed; collected. Standalone graph test build3109 passed,
linked against the newly built89/26-event library while unrelated full-build tests
continued compiling. Execution: 5 cases,4 passed/1 failed;1473/1479 assertions passed.
All six failures are the ConditionalExpressionGraph fixture's assumption that forced
evaluation always sets the parent cache. Scenarios with PatternVar create a local frame
(EvalContext::createLocal), which makes cacheResults false. Preserve the native behavior;
fix the fixture's expectation after build23623 ends. Other graph scenarios and identity
tests passed, including source/image release and constructor counters.

Audit found a missing native invariant: ConstantPattern::evalImpl dereferences the saved
expression constant. Added unregistered PatternValidationTests, compiled69228 and ran
against current library: correctly reproduces four failing expectations (both capture
and restore currently accept a missing/invalid constant). Next fix must reject these
states without evaluation, adapt valid component fixtures to contain cached constants,
and add malformed registered-graph coverage. Full build23623 still running at94%; no
registered inputs modified while it is active. Original goal active, no blocker.

Build23623 finished successfully. Added rejection of missing/invalid constant values
to PatternSnapshot capture/restore (no evaluation), updated valid native fixtures to
carry their actual cache invariant, and registered the three new tests. Corrected the
conditional fixture's cache expectation using the verified native temporary-frame rule.
Incremental full build93664 and strict38327 both passed, handles collected.

FullSLCU96733:346 cases,345 passed/1 failed;128193/128197 assertions passed. The four
remaining failures are the new malformed-constant graph fixture: it clears IntegerLiteral
caches but the actual ConstantPattern points at a cached ConversionExpression. Native
probe21221 confirmed Conversion with cache, collected. Change the corruption to the
conversion cache and assert that a record was actually changed; do not weaken rejection.
All older graph validators and component cases passed this run.

Targeted integration ASan compile20453 remains active, instruments12 implementations
(PatternSnapshot/Codec/Records, PatternVarCodec/Graph, LinkedListGraph,
ConditionalExpressionSnapshot/Codec/Records, ExpressionGraph, SemanticRestore,
RestoredSymbolTable) plus8 test files. Uses89/26-event library; other units uninstrumented.
Await terminal before editing its inputs, then correct the fixture and repeat validation.
No CTest pass claimed yet for89. Original full goal active with all broader gates pending.

Corrected malformed graph fixture to clear the actual ConversionExpression cache and
require exactly one changed record. Incremental build53312 passed. FullSLCU14236 passed
346 cases /128189 assertions; CTest72296 passed21/21,12.42s. All handles collected.
First ASan build20453 finished; old-fixture run had only the known four test failures
(9 cases,1962/1966 assertions), no sanitizer diagnostic. Rebuild5834 with corrected
fixture is active; await and execute before claiming sanitizer pass for this iteration.

Prepared unregistered AggregatePatternGraphTests.cpp for ordinary tagged-union and packed
structure patterns, nested pattern variables, field-target corruption, source/image
release, post-restore evaluation and full AST equality. Producer uses a local evaluation
input for the union; this does not create any saved AST objects. Native probe1885 confirmed
both source forms produce ConditionalOp, collected. Standalone test compile94548 active;
inspect before registration. No registered inputs changed during sanitizer compilation.
Original goal active; public API/CLI, provider/multi-unit merging, remaining native kinds,
whole-compiler sanitizers and performance acceptance remain outstanding.

## Registry89 conditional and aggregate pattern verification complete

Corrected integration ASan5834 passed9 cases /1958 assertions, instrumenting the12
implementations listed above and8 test files; remaining linked code uninstrumented,
detect_leaks=0, UBSan halt-on-error. Aggregate standalone94548 passed1/69, then registered
in CMake. Incremental build17851 and strict12392 passed; collected. FullSLCU86246 passed
347 cases /128258 assertions. CTest44521 passed21/21,11.30s. Aggregate sanitizer86811 built
successfully and execution result is being collected (PatternSnapshot/Codec/Records,
PatternVarCodec, SemanticRestore, RestoredSymbolTable and aggregate test instrumented).
No full-compiler sanitizer claim. Previous conditional-only346 baseline is superseded.

Started next native component: unregistered TaggedUnionExpressionSnapshot.h/.cpp and
TaggedUnionExpressionSnapshotTests.cpp. Snapshot retains common expression state, typed
FieldSymbol identity and nullable member value; ready native constructor performs no
binding. Member ownership/kind checks avoid canonical type or DeclaredType queries before
fixups. Strict27581 passed implementation, collected. Native test covers ordinary tagged
value/void syntax, cached/uncached state, identity, evaluation, malformed member/kind and
frozen target. Targeted sanitizer compile8213 active; inspect its result. These files are
not yet in CMake or wire registry; format remains89 kinds. Next implement tagged-union
record/codec, mixed graph ordering/receiver integration, ordinary builder counter and
source-free full graph tests. Preserve89 green baseline while preparing new components.
Full original SLCU goal remains active with no external blocker.

Aggregate sanitizer86811 execution passed1 case /69 assertions; collected. Tagged native
test build8213 initially failed on missing CompilationUnitSymbols.h; fixed include.
A subsequent command had a misspelled Catch2 archive path (no compiler work); corrected.
Build46315 passed and native ASan/UBSan execution passed1/86. Then added unregistered
TaggedUnionExpressionCodec.h/.cpp, reusing ExpressionCodec, RecordIO and typed symbol/
expression callbacks. Wire layout: u64 common length, CommonExpression, required Field
reference and nullable value-expression reference (104 bytes with empty attributes).
Shape validation, trusted builtin validation, attribute budget, exact framing and
missing/wrong-category targets are separate checks. No type getters or expression
evaluation are used during decoding/restoration.

Added independent-byte TaggedUnionExpressionRecordTests.cpp covering both value presence
states, all truncated prefixes, reserved bytes, wrong kind/domain/null member, unknown
builtin, extra bytes and attribute budget. Strict66386 passed codec, collected. Combined
ASan build27323 passed, execution2 cases /550 assertions; instrumented TaggedUnion
Snapshot/Codec and both new tests, remaining library uninstrumented, leaks disabled and
UBSan halt-on-error. Strict test-only check87999 passed, collected
(tagged-union-tests-strict.log). git diff --check passed. No current compiler/test remains active.
All tagged files remain UNREGISTERED in CMake/schema; no registry90 claim. Full registered
baseline remains89 kinds,26 events,347/128258 + CTest21/21,11.30s.

Next: native/wire bridge test with receiving identities and producer release; register
TaggedUnionExpression kind90, generated classification/PrimitiveRecords, capture/restore
dispatch and optional child edge in ExpressionGraph, actual fromSyntax counter, and
ordinary tagged value/void full-graph scenarios. Validate member/type/value-presence
relationships after symbol/DeclaredType fixups without triggering lazy getters. The
current snapshot only validates typed Field identity/ownership; aggregate/canonical type
consistency still requires that later validation. Do not equate this component work with
public SLCU acceptance. Original goal active, no external blocker.

## Registry90 tagged-union expression integration

Previous goal turn made implementation/test progress; this turn continues the same full
objective. Added TaggedUnionExpression kind90 with common expression + required Field
and nullable value refs. Generated schema/classification refreshed. Registered snapshot/
codec/native and record tests, PrimitiveRecords validator, capture and receiving dispatch,
and nullable child dependency in mixed ExpressionGraph. RestoredSymbolTable uses generated
expression classification and existing exact-kind binding. ContainerTests now expects90.

Added validateTaggedUnionExpression on capture and after receiving type/DeclaredType/local
scope fixups, before CompilationRegistration publication. Reads TypeSnapshot canonical
cache and DeclaredTypeSnapshot only: canonical type must be tagged packed/unpacked union,
field parent must be that union, absent value requires cached canonical void field type.
Does not call lazy getters/binders. Present erroneous child remains representable (ordinary
builder may wrap a TaggedUnionExpression with an invalid child inside InvalidExpression).
Strict61830 passed all six changed integration units; collected.

Added real TaggedUnionFromSyntax counter in existing hook-enabled MiscExpressions.cpp;
counter enum now27 and process helper names/optional positive fixture handling updated.
New registered TaggedUnionExpressionGraphTests covers packed/unpacked, void/value,
cached/uncached, malformed field, malformed result type, missing non-void value and void
self-cycle. It destroys producer/source/image before reuse, compares eval/full AST, and
checks positive ordinary builder vs zero export/import/reuse counters. Strict81616 passed
test/native hook, collected. Schema generator28/28 and git diff --check pass.

No registry90 runtime result yet. Start one full build next and await terminal without
editing inputs; run tagged graph/fullSLCU/CTest and targeted sanitizers after it completes.
The native/wire bridge is now exercised by the full graph test but remains runtime
unverified. Latest complete baseline remains89/26 events,347/128258 +21/21,11.30s.
Public API/CLI, provider/multiunit, remaining reachable kinds, whole-compiler sanitizers,
performance and full specification audit remain required. Goal active, no blocker.

Started full TTY build18253, tagged-union-integration-build.log; currently still running
past78%, library already completed. Do not edit registered inputs until terminal. Built
standalone three tagged tests90275 against the new90/27-event library; execution passed
3 cases /1390 assertions, including all packed/unpacked/value/void/cache/corruption graph
scenarios and constructor controls. Collected90275. No full90 SLCU/CTest result yet.

Started targeted ASan integration build (new handle), tagged-union-integration-asan-build.log:
instrumenting TaggedUnionSnapshot/Codec, ExpressionGraph, SemanticCapture/Restore,
SemanticGraphRestore, RestoredSymbolTable, PrimitiveRecords, native MiscExpressions.cpp,
and three tagged test files. Other linked code is not instrumented. Await and run with
detect_leaks=0 / UBSan halt-on-error; retain accurate scoped sanitizer claims.

Read-only next-work audit: CompilationOptions has21 flags plus resource limits,
minTypMax/language/defaultTimeScale, borrowed topModules string views, ordered
paramOverrides/defaultLiblist. Its metadata/compatibility path is still missing; preserve
all fields and own sorted top strings, but do not silently overwrite receiving link
options. Concat/replication/select expressions are another reachable-AST gap suitable
for grouped implementation. No option or next-expression component edits made yet.

Registry90 full build18253 completed successfully; collected. Targeted integration
ASan48489 completed and passed3 cases /1390 assertions, instrumenting the9 implementations
and3 tests listed above; other linked code uninstrumented, leaks disabled, UBSan halt.
FullSLCU now running (tagged-union-full-tests.log), then run CTest. No full90 result yet.

Prepared UNREGISTERED ConcatenationSnapshot.h/.cpp, grouping native concatenation and
replication ready constructors. Saves ordered operands (including duplicates/empty queue)
and replication count; restore checks receiving mutable operand identities and copies
concat spans into Compilation. Reuses common ExpressionSnapshot; no binding/evaluation
during capture/restore. Strict48553 passed implementation. New unregistered
ConcatenationSnapshotTests.cpp covers packed numeric concat, replication, cached/uncached,
shared operands, copied span lifetime, budgets/malformed states and empty queue. Targeted
ASan92229 built and passed2 cases /62 assertions; only new snapshot/test instrumented,
other library code uninstrumented, leaks off/UBSan halt. Test strict check currently
running (concatenation-tests-strict.log). No concat/replication wire integration yet.

Read-only select-expression audit: ElementSelect has private warnedAboutIndex and
RangeSelect private warnedAboutRange, both must be retained alongside child refs and
RangeSelectionKind. Needs narrow snapshot friends before implementing those adapters;
do not omit warning state or use fromSyntax/fromConstant on import. No select edits yet.

## Registry90 full verification result

FullSLCU70074 passed350 cases /129649 assertions. CTest30855 passed21/21,12.32s;
both handles collected. The90/27-event baseline supersedes89. Tagged integration ASan
remains3/1390 (nine implementations, three tests instrumented), no full-compiler sanitizer
claim. Concatenation test strict43806 passed; collected. Updated docs/slcu-format.md for
records77–90, typed expression/pattern ordering, constant-pattern invariant and tagged
post-fixup checks. git diff --check passed. No current compiler/test process active.

Next implementation: add concatenation/replication wire codecs and shared graph paths,
plus select snapshots preserving warning bits; group related schema/instrumentation
changes before the next broad rebuild. Concatenation native files/tests are still
unregistered, tested2/62 under targeted ASan. Continue unit options/checkpoint metadata,
remaining reachable native state, providers/multiunit, public API/CLI, independent-process
acceptance expansion, whole-compiler sanitizers and performance. None of those broad
requirements is implied complete by the90-kind baseline. Original goal remains active.

## Concatenation, replication and select component integration

Previous turn made implementation/test progress. Added ConcatenationRecords/Codec using
shared ExpressionCodec/RecordIO; concat count+ordered refs preserves duplicates/empty,
replication has required count/concat refs. Strict85529 passed. Native/wire bridge test
destroys producer, resolves fresh receiving children/type/cache, releases image/payload
then evaluates. Initial sanitizer compile77853 found allocConstant rvalue requirement in
test; changed to move the owned cached value. Build3757 passed, execution4 cases /998
assertions under ASan/UBSan (three concat implementations/three tests instrumented,
remaining code uninstrumented; leaks off/UBSan halt). Includes independent bytes,
truncations, reserved/type/domain/count/budget validation and native snapshot tests.

Added narrow SelectExpressionSnapshotAccess friends to ElementSelect/RangeSelect;
native snapshot saves value/selector/bounds, selection kind and both private warning
flags. Ready constructors and raw flag assignment only. Strict73562 passed. Native
ASan84462 passed1 case /256 assertions across all three range modes/element, warning
and cache states, invalid references/state and frozen target. Snapshot/test instrumented
only; library uninstrumented. All these handles collected.

Schema now94: ConcatenationExpression91, ReplicationExpression92,
ElementSelectExpression93, RangeSelectExpression94, plus RangeSelectionKind codes
1Simple/2IndexedUp/3IndexedDown. Generated headers refreshed. Added select records/codec,
strict87248 passed. Element payload112 bytes with empty attributes; range128, common
length/prefix, warned flag, reserved-or-selection word, required child refs. Added all
four capture/restore/graph dependency paths, PrimitiveRecords includes, six sources and
existing component tests in CMake; Container expects94. Strict91839 result being collected.
No full build/runtime94 yet;90/27-event350/129649 +21/21 remains full baseline.

New independent-byte SelectExpressionRecordTests.cpp is not yet CMake-registered.
Targeted sanitizer compile active (select-record-asan-build.log). Still required before
full rebuild: register it, native builder counters (including empty/fromConstant paths),
full source-free concat/select graph tests and positive controls, codec/graph sanitizers.
Do not treat schema registration or component checks as full original acceptance.

Strict91839 passed all four integration units, collected. Select record sanitizer49146
built and passed1 case /2144 assertions; source/test instrumented, other library code
uninstrumented, leaks off/UBSan halt. Registered select record test. Added seven real
builder events (concat, empty concat, replication, element fromSyntax/fromConstant,
range fromSyntax/fromConstant), enum now34. Hook-enabled SelectExpressions.cpp and
updated process helper names/optional positive fixture handling.

Added registered ConcatSelectGraphTests.cpp: ten ordinary sources (numeric/string/empty
queue concat, replication, element, three range modes, out-of-bounds element/range),
cached/uncached, wrong-category/cyclic children, producer/source/image release, eval,
full AST and formatted diagnostics equality, zero export/import/reuse builder counters.
Separate positive controls call both fromConstant factories. Strict30883 passed new
graph tests and both native hook units; collected. All28 schema tests and diff checks pass.

Native source probe23127 compilation failed because extracting the C++ input array
stopped at a semicolon inside an SV string. Corrected temporary probe extraction to
the actual array terminator; retry currently compiling (concat-select-probe-build.log).
No production code failure observed. Verify all ten sources before launching full build.
No compiler build currently active except this probe. Still need full94 build/SLCU/CTest,
select codec/full graph sanitizer, and completeness audit for these four records. Original
goal active; broad public API/provider/options/CLI/sanitizer/performance gates unchanged.

Probe13225 passed: all ten source initializers evaluate successfully. Numeric concat,
replication and string concat roots are Conversion wrappers (test intentionally checks
captured record kind rather than assuming root kind); empty queue is Concatenation,
remaining roots ElementSelect/RangeSelect. Values58,14906,empty queue,"abcd",1,11,11,11,
X,XXXX respectively. Collected. Started ONE full TTY build with new handle,
concat-select-integration-build.log. Await without editing registered inputs/restarting.
Run focused ConcatSelectGraph tests once library/test binaries are ready, then full
SLCU/CTest and targeted integration ASan/UBSan. Full94 runtime still unverified.

### Continuation: registry 94 integrated smoke checks and member-access work

Full TTY build56433 remains active (concat-select-integration-build.log); native
library and process helper have linked, remaining unit/tool targets are compiling.
Standalone focused compile1266 and run1282 against the new34-event library passed:
2 cases /2344 assertions, concat-select-focused-test.log. This exercises the ten
source-free concat/select scenarios, malformed children and positive native factory
controls. Full94 SLCU/CTest and targeted integration sanitizers remain pending.

Read-only audit of SelectExpressions.cpp identified MemberAccess's actual member
categories: values, constraint blocks and coverage members. Added UNREGISTERED
MemberAccessExpressionSnapshot/Codec headers and implementations, plus native and
independent-wire tests. Snapshot keeps resolved type/value/member without lookup;
field ownership validation uses raw cached canonical type and runs after scope fixups.
Wire common prefix +required value/member refs (104 bytes with empty attributes).
Strict19220 passed both implementations. Targeted component sanitizer39038 compiling;
no runtime result yet. These files are not in schema/CMake/semantic graph yet; do not
claim integrated member access support. Next: finish94 validation, then register/test
member graph plus native entry counters. Original public API/provider/CLI/merge/options,
complete reachable graph, full sanitizers/performance acceptance remains outstanding.

Member component sanitizer39038 completed successfully:2 cases /368 assertions,
member-access-asan-test.log; snapshot/codec implementations and their two tests
instrumented, other linked library objects not instrumented; leaks off/UBSan halt.
Added UNREGISTERED MemberAccessExpressionGraphTests draft (packed struct/union,
class property, parenthesized member selector, cached/uncached, malformed member,
cyclic/wrong-category value refs, producer/image destruction, AST/diagnostic equality).
It references future record95 and two future construction events; cannot compile
until integration. Do not register/change generated headers while build56433 or
integration sanitizer20455 compiles current94 inputs. Sanitizer20455 instruments
14 implementations plus ConcatSelectGraphTests; result pending. Documented91–94
wire layouts in docs/slcu-format.md.

Targeted concat/select integration sanitizer20455 build passed; run40151 passed
2 cases /2344 assertions (concat-select-integration-asan-test.log). Instrumented
Concat Snapshot/Records/Codec, Select Snapshot/Records/Codec, ExpressionGraph,
SemanticCapture, SemanticRestore, SemanticGraphRestore, RestoredSymbolTable,
PrimitiveRecords, native OperatorExpressions and SelectExpressions; other linked
objects remain uninstrumented. ASAN detect_leaks=0, UBSAN halt_on_error=1. Collected.
All28 schema-generator tests and git diff --check pass. Full build56433 still active;
do not start a second build. Member graph draft now four scenarios including a
parenthesized access to positively exercise MemberAccess::fromSyntax as well as
fromSelector; still not integrated or compiled.

Registry94/34-event full build56433 passed. Full SLCU40263 passed358 cases /
135395 assertions (concat-select-full-tests.log). CTest52194 passed21/21 in13.45s
(concat-select-ctest.log). All handles collected. Latest complete baseline is now94.
Member native tests expanded to class properties and cached failed evaluation;
component sanitizer rebuild66540 and rerun passed2 cases /409 assertions. No
compiler/test process active. Proceeding with member record95 integration and
36-event counters, followed by strict checks and a new build. Public API/CLI,
providers/multiunit merging, remaining native kinds/state and final acceptance
are not complete; goal remains active.

Member access registered as95 (CommonExpression, required value and member refs).
Added capture/restore, typed expression dependency edge, generated validator include,
post-local-scope field ownership validation before root publication, CMake sources and
three tests. Two native hooks at actual MemberAccess::fromSyntax/fromSelector entries;
construction enum now36 events, process helper names/optional positive fixture handling
updated. Member graph provides positive controls for both entries and requires zero
calls during export/import/reuse. Container schema count95. Strict63291 passed all
8 affected integration/native/test translation units; all28 schema tests and diff
checks pass. No95 full runtime result yet. Started ONE full TTY build with log
member-access-integration-build.log. Await completion without modifying registered
compiler inputs. Then run focused member graph, fullSLCU/CTest and targeted graph
ASan/UBSan; fix all failures. Latest fully green baseline remains94:358/135395,
CTest21/21, targeted concat/selectASan2/2344. Goal is active and incomplete.

### Compatibility manifest preparation during registry95 build

Build69843 remains active (member-access-integration-build.log), library has linked.
Started standalone focused member graph compilation against95/36-event library.
Created scripts/slcu_manifest_gen.py and test_manifest_gen.py (not CMake-registered
while the build runs). Canonical JSON hashes sorted relative input names and exact
contents from include/source/scripts/external/cmake +root build rules, with explicit
features and named actual dependency trees. Git revision/dirty provenance is separate
from the fingerprint. No absolute input/build paths, timestamps or object layouts in
the manifest. Changed-only atomic outputs retain timestamps on identical generation;
input-root escapes/directory symlinks and self-hashing output locations are rejected.
10 independent Python tests pass: exact canonical encoding, relocation/mtime stability,
modified/new/removed inputs, build features, real dependency content, provenance
separation and malformed configuration. Actual repository probe generation passed
with fmt/regex include trees under build/slcu/manifest-probe. NOT yet CMake-integrated
or used by public emit/import; dependency/build-feature policy and rebuild-trigger
integration tests remain required. Full goal and remaining gates unchanged.

Member focused compile87899 and run passed1 case /864 assertions against95/36
(member-access-focused-test.log). Component+graph sanitizer99582 build completed;
runtime result pending. Full build69843 remains active, last observed91%.

Added unregistered cmake/SlcuCompatibility.cmake helper: always checks input content
before its consuming target, uses changed-only generated header to avoid unnecessary
recompilation. test_manifest_build.py exercises actual build and executable digest,
unchanged rebuild, content change with preserved mtime, new/deleted source and external
dependency changes. Unix Makefiles test passed; Ninja test skipped because Ninja is
not installed (2 discovered,1 passed,1 skipped). This is a standalone fixture; slang's
actual target/dependency feature policy/public fingerprint access still needs wiring.
Do not treat the helper fixture as completed compiler compatibility acceptance.

Member integration sanitizer99582 run passed3 cases /1273 assertions
(member-access-integration-asan-test.log), covering snapshot, independent wire and
source-free whole graph tests. Instrumented9 implementations: MemberSnapshot/Codec,
ExpressionGraph, SemanticCapture/Restore, SemanticGraphRestore, RestoredSymbolTable,
PrimitiveRecords, nativeSelectExpressions. Other linked code uninstrumented;
ASAN detect_leaks=0, UBSAN halt_on_error=1. Documented record95 in slcu-format.md.
Remaining current iteration: full95 build/SLCU/CTest; then actual manifest target
integration (including real selected dependency inputs and feature policy), compiled
fingerprint access and rebuild verification. Broader goal is still incomplete.

### Registry95 validation complete; compatibility manifest integration next

Full build69843 passed. Full SLCU86223 passed361 cases /136669 assertions
(member-access-full-tests.log). CTest50269 passed21/21 in14.33s
(member-access-ctest.log). All current build/test handles collected; no compiler
process remains active. Latest fully green native graph baseline is95/36 events.
Member integration ASan/UBSan3/1273 passed as described above; this is targeted,
not full-library sanitizer acceptance. Manifest unit tests reran10/10 and diff
checks pass. No tests were removed/disabled to obtain these results.

Next concrete work: integrate cmake/SlcuCompatibility.cmake into slang_slang with
actual selected dependency source/header trees (fmt, boost regex/system boost,
tomlplusplus) and explicitly classified semantic build features. Current script
supports named dependency directories so absolute package locations do not enter
the manifest. Preserve Debug/Release independence from object layout; audit flags
that actually change behavior. Provide compiled fingerprint/provenance access for
future public CompiledUnit API, register both Python manifest tests in CTest,
verify real build dependency updates. Current helper is only proven in its tiny
Makefiles fixture; Ninja skipped (not installed). Do not claim actual library
manifest or import compatibility enforcement until wired and tested. Existing
manifest-probe output is an unregistered probe, not the library's fingerprint.

Broader remaining mandatory work includes public export/read/import/inspect and
controlled checkpoint policy, CompilationOptions/state coverage, unit ownership /
provider partition and external contracts, nonempty/multiunit import and mixed CLI,
SourceLoader/dependencies/clone paths, remaining reachable native AST kinds,
full sanitizer/regression/corruption matrix and performance measurements. Keep the
original goal active; successful95 tests do not establish full SLCU completion.

### Compatibility manifest attached to the library build

Added public CompilerCompatibility.h plus implementation: embedded fingerprint and
separate Git provenance access, with static storage and no runtime file reads.
Generator now emits separate provenance header. Attached always-check manifest target
to slang_slang; selected actual fmt/Boost/toml++ header trees have stable dependency
labels. Current features include C++20, compiler ID/version, system/processor,
endianness/word size, fuzz mode and normalized global custom flags digest. Standard
build type / object layout / allocation/thread selection are omitted; nonstandard
configuration-specific flags and broader cross-build policy still require audit.
Registered both Python manifest tests in CTest.10 generator tests passed; Makefiles
fixture passed, Ninja skipped unavailable (20255 collected). Started one full build
48613 (compatibility-integration-build.log); include-usage change caused broad rebuild.
Do not interrupt/restart it or edit registered inputs. Need actual embedded digest
probe, stable incremental rebuild, full CTest and validation of manifest changes.
No public compiled-unit API compatibility enforcement yet; goal remains incomplete.

Current actual manifest has811 inputs, including108 selected dependency files;
features reported Clang22.1.2/Linux/x86_64/little-endian/8-byte word, C++20, fuzzOFF,
empty global flags digest. Generated provenance correctly reports current revision
8970e0b1e3a9a142817e62079ea3c3b22ac3def0 and dirty=true. CompilerCompatibility.cpp
strict -Wall/-Wextra/-Werror/-fno-exceptions/-fno-rtti check passed. Prepared temporary
/tmp/slcu-compatibility-probe.cpp for runtime digest/provenance check once library links.
Full TTY48613 still active, last observed27%; no other current compile processes.

Important compatibility audit follow-up before public read/import relies on it:
current CMake custom-flags digest covers only CMAKE_CXX_FLAGS, not user modifications
to CMAKE_CXX_FLAGS_<CONFIG>. Standard Debug/Release layout/debug/optimization settings
should remain compatible, but semantic overrides (e.g. configuration-specific macros
or fast-math) must not silently share a fingerprint. Implement configuration-aware
semantic flag classification and account for multi-config generated output lifetimes;
never shadow newer per-config headers with the current root generated headers.
Also review selected dependency include expressions/multiple search prefixes and
prebuilt system dependency provenance. The existing default-build manifest path
is working, but full cross-configuration compatibility acceptance is not established.
Next collect48613, probe embedded digest, stable incremental rebuild and23-target
CTest; then finish this policy audit and the remaining public/unit/provider work.

### Configuration-aware compatibility options

Initial manifest full build48613 passed. Public digest/provenance probe compiled
and matched the generated canonical manifest and provenance exactly. CTest72186
passed23/23 in15.59s. All handles collected before further edits.

Added scripts/slcu_manifest_flags.py and7 tests. CMake tokenizes options with native
platform rules; standard optimization/debug/assertion/layout/runtime-check flags
are omitted, while unknown switches, -Ofast/fast-math, user macros, ordering and
duplicates are retained. Source/build normalization is limited to include/search
paths, respects directory boundaries and Windows separators, and leaves macro
values unchanged. Separate path operands that resemble flags stay intact.

Generator accepts a validated compiler-options document and hashes normalized argv
into the reserved compiler-options feature. CMake writes global +selected-config
options and emits outputs under source/slcu/<CONFIG>; that include directory has
priority over old root headers, preventing stale-header shadowing and config output
collisions. Removed the earlier global-flags-only hash. Registered flag tests in
CTest (expected24 targets).11 manifest unit tests +7 flag tests pass. Actual Makefiles
fixture now also verifies standard Debug/Release equality, a Release-only macro
changes the digest, Debug's header is retained, and an unnamed configuration builds.
61765 passed (2 discovered,1 passed,1 Ninja skip because unavailable). Diff check passes.

Started ONE full TTY build with log compatibility-config-build.log. Await completion
without editing registered inputs/restarting. Need runtime probe against NEW
source/slcu/Debug manifest, stable repeat build with no compilation, CTest24-target
suite. Actual multi-config generator remains untested (Ninja unavailable); selected
system dependency provenance / custom injected dependencies still require audit
before claiming broad compatibility acceptance. Public compiled-unit import/export,
providers/multiunit/mixed CLI and all other original gates remain outstanding.
