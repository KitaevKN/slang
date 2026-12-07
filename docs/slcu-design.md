# SLCU implementation audit

## Owning syntax/token/trivia component graph

SyntaxGraph owns source snapshots, normalized locations, strings, integer values
and typed syntax/token/trivia payloads with one-based IDs. Capture uses an iterative
work queue and producer-only maps. Syntax pointer identity and shared token info
are retained; token keys include missing/numeric flags because native Token equality
does not include them. Trivia value occurrences receive IDs, with their syntax and
skipped-token edges targeting the common object maps. Temporary native locations
are normalized through the existing source graph closure before returning.

Validation checks typed references, concrete syntax child kinds, reciprocal parent
links, enum-flag propagation, source locations and file text extents, native count
limits and accounted storage/value expansion. An iterative dependency pass covers
all records, rejects cycles across syntax/token/trivia, enforces depth and produces
the restoration order. Sources retain their existing separate component limits.
Macro offsets follow the source graph's virtual-location rules; exact implicit
trivia/expanded spelling provenance needs further whole-image validation.

Restoration validates before publishing source buffers, then installs source data
and builds native values in one receiving allocator using existing hooks. Child
dependencies precede their users; saved parent links are installed after all nodes
exist. The returned graph owns that allocator, while the caller owns SourceManager
and canonical SourceLibrary objects. Tests destroy producer trees/managers and then
the normalized graph before using restored nodes, including macros and recovery.

Binary graph assembly/ID normalization, parser/preprocessor metadata codecs and
the private ready-tree constructor now exist. Enclosing tree/unit records, saved
diagnostics/options, direct semantic RegisteredUnit restoration and CLI remain
to be integrated; there is not yet a full compiled-unit importer. No Compilation::addSyntaxTree or ParserMetadata::fromSyntax
shortcut is used on the restoration path.

## Generated native syntax reconstruction

`slcu_syntax_gen.py` reuses `syntax_gen.loadalltypes` and walks each declaration's
complete inheritance chain. It checks the resulting field order against native
constructor arguments and emits capture/restore cases for all 532 concrete
SyntaxKinds. Unknown is explicitly rejected. The generated code is compiled into
the library through SyntaxSnapshot.cpp; it does not call the parser or semantic
builders.

Capture keeps declared field boundaries, optional absence, token lists, syntax
lists and interleaved separators. Common state includes kind, parent reference
and containsEnum. Restore validates all field counts/categories and node types
before allocating lists or invoking the existing native constructors, which set
child parents. It preserves containsEnum through the existing marking API.

The snapshot holds borrowed graph edges. It does not own source/token data or
serialize pointers. A complete graph writer/reader must still assign IDs, resolve
token/trivia/syntax cycles, enforce budgets and source extents, validate common
parent/enum state, install the root's parent and attach parser/preprocessor
metadata. Tests currently keep source token storage alive while independently
reconstructing all syntax nodes; these are native syntax tests, not byte-image
or fresh-process AST acceptance.

## Token value and graph boundaries

`TokenValueCodec` translates native owning snapshots to registered payloads using
caller-owned typed string/integer interners. The reverse path resolves these
values, enforces a cumulative text-copy budget, maps explicit enum/flag codes,
and produces an owning snapshot for native restoration. It does not lex literal
spellings. Native snapshot validation is shared with the restore hook; wire field
validation is shared with the byte reader, so both paths reject the same inactive
payload fields and invalid codes.

Locations, trivia order, syntax pointers and skipped-token identities are graph
edges. Value conversion preserves their record references but does not claim to
resolve them. Raw trivia copies text; directive and skipped-syntax locations stay
derived from their resolved nodes. The pending graph reader must resolve every
typed reference, enforce global budgets and source extents, preserve shared
identities and establish node parents before publishing a SyntaxTree. The pending
integer resolver must bound width/allocation before calling the integer codec.

## Status

Work in progress against `8970e0b1e3a9a142817e62079ea3c3b22ac3def0`.
This document is an initial integration inventory, not a claim of exhaustive
kind coverage or a completed RegisteredUnit implementation.

## Checkpoint and integration decisions

RegisteredUnit must be obtained by a controlled preparation operation that owns
the transition through `Compilation::addSyntaxTree`. Merely checking
`isFinalized()` is insufficient: local lazy evaluation can already have occurred.
The future exporter must reject arbitrary externally mutated compilations.

The current `addSyntaxTree` creates a CompilationUnitSymbol, associates its
source library, imports per-node nettype/timescale/drive metadata, records global
instantiations, adds early declarations, and retains the tree. Restoration must
separate registration from `unit->addMembers`; calling the latter repeats work.

`DefParamResolver.cpp::cloneInto` currently calls `addSyntaxTree` for each tree.
Imported units need checkpoint restoration in these temporary compilations,
sharing immutable syntax identities but not mutable semantic objects. Otherwise
hierarchy override keys and saved-object instrumentation would be incorrect.

## Initial field inventory

| Owner and fields | Category | Required restoration |
|---|---|---|
| Compilation: compilationUnits, syntaxTrees | Owning roots | Retain trees and arena-backed unit objects |
| Compilation: syntaxMetadata, globalInstantiations, libraryNameMap | Registration indexes | Restore logical entries without addMembers |
| Scope: compilation, thisSym | Context references | Destination compilation and owning ObjectID |
| Scope: firstMember, lastMember, nameMap | Ordering / index | Preserve SymbolIndex gaps and logical map entries |
| Scope: importData | Lazy import state | Preserve entries and resolution state |
| Scope: needsElaboration, needsPrepass, isUncacheable, hasModportExports | State | Restore exactly; never force members() |
| CompilationUnitSymbol: timeScale, usesTimeScale, anyMembers, unitsRange, precisionRange | Values / locations | Preserve optionality and remap locations |
| PackageSymbol: exportData.decls, explicitExportSyms, wildcardExportPackages, resolved | Deferred or materialized state | Preserve ordered declarations and existing results together |
| DefinitionSymbol: parameters, portList, externHeader, modports, bindDirectives, syntaxTree, sourceLibrary | Edges / values | Restore constructor must not rescan module syntax |
| DefinitionSymbol: instanceCount | Checkpoint invariant | Must be zero |
| ParameterDecl: hasSyntax, isTypeParam and active unions | Discriminated state | Four explicit variants, no inactive union reads |
| ParserMetadata: nodeMeta, decls, refs, enumTypes, eofToken, hasDefparams, hasBindDirectives | Syntax/token references and values | Import metadata directly |
| SyntaxTree: rootNode, library, sourceMan, alloc, diagnosticsBuffer, options_, metadata, preprocessorMetadata | Ownership and context | Controlled factory based on private metadata constructor |
| SourceManager::FileData: name, mem, directory, fullPath | Snapshot storage | Separate original byte length from sentinel |
| SourceManager::FileData: lineOffsets | Derived cache | Recompute only from preserved bytes |
| SourceManager::FileInfo: data, library, includedFrom, sortKey, bufferKind, lineDirectives | Occurrence state | Preserve occurrences independently of cached paths |
| SourceManager::ExpansionInfo: originalLoc, expansionRange, isMacroArg, macroName | Provenance | Remap locations and own name storage |
| SVInt: width, signedness, four-state bits | Value | Explicit two-plane encoding, no native-memory dump |

This inventory is deliberately incomplete: reachable symbol/type/expression
kinds, preprocessing data, token extras, diagnostics and option consumers still
need full field-by-field classification before semantic codecs can be claimed.

## Format decisions

Use the supplied version 1 layout, explicit little-endian fields and zero
padding. Decode numeric values without parsing their spelling. Validate width,
word count, tags, unused high bits and input bounds before constructing SVInt.
Use existing SVInt digit construction for four-state restoration; wire codes
0/1/2/3 are translated explicitly to logic_t rather than assuming native codes.

No CLI emit/import action is exposed until a real semantic checkpoint can be
restored. A source archive or SyntaxTree-only round trip cannot satisfy that API.

## Option policy to implement

Preprocessing/parsing options belong to each saved unit. Early semantic options
require compatibility checks; late top/parameter selection remains a link-time
operation. Diagnostic policy must operate on saved structured diagnostics.
Output paths, colors and quiet mode do not change semantic compatibility.
This policy still needs an exhaustive table of actual option consumers.

