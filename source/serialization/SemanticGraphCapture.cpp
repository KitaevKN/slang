// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SemanticGraphCapture.h"

#include "CompilationSyntaxCodec.h"
#include "DefinitionRegistryCodec.h"
#include "DefinitionRegistrySnapshot.h"
#include "EnumTypeRecords.h"
#include "RecordValueTable.h"
#include "RegistrationCodec.h"
#include "StructUnionTypeRecords.h"
#include "SyntaxTreeGraph.h"

#include "slang/ast/Compilation.h"
#include "slang/ast/types/Type.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {

nonstd::expected<CapturedSyntaxTrees, std::string> captureSemanticGraph(
    const ast::Compilation& compilation, const SourceManager& manager, ObjectTable& objects,
    std::span<const BuiltinReference> builtins, const SyntaxGraphLimits& limits,
    const SemanticGraphRoots& roots) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (compilation.isFinalized() || compilation.isElaborated() ||
        (compilation.getSourceManager() && compilation.getSourceManager() != &manager))
        return fail("invalid semantic graph capture checkpoint");
    std::vector<const syntax::SyntaxNode*> nodes;
    std::vector<SourceLocation> locations;
    std::vector<const SourceLibrary*> libraries;
    std::vector<SyntaxTreeCaptureInput> trees;
    flat_hash_map<const syntax::SyntaxNode*, SyntaxId> syntaxIds;
    flat_hash_map<SourceLocation, LocationId> locationIds;
    flat_hash_map<const SourceLibrary*, LibraryId> libraryIds;
    uint64_t remaining = limits.maxObjects;
    auto consume = [&]() {
        if (!remaining)
            return false;
        remaining--;
        return true;
    };
    auto syntax = [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        if (auto it = syntaxIds.find(&node); it != syntaxIds.end())
            return it->second;
        if (!consume())
            return fail("semantic syntax discovery limit exceeded");
        SyntaxId id{nodes.size() + 1};
        syntaxIds.emplace(&node, id);
        nodes.push_back(&node);
        return id;
    };
    auto location = [&](SourceLocation value) -> nonstd::expected<LocationId, std::string> {
        if (value == SourceLocation{})
            return LocationId{};
        if (auto it = locationIds.find(value); it != locationIds.end())
            return it->second;
        if (!consume())
            return fail("semantic location discovery limit exceeded");
        LocationId id{locations.size() + 1};
        locationIds.emplace(value, id);
        locations.push_back(value);
        return id;
    };
    auto library = [&](const SourceLibrary& value) -> nonstd::expected<Reference, std::string> {
        if (auto it = libraryIds.find(&value); it != libraryIds.end())
            return localReference(it->second);
        if (!consume())
            return fail("semantic library discovery limit exceeded");
        LibraryId id{libraries.size() + 1};
        libraryIds.emplace(&value, id);
        libraries.push_back(&value);
        return localReference(id);
    };
    // Discovery bytes are discarded. Strings and constant values have no outgoing
    // AST/source edges; their final IDs are assigned after the syntax records.
    auto string = [](std::string_view) -> nonstd::expected<StringId, std::string> {
        return StringId{1};
    };
    auto value = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
        return ValueId{1};
    };
    auto tree = [](const syntax::SyntaxTree&) -> nonstd::expected<SyntaxTreeState, std::string> {
        return nonstd::make_unexpected("syntax tree must use the shared graph collector"s);
    };
    auto noAnchor = [](const DimensionList&)
        -> nonstd::expected<std::optional<SyntaxFieldAnchor>, std::string> { return std::nullopt; };
    SemanticCaptureContext discover{string, location, syntax,   library,
                                    value,  tree,     noAnchor, builtins};
    if (roots.syntax.size() > limits.maxEdges || roots.locations.size() > limits.maxEdges ||
        roots.libraries.size() > limits.maxObjects)
        return fail("semantic root limit exceeded");
    for (auto node : roots.syntax) {
        if (!node)
            return fail("null semantic syntax root");
        if (auto id = syntax(*node); !id)
            return fail(id.error());
    }
    for (auto loc : roots.locations) {
        if (auto id = location(loc); !id)
            return fail(id.error());
    }
    for (auto lib : roots.libraries) {
        if (!lib)
            return fail("null semantic library root");
        if (auto id = library(*lib); !id)
            return fail(id.error());
    }
    for (uint64_t id = 1; id <= objects.size(); id++) {
        if (objects.size() > limits.maxObjects)
            return fail("semantic object count limit exceeded");
        auto object = objects.getObject(ObjectId{id});
        if (!object)
            return fail("missing semantic capture object");
        if (auto ptr = std::get_if<const syntax::SyntaxTree*>(&*object)) {
            trees.push_back({ObjectId{id}, *ptr});
            continue;
        }
        auto records = captureSemanticObject(compilation, objects, ObjectId{id}, discover, limits);
        if (!records)
            return fail(records.error());
    }
    auto result = captureSyntaxTrees(manager, trees, nodes, locations, libraries, limits);
    if (!result)
        return fail(result.error());
    flat_hash_map<const DimensionList*, SyntaxFieldAnchor> anchors;
    for (auto& [node, id] : result->syntaxIds) {
        auto fields = getSyntaxFields(node->kind);
        if (!fields)
            return fail("missing syntax field descriptors");
        for (size_t i = 0; i < fields->size(); i++) {
            if (auto list = getDimensionField(*node, uint32_t(i)))
                anchors.emplace(list, SyntaxFieldAnchor{node, uint32_t(i)});
        }
    }
    auto strings = RecordStringTable::create(result->records, limits.maxObjects, limits.maxBytes);
    auto values = RecordValueTable::create(result->records, getTreeValueLimits(limits));
    if (!strings)
        return fail(strings.error());
    if (!values)
        return fail(values.error());
    auto intern = [&](std::string_view text) { return strings->intern(text, result->records); };
    auto internValue = [&](const ConstantValue& constant) {
        return values->intern(constant, *strings, result->records);
    };
    auto resolveSyntax =
        [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        auto it = result->syntaxIds.find(&node);
        if (it == result->syntaxIds.end())
            return fail("undiscovered semantic syntax edge");
        return it->second;
    };
    auto resolveLocation = [&](SourceLocation native) -> nonstd::expected<LocationId, std::string> {
        if (native == SourceLocation{})
            return LocationId{};
        auto it = result->locationIds.find(native);
        if (it == result->locationIds.end())
            return fail("undiscovered semantic location edge");
        return it->second;
    };
    auto resolveLibrary =
        [&](const SourceLibrary& native) -> nonstd::expected<Reference, std::string> {
        auto it = result->libraryIds.find(&native);
        if (it == result->libraryIds.end())
            return fail("undiscovered semantic library edge");
        return localReference(it->second);
    };
    auto anchor = [&](const DimensionList& list)
        -> nonstd::expected<std::optional<SyntaxFieldAnchor>, std::string> {
        auto it = anchors.find(&list);
        if (it == anchors.end())
            return std::nullopt;
        return it->second;
    };
    SemanticCaptureContext context{intern,         resolveLocation, resolveSyntax,
                                   resolveLibrary, internValue,     tree,
                                   anchor,         builtins};
    const auto count = objects.size();
    for (uint64_t id = 1; id <= count; id++) {
        auto object = objects.getObject(ObjectId{id});
        if (!object)
            return fail("missing discovered semantic object");
        if (std::holds_alternative<const syntax::SyntaxTree*>(*object))
            continue;
        auto records = captureSemanticObject(compilation, objects, ObjectId{id}, context, limits);
        if (!records)
            return fail(records.error());
        if (objects.size() != count)
            return fail("semantic graph changed during capture");
        for (auto& record : *records)
            result->records.push_back(std::move(record));
    }
    return result;
}

