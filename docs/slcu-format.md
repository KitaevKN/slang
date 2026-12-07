# SLCU wire implementation status

## Syntax node payload

SyntaxNode (record kind 11, section 6, Syntax domain) contains:

| Offset | Field |
| --- | --- |
| 0 | concrete SyntaxKind wire code, u32; Unknown is rejected |
| 4 | flags, u32: containsEnum=1; other bits zero |
| 8 | parent SyntaxID, u64; zero for no parent |
| 16 | declared field count, u64 |
| 24 | total child element count, u64 |
| 32 | one u64 element count per declared field |
| following | concatenated field elements, each 16 bytes |

An element is a u32 RecordDomain code (2 Syntax, 3 Token), four reserved
zero bytes and a nonzero u64 local ID. Field counts sum exactly to the total.
The generated native field descriptors select cardinality and reference domain:
scalar token/node fields have one element; optional nodes have zero or one;
lists retain their lengths; separated lists alternate node and token references,
including an optional final separator. Absent tokens use token records rather
than null node references. Names and native type constraints come from the
kind-specific generated field description, not from untrusted names in the image.

Validators use two bounded cursors over count and element spans without allocating
temporary arrays. Decoders charge both fields and elements to their item budget.
Concrete referenced node types are checked by SyntaxValueCodec after typed
resolution, before constructing the node. Existence, cycles, parent/containsEnum
consistency and global resource limits still need whole-graph validation.

The generator exposes a separate syntax layout SHA-256 digest including kind,
field order/name/category and declared native type. It changes for field changes
even without new kinds. This is input for the pending compatibility manifest;
it is not yet a full compiler fingerprint or an accepted unit manifest.

## Token and trivia payloads

The schema now assigns explicit nonzero u32 codes to TokenKind, TriviaKind,
KnownSystemName, SyntaxKind, LiteralBase and TimeUnit. Codes are committed in
`scripts/slcu-schema.json`; the build does not derive codes from runtime enum
ordinals. `SlcuWireEnums.h` provides checked bidirectional mappings. Unknown codes
fail; zero is reserved for inactive fields. Tests require complete coverage of
the current runtime enums. Code changes affect the schema digest; this digest is
still not the full compiler compatibility fingerprint.

Token (record kind 9, section 15, Token domain) has a 72-byte fixed prefix:

| Offset | Field |
| --- | --- |
| 0 | TokenKind code, u32 |
| 4 | flags, u32: valid=1, missing=2, signed base=4, out of range=8 |
| 8 | LiteralBase code, u32; zero unless IntegerBase |
| 12 | TimeUnit code, u32; zero unless TimeLiteral |
| 16 | raw spelling StringID, u64 |
| 24 | LocationID, u64 |
| 32 | decoded string StringID, u64; StringLiteral only |
| 40 | integer ValueID, u64; IntegerLiteral only |
| 48 | IEEE754 binary64 bits, u64; RealLiteral/TimeLiteral only |
| 56 | SyntaxKind/KnownSystemName code, u32; directive/system kinds only |
| 60 | logic code, u32: 0, 1, X=2, Z=3; unbased literals only |
| 64 | trivia count, u64, followed by ordered nonzero u64 TriviaIDs |

Inactive payload fields must be zero. Valid tokens require a raw spelling ID;
absence is Unknown with flags, references and payload fields zero. Signed and
out-of-range flags are restricted to the corresponding literal kinds.

Trivia (record kind 10, section 16, Trivia domain) contains kind u32, reserved
zero u32, raw StringID u64, explicit LocationID u64, SyntaxID u64, token count u64,
and ordered nonzero u64 TokenIDs. Raw trivia requires text and permits a location;
syntax trivia requires only the syntax edge; SkippedTokens requires only a
nonempty token list. Derived locations are recovered from those edges.

These are validated payload codecs, not complete token/syntax graph import.
Cross-record reference existence, shared identities and source extent checks
remain the responsibility of the graph reader under development.

The complete proposed container is specified in `CODEX_SLCU_IMPLEMENTATION.md`,
sections 6–7. The envelope reader is implemented, including SHA-256, bounds, section
presence/counts, overlap and padding checks. A partial primitive/source record
registry and typed-table writer/reader exist; complete semantic schemas and import
are not yet implemented. Envelope validation alone must
not be used to label a file a valid compilation unit.

## Integer value payload

All fields are little-endian. There is no native alignment inside the payload.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 4 | Positive bit width, bounded by SVInt::MAX_BITS and decoder limit |
| 4 | 1 | Signedness: exactly 0 or 1 |
| 5 | 1 | Encoding: exactly 1 |
| 6 | 2 | Reserved: zero |
| 8 | 8 | Word count: ceil(width / 64) |
| 16 | 8 × count | Low bit plane, least significant word first |
| 16 + 8 × count | 8 × count | High bit plane, least significant word first |

Each bit is encoded as `low + 2 * high`: 0, 1, X, Z respectively.
Unused bits in the last word of **each** plane must be zero. The decoder accepts
exactly the payload length, rejects trailing bytes, and never parses text.
It checks the header, word count, exact size and padding before allocation.
The destination SVInt remains unchanged on validation failure.

The default limit is 1,048,576 bits; callers can supply another limit up to the
runtime SVInt maximum. Temporary decoding storage uses one logic_t per bit;
this is a per-value limit, not the aggregate allocation budget required of the
future container reader. The eventual reader must enforce its own aggregate
limits before invoking this primitive.

A manually specified fixture encodes signed `4'bzx01` using width 4, count 1,
low word 9 and high word 12. Tests separately cover boundaries at 31/32/63/64/65,
128 and 257 bits, all four states, reserved flags, lengths and hostile counts.

## Envelope API

`readContainerEnvelope` owns its returned section descriptors and fingerprints;
it retains no input views. It does not construct semantic objects or accept an
artifact for import. Compatibility checks must compare the returned fingerprint
against the generated manifest before any import (manifest not yet implemented).
Default limits: 1 GiB input, 1,024 sections, 10,000,000 total directory records.
Limits are caller configurable. Unknown required sections are rejected; unknown
optional sections remain in the returned directory for subsequent graph checks.
Known sections 1–17 must each occur exactly once with REQUIRED set. Counts are
checked against section counts and minimum physical record sizes; OBJECT_INDEX
must have exactly 8 + 40 * count bytes. Full typed-record and index validation
remains the next layer.