## Additional verified integration details

* `Scope::getFirstMember()` and `getLastMember()` already explicitly avoid
  elaboration. Reuse these instead of adding duplicate traversal APIs. Access
  to private import/name-map/flag state still requires an owner-local adapter.
* `Scope::addDeferredMembers` increments the inserted placeholder's index by
  `countMembers(syntax)`; restore must retain that index without calling this
  routine or `linkMember`'s normal renumbering path.
* The current driver dependency options type is **DepFileOptions**, not the
  illustrative DependencyOptions name in the task. Reuse
  `Driver::writeDepFiles` and extend its input accounting.
* `slang_main.cpp` calls parseAllSources, writes depfiles, creates Compilation,
  then calls reportCompilation. Emit must branch before reportCompilation;
  depfile publication must be coordinated with successful artifact emission.
* SourceLoader discovery consumes ParserMetadata via visitDeclaredSymbols and
  visitReferencedSymbols. Restored input metadata must enter this accounting
  before library lookup, not just before createCompilation.
* PreprocessorMetadata owns ordered definedMacros, includeDirectives, macroRefs
  and sourceBufferIds. IncludeMetadata contains syntax, path, buffer and
  isSystem; MacroRefMetadata contains syntax and definition. References need
  remapping; sourceBufferIds includes source occurrences, not macro expansions.
* No file named `slang.sv` was found in the repository file inventory. No claim
  is made about checking a user-provided design of that name.

## Source-byte ownership decision

Verified in both platform implementations: OS::readFile always adds a separate
NUL sentinel. assignText instead reuses an existing final NUL. Preserve both
runtime conventions (changing them could alter lexer/diagnostic behavior).
FileData now records originalLength at creation, not by stripping bytes during
serialization. getSourceOriginalText returns exactly that prefix; getSourceText
continues returning runtime storage unchanged. assignBuffer explicitly accepts
sentinel-terminated runtime storage and records size minus one; malformed input
without a sentinel is rejected instead of handing an unsafe buffer to the lexer.
The future occurrence codec must preserve the difference between runtime storage
length and original length (0 or 1), independently of shared SourceBlob identity.

The assignBuffer sentinel requirement matches Lexer constructor assertions
(nonempty storage and sourceEnd[-1] == NUL). Rejecting invalid storage at the
SourceManager boundary does not change the supported lexer input contract.

## Source occurrence and expansion restore hooks

SourceSnapshotAccess is a narrow friend of SourceManager. FileSnapshot owns
bytes and directive strings; ExpansionSnapshot owns the macro name. Locations
passed to restoreExpansion must already have been remapped into the receiving
manager. References target existing buffers, so these hooks do not create
cycles. The graph reader must separately validate artifact IDs and resource
limits before invoking the hooks; the runtime snapshot structs are not wire
layouts. SourceManager owns imported file storage independently of its path
cache, and a node-based string pool keeps macro/diagnostic names alive.

Macro offsets cannot generally be checked against the length of the original
invocation: __FILE__ produces synthetic spelling longer than its source token.
File locations are bounded by runtime storage; macro extents and encoded offset
representability belong to the typed source/token graph validation phase.

## Source graph identity and restoration

SourceGraph collects only ordered root buffers and their include/macro closure.
Its IDs are one-based indices assigned after dependencies, independent of runtime
BufferID values. The walk is iterative and rejects active dependency cycles.
CapturedSourceGraph keeps the runtime-to-local map only for exporter fixups.
SourceReference separates an ID and offset; (0, 0) means absent, while
(UINT64_MAX, 0) means SourceLocation::NoLocation. These are logical values to be
encoded explicitly, not native object layouts.

The graph validator checks topology, resource budgets and positions before
restoration. Macro spelling bases are accumulated to reject offsets that would
wrap SourceLocation's representation without incorrectly bounding intrinsic
spelling by the invocation's file length. All FileSnapshots are prepared and
validated before publishing any buffers. Installation uses the SourceManager
mutex and the same narrow file/expansion hooks. RestoredSourceGraph supplies
bounded location remapping for later token/syntax/semantic fixups. SourceLibrary
objects are provided by the receiving Compilation and checked by name; the graph
owns copies of original library metadata for the surrounding import policy.

Binary source and syntax component codecs now share a validated record view. Graph
byte budgets are conservative bounds on graph content and validation tables;
capture operates on a trusted stable checkpoint, not untrusted wire bytes.

## Shared syntax image and metadata identities

RecordTableView owns the validated envelope and sorted record descriptors, borrowing
immutable image bytes until component decoding finishes. Its factory checks the
production registry and checksum once. Source and syntax readers share this view;
lookup is by (domain, ID), including sparse and maximum nonzero u64 IDs.

SyntaxGraphCodec interns graph strings into the source component's existing string
table and remaps locations through the same source closure. Decoding normalizes
all parent, child, token, trivia, value and location references into owning vectors.
The normalized graph is validated before native restoration. Enclosing tree/unit
metadata must persist the returned root IDs; this component deliberately does not
introduce a substitute compilation-unit root record.

Capture can register additional metadata nodes and tokens through the same identity
maps without making them roots. Exporter-only syntax/source maps and ordered extra
token IDs allow metadata fixups, including detached macro definitions and EOF.
These maps are not serialized pointers and cannot be dereferenced after producer
destruction. Parser/preprocessor metadata payloads and ready SyntaxTree construction are now
implemented as components; enclosing records and direct semantic AST checkpoint
restoration remain unfinished.

## Parser and preprocessor metadata restoration

ParserMetadataCodec and PreprocessorMetadataCodec capture owning metadata payloads
with graph-local typed IDs. Callbacks use the common graph identity allocator;
metadata-only nodes and EOF must be registered before lookup-only capture. No
metadata visitor runs during restoration. These payloads are currently logical
objects, not registered binary records; this remains an incomplete wire requirement.

Parser metadata preserves nodeMeta (including explicit wire TokenKind codes,
cellDefine and optional TimeScale), ordered decls/refs/enumTypes, EOF, hasDefparams
and hasBindDirectives. Validation checks each list against the concrete kinds its
native consumer accepts before typed casts. Enum values, time units/magnitudes,
missing references and item budgets are checked. TimeScale still uses its native
value structure in the logical payload and needs explicit fieldwise wire encoding.

Preprocessor metadata preserves ordered definedMacros, includeDirectives, macroRefs
and sourceBufferIds. Include paths own exact bytes and are copied into the receiving
syntax arena. Include buffers reference source occurrences, preserving identity
and libraries through the source resolver. Buffer ID zero is allowed for failed or
skipped includes; ordered sourceBufferIds must be nonzero file occurrences. Historical
macro definitions remain distinct from final active definitions. The validator
accepts only DefineDirective, IncludeDirective and MacroUsage/UndefDirective in the
corresponding positions, and bounds counts and path bytes before native allocation.

All resolver callbacks must be stable for the duration of validation/restoration;
source resolvers must return only restored file buffers, never macro expansions.
The whole-unit reader must call metadata validators against normalized graph
kinds before publishing source buffers, then provide stable native lookup tables.
Whole-unit combined limits, metadata binary records, diagnostics/options, root and
library association, and ready SyntaxTree arena ownership remain to be integrated.
The existing private SyntaxTree constructor calls markEnums; a ready-state path
must preserve validated enum flags rather than re-derive them during import.


MetadataRecords now supplies explicit binary codecs for both logical metadata
payloads. Nested schemas and fixed entry layouts are registered in the schema
source and digest; they do not yet define the enclosing tree/unit record. Runtime
TimeScale fields are encoded through explicit units and magnitudes. Include paths
use the shared StringID table. Integration tests pass the captured logical payloads
through these binary codecs before direct native metadata restoration.

## Ready SyntaxTree ownership

SyntaxTree now owns its arena through shared_ptr<BumpAllocator>. Ordinary parser
and rewriter constructors move their existing arena into one shared owner and
retain their previous metadata and markEnums behavior. The public allocator()
interface still returns the same mutable BumpAllocator reference. This introduces
one shared-owner allocation per ordinary tree; end-to-end performance effects
must be measured with the final benchmark suite.