nonstd::expected<CapturedSyntaxTrees, std::string> captureRegisteredGraph(
    const ast::Compilation& compilation, const SourceManager& manager, ObjectTable& objects,
    std::span<const BuiltinReference> builtins, const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (objects.size())
        return fail("registered graph capture requires a fresh local object table");
    std::vector<const syntax::SyntaxNode*> nodes;
    std::vector<const SourceLibrary*> libraries;
    flat_hash_map<const syntax::SyntaxNode*, SyntaxId> syntaxIds;
    flat_hash_map<const SourceLibrary*, LibraryId> libraryIds;
    std::vector<OwnedRecord> discoveryStrings;
    auto strings = RecordStringTable::create({}, limits.maxObjects, limits.maxBytes);
    if (!strings)
        return fail(strings.error());
    auto intern = [&](std::string_view text) { return strings->intern(text, discoveryStrings); };
    auto symbol = [&](const ast::Symbol& value) { return objects.reference(&value); };
    auto tree = [&](const syntax::SyntaxTree& value) { return objects.reference(&value); };
    auto syntax = [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        if (auto it = syntaxIds.find(&node); it != syntaxIds.end())
            return it->second;
        if (nodes.size() >= limits.maxObjects)
            return fail("registration syntax root limit exceeded");
        SyntaxId id{nodes.size() + 1};
        syntaxIds.emplace(&node, id);
        nodes.push_back(&node);
        return id;
    };
    auto library = [&](const SourceLibrary& value) -> nonstd::expected<Reference, std::string> {
        if (auto it = libraryIds.find(&value); it != libraryIds.end())
            return localReference(it->second);
        if (libraries.size() >= limits.maxObjects)
            return fail("registration library root limit exceeded");
        LibraryId id{libraries.size() + 1};
        libraryIds.emplace(&value, id);
        libraries.push_back(&value);
        return localReference(id);
    };
    RegistrationCaptureContext discover{{symbol, intern, builtins}, syntax, tree, library};
    auto registration = captureRegistration(compilation, discover, limits.maxEdges,
                                            limits.maxBytes);
    if (!registration)
        return fail(registration.error());
    auto definitions = DefinitionRegistrySnapshotAccess::capture(compilation);
    if (!definitions)
        return fail(definitions.error());
    for (auto definition : definitions->ownedDefinitions) {
        if (auto ref = symbol(*definition); !ref)
            return fail(ref.error());
    }
    auto syntaxState = CompilationRegistrationSnapshotAccess::captureSyntaxState(compilation);
    if (!syntaxState)
        return fail(syntaxState.error());
    std::vector<const syntax::SyntaxNode*> stateNodes;
    for (auto& entry : syntaxState->externDefinitions)
        stateNodes.push_back(entry.syntax);
    for (auto& entry : syntaxState->outOfBlockDeclarations) {
        stateNodes.push_back(entry.syntax);
        stateNodes.push_back(entry.name);
    }
    for (auto& entry : syntaxState->referenceUsage)
        stateNodes.push_back(entry.syntax);
    // These are discovery roots only. Semantic scopes already belong to the unit
    // closure and receive their IDs in its normal traversal, not hash-table order.
    std::ranges::sort(stateNodes, {}, [](const auto* node) {
        auto loc = node->getFirstToken().location();
        return std::tuple{loc.buffer().getId(), loc.offset(), uint32_t(node->kind)};
    });
    for (auto node : stateNodes) {
        if (auto id = syntax(*node); !id)
            return fail(id.error());
    }
    auto diagnostics = CompilationRegistrationSnapshotAccess::captureDiagnostics(compilation);
    if (!diagnostics)
        return fail(diagnostics.error());
    const DiagnosticLimits diagnosticLimits{limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                            limits.maxDepth};
    std::vector<SourceLocation> locations;
    flat_hash_map<SourceLocation, LocationId> locationIds;
    auto location = [&](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
        if (!loc)
            return LocationId{};
        if (auto it = locationIds.find(loc); it != locationIds.end())
            return it->second;
        if (locations.size() >= limits.maxObjects)
            return fail("diagnostic location limit exceeded");
        LocationId id{locations.size() + 1};
        locationIds.emplace(loc, id);
        locations.push_back(loc);
        return id;
    };
    auto diagnosticType = [&](const ast::Type& type) { return symbol(type); };
    auto deferredValue = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
        return ValueId{1};
    };
    auto discoveredDiagnostics = captureDiagnostics(diagnostics->diagnostics,
                                                    {location, symbol, diagnosticType,
                                                     deferredValue, builtins,
                                                     DiagnosticPhase::RegisteredUnit},
                                                    diagnosticLimits);
    if (!discoveredDiagnostics)
        return fail(discoveredDiagnostics.error());
    auto enums = CompilationRegistrationSnapshotAccess::captureEnums(compilation, limits.maxObjects,
                                                                     limits.maxEdges,
                                                                     limits.maxDepth);
    if (!enums)
        return fail(enums.error());
    auto typeState = CompilationRegistrationSnapshotAccess::captureTypeState(compilation);
    if (!typeState)
        return fail(typeState.error());
    if (!validateCompilationTypeState(*typeState, limits.maxNominalIds))
        return fail("nominal type allocation history limit exceeded");
    CompilationEnumPayload enumPayload;
    for (auto declaration : enums->declarations) {
        auto ref = objects.reference(declaration);
        if (!ref)
            return fail(ref.error());
        if (ref->tag != ReferenceTag::Local)
            return fail("registered enum declaration must have a local identity");
        enumPayload.declarations.push_back(ObjectId{ref->value});
    }
    std::ranges::sort(enumPayload.declarations, {}, &ObjectId::value);
    auto vectors = CompilationRegistrationSnapshotAccess::captureVectors(compilation,
                                                                         limits.maxObjects);
    if (!vectors)
        return fail(vectors.error());
    CompilationVectorPayload vectorPayload;
    for (auto entry : vectors->entries) {
        auto ref = symbol(*entry.type);
        if (!ref)
            return fail(ref.error());
        if (ref->tag != ReferenceTag::Local)
            return fail("cached vector type must have a local identity");
        vectorPayload.entries.push_back({entry.key, ObjectId{ref->value}});
    }
    auto result = captureSemanticGraph(compilation, manager, objects, builtins, limits,
                                       {nodes, locations, libraries});
    if (!result)
        return fail(result.error());
    flat_hash_set<uint64_t> indexedEnums;
    std::vector<uint32_t> enumIds;
    std::vector<uint32_t> structIds, unionIds;
    for (auto id : enumPayload.declarations)
        indexedEnums.emplace(id.value);
    for (auto& record : result->records) {
        if (auto kind = getStructUnionSymbolKind(record.kind)) {
            auto type = decodeStructUnionTypePayload(record.payload, *kind, builtins,
                                                     limits.maxEdges);
            if (!type)
                return fail(type.error());
            auto& ids = *kind == ast::SymbolKind::PackedStructType ||
                                *kind == ast::SymbolKind::UnpackedStructType
                            ? structIds
                            : unionIds;
            ids.push_back(type->systemId);
        }
        if (record.kind == RecordKind::EnumType) {
            auto type = decodeEnumTypePayload(record.payload, builtins, limits.maxEdges);
            if (!type)
                return fail(type.error());
            enumIds.push_back(type->systemId);
        }
        if (record.kind == RecordKind::EnumDeclaration && !indexedEnums.erase(record.id))
            return fail("enum declaration is absent from the compilation index");
    }
    if (!indexedEnums.empty())
        return fail("enum registry descriptor was not captured");
    auto enumBytes = encodeCompilationEnums(enumPayload);
    if (!enumBytes)
        return fail(enumBytes.error());
    if (enumBytes->size() > limits.maxBytes)
        return fail("enum registry byte limit exceeded");
    result->records.push_back({RecordKind::CompilationEnumState, 0, std::move(*enumBytes)});
    if (!validateNominalTypeIds(typeState->nextEnumId, enumIds))
        return fail("enum nominal identities conflict with compilation allocation state");
    if (!validateNominalTypeIds(typeState->nextStructId, structIds) ||
        !validateNominalTypeIds(typeState->nextUnionId, unionIds))
        return fail("struct or union identities conflict with compilation allocation state");
    auto typeBytes = encodeCompilationTypes(*typeState);
    if (!typeBytes)
        return fail(typeBytes.error());
    if (typeBytes->size() > limits.maxBytes)
        return fail("nominal type state byte limit exceeded");
    result->records.push_back({RecordKind::CompilationTypeState, 0, std::move(*typeBytes)});
    auto vectorBytes = encodeCompilationVectors(vectorPayload);
    if (!vectorBytes)
        return fail(vectorBytes.error());
    if (vectorBytes->size() > limits.maxBytes)
        return fail("vector cache byte limit exceeded");
    result->records.push_back({RecordKind::CompilationVectorState, 0, std::move(*vectorBytes)});
    auto finalStrings = RecordStringTable::create(result->records, limits.maxObjects,
                                                  limits.maxBytes);
    if (!finalStrings)
        return fail(finalStrings.error());
    auto finalIntern = [&](std::string_view text) {
        return finalStrings->intern(text, result->records);
    };
    auto finalSyntax =
        [&](const syntax::SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        auto it = result->syntaxIds.find(&node);
        if (it == result->syntaxIds.end())
            return fail("undiscovered registration syntax");
        return it->second;
    };
    auto finalLibrary = [&](const SourceLibrary& lib) -> nonstd::expected<Reference, std::string> {
        auto it = result->libraryIds.find(&lib);
        if (it == result->libraryIds.end())
            return fail("undiscovered registration library");
        return localReference(it->second);
    };
    const auto count = objects.size();
    RegistrationCaptureContext context{
        {symbol, finalIntern, builtins}, finalSyntax, tree, finalLibrary};
    auto state = captureRegistration(compilation, context, limits.maxEdges, limits.maxBytes);
    if (!state)
        return fail(state.error());
    if (objects.size() != count)
        return fail("registration graph changed during capture");
    auto bytes = encodeRegistrationPayload(*state, builtins);
    if (!bytes)
        return fail(bytes.error());
    if (bytes->size() > limits.maxBytes)
        return fail("registration record byte limit exceeded");
    result->records.push_back({RecordKind::CompilationRegistration, 0, std::move(*bytes)});
    auto indexes = captureDefinitionRegistry(compilation,
                                             {{symbol, finalIntern, builtins}, finalSyntax},
                                             limits.maxEdges, limits.maxBytes);
    if (!indexes)
        return fail(indexes.error());
    if (objects.size() != count)
        return fail("definition registry graph changed during capture");
    auto indexBytes = encodeDefinitionRegistryPayload(*indexes, builtins);
    if (!indexBytes)
        return fail(indexBytes.error());
    if (indexBytes->size() > limits.maxBytes)
        return fail("definition registry record byte limit exceeded");
    result->records.push_back({RecordKind::DefinitionRegistry, 0, std::move(*indexBytes)});
    auto syntaxPayload = captureCompilationSyntax(*syntaxState,
                                                  {{symbol, finalIntern, builtins}, finalSyntax},
                                                  limits.maxEdges, limits.maxBytes);
    if (!syntaxPayload)
        return fail(syntaxPayload.error());
    if (objects.size() != count)
        return fail("compilation syntax scope outside the registered closure");
    auto syntaxBytes = encodeCompilationSyntaxPayload(*syntaxPayload, builtins);
    if (!syntaxBytes)
        return fail(syntaxBytes.error());
    if (syntaxBytes->size() > limits.maxBytes)
        return fail("compilation syntax record byte limit exceeded");
    result->records.push_back({RecordKind::CompilationSyntaxState, 0, std::move(*syntaxBytes)});
    auto finalLocation = [&](SourceLocation loc) -> nonstd::expected<LocationId, std::string> {
        if (!loc)
            return LocationId{};
        auto it = result->locationIds.find(loc);
        if (it == result->locationIds.end())
            return fail("undiscovered compilation diagnostic location");
        return it->second;
    };
    auto values = RecordValueTable::create(result->records, getTreeValueLimits(limits));
    if (!values)
        return fail(values.error());
    auto finalValue = [&](const ConstantValue& value) {
        return values->intern(value, *finalStrings, result->records);
    };
    auto diagnosticGraph = captureDiagnostics(diagnostics->diagnostics,
                                              {finalLocation, symbol, diagnosticType, finalValue,
                                               builtins, DiagnosticPhase::RegisteredUnit},
                                              diagnosticLimits);
    if (!diagnosticGraph)
        return fail(diagnosticGraph.error());
    if (objects.size() != count)
        return fail("compilation diagnostic graph changed during capture");
    CompilationDiagnosticPayload diagnosticPayload{
        std::move(*diagnosticGraph), diagnostics->numErrors, diagnostics->typoCorrections,
        diagnostics->diagsDisabled, diagnostics->sawFatalError};
    auto diagnosticBytes = encodeCompilationDiagnostics(diagnosticPayload, finalIntern, builtins,
                                                        diagnosticLimits);
    if (!diagnosticBytes)
        return fail(diagnosticBytes.error());
    if (diagnosticBytes->size() > limits.maxBytes)
        return fail("compilation diagnostic record byte limit exceeded");
    result->records.push_back(
        {RecordKind::CompilationDiagnosticState, 0, std::move(*diagnosticBytes)});
    return result;
}

} // namespace slang::serialization::detail