SHA-256 uses the unmodified MIT-licensed [PicoSHA2](https://github.com/okdshin/PicoSHA2)
header, pinned to commit `161cb3fc4170fa7a3eca9e582cebd27cc4d1fe29`.
Header SHA-256: `b13c180161ffac8d0adc81e033e493c409457c4d1258ab9781ac80579ba3bdd8`.
The header includes its full license; REUSE attribution is included. Only the
implementation translation unit includes this dependency, not public headers.

## Canonical envelope assembly

`writeContainerEnvelope` accepts borrowed encoded section tables and a compiler
fingerprint; it returns an owning byte vector. It sorts sections by numeric kind,
rejects duplicate kinds, emits the directory at byte 128, aligns each section to
8 bytes with zero padding, writes the final file size, and calculates the digest
with the digest field initially zero. It checks aggregate record/byte budgets
before reserving output storage and validates the resulting envelope using the
same reader. No borrowed section storage survives the call. It does not publish
a file: atomic filesystem output belongs to the forthcoming compiled-unit writer.

Like the envelope reader, this API does not validate typed-record semantics or
turn empty tables into a valid RegisteredUnit. Full image assembly must validate
the schema and graph before invoking it. Tests compare all bytes against the
independent 944-byte fixture and exercise optional unaligned section payloads,
canonical ordering, exact byte limits and malformed/duplicate section inputs.

## Typed-record and index validation layer

The internal `readRecordTables` first validates the envelope, then consumes a
trusted application-supplied record schema (not bytes from the artifact). Each
entry fixes kind, section, identity domain, minimum/maximum cardinality and a
payload validator. Duplicate/invalid schema entries are rejected. The complete
production kind/field registry is still required; test schemas are not that
registry and do not establish AST coverage.

Every known section except OBJECT_INDEX is parsed to exact exhaustion: u64
count, 24-byte headers, version 1 / flags 0, bounded payload and zero padding.
Unknown kinds, invalid payloads, wrong sections, absent required records and
invalid service/addressable identities fail. Returned descriptors retain offsets
only; payload views are used only during validation.

Descriptors are sorted by (domain, id) for identity and index checks; payload
order is unchanged. Service records are excluded from indexing. Every fixed
40-byte index entry must exactly match the actual record's domain, section, ID,
header offset, unpadded size and kind, with zero reserved bytes. The entire index
must be a sorted bijection with addressable records; duplicate IDs, missing and
extra index entries fail. The descriptor storage has a separate default 256 MiB
cap, checked before reserve. This is not yet a whole-import allocation budget.
Graph-edge categories, ownership cycles, root invariants, fingerprint matching
and all semantic payload codecs remain additional required validation layers.

## Production registry (partial coverage)

`scripts/slcu-schema.json` is the current single source for record kind codes,
sections, domains, cardinalities and ordered field descriptions. Its generator
emits SlcuRecordKind.h and SlcuRecordRegistry.inc as normal CMake outputs;
changing the schema or generator rebuilds them. The generator rejects duplicate
kinds/names/fields, invalid domain-section mappings and unknown count fields.
The canonical JSON digest changes with field descriptions and is independent of
record declaration order. It is a schema digest, **not** compilerFingerprint.
Payload codecs remain explicit C++ implementations checked by fixtures; field
codec generation and the full reachable AST registry are not yet implemented.

Currently registered records (version 1 / flags 0):

| Kind | Name | Section | Domain | Payload |
|---:|---|---:|---|---|
| 1 | StringBytes | 2 | String (5) | u64 byteLength, exactly byteLength raw bytes |
| 2 | IntegerValue | 17 | Value (9) | Integer payload described above |

Both require nonzero record IDs and may occur zero or more times. Empty existing
strings have an eight-byte zero-length payload and a nonzero StringID; absence
is represented by a null reference, not a string record. Strings own decoded
bytes, including embedded NUL and non-UTF-8 values. Integer registry validation
checks framing and padding without constructing an SVInt or allocating digits.
The full runtime SVInt width is supported at schema validation; decoding callers
still enforce their configured per-value limits.

UnitMetadata and complete UnitState codecs remain outstanding. The concrete
CompilationUnit record below does not establish a complete RegisteredUnit.

## SourceBlob record

Kind 3, section SOURCES (3), domain SourceBlob (6), version 1 / flags 0.
Payload: u64 original byte length, exactly 32 digest bytes, then exactly the
original byte length of source bytes. Digest is SHA-256 of only those source
bytes (including any real final NUL). No runtime sentinel is inserted into this
record. Validation checks exact length and digest before allocating a decoded
string. A snapshot occurrence still needs runtime sentinel policy, paths, library,
include/expansion provenance and mappings; the payload records are described below.
Connecting them to source graph assembly and restoration is still required.


## Source records (kinds 4–8)

All integers are little-endian; i32 uses two's-complement bits. IDs are compact
u64 references to the domains explicitly listed in slcu-schema.json. A required
reference must be nonzero even when it points to an existing empty string.
Reserved bytes are zero, booleans are exactly 0 or 1, and payloads must be
consumed exactly. Native enum representations and structure padding are not
serialized. LocalId<Domain> wrappers distinguish C++ ID domains.

| Kind | Name | Section / domain | Cardinality |
|---:|---|---|---|
| 4 | SourceOccurrence | SOURCES / Source | zero or more, nonzero ID |
| 5 | MacroExpansion | SOURCES / Source | zero or more, nonzero ID |
| 6 | SourceLocation | LOCATIONS / Location | zero or more, nonzero ID |
| 7 | SourceLibrary | COMPILATION_STATE / Library | zero or more, nonzero ID |
| 8 | SourceRoots | COMPILATION_STATE / service | at most one, ID zero, not indexed |

SourceOccurrence payload, in order:

- Seven u64 fields: SourceBlobID, name StringID, full-path StringID, directory
  StringID, included-from LocationID (nullable), LibraryID (nullable), sort key.
- u8 file kind (1 design, 2 library, 3 library map, 4 include), bool appendSentinel,
  six reserved bytes.
- u64 line-directive count; that many 40-byte SourceLineDirective entries.
- u64 diagnostic-directive count; that many 24-byte SourceDiagnosticDirective entries.

A line-directive entry contains name StringID, written-name StringID, actual
line u64, prescribed line u64, level u8 (0–2), and seven reserved bytes. Actual
lines are nonzero and nondecreasing. A diagnostic entry contains name StringID,
byte offset u64, severity u8 (0 ignored, 1 note, 2 warning, 3 error, 4 fatal),
kind u8 (0 mapping, 1 waiver begin, 2 waiver end), and six reserved bytes.
Directive order is preserved. File content and line bounds are graph checks.
The zero-directive occurrence payload is 80 bytes.

MacroExpansion is 40 bytes: original, expansion-start and expansion-end
LocationIDs, macro-name StringID, bool isArgument and seven reserved bytes.
All four references are required. Macro argument names can reference an empty
string; they must not use a null StringID.

SourceLocation is 24 bytes: SourceID, byte offset u64, bool noLocation and seven
reserved bytes. For an ordinary position noLocation is false and SourceID is
nonzero. For the special NoLocation value noLocation is true and SourceID and
offset are both zero. An absent location uses LocationID zero, not a record.
Offset representability and bounds are checked during graph validation.

SourceLibrary has name StringID, signed priority i32, bool isDefault, three
reserved bytes, u64 include-directory count and that many nonzero StringIDs.
SourceRoots has a u64 count and that many nonzero SourceIDs, preserving order
and duplicates. Library canonicalization belongs to the receiving Compilation.

Payload validation allocates no arrays. Decoders own their results, bound counts
by remaining bytes before allocating, and default to one million array entries
per payload (shared across both occurrence arrays). Existence and target-category
checks against the index, aggregate budgets, and source graph construction are
additional required steps; valid payloads alone do not establish valid imports.
The schema now describes fixed-layout directive structures and typed references.
The generator validates those descriptions and includes them in the schema digest;
actual payload codecs remain explicit C++ implementations tested against fixtures.

## Registered record table writer

writeRecordTables accepts borrowed RecordInput payloads and uses the production
registry to choose section and domain. It preflights byte/count budgets, emits
all 17 required tables, canonicalizes addressable record order and constructs
all OBJECT_INDEX entries. Service records are excluded from the index. The
writer reuses readRecordTables to check payloads, cardinalities, duplicate IDs
and the resulting index before returning owning bytes. The current implementation
also repeats envelope/checksum validation; performance has not yet been measured.
It neither publishes files nor validates cross-record graphs or RegisteredUnit
semantics. The source-record test image is a partial-schema fixture, not a
completed compiled-unit artifact.

## Binary source-component assembly and reading

encodeSourceGraph converts the normalized source graph into owned records. It
interns exact strings, source blob bytes and logical positions deterministically
in traversal order; equal byte blobs do not merge file occurrences. Callers can
supply additional positions for token/syntax/diagnostic fixups and receive their
LocationIDs. SourceNoLocation uses the explicit location-record flag, never a
special wire SourceID. The internal graph's UINT64_MAX sentinel is not a wire
identity restriction.

decodeSourceGraph validates an image using the registered record reader, resolves
source-component edges by their declared ID domains, and normalizes dependencies
iteratively. Wire IDs can be sparse, forward-referencing and span the full nonzero
u64 range. Cycles, missing references, invalid metadata and source bounds fail.
Referenced blob/string copies and array counts are budgeted before materialization.
The returned graph, library descriptions and location maps own their data; the
input bytes can be discarded immediately. Restoration then uses the existing
SourceManager hooks with receiving Compilation-owned library objects. Paths are
metadata and are not opened for ordinary source restoration.

This component requires a SourceRoots record but does not validate UnitMetadata,
UnitState, compiler compatibility or semantic objects. Its partial-schema images
must not be presented as complete .slcu artifacts. Source and syntax readers now share RecordTableView to avoid repeated validation
within component decoding. A whole-unit reader and performance study remain
required before claiming a completed or accelerated pipeline.

## Binary syntax-component assembly and reading

SyntaxGraphCodec adds integer, syntax, token and trivia records to the source
component, sharing strings and locations. EncodedSyntaxGraph returns root IDs and
string/location remappings for enclosing metadata. Roots are not yet persisted by
a tree/unit metadata record, so this is not a standalone compiled-unit artifact.

The reader uses domain-specific wire-to-local maps and resolves forward references
before validating graph shapes, node categories, parent reciprocity, cycles and
resource limits. It owns decoded text and values; the image storage may be released
before restoring native objects. Deterministic re-encoding and sparse IDs are tested.
No parsing or semantic construction occurs in this component restore path.

## Nested parser and preprocessor metadata payloads

MetadataRecords encodes nested metadata fields explicitly in little-endian order.
These payload layouts are tracked in slcu-schema.json and affect its digest, but
are not standalone record kinds. The enclosing tree/unit service record still
needs implementation. Native object memory is never written.

Parser metadata starts with flags u32 (defparam=1, bind=2), zero u32 and nonzero
EOF TokenID u64. A count u64 precedes 40-byte node metadata entries: SyntaxID u64,
default-nettype and unconnected-drive wire TokenKind codes u32 each, cellDefine
and hasTimeScale bytes, six zero bytes, then base unit/magnitude and precision
unit/magnitude u32 each. Units use the committed TimeUnit map; magnitudes are
1, 10 or 100. All four fields are zero if hasTimeScale is false. Three counted
SyntaxID arrays follow, for declarations, references and enum types.

Preprocessor metadata contains four sequential counted arrays: defined macro
SyntaxIDs; 32-byte includes (SyntaxID, StringID path, nullable SourceID, isSystem
byte, seven zero bytes); 16-byte macro references (usage/undef SyntaxID and
active-definition SyntaxID); and ordered nonzero SourceIDs. Include paths use the
common string table, including exact embedded NUL bytes if present.

Validators do not allocate counted arrays. Decoders preflight the complete nested
payload with an item budget before materializing arrays, reject trailing data and
resolve include strings with a cumulative copied-text budget. Graph reference
existence, target categories and full-unit combined budgets remain the surrounding
reader's responsibility. The whole-unit compatibility manifest is still pending.

## Tree metadata service records

Registered kind 12, SyntaxTreeMetadata, is a singleton service record in METADATA
with recordId zero. Its payload is root SyntaxID u64 (required), library LibraryID
u64 (nullable), isLibraryUnit byte, seven zero bytes, parser payload length u64,
and the nested ParserMetadata bytes. Registered kind 13, PreprocessorMetadata,
is a singleton service record in PREPROCESSOR with recordId zero and the nested
preprocessor layout described above. These service records are excluded from
OBJECT_INDEX. Their cardinality is zero-or-one in the component registry; the
tree component reader requires exactly one of each.

SyntaxTreeMetadata is not the final UnitMetadata compatibility/checkpoint record,
and neither service record replaces UnitState or CompilationUnitSymbol. Images
containing only these components remain incomplete compiled units. Diagnostics
and options are not yet represented by these records.

SyntaxTreeGraph reads both records from one validated RecordTableView and obtains
the root from the image. SyntaxGraph decoding then normalizes the source/syntax
closure; tree/parser/preprocessor IDs use the same domain-specific maps. Include
path strings resolve through that graph's common string table. Concrete metadata
reference categories and file-only preprocessing source references are validated
before any native buffers or nodes are published. Root and library IDs can be
sparse or span the full nonzero u64 range. Limits remain component budgets;
a complete aggregate unit memory/edge budget is still required.

## Syntax options service record

Kind 14, SyntaxOptions, is a singleton zero-ID service record in METADATA. The
tree component reader requires it, including an eight-byte empty-presence payload
when no syntax option types were supplied. Presence u32 uses lexer=1,
preprocessor=2 and parser=4; a zero u32 follows. Present blocks occur in that order
with no native struct layout or pointer data.

Lexer block: maxErrors u32, LanguageVersion code u32, flags u32 (legacy protect=1,
macro trailing space=2), zero u32, group count u64. Each group contains name StringID
u64 and comment count u64. Each comment is directive StringID u64, handler code u32,
zero u32 and endRegion StringID u64. Groups/directives are unique and sorted by
resolved text, not by arbitrary wire IDs.

Preprocessor block: maxIncludeDepth u32, language code u32, flags u32 (missing
protected scope end=1), zero u32, predefineSource StringID u64. Four sequential
counted StringID arrays hold predefines, undefines, UTF-8 include paths and ignored
directives. A counted array of (pattern StringID u64, keyword code u32, zero u32)
follows. Ordered arrays retain duplicates and precedence; ignored directives are
unique and sorted. Parser block is maxRecursionDepth u32 and language code u32.
All string references are required nonzero IDs, including empty strings.

The allocation-free structural validator checks all framing, enum codes, flags,
reserved bytes and counts. Decode preflights the complete payload before arrays,
resolves strings with cumulative text/path budgets, then validates sorted keys.
Include paths use UTF-8 conversion into native filesystem paths without opening
files. All strings share RecordStringTable with source/syntax/preprocessor records.
Tree restoration builds the saved Bag in the common arena; callers no longer
supply a replacement options Bag. Diagnostics and semantic unit state are pending.

## Diagnostic service payload

Diagnostics (kind 15, section 12, no object identity) is a singleton service
record. All counts and IDs below are little-endian u64. It contains a node count,
that many variable-size nodes, a root count and ordered one-based root indices.
Notes are ordered one-based indices into the same node array, with unique value
ownership. They do not consume ObjectIDs.

Each node contains code StringID; phase u8 (1 Syntax, 2 RegisteredUnit);
hasCoalesce u8; six zero bytes; nullable LocationID; nullable 16-byte Object
Reference for the symbol; coalescing count; argument count and arguments; range
count and pairs of nullable LocationIDs; note count and note indices. An absent
coalescing count has a zero payload. Syntax covers completed lexical,
preprocessing and parsing work; phase identifies the checkpoint stage, not
severity. Notes retain their own phase fields.

Arguments are 24 bytes: tag u8, seven zero bytes, and 16 payload bytes. Tags are
1 StringID, 2 signed integer bits, 3 unsigned integer, 4 character byte, 5 ValueID,
6 nonnull Object Reference naming a Type. Scalar arguments use the first eight
payload bytes and zero the remaining eight. Char values must fit u8; signed
integers preserve the full two's-complement bit pattern. String and Value IDs are
required. Type references retain LOCAL/BUILTIN/EXTERNAL tags.

Framing preflight does not allocate counted arrays or invoke string resolvers.
Owning decode resolves strings within a cumulative text budget, checks diagnostic
names against generated KnownCodes, checks the trusted builtin catalogue and
validates root/note ownership, reachability and depth. Native target kinds and
all referenced object/value/location identities remain the responsibility of
the enclosing unit reader before publication. Container framing alone does not
establish these cross-record invariants. Complete tree/unit integration and
warning-policy replay remain unfinished.

## Constant values

Integer constants reuse IntegerValue (kind 2) and its two-plane SVInt payload.
Other ConstantValue variants use kind 16 in VALUES, sharing the Value ID domain.
Their payload is tag u8, hasActiveMember bool, six zero bytes, scalar bits u64,
StringID u64, childCount u64 and required child ValueIDs.

Tags are 1 invalid, 3 real, 4 shortreal, 5 null handle, 6 elements, 7 string,
8 associative map, 9 queue, 10 union, 11 unbounded. Tag 2 is not accepted in this
payload. Real stores IEEE754 bits; shortreal uses the low 32 bits. Queue stores
its native maxBound in low 32 bits. Union stores its optional active member index
in low 32 bits and preserves absent versus present zero. Other scalar bits and
inactive fields are zero. Only strings have a nonzero StringID. Invalid, null,
unbounded, strings and real values have no children. Elements and queues retain
ordered children. Map children are default value followed by ordered key/value
pairs; union has exactly one value child.

The native codec rejects empty CopyPtr storage for map/queue/union: it is not a
SystemVerilog null handle and cannot be copied safely by native ConstantValue.
Map decoding rejects duplicate or out-of-order keys instead of silently merging
entries. Queue decoding preserves its stored bound and elements without executing
resizeToBound. No type evaluation or string-to-number conversion is used. Record
framing validates tags, inactive fields, counts and required identities before
allocation; the enclosing value graph reader must still reject cycles and bound
total expanded value storage and depth before invoking native child resolvers.

### DeclaredType record (kind 17)

Section 7 uses ObjectID for an embedded declared-type identity. The 120-byte payload
starts with flags u32, override index u32 (less than 2^30), hasLink bool,
initializer state u8 (1 unresolved, 2 absent, 3 expression) and six zero bytes.
Five 16-byte Reference structures follow: required local owner, nullable type,
nullable link, initializer (required iff state 3) and nullable dimension container.
The tail has three u64 IDs: type syntax, initializer syntax and initializer location.
The dimension container is an Object reference, not a SyntaxID: SyntaxList is not a
SyntaxNode. Its graph identity must preserve any alias to an embedded syntax field.
A link excludes type syntax; inactive link/initializer references must be NULL.
Flags 0..19 have the explicit meanings listed in slcu-schema.json. Other bits are
rejected. Builtins are permitted for the type reference only, with trusted registry
validation at decode. Native target kinds, link cycles and graph ownership must
be validated by the semantic graph reader; payload validity alone is insufficient.

### VariableDimensions record (kind 18)

Section 7/Object identifies a SyntaxList of variable dimension nodes. The prefix
is storage u8 (1 syntax field, 2 owned), three zero bytes, field ordinal u32,
owner SyntaxID u64 and element count u64. A field anchor requires its owner and
zero elements; its ordinal selects a generated field of exactly
SyntaxList<VariableDimensionSyntax> type. The restored pointer aliases that field.
Owned storage has zero owner/field and is followed by ordered, required dimension
SyntaxIDs; an empty list is valid. Graph collection preserves identity and discovers
embedded fields through generated accessors before assigning container ObjectIDs.

### Common symbol payload

Concrete semantic symbol records embed CommonSymbol; it has no independent record
kind or identity. Its header is kind u32 (explicit SymbolKind code; Unknown rejected),
zero u32, required name StringID u64, location LocationID u64, syntax SyntaxID u64
and attribute count u64. Ordered 16-byte Reference entries identify Attribute
objects and permit LOCAL or EXTERNAL only. Empty names still have a StringID.
Parent/member order and kind-specific data must be provided by the corresponding
concrete record and scope state. A known SymbolKind code does not establish support
for that kind's complete restore factory or checkpoint representation.

### Attribute record (kind 19)

Section 7/Object stores an AttributeSymbol. A u64 byte length precedes a CommonSymbol
payload whose SymbolKind must be Attribute. Three 16-byte Reference structures
follow (symbol context, scope context, lookup scope), then expression SyntaxID u64,
cached ValueID u64, lookup index u32 and four zero bytes. An expression requires
exactly one symbol/scope context; an absent expression requires a value and neither
context. A resolved attribute can retain both its expression/context and cached
value. References are remapped before native restoration; scope/expression/value
kinds and destination ownership still require semantic graph validation.

### ScopeState record (kind 20)

Section 11 stores repeatable service records with zero record ID. A required
LOCAL/BUILTIN owner Reference identifies the scope's symbol. Flags u32 and zero u32
follow; bits 0..5 denote needsElaboration, needsPrepass, isUncacheable,
hasModportExports, hasImports and hasForceElaborated (the last requires hasImports).
Four counted collections follow: members (Reference, index u32, zero u32), names
(StringID, Reference), wildcard imports (Reference), and imported names (StringID,
Reference). Members/import directives are local; name targets may be local,
external or registered builtins. All references are Object-domain and required.
Member order preserves zero/equal indices but rejects decreasing indices. Maps are
ordered by resolved string bytes, not StringID. Import collections must be empty
without hasImports. Graph validation must enforce one state per owner, validate
member/import native kinds and ownership, and reconcile roots when merging units.

### CompilationUnit record (kind 21)

Section 7/Object stores a CompilationUnitSymbol. A u64 byte length precedes a
CommonSymbol payload with kind CompilationUnit. A required Library-domain
Reference follows, then flags u32 and zero u32. Flag bits 0..4 denote usesTimeScale,
anyMembers, hasTimeScale, hasUnitsRange and hasPrecisionRange. Two eight-byte time
values follow (explicit TimeUnit u32 and magnitude u32, one of 1/10/100), then
four LocationIDs for the units and precision range endpoints. Absent time/range
fields are zero-filled; a present range may have zero endpoints, preserving the
native optional state. The minimum payload size is 120 bytes.

The native bridge resolves the receiving library, locations, syntax and attributes,
then uses the raw unit factory and common symbol adapter. It does not insert std
imports, scan syntax, populate members or register the unit in Compilation. Those
edges and publication are separate scope and compilation graph phases. Library
canonicalization and whole-image reference closure remain graph responsibilities.

### Embedded parameter declaration payload

DefinitionSymbol::ParameterDecl uses ParameterDeclaration rather than a standalone
ParameterSymbol record. The prefix contains kind u8 (1 syntax value, 2 syntax type,
3 given value, 4 given type), isLocal and isPort bools, and five zero bytes. Four
u64 IDs follow: required name StringID, nullable location, declaration syntax and
declarator syntax. Two 16-byte Object references store type and initializer; then
u64 attribute count and required AttributeInstanceSyntax IDs. Minimum size is 80
bytes. Syntax variants require both syntax IDs and null native references. Given
variants require zero syntax IDs. Given value requires a type, and an initializer
unless it is a non-local port parameter. Given type permits a missing type only
for a non-local port parameter and never has an initializer. Types may be trusted
builtins; initializers must be local or external expressions. Native restoration
checks syntax classes and type referents; expression lookup is a typed resolver.

### Definition record (kind 22)

Section 7/Object stores DefinitionSymbol state. A u64 common byte length and
CommonSymbol of kind Definition precede four References: required parent scope,
required default net type, required Library, and nullable SyntaxTree Object identity.
The tree reference permits local/external identities and is not a root SyntaxID.
Index, DefinitionKind, VariableLifetime and UnconnectedDrive use u32 fields; the
latter three use explicit schema enum codes. Flags u32 contain cellDefine,
hasNonAnsiPorts and hasTimeScale in bits 0..2, followed by zero u32. Two time values
use the shared TimeUnit/magnitude layout (zero when absent). Nullable port-list and
extern-header SyntaxIDs follow.

Three u64-counted collections complete the record: length-prefixed embedded
ParameterDeclaration payloads, required modport StringIDs, and bind directives.
Each bind stores four SyntaxIDs (required directive, nullable config rule, config
block and instantiation definition), isNewConfigRoot bool, seven zero bytes, then
a counted list of required Library References. Empty Definition payloads occupy
192 bytes. Decoder maxEntries is shared across common attributes, parameters,
parameter attributes, modports, bind directives and their libraries. Resolved
modport names must be sorted uniquely; native reference kinds, canonical libraries,
SyntaxTree identity and ownership are semantic graph checks, not framing checks.

DefinitionCodec captures native definitions without invoking parameter binding or
forcing scope elaboration. It preflights aggregate entry/name limits, interns typed
edges and preserves declaration order. Restore resolves a receiving parent scope,
NetType, canonical library, independent SyntaxTree identity and parameter referents;
checks module/port/header, bind/configuration/target syntax classes and unique sorted
modport names; then uses the existing raw DefinitionSymbol factory. Common symbol
attributes are retained through Compilation's attribute table. The returned owned
definition is adopted only through the existing registry restoration after its
indexes are validated. Whole-graph identity collection, cycles and transactional
publication remain the responsibility of the complete importer.

### Fixed builtin symbol catalogue

BuiltinSymbol assigns explicit Object-domain codes in the schema: Root=1, Std=2;
base types=100..122; signed scalars and canonical unsigned predefined integers=
130..134; net types=200..213; gate primitives=300..325; top-level std declarations=400..404; checked gate
ports use explicit codes in 1000..1201. The public code enum and
schema mapping pin these values independently of native SymbolKind, SyntaxKind,
TokenKind or primitive enums. Unknown codes and wrong reference tags/domains are
rejected. The catalogue obtains canonical types through Compilation or its existing
shared Builtins registry, and obtains per-Compilation root/std/net/gate objects from
the receiving Compilation. Raw root access uses the native snapshot adapter and
does not call Compilation::getRoot or finalize.

This catalogue contains 141 symbols. Gate ports use fixed owner/ordinal selectors
that validate the native gate kind, port count, direction and parent scope. Top-level
std declarations use non-elaborating name-map lookup with expected kind and owner.
Deeper std objects, generic specializations, system subroutines/methods and extension
providers still require checked selectors
or provider descriptions; they are not classified as builtin by this catalogue.
The dynamically cached getUnsignedIntType result is not confused with the shared
predefined UInt object. Structural type canonicalization remains separate work.

### Builtin callable catalogue

BuiltinSubroutine pins 353 Object-domain codes (10000..10352) for the existing
229 global system subroutines and 124 methods. Descriptors identify the registered
KnownSystemName and spelling, and the receiver SymbolKind for methods. The receiving
Compilation must return the same canonical object as the native shared Builtins
registry. Missing/changed entries, duplicate identities and registry cardinality
mismatches are rejected. No implementation or function pointer is written to wire.
Methods with equal names on different receiver kinds retain distinct identities.

ObjectTable includes SystemSubroutine as a separate native category and accepts
only pre-bound builtin/provider references for non-null callable pointers. A custom
callback cannot silently become a local object. This guard does not implement the
external provider contract or its fingerprint; that remains importer/exporter work.

### Addressable SyntaxTree and owner-qualified state

Kind23 SyntaxTree is an Object-domain record in section7. Its 24-byte payload is
required root SyntaxID u64, nullable LibraryID u64, isLibraryUnit bool and seven
zero bytes. Tree identity is independent of root syntax identity: two tree objects
may refer to the same root and retain different metadata or library-unit flags.

Kinds24..27 are repeatable ID0 service records: TreeParserState (section1),
TreePreprocessorState (section5), TreeOptionsState (section1) and
TreeDiagnosticState (section12). Each stores required local owner ObjectID u64,
body byte length u64 and the existing parser/preprocessor/options/diagnostic body.
Thus state stays in its designated section and reuses the established typed codecs.
The state reader borrows the body and enforces the caller's byte limit.

indexSyntaxTrees requires one record of every state kind per tree, validates local
tree ownership, root and library existence, and rejects duplicate/missing/orphan
states. It returns record indices for decoding against shared graph resolvers.
This indexing is not complete metadata-edge validation or native restoration.
Existing singleton tree-component codecs remain component helpers; the complete
semantic importer must use addressable trees and shared source/syntax identities.

## Variable objects

Variable (kind28, section7, Object domain) stores a length-prefixed CommonSymbol
restricted to SymbolKind::Variable, required embedded DeclaredType ObjectID, u32
VariableLifetime code, six explicit variable flag bits, and a u64 port-backreference
count followed by required Object references in native list order. Flag bits0..5
are Const, CompilerGenerated, ImmutableCoverageOption, CoverageSampleFormal,
CheckerFreeVariable and RefStatic. Other bits, null declared-type IDs, unknown
lifetime codes, truncated/trailing data and invalid references are rejected.
Attribute and port counts share the decoder's entry budget. The framing validator
checks port reference shapes without allocating their vector; builtin references
require the trusted catalogue when decoded.

The declared-type ID designates the variable's existing embedded object. The graph
restorer must register that exact address and check its DeclaredType record's parent
edge before applying state; allocating another DeclaredType would break identity.
VariableCodec allocates the ordinary variable without syntax scanning or type
resolution, restores common fields and flags, and leaves scope publication and
declared-type fixups to their graph phases. Port backreferences are applied after
scopes and ports exist, checking all targets before insertion and preserving list
order (including repeated references). Variable subclasses require their own codecs.

## Package imports

PackageImport (kind29, section7, Object domain) contains a length-prefixed
CommonSymbol (ExplicitImport or WildcardImport), required package-name StringID,
explicit-import-name StringID (zero for wildcard), an initialized byte, seven zero
bytes, and nullable package/imported Object references. Uninitialized records must
have neither cached edge. An imported symbol requires a cached package and an
explicit import. An initialized record with null package represents a completed
failed lookup; explicit imports may also retain a package with a missing member.

ImportSnapshotAccess reads and restores native caches directly through narrow friend
access. Strings are copied into Compilation storage, cached packages are checked
against the receiving Compilation, and common syntax/attributes use SymbolSnapshot.
Neither importedSymbol(), package() nor getPackage() is invoked by capture/restore.
Deferred imports remain deferred; already failed imports retain the failed cache and
therefore do not repeat lookup or issue a second diagnostic. Original raw diagnostics
remain the responsibility of the complete Compilation checkpoint graph.

## Deferred scope members

DeferredMember (kind30, section7, Object domain) contains a length-prefixed
CommonSymbol restricted to DeferredMember and a required SyntaxID for the deferred
operation. This node is distinct from the optional common symbol syntax pointer;
the native placeholder normally leaves that common pointer null. ScopeState retains
the original member index, including its reserved interval and surrounding order.

DeferredMemberSnapshotAccess is implemented in Scope.cpp beside the private native
class. Restore allocates that same class and restores common symbol fields; it does
not call addMembers, addDeferredMembers, countMembers or an elaboration routine.
A shared accepted-kind predicate guards both native deferred insertion and restored
syntax. The normal Scope elaboration path later consumes the saved placeholder.
Whole-unit validation must still verify deferred-operation context and index capacity
against referenced syntax; a valid component record alone is not checkpoint validity.

## Packages and export caches

Package (kind31, section7, Object domain) stores a length-prefixed CommonSymbol,
required default NetType reference, VariableLifetime code, seven explicit flag bits,
optional time scale, ordered export-declaration SyntaxIDs, and two logical name maps.
Bits0..6 indicate hasExportAll, usesTimeScale, hasTimeScale, hasExports,
hasExplicitSymbols, hasWildcardPackages and resolved. Each map has a u64 count and
ScopeName entries (StringID plus Object reference). Absent maps are distinct from
allocated empty maps. Counts for attributes, declarations and both maps share one
entry budget. Unresolved maps cannot contain cached entries; absent export data has
no declarations, map flags or resolved flag.

PackageSnapshotAccess preserves the native ExportData object and map presence through
narrow friend access. Its common name-map helpers are shared with ScopeSnapshot.
Restore verifies syntax item kinds, map presence against declaration categories,
logical ordering, target kinds/ownership, limits, lifetime and time scale before
creating the package. It does not resolve exports, search package names, register the
package in Compilation, or rebuild its members. Scope and Compilation registration
remain separate graph phases; all cached edges must designate receiving objects.

Before registering a restored variable's embedded DeclaredType address,
indexVariables checks the variable's target record kind and the reverse parent
reference, then rejects any additional DeclaredType record claiming that variable.
It returns record indices and original ObjectIDs without assuming dense IDs. Variable
count and aggregate attribute/port entry budgets bound the pass. Other declared-type
owner kinds, reference closure and link cycles still require their graph validators;
this ownership index is not full RegisteredUnit validation.

DeclaredType link validation is iterative and keyed by sparse ObjectIDs. Every local
link must point to a DeclaredType record, including dormant links on cached types;
self-links are rejected to match the native restore adapter. The active dependency
chain follows a link only when that record has no cached type, matching getType().
Cycles in active local chains and chains beyond the configured depth are rejected.
Memoized tail depths enforce the total limit even when a shared tail was visited
previously. External links still require provider-graph validation, and this pass
does not validate parent ownership, cached Type targets or other semantic edges.


### Port symbol record

Kind45 (`Port`, section7, Object domain) contains length-prefixed CommonSymbol, four nullable
Object references (`internalSymbol`, cached `type`, `initializer`, `internalExpr`), external
LocationID, initializer SyntaxID, initializer LocationID, ArgumentDirection u32 and flags u32.
Flag0 denotes a null port and flag1 ANSI syntax; other bits are rejected. Cached expression
references require a cached type and cannot use builtin references. The internal symbol must
resolve to a ValueSymbol, cached type to Type and initializer syntax to ExpressionSyntax.
Native private caches are copied directly without calling lazy accessors. Value-to-port reverse
edges are stored in the value records and restored after scope parents, preserving list order.
Port has no embedded DeclaredType. MultiPort and InterfacePort remain separate pending kinds.


### Compilation registration (kind46)

CompilationRegistration is a section11 service record, recordId0, at most one per image.
Component images may omit it; complete-unit presence policy is enforced by the future unit
orchestrator. It is not a substitute for UnitMetadata or the remaining checkpoint state.
The little-endian payload is:

- u64 rootLength, followed by rootLength bytes of the existing ScopeState payload;
- u64 flags (bit0 anyElemsWithTimescales; remaining bits zero);
- five counted u64-ID lists, each u64 count then count IDs: units, retained trees, user packages,
  registered libraries, global instantiation strings;
- u64 metadataCount followed by metadataCount fixed64-byte entries.

Each metadata entry stores SyntaxID(u64), nullable local tree Reference(16 bytes), nullable
NetType Reference(16 bytes), flags(u32: bit0 cellDefine, bit1 timeScale present), UnconnectedDrive
code(u32), then four u32 time-scale components (base unit/magnitude, precision unit/magnitude).
Absent time scales have zero components. Tree references must designate retained trees.
The root owner is a trusted builtin scope reference, resolved to the receiving root by the typed
codec. Ordered root member references must equal the unit list. Each list contains unique nonzero
IDs; metadata syntax IDs are unique. Native kinds and registration name ordering require typed
resolution. The decoder shares an aggregate entry budget between root scope and outer lists.


### Definition registry (kind47)

DefinitionRegistry is a section8 service record with recordId0 and at most one occurrence. Its
payload starts with u64 ownedCount and ownedCount nonzero ObjectIDs in native ownership order.
Next are u64 nameCount and variable-size name entries: StringID(u64), nullable scope Reference
(16 bytes), hasNestedDefinition(u8), seven zero bytes, u64 definitionCount, and definitionCount
nonzero local ObjectIDs in their native lookup order. Targets are Definition or Primitive symbols.
Finally u64 syntaxCount precedes fixed32-byte entries: SyntaxID(u64), nullable scope Reference
(16 bytes), and owned Definition ObjectID(u64). Null scope denotes the root index.

Owned IDs, scoped name keys, scoped syntax keys and each name's target list must be unique. Syntax
index targets must be owned definitions. An empty root name entry requires the nested-definition
marker; a non-root name entry has exactly one target and the marker set. Typed resolution checks
scope categories, native names and exact syntax identity. Ownership transfer and registry merging
are not implied by decoding this service record.

### CompilationSyntaxState (kind48)

Section11, service record with recordId0 and component cardinality0..1. Registered graph imports
require exactly one. It stores three count-prefixed arrays; counts share the reader's aggregate
entry budget. The minimum payload is24bytes.

- Extern definitions: StringID name (8), required Object scope Reference (16), SyntaxID (8).
  Unit-level extern declarations use the receiving root's explicit builtin reference.
- Out-of-block declarations: StringIDs className and declName (8 each), required Object scope
  Reference (16), declaration SyntaxID and ScopedName SyntaxID (8 each), saved nonzero SymbolIndex
  (u32), used boolean (u8), zero padding (3). Entry size56bytes.
- Reference usage: SyntaxID (8), flags (u8: read bit0, written bit1, at least one set), zero padding
  (7). Entry size16bytes.

Duplicate scoped name keys and duplicate reference-usage SyntaxIDs are invalid. Typed restoration
also checks receiving scope ownership, actual syntax categories and declaration/name identities.
Hash-table iteration order is not stored; capture orders entries using names and shared identities.
Restoration publishes saved maps directly and does not repeat extern matching, declaration checks,
or reference-discovery walks. This record does not represent the remaining Compilation checkpoint.

### CompilationDiagnosticState (kind49)

Section12, service record with recordId0 and component cardinality0..1. Registered graph import
requires one. Prefix fields are numErrors(u64), typoCorrections(u32), flags(u32: diagsDisabled bit0,
sawFatalError bit1), bodyLength(u64), followed by an existing DiagnosticState payload. Unknown flag
bits, trailing bytes and invalid nested framing reject. Typed decode requires RegisteredUnit phase
for every node; the syntax stage remains in each tree's diagnostic service.

Diagnostics are uncoalesced and preserve order within each code/location group. Native restore
recomputes the number of unique intrinsic error groups and checks it against numErrors before
publishing. Names/codes, locations, symbol/type references, constant arguments, ranges and notes
use the shared domains and structured diagnostic codec. This service does not serialize formatted
messages or freeze the final DiagnosticEngine warning mapping.

EnumValue (kind50, Object / AST) uses the common symbol prefix followed by its
embedded DeclaredType ObjectID, nullable LOCAL/EXTERNAL EnumDeclaration reference,
nullable cached ValueID, and counted ordered Port references. A cached Invalid value
has a nonzero ValueID and is distinct from deferred evaluation.

EnumDeclaration (kind51, Object / AST) stores EnumType SyntaxID, required scope
reference, nullable shared DeclaredType ObjectID, and counted ordered EnumValue IDs.
The shared type exists exactly when the value list is nonempty. Values are unique
and distinct from the shared type; typed restoration validates the first value as
its parent, the EnumValues flag, exact syntax identity and every embedded type's
link to the shared object. The descriptor is a native non-Symbol object, with its
own ObjectTable identity. The registered graph allocates shared types and descriptor
shells before field fixups and publishes the compiler's enum index separately.

TransparentMember (kind52, Object / AST) stores CommonSymbol and one required wrapped
Symbol reference. Its target is an immutable constructor prerequisite; receiving
allocation orders local chains topologically and rejects cycles, missing targets
and excessive depth. Common parent/index and scope membership remain separate.

CompilationEnumState (kind53, service / section11) has recordId0 and cardinality0..1;
registered import requires one. Its payload is a u64 count followed by sorted unique
EnumDeclaration ObjectIDs. It covers every local descriptor, including descriptors
with no values. Missing, duplicate, dangling or incomplete indexes reject import.

EnumType (kind54, Object / TYPES) stores CommonSymbol, required canonical self and
base Type references, then u32 systemId, bitWidth, flags and zero padding. Flags are
signed bit0 and four-state bit1; other bits are zero. systemId is positive and fits
native int; bitWidth is at most SVInt::MAX_BITS, including zero for erroneous bases.
The immutable base reference participates in the existing topological allocation
pass. Scope members and parent/index links use the normal shared scope records.
Restoration does not allocate a new nominal ID; compilation counter publication is
separate required state and must prevent collisions with subsequently created types.

CompilationTypeState (kind55, service / section11) has recordId0, cardinality0..1,
and a fixed16-byte payload: nextEnumId, nextStructId, nextUnionId and zero padding,
all u32. Registered import requires one. Counters are positive native int values;
local nominal IDs must be unique within their category and less than its counter.
Unused allocation gaps are retained. The receiving compilation must have unused
counters; graph restoration publishes saved counters without replaying constructors.
Struct and union record coverage remains separate from preserving these counters.
Shared graph limits also bound each category's allocation history (`nextId - 1`)
through maxNominalIds, default1,000,000. This is separate from the number of reachable
wire objects, so valid gaps remain representable within an explicit resource bound.

Array type records56..61 occupy TYPES and share CommonSymbol followed by required
canonical-self and immutable element-Type references. Each concrete kind validates
its own SymbolKind and exact tail; tails are not interchangeable:

- PackedArrayType(56): left/right i32, bitWidth u32, flags u32 (signed bit0,
  four-state bit1). Width is bounded by SVInt::MAX_BITS; other flag bits are zero.
- FixedSizeUnpackedArrayType(57): left/right i32, selectableWidth and bitstreamWidth u64.
- DynamicArrayType(58): no additional fields.
- DPIOpenArrayType(59): isPacked u32 (0 or1), zero u32 padding.
- AssociativeArrayType(60): nullable index-Type reference; null preserves wildcard indexing.
- QueueType(61): maxBound u32, zero u32 padding.

Array element references use the shared topological allocation pass. Mutable index
references and saved integral/width fields are applied after identities exist, without
resolving aliases or recalculating properties. Signed endpoints use explicit two's
complement encoding. These records do not replace compilation interning-cache state.

CompilationVectorState (kind62, service / section11, recordId0, cardinality0..1)
is required by registered import. Its payload is a u64 count followed by16-byte
entries: native cache key u32, zero u32, required local PackedArrayType ObjectID u64.
Keys are strictly increasing. The low24 bits hold a nonzero width; the high bits
hold signed, four-state and reg flags, with reg requiring four-state. Unknown flags
reject. Native publication validates the matching range `[width-1:0]`, integral
fields and exact builtin scalar element identity. Entries seed graph discovery even
when their types have no declaration references. Import restores the existing cache
identities without calling the allocating Compilation::getType path.

Field (kind63, AST) reuses the variable record prefix (CommonSymbol, embedded
DeclaredType identity, lifetime, flags and ordered port backrefs), followed by
bitOffset u64, fieldIndex u32 and the existing RandMode wire code u32. Shared
DeclaredType ownership validation applies in both directions.

Struct/union types64..67 occupy TYPES and own Scope records: PackedStructType,
UnpackedStructType, PackedUnionType and UnpackedUnionType respectively. All carry
CommonSymbol, required local canonical-self reference, positive systemId u32 and
flags u32 (signed bit0, four-state bit1, tagged bit2, soft bit3). Packed tails contain
bitWidth and tagBits u32; unpacked tails contain selectableWidth and bitstreamWidth
u64, fieldCount u64 and ordered unique Field references. Inapplicable flags and
fields reject; tagged and soft are mutually exclusive. Packed and unpacked structs
share the struct nominal sequence; both union forms share the union sequence.

CommonExpression is a shared payload prefix, not a standalone record: ExpressionKind
u32, zero u32, required Type Object reference, optional syntax/start/end/constant IDs
(u64 each), attributeCount u64 and ordered Attribute references. Null constant ID
means unevaluated; a nonzero ID can reference an invalid ConstantValue to retain a
cached failure. Explicit ExpressionKind codes cover41 native kinds; this does not
assert concrete record/factory support for those kinds. Attribute rules are shared
with CommonSymbol (local or external required Attribute references).

Literal expression records 68–74 occupy AST_OBJECTS and share a u64 byte length
followed by CommonExpression. Concrete tails are:

- IntegerLiteral (68): required integer ConstantValue ID u64, declared-unsized
  flag u32 (bit 0 only), zero u32.
- RealLiteral (69): IEEE double bits u64, preserving NaN payloads and signed zero.
- TimeLiteral (70): double bits u64, then base and precision TimeScaleValue pairs
  (TimeUnit wire code u32 and magnitude u32, each magnitude 1, 10 or 100).
- UnbasedLiteral (71): bit u32 (0, 1, 2 for X, 3 for Z), zero u32.
- NullLiteral (72) and UnboundedLiteral (73): no tail.
- StringLiteral (74): required processed and raw String IDs u64, followed by a
  required integer ConstantValue ID u64. String byte lengths are independently
  represented in the shared string table, including embedded NULs.

Each record requires the matching CommonExpression kind. Trailing bytes, unknown
flags, invalid padding, wrong value variants and unsupported common typed targets
are rejected. String integer storage and common cached values resolve through the
same Compilation-owned value table; expression IDs share the receiving object
table with symbols and declared types. Literal constructors consume restored data
without querying types or interpreting syntax. Other expression families still
require their own concrete records and restoration paths.

InvalidExpression (75, AST_OBJECTS) contains a u64 byte length followed by
CommonExpression, then one nullable child Expression reference (16 bytes). Its
common kind must be Invalid. Null child and an unevaluated cache are independent;
a nonnull cached value must contain an invalid ConstantValue, since this native
expression cannot evaluate successfully. The receiving expression graph validates
local child categories and orders children before parents. Shared children retain
one identity; cycles and configured depth/edge limits are rejected before semantic
allocation. Type/symbol references still use the common receiving object table.

NamedValue (76, AST_OBJECTS) contains a u64 byte length followed by CommonExpression
and a required ValueSymbol reference (16 bytes). Its common kind must be NamedValue.
Typed decoding rejects non-value symbols. The referenced symbol and the saved
expression type have independently preserved identities. The restore constructor
accepts both directly, before DeclaredType caches are restored, without performing
lookup or calling ValueSymbol::getType. Symbol links are not child-expression edges;
NamedValue is a leaf in expression child ordering.

## Additional expressions and patterns

The authoritative layouts and stable codes are in `scripts/slcu-schema.json`.
DataTypeExpression (77) has only its length-prefixed CommonExpression;
TypeReferenceExpression (78) adds a required referenced-type Object reference.
BinaryExpression (79) adds an operator code, zero reserved word, two required
expression references and operator start/end LocationIDs. UnaryExpression (80)
uses one operand instead. ConversionExpression (81) stores conversion kind,
the `isConstCast` flag, its required operand and implicit operator range.

ConditionalExpression (82) stores left/right expression references, operator
LocationID, independent `isConst`/`isTrue` bits, a zero reserved word and an ordered
predicate list. Each predicate is an expression reference and a nullable pattern
reference. Patterned conditions cannot have `isConst` set. Saved values and flags
are restored directly, including the uncached state of conditions with locals.

Patterns (83–88) use a length-prefixed 32-byte CommonPattern: kind, reserved zero,
SyntaxID and start/end LocationIDs. InvalidPattern adds a nullable child pattern;
WildcardPattern adds nothing; ConstantPattern adds an expression; VariablePattern
adds a PatternVar symbol; TaggedPattern adds a Field symbol and nullable child;
StructurePattern adds a count and ordered Field/pattern reference pairs. Constant
patterns require a saved successful expression constant. Import does not compute
a missing value. Expression and pattern child edges share a typed, bounded
topological ordering, preserving shared identities and rejecting cycles.

PatternVar (89) extends the variable layout with a nullable temporary successor
reference. DeclaredType, scope, index and common symbol state use the existing
graph fixups. Local temporary chains are checked for missing targets, cycles and
depth limits before allocation.

TaggedUnionExpression (90) contains length-prefixed CommonExpression, a required
Field reference and a nullable value-expression reference. With no attributes its
payload is 104 bytes. The value is a child-expression edge; the member uses the
shared symbol table. After type, DeclaredType and local-scope fixups, validation
checks the saved canonical tagged-union type and field ownership. A missing value
requires a cached void field type. Validation reads raw snapshots, and the ready
constructor does not bind syntax, resolve types or evaluate an initializer.

ConcatenationExpression (91) stores length-prefixed CommonExpression followed by
an operand count and ordered required expression references. Repeated references
retain their identity; zero operands preserves an empty queue concatenation.
ReplicationExpression (92) instead stores two required expression references:
the repetition count and concatenated operand. With no attributes these payloads
occupy `80 + 16 * operandCount` and 104 bytes, respectively. Neither codec evaluates
or reconstructs operands from syntax. The receiving compilation owns operand spans.

ElementSelectExpression (93) adds a warning flag word, zero reserved word and
required value/selector expression references to length-prefixed CommonExpression.
RangeSelectExpression (94) uses the second word for RangeSelectionKind (Simple=1,
IndexedUp=2, IndexedDown=3) and adds a required right-bound expression reference.
With no attributes the payloads are 112 and 128 bytes. Bit zero of the flag word
preserves the native already-warned state; all other bits must be zero. Restoration
uses ready constructors and restores the warning bit directly. Child ordering and
cycle/budget checks use the common expression graph. Source-free integration tests
compare values, AST and formatted diagnostics, including out-of-bounds selections.

MemberAccessExpression (95) contains length-prefixed CommonExpression followed by
required value-expression and resolved member-symbol references (104 bytes without
attributes). The member may be a value, constraint block or coverage member, matching
the native selector's result categories. The value participates in expression child
ordering; the member retains its symbol identity. After local scope fixups, field
accesses require the field's owning scope to match the saved canonical value type.
Import uses the ready native constructor with the saved result type, without name
lookup, syntax binding or lazy type resolution. Tests cover packed struct / union
fields, class properties, parenthesized selections and corrupt typed references.