SyntaxTreeSnapshotAccess is a narrow internal friend factory using a private
constructor that takes the restored arena, root, source library, SourceManager,
diagnostics, parser/preprocessor metadata and options. It installs saved state
without parsing, metadata visitors or markEnums. The factory rejects a null arena,
null root or root with a parent. The enclosing reader must already validate and
remap all remaining state; this hook is not an untrusted byte decoder.

Multiple trees may share an arena and immutable syntax references. Destruction
of one tree cannot release objects referenced by another; the arena is released
when the last owner disappears. Manager/library lifetimes remain caller-owned.
The graph's unique arena can transfer into a shared_ptr without moving native
objects; metadata references and root identities stay unchanged. Parser and
preprocessor binary round-trip tests now finish by constructing this ready tree
and releasing intermediate graph storage.

Root/tree/library wire associations, diagnostics/options codecs and the enclosing
unit reader remain unfinished. Accepting already restored diagnostics/options in
the factory does not mean they have been serialized. Semantic RegisteredUnit
restoration and CLI integration are still required after tree assembly.


SyntaxTreeGraph now combines the tree and preprocessing service records with the
existing binary graph reader. Root identity no longer needs out-of-band input for
this path. It owns normalized graph and metadata values after decoding, validates
all metadata target kinds before native publication, and preserves library/unit
flags. Metadata lives in METADATA and PREPROCESSOR as specified; these records
are not replacements for the pending UnitMetadata/UnitState semantic descriptors.
The tree integration test uses the same restoration hooks to produce a ready
SyntaxTree after discarding the producer and image. A unified capture/writer and
restoration orchestrator, diagnostics/options, dependency-aware identities and
direct semantic AST integration still need implementation.

## Tree component orchestration

SyntaxTreeGraph is the owning normalized representation used by capture, validation,
encoding, decoding and restoration. captureSyntaxTreeGraph collects every saved
parser/preprocessor node and EOF through the existing graph collector. Includes
whose buffers were not pushed (such as skipped occurrences) extend source closure
without changing the original ordered preprocessing buffer list. A synthetic
source-free tree can still capture its source library; names with conflicting
library metadata are rejected.

encodeSyntaxTreeGraph reuses encodeSyntaxGraph's string interner for include paths,
then adds the two metadata service records. Extra strings share the existing table
and obey component budgets. There is no separate metadata string pool.
validateSyntaxTreeGraph checks the graph, root/library association, exact source
order and typed metadata links before native publication. restoreSyntaxTreeGraph
uses the existing graph restore, metadata restore and ready-tree factory in order;
the receiving canonical libraries and SourceManager remain external owners.
Diagnostics and options must be separately decoded/remapped by the caller and
are required arguments, not implicitly reconstructed state.

Component limits remain separate from the unfinished full-unit aggregate accounting.
These functions do not establish RegisteredUnit validity or provider dependencies;
external syntax/semantic identities must still be integrated by the enclosing
unit writer/reader before exposing a complete .slcu pipeline.

## Syntax option ownership and diagnostic field audit

SyntaxOptions captures the three known syntax-related Bag entries, preserving
absence versus an explicitly supplied default. LexerOptions fields are maxErrors,
languageVersion, enableLegacyProtect, allowMacroTrailingSpace and the complete
commentHandlers map (including empty groups, directive names, handler kinds and
endRegion). All borrowed text becomes owning strings. PreprocessorOptions fields
are maxIncludeDepth, languageVersion, predefineSource, ordered predefines/undefines,
ordered additionalIncludePaths, ignoreDirectives, ordered keywordMapping and
allowMissingProtectedScopeEnd. ParserOptions preserves maxRecursionDepth and
languageVersion. The shared schema now registers explicit LanguageVersion,
KeywordVersion and CommentHandler::Kind codes; Default is a native alias of
v1800_2017, not a separate wire code.

Only unordered maps/sets are sorted for deterministic snapshots; ordered lists
and duplicate keyword patterns retain their order. Validation checks enum codes,
unique sorted keys and item/text/path budgets before allocating into the receiving
arena. Restoration copies borrowed view strings into that arena and moves owning
strings/vectors into the native Bag. This component is not a generic serializer
for unrelated/custom Bag entries, and does not serialize CompilationOptions.

PreprocessorOptions::bufferChangeCB is outside-checkpoint: it reports completed
source push/pop events and is not consulted to interpret syntax. Its process-local
function_ref is neither copied nor replayed. Restored source provenance and buffer
order are carried by source/preprocessor metadata. Source observers for new input
belong to the receiving driver. No callback-presence flag is part of semantic
configuration, so observation alone cannot change restored option state.

The options snapshot is currently logical; binary fields and tree-image integration
remain pending. Diagnostics audit identified code, location, symbol, ordered args,
ranges, nested notes and optional coalesceCount. Diagnostic::Arg has string, int64,
uint64, char, ConstantValue and CustomArgType alternatives; the core custom producer
in Type.cpp stores const Type*. Symbol is also a separate diagnostic field.
DiagCode runtime subsystem/number must not become an unchecked ordinal; generated
KnownCodes/toString provide stable diagnostic names for a checked registry.
Unknown user diagnostic codes/custom args need explicit handling, never preformatted
text substitution. ConstantValue and semantic reference codecs are still required.
Diagnostic::operator== omits ranges/notes/coalescing and is insufficient as a full
round-trip test oracle; future tests must compare every saved field.


SyntaxOptions now has an explicit binary service record integrated into
SyntaxTreeGraph. Capture stores the owning snapshot; writer uses the existing
string interning logic extracted into RecordStringTable, shared by graph and tree
components. Reader requires the options record, resolves its StringIDs using the
common normalized string table and validates before native publication. Restore
creates the native Bag in the restored arena. The previous caller-provided options
argument was removed to prevent configuration from being silently replaced.
Only diagnostics remain an explicit external restored input to this component.
Schema validation checks nested payload names, repetition counters and presence
conditions. Full-unit aggregate budgets and semantic compatibility still need work.

### Typed references and raw diagnostic graph

References use the specified 16-byte NULL/LOCAL/BUILTIN/EXTERNAL representation,
with explicit target domain and zero reserved bytes. The current primitive checks
builtin identities against a trusted caller catalogue; complete builtin and
external provider resolution still belong to unit restoration.

DiagnosticCodec captures owning nodes with stable generated code names, typed
arguments, source/range identities, symbol/type references, ordered notes and
optional coalescing counts. It restores native diagnostics through checked typed
resolvers without formatting or semantic evaluation. Unknown diagnostic codes and
custom argument types fail explicitly. Unique note ownership and bounded iterative
traversal reject cycles, shared notes and unreachable nodes before resolver calls.
Tests compare fields individually and rebind references after destroying the
producing Compilation. Value callbacks currently delegate to the future full
ConstantValue codec. Binary DIAGNOSTICS framing, phase tracking, tree/unit image
integration, early semantic capture and warning policy replay remain unfinished.

### Value graph restoration

ValueGraph reads all Value-domain records from one validated RecordTableView.
Its wire-ID map supports sparse, forward and UINT64_MAX identities without using
IDs as vector sizes. ConstantPayload framing is checked before counted child
arrays, and string references borrow validated image bytes during preflight.
Every edge must resolve in the Value domain; all records are checked, including
those disconnected from the eventual unit roots.

An iterative three-state DFS rejects cycles and computes a children-first restore
order. Bottom-up depth and expanded-copy counts include repeated DAG edges because
native ConstantValue owns nested values by value. Limits cover descriptor count,
edge count, integer width, depth, expanded value count and conservative storage
charges for descriptors, identity/traversal tables, native values/containers and
scratch arrays. Storage charges are a resource policy, not an exact measurement
of allocator RSS. Total retained copies are checked before native value creation;
small records cannot bypass limits through repeated references to large subtrees.
Native construction then reuses ConstantValueCodec and the existing numeric types.
Returned values and strings own their storage independently of the input image.
The enclosing unit must budget additional copies into diagnostic/semantic fields.
The writer-side shared value table and complete tree/unit integration remain pending.

### Shared value writer

RecordValueTable continues the common Value domain from previously emitted token
integers or constant records. Content keys include the explicit record kind and
canonical payload bytes, preserving integer width/signedness, floating bit patterns
and special-value distinctions. Existing noncanonical duplicate records are not
rewritten; exact content matches reuse the first available identity. New identities
use unused IDs, so existing sparse/MAX identities do not exhaust the writer.

Each intern call uses an iterative children-first traversal with temporary native
pointer maps. Those pointers do not survive the call. Child values and strings
are encoded through ConstantValueCodec and the caller's common RecordStringTable;
composites store only ValueIDs. Traversal has node/edge/depth/width/storage limits,
and the table bounds retained records and payload-key storage. Native traversal
limits and reader expanded-copy limits have different purposes; unit-wide accounting
must combine them. An error may leave complete child/string records appended, but
no incomplete parent record is published; the enclosing unit must abort emission.
A single table instance and shared string table must be used throughout appends.

### Diagnostics integrated into tree images

SyntaxTreeGraph now includes the captured syntax-stage DiagnosticGraph and owning
ConstantValues referenced by its arguments. The internal snapshot access reads
existing diagnostics without a finalizing semantic query. Diagnostic-only source
locations are added to SyntaxGraph capture before source provenance closure,
including macro expansions and buffers that have no retained syntax tokens.
Preprocessor source order remains unchanged.

Encoding shares RecordStringTable and RecordValueTable with the syntax component,
remaps locations/value identities and emits the required Diagnostics service record.
Decoding validates the value graph, normalizes diagnostic locations and values and
retains only values used by diagnostic arguments. Semantic symbol/type references
and RegisteredUnit-phase diagnostics are rejected by this syntax-stage component;
they belong to the enclosing semantic unit restore path. Empty diagnostics still
have an explicit service record. Error diagnostics are supported by this component
for snapshot testing; the future unit emitter must reject erroneous checkpoints.

restoreSyntaxTreeGraph no longer accepts caller-provided Diagnostics. It validates
saved state, restores source locations and native diagnostic values, and installs
the resulting raw diagnostics through the ready-tree factory. Tests destroy
producer source/image storage, compare real diagnostic reports, check macro-only
provenance/ranges/notes/values and apply receiving warning policies to saved raw
warnings. Source pragma suppression and warnings-as-errors replay work through the
normal DiagnosticEngine APIs. Driver/CLI policy and exit-code tests remain pending,
as do early semantic diagnostics and combined whole-unit allocation accounting.

### Native scope checkpoint adapter and registration split

Compilation::addSyntaxTree now calls a private registerCompilationUnit helper for
root linkage, compilationUnits, syntaxMetadata and globalInstantiations. Local
member construction and tree retention remain in their original order in the
normal path. This separates registration indexes from addMembers for the future
ready-object import path; it does not yet expose an import API.

ScopeSnapshotAccess reads first/last links, exact SymbolIndex values, canonical
logical name maps, wildcard imports/resolution state and all four deferred flags
without calling members(), find() or ensureElaborated(). Restore requires an empty
mutable target and validated destination symbol references. It checks all member
ownership/order and maps before publishing links, copies map key storage into the
receiving Compilation, and bypasses linkMember/insertMember. Indices may be zero
or equal as well as have gaps: these states are produced by native inheritance and
deferred insertion. Scope compilation/owner references come from the destination
constructor. This native adapter still needs wire IDs and symbol-kind codecs.

A live non-finalizing inventory fixture containing unit variables, enums, a
package/class and a parameterized module confirmed early reachable Variable,
TransparentMember, TypeAlias, Package, Parameter, ClassType, ClassProperty,
Subroutine and FormalArgument objects. Class constructors already create implicit
randomization/state methods. Module Definition objects appear in getDefinitions()
and are not ordinary compilation-unit members. Capturing only the member list
would therefore lose definition registration and implicit-method state. The
inventory is evidence for this fixture, not an exhaustive kind coverage claim.

### Native compilation unit and definition factories

CompilationUnitSnapshotAccess restores the saved declaration-order and time-scale
state through a private constructor that creates neither source members nor std
imports. Scope linkage and imports are restored separately. DefinitionSnapshotAccess
uses a private constructor without ParameterBuilder, syntax scans or time-scale
population. Parameter snapshots explicitly distinguish syntax value, syntax type,
given value and given type states, reading only the active native union members.
Restored definitions own copied names and arena-backed attribute/library spans;
the caller receives unique ownership for later Compilation adoption. These native
adapters do not yet provide wire records or an import API, and do not restore common
symbol attributes. Reference remapping and graph validation must precede them.

### Native type and alias state

TypeSnapshotAccess preserves the raw canonical cache shared by all Type subclasses.
Non-alias types retain a self identity; aliases retain either an unresolved null
cache or a resolved non-alias target. Capture rejects alias-valued canonical caches
that indicate in-progress resolution. Restore checks receiving ownership where a
parent scope exists, remaps self identities explicitly and never calls getCanonicalType.

TypeAliasSnapshotAccess adds visibility, the first forward-declaration edge and the
declared-interface-based flag. It can allocate the native TypeAliasType or apply
state to a previously registered allocation, preserving all references to that object
and its embedded targetType. Scope linkage and forward declaration chains belong to
separate graph phases.

TypeAlias record kind33 stores the common symbol prefix, embedded targetType ID,
canonical and first-forward references, explicit Visibility code and interface flag.
TypeAliasCodec maps these fields through typed callbacks without resolving types.
Decoding requires a non-alias Type for a populated canonical cache and an actual
ForwardingTypedefSymbol for the forward edge. SemanticCapture discovers these edges
through the shared ObjectTable, and indexDeclaredTypeOwners validates alias ownership
alongside variables and parameters. Remaining type kinds, forward declaration records
and the complete graph importer remain unfinished.

### Native parameter state

TypeParameterSnapshotAccess preserves common symbol fields, the existing mutable
alias identity, local/port flags, type restriction and default data-type syntax.
A private RestoreTag constructor takes that alias directly and initializes an empty
targetType. It does not create, parent, rename or relink an alias and does not derive
declared-type flags from the receiving language version. Saved DeclaredType records
restore flags and the alias-to-parameter link separately. Scoped foreign aliases and
invalid restriction/syntax states reject. TypeParameter record kind35 preserves the
common symbol, distinct local targetType and typeAlias IDs, nullable default syntax,
explicit ForwardTypeRestriction code, and local/port flags. TypeParameterCodec captures
these without type resolution and decodes through a mutable local alias resolver.
SemanticCapture traverses these identities and indexDeclaredTypeOwners validates the
embedded target ownership. The owner index also requires each parameter's alias to
be a distinct local TypeAlias whose embedded DeclaredType retains its local link to
the parameter target, even when the alias type is cached. Existing owner validation
checks both reverse parent links. SymbolScope validates attachments separately;
common name/syntax consistency and complete semantic graph validation remain pending.

SymbolScopeSnapshot captures raw parent/index independently of scope membership.
restoreSymbolScopes applies a validated batch after ScopeSnapshot has restored member
lists. Existing attachments must match exactly; unattached symbols receive their
saved parent/index without being inserted into members or name maps. The pass checks
receiving-compilation scope ownership and duplicate targets, then iteratively validates
proposed and existing ancestry with cycle, depth and entry limits before any mutation.
This covers hidden parameter aliases as well as ordinary members.

SymbolScope service kind34 stores a local owner ObjectID, nullable parent Scope
reference and exact uint32 index; it has no independent object identity. SemanticCapture
emits one for each captured local Symbol, including null-parent symbols, through the
same ObjectTable as other edges. ScopeCodec resolves it into SymbolScopeRestore using
a mutable local-owner callback and a typed parent-scope check, without mutating objects.
All decoded attachments then pass to the batch restore operation. indexSymbolScopes
first requires exactly one attachment for every local symbol, validates local parent
kinds and local scope-state coverage, rejects duplicate scope owners and multiply owned
members, and matches each member's parent/index to its attachment. Hidden symbols may
have parents without appearing in member lists. An iterative pass bounds local
attachment depth and rejects cycles, including already-visited ancestor tails.
The schema generator derives symbol classification from CommonSymbol payloads and
validates explicit scope classifications. Builtin/external referent kinds and
cross-provider ancestry still require receiving-context validation; unrelated graph
edges and final import registration are outside this index.

ParameterSymbolSnapshotAccess separately preserves the state of instantiated value
parameters: local/port flags, default declarator syntax, cached ConstantValue,
implicit-string and pending-coercion bits, and config/genvar provenance. It rejects
active evaluation or binding and restores private fields directly, without invoking
getValue, setValue, binding or coercion. Its embedded DeclaredType, port backreferences
and scope placement are separate graph phases. Cached constants and syntax must be
remapped to receiving storage. Definition::ParameterDecl uses its own distinct codec.

ParameterSymbol record kind32 stores the common symbol prefix, its embedded local
DeclaredType ID, nullable default declarator SyntaxID and cached ValueID, six state
bits, and ordered port backreferences. Invalid cached values retain a ValueID;
absence means no cached result. Implicit-string and pending-coercion bits require
a cached value. Framing validates reserved bits, reference shapes and aggregate
attribute/port budgets; decoding validates builtin references against the trusted
catalogue. ParameterSymbolCodec maps this payload through the native snapshot,
shared symbol codec and typed syntax/value callbacks. It preserves pending caches
and leaves the embedded DeclaredType untouched until the graph's fixup phase.
SemanticCapture queues the embedded identity through the same ObjectTable as all
other semantic edges. ValueSymbolCodec shares ordered port capture and validated
post-scope fixups between variables and parameters. DeclaredTypeRecords now indexes
variables, parameters and aliases through indexDeclaredTypeOwners. It checks each required local
target's record kind and reverse parent, rejects additional DeclaredType records
claiming the same owner, and bounds owner and aggregate attribute/port counts across
both kinds. Returned groups retain sparse IDs and record indices for later allocation
and fixups. Other owner kinds and complete graph/reference validation remain pending.

### Native definition registry state

DefinitionRegistrySnapshotAccess captures the definition ownership sequence, exact
name/scope lists and nested-definition flags, and syntax/scope indexes. Root scope
is represented explicitly without finalizing the compilation. Restoration prepares
and validates indexes before transferring ownership into Compilation. Index strings
are destination-owned. This empty-registry operation preserves duplicate ordering
without replaying local extern/duplicate diagnostics. It is not a multi-unit merge:
normal conflict and library priority checks in a new project context must still be
implemented separately. It also does not replace restoration of compilation units,
source metadata, common symbol attributes or time-scale diagnostic state.

### Native compilation registration state

CompilationRegistrationSnapshotAccess preserves the root scope, unit ordering,
retained trees, syntax metadata, library identities, global instantiation names and
time-scale presence state. It publishes only after validating the native edges and
restoring root linkage, using the existing ScopeSnapshot adapter. It neither calls
addSyntaxTree nor scans syntax to reconstruct metadata. A native integration test
restores a parameterized module and its definition indexes into another Compilation,
destroys the producer, and runs ordinary elaboration with the restored definition.
This is not yet a full checkpoint: other Compilation maps, diagnostic state and
semantic wire codecs remain required, as does merging multiple units with normal
new-project conflict validation.

### Common symbols and attributes

SymbolSnapshot captures name, location, syntax and attribute links through the
existing Compilation attribute table. Scope ownership and declaration order are
handled separately. AttributeSnapshot preserves either constant state or deferred
expression state, including the owner symbol or explicit scope/lookup location.
Capture never calls AttributeSymbol::getValue, and restoration uses a raw native
constructor without evaluating the expression. Cached values are destination graph
references, not borrowed producer storage. Tests demonstrate later ordinary lazy
evaluation and cached identity. These adapters still require semantic wire records
and graph-level lifetime/reference validation before they can form an importer.

### Declared type state

DeclaredTypeSnapshot distinguishes the active syntax/link union, cached type,
dimension syntax and unresolved/absent/bound initializer states. Native initializer
sentinels are private class constants and are converted to explicit snapshot states.
Capture rejects active evaluation/binding and never resolves types or initializers.
Restore assigns validated state to an empty embedded DeclaredType, preserving flags
and override index. Declared-type link cycle/depth checks and stable wire references
remain part of the future semantic graph layer. Later normal resolution of restored
deferred array declarations is covered by targeted sanitizer tests.

### Attribute record/native bridge

AttributeCodec combines the non-forcing native attribute snapshot with CommonSymbol
conversion and typed graph callbacks. Only a cached value is interned; unresolved
expressions remain syntax references. Restore checks actual scope and expression
kinds, obtains destination-owned value pointers and then calls the raw factory.
Common attributes use Compilation's existing attribute table. Tests retain cached
value identity and defer expression evaluation until its first ordinary query
after producer destruction. Full graph collection, source-free process lifetime
and complete importer acceptance remain separate unfinished work.

## Semantic identity queue

ObjectTable owns capture-time identity maps and a first-encounter queue of native
object pointers. The typed key distinguishes native categories at the same address;
Type shares the Symbol alternative and Scope uses its owning Symbol. Null edges
consume no ID. Builtin and provider references are bound before discovery, require
trusted builtin codes where applicable, and cannot replace an already assigned
local identity. Distinct native objects cannot claim the same nonlocal identity.
The identity limit includes both local and nonlocal entries. Reading queue items
by value allows edge discovery to grow the queue without invalidating the current
item; repeated references and cycles do not enqueue another object.

DefinitionCodec uses this queue through its existing typed callbacks in integration
coverage. ObjectTable category coverage is not concrete-kind codec coverage and is
not a full semantic collector. Producer objects must remain alive while capturing.
Each artifact gets its own table; receiving import-instance remapping remains a
separate requirement. Native pointer hashes determine lookup only, never emitted
order or bytes.

## Shared tree state restoration

SyntaxTreeCodec encodes and decodes each addressable tree's four owner-qualified
state records using the existing parser, preprocessor, option and diagnostic codecs.
References stay in the enclosing graph's wire domains. Encoding accepts a shared
string interner; decoding returns owned metadata strings and checks record owners,
state kinds and aggregate body bytes. Syntax diagnostics cannot contain semantic
symbol/type references.

Restoration resolves already reconstructed syntax, tokens, sources and diagnostic
values through typed callbacks. Each tree retains the same shared BumpAllocator;
no syntax graph copy, parser pass or metadata discovery occurs. The existing
single-tree component restore uses this path as well. SourceManager and library
lifetimes remain the enclosing importer's responsibility. Record grouping and this
adapter do not establish whole-unit semantic checkpoint validity or source closure.

SemanticCapture dispatches queued local objects through the native/wire codecs.
All semantic edge callbacks use the same ObjectTable, including definition parent,
attributes, declared-type links, dimensions and tree references. Scope state is
emitted beside its owner and has no independent object identity. Shared source,
syntax, value and string collection is supplied by the enclosing graph capture;
tree metadata likewise uses that graph's IDs. Each dispatch copies its queue item
before discovering further edges. Errors invalidate the capture attempt because
interners and the queue may already contain newly discovered entries.

The initial dispatcher handles compilation units, definitions, attributes, declared
types, dimension containers and addressable trees. Other concrete symbols and
expression/statement-related categories still require codecs and currently fail
explicitly. This dispatch coverage is not the complete RegisteredUnit closure.
Whole-graph traversal, aggregate budgets, root registration state and restore
allocation/fixup phases remain responsibilities of the unfinished importer/writer.

### Forward typedef chains

ForwardingTypedef record kind36 stores common symbol state, a nullable local/external
successor, an explicit ForwardTypeRestriction code and optional Visibility (zero means
absent). The native snapshot has allocation and preallocated-fixup paths; both preserve
next identity without semantic insertion or compatibility checks. The codec uses the
common symbol contexts and requires actual ForwardingTypedef successors. SemanticCapture
traverses TypeAlias heads and successor edges through the same ObjectTable.

ForwardingTypedefGraph checks local head/successor kinds and rejects cycles with an
iterative depth-bounded traversal, accounting for previously visited chain tails.
Node and attribute limits bound temporary storage. External references terminate this
local traversal; provider kinds and cross-provider cycles require importer validation.
Name/restriction/visibility mismatches that are ordinary source diagnostics are not
silently resolved or suppressed by restoring a chain.

### Net symbols

Net record kind37 preserves common symbol state, embedded DeclaredType identity,
netType reference, expansion hint, implicit flag, optional cached TimingControl and
ordered port backreferences. Delay initialization is explicit: unresolved, resolved
absent and resolved control remain distinct. NetSnapshotAccess reads the raw optional
cache; its restore constructor leaves DeclaredType empty instead of replaying the
ordinary constructor's net-type link and flags. DeclaredType and port records are
applied in their own phases. NetCodec reuses common symbol and ValueSymbol port helpers,
resolves actual NetType objects and requires a timing referent for a populated cache.

SemanticCapture uses the shared ObjectTable and declared-type ownership index for nets.
Builtin embedded DeclaredType links use the checked BuiltinDeclaredTypes catalogue.
User-defined NetType state and concrete timing control records still need full graph
support for broader net coverage; saved caches cannot be replaced with recomputation.


### Builtin declared type identities

BuiltinDeclaredType pins81 explicit wire codes for embedded declarations owned by the
checked builtin symbol catalogue:14 net types,66 primitive ports and std::randomize.
BuiltinDeclaredTypes resolves their exact receiving DeclaredType objects, verifies
parent identities via the native snapshot adapter, and rejects catalogue drift that
would leave a builtin embedded declaration unregistered. It never forces getType or
serializes a replacement object. Symbol, declared-type and callable catalogues retain
separate typed resolvers; their code spans are merged before constructing ObjectTable.

DeclaredType link references now permit trusted builtins. The structural reader checks
reference framing and the logical decoder checks the trusted code list; native restore
requires a typed DeclaredType resolver, so a known builtin Symbol code is insufficient.
ObjectTable binds these subobjects before traversal and excludes them from its local
queue. A net's cached data type and dormant builtin declared-type link are both retained.

### User-defined net type snapshots

NetTypeSnapshotAccess preserves common symbol state and the independent optional
resolver / aliasTarget caches. Each cache distinguishes unresolved, resolved absent and
resolved referent. It uses the existing user-defined NetType constructor with an empty
DeclaredType and can fix up preallocated identities before scope publication. Saved
DeclaredType state is applied separately; builtin net types are rejected by this factory
and use canonical builtin references. Scoped foreign edges, self aliases, invalid common
syntax and initialized fixup targets reject before common fields are changed.

Capture and restore do not invoke the semantic alias or resolution-function getters.
Native alias resolution first checks the data type, so circular source declarations
produce diagnostics instead of cached alias cycles. Wire graph validation must reject
cycles among saved resolved targets while allowing unresolved syntax to reach normal
compiler diagnostics. Kind38 NetType stores the embedded declared-type identity and both
cache references with independent initialized flags. The typed codec checks actual
Subroutine and NetType referents without lookup. SemanticCapture and the embedded owner
index include this record. NetTypeGraph checks local alias target kinds, cycles and
cached-tail depths with bounded iterative traversal. Builtin / external referents still
require typed receiving resolution and provider graph validation; local Subroutine
coverage and the complete importer remain unfinished.

### Formal argument snapshots

FormalArgumentSnapshotAccess preserves direction, inherited variable state, the merged
variable pointer and both default syntax / cached expression. Native default binding
retains its syntax after caching; restore must retain both. The adapter resides beside
VariableSymbols implementation to recognize the existing in-progress evaluation marker
and reject it without duplicating pointer conventions. Embedded DeclaredType and port
backrefs remain separate. Restore never invokes mergeVariable, getDefaultValue or clone.
Its wire representation and typed graph integration are described below.

### Formal argument binary state

Kind39 uses the shared Variable prefix plus explicit direction, nullable merged variable,
default SyntaxID and default Expression reference. The two default fields are independent;
a cached expression does not erase its original syntax. Variable field helpers validate
concrete kind and reuse lifetime / flag / port processing. The ordinary Variable factory
still rejects FormalArgument payloads. The argument codec restores raw fields through its
native adapter, checks receiving referent types and leaves embedded DeclaredType, port
fixups and scope publication to the existing graph mechanisms. SemanticCapture and the
embedded owner index include arguments. Owning Subroutine records and the full importer
remain unfinished.

### Native subroutine state

SubroutineSnapshotAccess reads private arguments / blocks and body / output-argument
caches directly. Calling getArguments would elaborate the scope; getBody would bind saved
syntax; setArguments would clear a preserved cache. None are used by capture or restore.
The ordinary SubroutineSymbol constructor only allocates base state, so it is reused for
restore. A preallocated fixup overload preserves identities across override/prototype and
other graph links. Both ordered spans are copied into the receiving Compilation. Scope
members, parent/index and embedded declaredReturnType are restored separately. Capture
rejects active body construction and DeclaredType work. Wire integration is described below; full graph coverage and the importer remain unfinished.

### Subroutine wire state and scope integration

Kind40 stores the full raw subroutine snapshot plus its embedded return-declaration ID.
SubroutineKind has explicit Function/Task wire codes; MethodFlags occupy17 pinned bits.
The output-argument cache uses0 unresolved,1 false,2 true independently of the body edge.
Lists retain native order and identity. The decoder checks actual VariableSymbol,
FormalArgument, StatementBlock, Subroutine and MethodPrototype targets, and requires a
resolved Statement for a nonnull body. Allocation/fixup stays in the native adapter.
The generated registry classifies Subroutine as a Scope, so existing scope services and
parent/index validation apply unchanged. DeclaredType ownership and semantic queue traversal
include subroutines. StatementBlock, MethodPrototype and broader graph coverage are still
needed before complete function/class artifacts can be imported.

### Statement block native and wire state

StatementBlockSnapshotAccess preserves the private nested-block span and cached statement,
plus block kind / lifetime and common syntax. Restore uses the existing allocation-only
constructor and copies span storage; Scope flags/members remain separate. It does not
elaborate foreach/pattern/randsequence variables or recreate nested declarations. Accepted
syntax matches native construction paths: any StatementSyntax, ConditionalPattern,
PatternCaseItem, RsRule and RsCodeBlock, or absent syntax for programmatic blocks.

Kind41 is a Scope record with pinned four-way block-kind codes, lifetime, nullable cached
Statement edge and ordered required nested block edges. The typed decoder requires actual
receiving StatementBlock targets and a resolved Statement for a nonnull cache. Generic
Scope / SymbolScope mechanisms retain ownership, member order and deferred flags. Full
importer graph validation must also check nested-block relationships and context; this
codec does not replace those whole-artifact checks.

### Native method prototype state

MethodPrototypeSnapshotAccess preserves arguments, cached subroutine optionality, overrides,
needsMatchCheck and the external implementation list, together with common method fields.
The match flag requires a nonnull cached subroutine; restoration never performs signature
matching or out-of-block lookup. The existing allocation-only constructor is reused, and
Scope / embedded declaredReturnType / parent-index restoration remain independent.
ExternImpl nodes are list storage rather than semantic objects referenced elsewhere in the
compiler; ordered Subroutine identities are preserved by invoking the allocation-only
addExternImpl in reverse order after validation. The shared MethodFlagsCodec now supplies
the pinned17-bit mapping to SubroutineCodec and both native method adapters. MethodPrototype
wire and full graph integration remain pending.

### Method prototype graph records

Record42 MethodPrototype extends the symbol and embedded declared-type graph with a scope
owner. Its payload stores the common symbol, local return-declaration identity, pinned
subroutine kind / visibility / method flags, explicit cache initialization and deferred
signature-check bits, nullable cached subroutine / override references, and ordered argument
and external implementation references. A pending cache must have a null target; deferred
matching requires an initialized nonnull cache. The typed decoder requires Subroutine targets
for cache / external implementations, FormalArgument targets for arguments, and Subroutine
or MethodPrototype for overrides. Generic scope and parent/index records remain separate.

SemanticCapture uses the existing object queue for all these edges; declared-type ownership
validation includes prototypes and their aggregate attribute/list budgets. Preallocated
native identities preserve a prototype -> cached subroutine -> prototype cycle without
lookup, matching, argument cloning or body construction. Component byte tests destroy the
producer before restoring these references. ClassType and broader graph support are still
required before a complete class can be imported.

### Class property records

Record43 ClassProperty reuses the Variable prefix (common symbol, local embedded declared
type, lifetime, flags and ordered port references), followed by Visibility and RandMode
u32 codes. RandMode is explicitly pinned to None1, Rand2, RandC3. Restore uses the existing
allocation-only ClassPropertySymbol constructor and shared variable-field decoder. Declared
type, ports and parent/index links retain the common graph fixup path. The dispatcher and
embedded ownership validator accept the concrete kind; ordinary Variable decoding remains
strict about its own kind. ClassType restoration is a separate required component.

### Native class type state

ClassTypeSnapshotAccess reads private class caches through a narrow friend, alongside the
existing TypeSnapshot canonical-self state. It preserves generic origin/parameters, hidden
this variable, class flags, base/constructor/forward links, ordered interface lists, optional
constructor-call/width/cycle caches, specialization depth and header lookup index. Preallocated
receiving identities allow self references without replacing the ClassType object. Scope
publication and specialization registration remain separate graph phases. No lazy class
getter or populate/inheritMembers method participates in restoration.

Directly allocated classes now initialize headerIndex to zero; populate retains its ordinary
parameter-sensitive assignment. Active base resolution is rejected. Cached0 and cachedfalse
can also be recursion sentinels in native size/cycle computations, so the global controlled
checkpoint must exclude active semantic operations; those fields alone cannot prove quiescence.
Wire encoding and full class graph import are still required.

### ClassType wire graph

Record44 ClassType is a symbol and scope owner, with canonical self represented by a required
local Object reference. It preserves generic origin, hidden this variable, base/constructor/
forward links, optional constructor-expression cache, public class flags, explicit cache
presence/value bits, cached width, specialization depth, header index and ordered generic /
interface lists. Typed decoding resolves receiving objects and produces the existing native
snapshot; allocation and fixup remain separate. No built-in methods are regenerated.

ClassTypeGraph validates exact canonical self and local base/interface targets, using iterative
DFS with memoized longest depth to reject cycles and bound shared inheritance DAGs. Other
semantic cycles, such as a property referring to its owning class, are outside this pass.
Builtin/external target types and cross-provider ancestry remain receiving-context checks.
The generic specialization registry and complete class artifact importer are still required.

### Preallocated unit and attribute contexts

AttributeSnapshotAccess and CompilationUnitSnapshotAccess separate inert allocation from
state fixup. Their codecs accept a preallocated target as well as offering the existing
allocate-and-restore convenience entry point; both routes share reference decoding. A unit
can therefore refer to an attribute whose deferred context points back to the exact same
unit, regardless of record/fixup order. No scope is published and no deferred value is bound
by these operations. Unit library identity is checked before target mutation. Attribute
context ownership includes an unparented scope symbol's own Compilation. Publication and
receiving object-table orchestration remain subsequent phases of the importer.

### Receiving symbol identity registry

RestoredSymbolTable indexes validated local Symbol and embedded DeclaredType records before
allocation. It stores record indices and expected native kinds, reuses declared-type ownership
validation, and provides mutable local pointers for explicit fixup phases without const casts.
Bindings are one-to-one and immutable once assigned (identical repeated binding is harmless).
Embedded type bindings require the exact field of the already-bound owner. Missing/unsupported
owners, wrong kinds, aliasing and foreign scope contexts are rejected. Arena objects remain
owned by the receiving Compilation. The receiving table retains unique_ptr definitions until
validated registry adoption; immutable builtin/provider resolution remains separate.

The schema generator enforces that every concrete Symbol starts with one length-prefixed
CommonSymbol payload, making the registry's prefix interpretation an explicit checked contract.
This table is used by cyclic unit/attribute restoration tests; the complete staged allocator,
fixup dispatcher and artifact importer remain in progress.


### Staged semantic object restoration

`SemanticRestore` uses `RestoredSymbolTable` to allocate local symbols and their embedded
DeclaredTypes before applying references. It checks receiving Compilation identity, requires
all table identities bound for fixup, and delegates to typed record codecs and native snapshot
adapters. Nonlocal references use receiving builtin/provider callbacks. No parsing, lazy binding,
scope insertion or root publication occurs in these phases. Failed attempts must be discarded.

The dispatcher currently supports 19 symbol record kinds: unit, attribute, variable, class
property, formal argument, class, subroutine, method prototype, block, alias, forward typedef,
user net type, value parameter, net, type parameter, package, package import, deferred member
and definition. Unsupported kinds fail explicitly. Whole-graph scope/parent/port and
Compilation publication remain unfinished; this is not the completed artifact import API.

Allocation uses two linear passes: independent symbols first, then nets, packages, definitions and type
parameters. Nets and packages require an existing NetType for their immutable reference;
type parameters require their saved hidden TypeAlias. Native restore constructors establish
only those identities and empty DeclaredTypes. Metadata and links are fixed later, without
ordinary net-type linking or hidden-alias creation.

Explicit and wildcard imports allocate empty names/caches, then restore receiving references
and owned string storage directly. Imported scopes are checked for receiving Compilation
ownership even when unparented. Deferred members require a restored syntax anchor at allocation
and retain that exact reference during common-state fixup; their private implementation remains
in Scope.cpp. Shared decoders and native preallocated adapters also serve convenience factories.
No import lookup, package export resolution or deferred expansion runs during these phases.


Definitions allocate with receiving NetType/library identity and empty owned containers. Their
preallocated fixup applies fields and common state without publishing parent/index. The existing
factory retains its convenience parent attachment behavior. Definition and SymbolScope wire
parent/index fields must agree before graph publication. RestoredSymbolTable owns each staged
definition through unique_ptr; adoption checks the saved ownership bijection, reorders objects
into registration order and delegates to DefinitionRegistrySnapshotAccess. On validation failure
it restores its ownership vector; success transfers the exact objects into Compilation's normal
storage. Thus failed import attempts destroy unadopted definitions while adopted definitions
outlive the temporary receiving table. Full registration-record orchestration is still pending.


`restoreSemanticScopes` validates whole local attachment coverage and publishes member lists,
indexes, names, flags and wildcard-import caches through existing native scope adapters. It
preflights receiving owners and occupied scopes before mutation. Nonlocal ScopeState owners
are rejected for separate registration/provider handling. `restoreSemanticParents` first checks
that saved member lists exist and that root-bound units have been registered, then applies the
validated batch of parent/index attachments. Hidden aliases acquire their saved parent without
joining member lists. Root registration occurs between these phases. Mutable local scopes are
obtained through the existing Symbol visitor and typed casts from a mutable receiving owner,
without casting away constness. Artifact-wide registration/provider orchestration remains open.


PortSymbol support adds the twentieth dispatched symbol record kind (wire registry45). Its
snapshot preserves raw cached type/expressions and deferred initializer syntax, plus public
port metadata, using narrow friend access. The native constructor performs allocation only.
Global checkpoint quiescence must exclude active port binding because the native implementation
has no in-progress flag. The value backreference phase checks saved parent/index attachments
before restoring lists through ValueSymbolCodec; it does not replay type resolution to discover
reverse edges. The capture queue preserves Port/Value cycles through existing object identities.


### Shared syntax tree capture

`captureSyntaxTrees` receives tree identities from the semantic ObjectTable and captures all
roots and metadata-only edges in one source/syntax graph. It retains exporter-only native maps
for subsequent AST codecs. Addressable tree metadata uses common wire IDs, including remapped
source locations; shared string/value tables continue existing token records. Additional syntax
and locations discovered from materialized AST objects join the same graph. Metadata discovery
and encoding are separate traversals of saved state; neither invokes the parser or semantic
construction. The semantic graph and Compilation registration orchestration remain to be joined.


### Combined graph capture

`captureSemanticGraph` walks a seeded ObjectTable with the native typed codecs, discovers
materialized semantic edges and their syntax/source dependencies, then captures all trees in
one common graph. A second non-forcing traversal emits semantic records using final shared IDs;
discovery bytes never enter the artifact. Generated syntax field accessors identify embedded
DimensionList storage. Strings and values continue the tree graph's tables, and each queued
SyntaxTree is emitted only once. The caller must bind builtin/provider identities, seed all
registration roots and hold a stable checkpoint. Unit registration wire state and receiving
orchestration are still required before this is a complete emit/import API.


### Typed compilation registration

RegistrationCodec converts native registration state to the shared identity domains and resolves
its binary payload into receiving objects. ScopeCodec now exposes decoding separately from
publication, so root members stay unattached until other registration edges validate. Unit and
package identities must belong to the receiving Compilation; tree references retain shared
ownership, metadata references resolve to the proper syntax/net categories, and global/library/
package ordering is checked. Native publication reuses CompilationRegistrationSnapshotAccess.
Definition registry serialization and the remaining checkpoint tables still require integration.


### Registration-aware graph export

`captureRegisteredGraph` seeds native registration roots into a fresh bound ObjectTable, captures
the materialized closure and appends CompilationRegistration with shared wire identities and
strings. Extra registration syntax and libraries join the common source graph. The final pass
rejects newly discovered semantic objects, making checkpoint instability an error. Definition
ownership roots are included, but definition lookup indexes and other checkpoint records remain
to be integrated. This internal full-Compilation collector still needs owned-unit/provider
partitioning before serving as the public single-unit emitter.

### Definition registry identity and imported library ownership

DefinitionRegistry kind47 preserves owned-definition order and scoped name/syntax indexes.
Capture sorts hashed entries using shared identities; typed decode resolves preallocated objects
without cloning or publishing them. Native ownership adoption follows local scopes, root
registration and parent fixups, so scope ancestry is valid before syntax-index lookup.

Imported source libraries are retained in Compilation-owned storage before restoring source
buffers and symbols. Compatible destination identities are reused; conflicting metadata and
duplicate names reject the batch before retaining new objects. Library name-map publication
remains part of native registration. SourceManager must outlive the receiving compilation as
with ordinary source compilation. This ownership step does not implement provider partitioning
or merging of unit registries.

### Shared receiving graph

RestoredSyntaxTrees resolves addressable tree records through the common source/syntax/value
image. It uses existing raw snapshot restoration and ready-tree construction, preserving the
wire identity maps for later AST fixups. Decoded strings and constants belong to the temporary
reader; native fixups copy them into receiving storage. Syntax arenas are shared by all restored
trees, including syntax referenced only from semantic records. Imported libraries belong to
Compilation. SourceManager remains caller owned.

The internal restoreRegisteredGraph operation composes this storage with RestoredSymbolTable,
constructor-prerequisite allocation, symbol and declared-type fixups, native scopes, root
registration, parent and port backreferences, and definition ownership adoption. Retained trees
must cover the image's tree objects, and a syntax graph cannot be published without a retaining
tree. The function currently accepts only the implemented materialized categories and an empty
receiving Compilation; it does not yet restore the full checkpoint or merge independent unit
registries. Failed attempts must be discarded. The public import API still needs its explicit
failed-state guarantee, compatibility validation and complete checkpoint coverage.

### Early syntax lookup and usage tables

CompilationSyntaxSnapshot preserves externDefMap, outOfBlockDecls and referenceStatusMap as native
identity edges. Its adapter shares CompilationRegistrationSnapshotAccess's existing friendship.
The implementation resides in Compilation.cpp to reuse the existing extern-name token helper.
Out-of-block declarations retain both declaration and ScopedName syntax, their reserved SymbolIndex
and mutable used flag. References retain separate read/written bits. Native publication validates
all three tables before replacing any of them and copies names into receiving storage.

CompilationSyntaxState kind48 carries these tables in the shared graph. Discovery adds their
syntax-only roots; semantic scope IDs come from the normal unit closure. Typed decode resolves
receiving scopes and syntax, and the common receiver publishes saved maps after parent fixups.
No calls to noteExternDefinition, addOutOfBlockDecl or noteReference are made during restoration.
Options, diagnostics, nominal-type declarations/counters and other checkpoint tables remain to be
integrated; these three maps are not the complete early Compilation state.

### Raw early compilation diagnostics

The independent-process test exposed loss of a PreferLocalparam warning emitted during early
package construction. CompilationDiagnosticState(kind49) now carries raw ASTDiagMap diagnostics
and its intrinsic unique-error counter, typo-correction counter, diagnostic-disable and fatal flags.
Capture reads groups through a narrow friend adapter and retains group order; it never calls
coalesce, which can mutate expansion notes. RegisteredUnit is distinct from syntax diagnostic
phase. Existing structured diagnostic codecs preserve arguments, ranges, notes, symbols and values
in the common wire domains. Restoration rebuilds raw groups directly after graph publication, so
later coalescing and warning-policy application use native DiagnosticEngine behavior.

The subprocess test helper is test-only. It compares normal compilation with separate-process
emit/import after deleting the original source/include and releasing the input image. Its report
includes detailed AST, source positions and formatted diagnostics. It has already exposed a gap
that in-process empty-diagnostic assertions missed. Forbidden-entry instrumentation and complete
public import guarantees remain separate required work.

### Early enum declarations and their compilation index

EnumValue and TransparentMember records preserve ordinary symbols, including the
wrapper identity used in native scope member lists. EnumDeclaration is a separate
object: it owns an ordered value list and references its syntax, scope and shared
DeclaredType. Embedded value types link to that shared type. Cross-record validation
checks reciprocal ownership before allocation; restoration allocates shells, fixes
declared types, and then fills descriptor value spans without evaluating constants.

CompilationEnumState(kind53) retains the complete native `(syntax, scope)` index,
including descriptors with no values. Capture seeds these roots using retained parser
metadata and scope ancestry for deterministic discovery. The reader requires exact
descriptor coverage and publishes the index after parent restoration without calling
`noteEnumDeclaration`. Ambiguous discovery keys currently fail explicitly; handling
all supported checkpoint states remains part of the completeness audit.

Materialized EnumType records preserve the raw integral fields, nominal ID, canonical
self and immutable base Type identity. Their private restore constructor avoids lazy
base-type getters and does not advance nominal-ID counters. The existing topological
pass for immutable constructor inputs now also orders enum bases. Enum descriptor
shells are allocated after this pass, so all receiving scopes are available. Native
counter publication and the remaining type kinds are separate completeness gates.

CompilationTypeState retains the three next nominal-ID counters independently of
wire identity. The shared receiver validates enum ID uniqueness and counter bounds
before allocation, then publishes saved counters after parent fixups. Capturing the
native counters preserves gaps caused by types no longer reachable from the unit.
Cross-unit relocation and remaining struct/union graph records are separate work.

RestoredSyntaxTrees resolves ValueIDs to the Compilation's native constant pool.
Decoded values move into that pool once, preserving shared ValueID references without
extra expanded copies. An integration test with materialized enum caches exposed
that retaining pointers into the temporary DecodedValueGraph was insufficient: those
pointers outlived the shared reader. Semantic cache lifetimes now follow Compilation,
while source/syntax trees continue to retain their shared syntax arena.

The native vectorTypeCache is serialized as a sorted compilation service table.
Its values are graph roots, including entries otherwise unreachable from declarations.
The reader validates local packed-array targets before graph allocation and validates
key/type consistency after native fixups. Publication replaces an empty receiving
cache directly, preserving future getType identity without allocating equivalent
types. Scalar selection uses the existing nonallocating builtin catalogue accessor.
Whole-compilation collection is implemented here; provider partitioning and cache
merging across separately imported units remain separate integration work.

FieldSymbol extends the existing variable codec; its embedded DeclaredType, common
fields and port fixups retain the same ownership model. Four struct/union native
restore constructors allocate empty Scopes without consuming nominal IDs or setting
parents. The shared type fixup restores integral/width fields and ordered unpacked
field references; existing Scope and SymbolScope records publish members and parents.
The common registration collector/receiver checks struct and union nominal uniqueness
against their independent saved counters. Complete malformed aggregate cross-field
validation and error-state acceptance remain under review.

Common expression snapshots preserve raw type/syntax/range, ordered attribute edges
and nullable cached ConstantValue. A nonnull invalid value retains a cached failure;
it must not become an unevaluated expression. Literal snapshots reuse non-building
value accessors and native constructors. StringLiteral now supports read-only
constant storage through a const overload while retaining its original constructor
signature, allowing import to preserve an interned value identity without copying.
These components are not yet concrete expression graph factories or a checkpoint API.
