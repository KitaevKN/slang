// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SemanticGraphRestore.h"

#include "CompilationSyntaxCodec.h"
#include "DefinitionRegistryCodec.h"
#include "DimensionCodec.h"
#include "EnumTypeRecords.h"
#include "MemberAccessExpressionSnapshot.h"
#include "RegistrationCodec.h"
#include "StructUnionTypeGraph.h"
#include "StructUnionTypeRecords.h"
#include "TaggedUnionExpressionSnapshot.h"

#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/expressions/SelectExpressions.h"
#include "slang/ast/types/Type.h"

namespace slang::serialization::detail {

nonstd::expected<void, std::string> restoreRegisteredGraph(ast::Compilation& compilation,
                                                           SourceManager& manager,
                                                           const RecordTableView& view,
                                                           const NonlocalRestoreContext& nonlocal,
                                                           const SyntaxGraphLimits& limits) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    if (compilation.isFrozen() || compilation.isFinalized() || compilation.isElaborated() ||
        !compilation.getCompilationUnits().empty() || !compilation.getSyntaxTrees().empty())
        return fail("registered graph restore requires an empty mutable compilation");
    auto initialTypes = CompilationRegistrationSnapshotAccess::captureTypeState(compilation);
    if (!initialTypes || *initialTypes != CompilationTypeState{})
        return fail("registered graph restore requires unused nominal type counters");
    auto initialVectors = CompilationRegistrationSnapshotAccess::captureVectors(compilation);
    if (!initialVectors || !initialVectors->entries.empty())
        return fail("registered graph restore requires an empty vector cache");
    std::optional<size_t> registrationIndex;
    std::optional<size_t> definitionsIndex;
    std::optional<size_t> syntaxStateIndex;
    std::optional<size_t> diagnosticIndex;
    std::optional<size_t> enumIndex;
    std::optional<size_t> typeStateIndex;
    std::optional<size_t> vectorStateIndex;
    size_t treeCount = 0;
    bool hasSyntax = false;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        auto& record = view.getRecords()[i];
        auto kind = RecordKind(record.kind);
        if (view.getPayload(i).size() > limits.maxBytes)
            return fail("registered graph payload byte limit exceeded");
        if (kind == RecordKind::SyntaxTreeMetadata || kind == RecordKind::PreprocessorMetadata ||
            kind == RecordKind::SyntaxOptions || kind == RecordKind::Diagnostics)
            return fail("legacy single-tree state in registered graph");
        if (kind == RecordKind::CompilationRegistration)
            registrationIndex = i;
        else if (kind == RecordKind::DefinitionRegistry)
            definitionsIndex = i;
        else if (kind == RecordKind::CompilationSyntaxState)
            syntaxStateIndex = i;
        else if (kind == RecordKind::CompilationDiagnosticState)
            diagnosticIndex = i;
        else if (kind == RecordKind::CompilationEnumState)
            enumIndex = i;
        else if (kind == RecordKind::CompilationTypeState)
            typeStateIndex = i;
        else if (kind == RecordKind::CompilationVectorState)
            vectorStateIndex = i;
        else if (kind == RecordKind::SyntaxTree)
            treeCount++;
        else if (record.domain == RecordDomain::Object && !isSymbolRecordKind(kind) &&
                 !isExpressionRecordKind(kind) && !isPatternRecordKind(kind) &&
                 kind != RecordKind::DeclaredType && kind != RecordKind::EnumDeclaration &&
                 kind != RecordKind::VariableDimensions)
            return fail("unsupported materialized object record");
        hasSyntax |= record.domain == RecordDomain::Syntax;
    }
    if (!registrationIndex || !definitionsIndex || !syntaxStateIndex || !diagnosticIndex ||
        !enumIndex || !typeStateIndex || !vectorStateIndex)
        return fail("missing registered graph state");
    auto registration = decodeRegistrationPayload(view.getPayload(*registrationIndex),
                                                  nonlocal.builtins, limits.maxEdges,
                                                  limits.maxBytes);
    if (!registration)
        return fail(registration.error());
    if (registration->trees.size() != treeCount || (hasSyntax && !treeCount))
        return fail("registered trees do not retain the shared syntax arena");
    auto definitions = decodeDefinitionRegistryPayload(view.getPayload(*definitionsIndex),
                                                       nonlocal.builtins, limits.maxEdges,
                                                       limits.maxBytes);
    if (!definitions)
        return fail(definitions.error());
    auto syntaxState = decodeCompilationSyntaxPayload(view.getPayload(*syntaxStateIndex),
                                                      nonlocal.builtins, limits.maxEdges,
                                                      limits.maxBytes);
    if (!syntaxState)
        return fail(syntaxState.error());
    auto objects = RestoredSymbolTable::create(compilation, view, nonlocal.builtins,
                                               limits.maxObjects, limits.maxEdges);
    if (!objects)
        return fail(objects.error());
    auto typeState = decodeCompilationTypes(view.getPayload(*typeStateIndex));
    if (!typeState)
        return fail(typeState.error());
    if (!validateCompilationTypeState(*typeState, limits.maxNominalIds))
        return fail("nominal type allocation history limit exceeded");
    std::vector<uint32_t> enumIds;
    std::vector<uint32_t> structIds, unionIds;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        if (auto kind = getStructUnionSymbolKind(RecordKind(view.getRecords()[i].kind))) {
            auto type = decodeStructUnionTypePayload(view.getPayload(i), *kind, nonlocal.builtins,
                                                     limits.maxEdges);
            if (!type)
                return fail(type.error());
            auto& ids = *kind == ast::SymbolKind::PackedStructType ||
                                *kind == ast::SymbolKind::UnpackedStructType
                            ? structIds
                            : unionIds;
            ids.push_back(type->systemId);
        }
        if (view.getRecords()[i].kind != uint32_t(RecordKind::EnumType))
            continue;
        auto type = decodeEnumTypePayload(view.getPayload(i), nonlocal.builtins, limits.maxEdges);
        if (!type)
            return fail(type.error());
        enumIds.push_back(type->systemId);
    }
    if (!validateNominalTypeIds(typeState->nextEnumId, enumIds))
        return fail("enum nominal identities conflict with compilation allocation state");
    if (!validateNominalTypeIds(typeState->nextStructId, structIds) ||
        !validateNominalTypeIds(typeState->nextUnionId, unionIds))
        return fail("struct or union identities conflict with compilation allocation state");
    auto enumState = decodeCompilationEnums(view.getPayload(*enumIndex), limits.maxObjects);
    if (!enumState)
        return fail(enumState.error());
    if (enumState->declarations.size() != objects->getEnumDeclarations().size())
        return fail("enum registry does not cover local declarations");
    for (auto id : enumState->declarations) {
        auto index = view.find(RecordDomain::Object, id.value);
        if (!index || view.getRecords()[*index].kind != uint32_t(RecordKind::EnumDeclaration))
            return fail("enum registry target is not a local declaration");
    }
    auto vectorState = decodeCompilationVectors(view.getPayload(*vectorStateIndex),
                                                limits.maxObjects);
    if (!vectorState)
        return fail(vectorState.error());
    for (auto entry : vectorState->entries) {
        auto index = view.find(RecordDomain::Object, entry.type.value);
        if (!index || view.getRecords()[*index].kind != uint32_t(RecordKind::PackedArrayType))
            return fail("vector cache target is not a local packed array type");
    }
    auto trees = RestoredSyntaxTrees::restore(compilation, manager, view, limits);
    if (!trees)
        return fail(trees.error());
    auto string = [&](StringId id) { return trees->getString(id); };
    auto location = [&](LocationId id) { return trees->getLocation(id); };
    auto syntax = [&](SyntaxId id) { return trees->getSyntax(id); };
    flat_hash_map<uint64_t, const VariableDimensions*> dimensions;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        auto& record = view.getRecords()[i];
        if (RecordKind(record.kind) != RecordKind::VariableDimensions)
            continue;
        auto payload = decodeDimensionPayload(view.getPayload(i), limits.maxEdges);
        if (!payload)
            return fail(payload.error());
        auto restored = restoreDimensions(compilation, *payload, syntax, limits.maxEdges);
        if (!restored)
            return fail(restored.error());
        dimensions.emplace(record.id, *restored);
    }
    auto dimension = [&](const Reference& ref) -> const VariableDimensions* {
        if (ref.tag != ReferenceTag::Local || ref.domain != RecordDomain::Object)
            return nullptr;
        auto it = dimensions.find(ref.value);
        return it == dimensions.end() ? nullptr : it->second;
    };
    auto library = [&](const Reference& ref) -> const SourceLibrary* {
        return ref.tag == ReferenceTag::Local && ref.domain == RecordDomain::Library
                   ? trees->getLibrary(LibraryId{ref.value})
                   : nullptr;
    };
    auto tree = [&](const Reference& ref) -> const syntax::SyntaxTree* {
        return ref.tag == ReferenceTag::Local && ref.domain == RecordDomain::Object
                   ? trees->getTree(ObjectId{ref.value}).get()
                   : nullptr;
    };
    auto value = [&](ValueId id) { return trees->getValue(id); };
    auto expression = [&](const Reference& ref) -> const ast::Expression* {
        return ref.tag == ReferenceTag::Local && ref.domain == RecordDomain::Object
                   ? objects->getExpression(ObjectId{ref.value})
                   : nullptr;
    };
    // These categories have no concrete records in the current registry. Typed
    // field decoders reject non-null references instead of rebuilding their AST.
    auto statement = [](const Reference&) -> const ast::Statement* { return nullptr; };
    auto timing = [](const Reference&) -> const ast::TimingControl* { return nullptr; };
    SemanticRestoreContext context{string,
                                   location,
                                   syntax,
                                   nonlocal.symbol,
                                   nonlocal.declaredType,
                                   expression,
                                   statement,
                                   timing,
                                   dimension,
                                   library,
                                   value,
                                   tree,
                                   nonlocal.builtins,
                                   nonlocal.enumDeclaration};
    auto allocated = allocateSemanticSymbols(compilation, view, *objects, context, limits);
    if (!allocated)
        return fail(allocated.error());
    for (bool declaredTypes : {false, true}) {
        for (auto& record : view.getRecords()) {
            auto kind = RecordKind(record.kind);
            nonstd::expected<void, std::string> restored;
            if (!declaredTypes && isSymbolRecordKind(kind))
                restored = restoreSemanticSymbol(compilation, view, *objects, ObjectId{record.id},
                                                 context, limits);
            else if (declaredTypes && kind == RecordKind::DeclaredType)
                restored = restoreSemanticDeclaredType(view, *objects, ObjectId{record.id},
                                                       context);
            if (!restored)
                return fail(restored.error());
        }
    }
    auto enumFields = restoreSemanticEnums(compilation, view, *objects, context, limits);
    if (!enumFields)
        return fail(enumFields.error());
    CompilationEnumSnapshot nativeEnums;
    for (auto id : enumState->declarations) {
        auto declaration = objects->getEnumDeclaration(id);
        if (!declaration)
            return fail("enum registry declaration was not allocated");
        nativeEnums.declarations.push_back(declaration);
    }
    auto localSymbol = [&](ObjectId id) { return objects->getSymbol(id); };
    auto symbol = [&](const Reference& ref) -> const ast::Symbol* {
        if (ref.tag == ReferenceTag::Null || ref.domain != RecordDomain::Object)
            return nullptr;
        return ref.tag == ReferenceTag::Local ? localSymbol(ObjectId{ref.value})
                                              : nonlocal.symbol(ref);
    };
    auto sharedTree = [&](ObjectId id) { return trees->getTree(id); };
    auto sourceLibrary = [&](LibraryId id) { return trees->getLibrary(id); };
    ScopeRestoreContext scope{symbol, string, nonlocal.builtins};
    auto nativeRegistration = decodeRegistrationSnapshot(compilation, *registration,
                                                         {scope, syntax, sharedTree, sourceLibrary},
                                                         limits.maxEdges, limits.maxBytes);
    if (!nativeRegistration)
        return fail(nativeRegistration.error());
    auto nativeDefinitions = decodeDefinitionRegistrySnapshot(compilation, *definitions,
                                                              {scope, localSymbol, syntax},
                                                              limits.maxEdges, limits.maxBytes);
    if (!nativeDefinitions)
        return fail(nativeDefinitions.error());
    auto nativeSyntax = decodeCompilationSyntax(compilation, *syntaxState, {scope, syntax},
                                                limits.maxEdges, limits.maxBytes);
    if (!nativeSyntax)
        return fail(nativeSyntax.error());
    const DiagnosticLimits diagnosticLimits{limits.maxObjects, limits.maxEdges, limits.maxBytes,
                                            limits.maxDepth};
    auto diagnosticState = decodeCompilationDiagnostics(view.getPayload(*diagnosticIndex), string,
                                                        nonlocal.builtins, diagnosticLimits);
    if (!diagnosticState)
        return fail(diagnosticState.error());
    auto diagnosticSymbol =
        [&](const Reference& ref) -> nonstd::expected<const ast::Symbol*, std::string> {
        auto target = symbol(ref);
        if (!target)
            return fail("missing diagnostic symbol");
        return target;
    };
    auto diagnosticType =
        [&](const Reference& ref) -> nonstd::expected<const ast::Type*, std::string> {
        auto target = symbol(ref);
        if (!target || !target->isType())
            return fail("invalid diagnostic type");
        return &target->as<ast::Type>();
    };
    auto diagnosticValue = [&](ValueId id) -> nonstd::expected<ConstantValue, std::string> {
        auto target = value(id);
        if (!target)
            return fail("missing diagnostic value");
        return *target;
    };
    auto nativeDiagnostics = restoreDiagnostics(diagnosticState->diagnostics,
                                                {location, diagnosticSymbol, diagnosticType,
                                                 diagnosticValue, nonlocal.builtins},
                                                diagnosticLimits);
    if (!nativeDiagnostics)
        return fail(nativeDiagnostics.error());
    auto scopes = restoreSemanticScopes(compilation, view, *objects, context, limits);
    if (!scopes)
        return fail(scopes.error());
    for (auto& record : view.getRecords()) {
        auto kind = RecordKind(record.kind);
        if (kind != RecordKind::TaggedUnionExpression && kind != RecordKind::MemberAccessExpression)
            continue;
        auto expression = objects->getExpression(ObjectId{record.id});
        if (!expression)
            return fail("missing restored member expression");
        auto valid =
            kind == RecordKind::TaggedUnionExpression
                ? validateTaggedUnionExpression(compilation,
                                                expression->as<ast::TaggedUnionExpression>())
                : validateMemberAccessExpression(compilation,
                                                 expression->as<ast::MemberAccessExpression>());
        if (!valid)
            return fail(valid.error());
    }
    auto published = CompilationRegistrationSnapshotAccess::restore(compilation,
                                                                    *nativeRegistration);
    if (!published)
        return fail(published.error());
    auto parents = restoreSemanticParents(compilation, view, *objects, context, limits);
    if (!parents)
        return fail(parents.error());
    for (auto& record : view.getRecords()) {
        if (!getStructUnionSymbolKind(RecordKind(record.kind)))
            continue;
        auto type = objects->getSymbol(ObjectId{record.id});
        if (!type || !validateStructUnionMembers(type->as<ast::Type>(), limits.maxEdges))
            return fail("struct or union field list disagrees with restored scope");
    }
    CompilationVectorSnapshot nativeVectors;
    for (auto entry : vectorState->entries) {
        auto type = objects->getSymbol(entry.type);
        if (!type || type->kind != ast::SymbolKind::PackedArrayType)
            return fail("vector cache type was not allocated");
        nativeVectors.entries.push_back({entry.key, &type->as<ast::Type>()});
    }
    auto vectorsPublished = CompilationRegistrationSnapshotAccess::restoreVectors(compilation,
                                                                                  nativeVectors);
    if (!vectorsPublished)
        return fail(vectorsPublished.error());
    auto typesPublished = CompilationRegistrationSnapshotAccess::restoreTypeState(compilation,
                                                                                  *typeState);
    if (!typesPublished)
        return fail(typesPublished.error());
    auto enumsPublished = CompilationRegistrationSnapshotAccess::restoreEnums(compilation,
                                                                              nativeEnums);
    if (!enumsPublished)
        return fail(enumsPublished.error());
    auto syntaxPublished = CompilationRegistrationSnapshotAccess::restoreSyntaxState(compilation,
                                                                                     *nativeSyntax);
    if (!syntaxPublished)
        return fail(syntaxPublished.error());
    auto ports = restoreSemanticPortBackrefs(compilation, view, *objects, context, limits);
    if (!ports)
        return fail(ports.error());
    auto adopted = objects->adoptDefinitions(*nativeDefinitions);
    if (!adopted)
        return fail(adopted.error());
    return CompilationRegistrationSnapshotAccess::restoreDiagnostics(
        compilation, {std::move(*nativeDiagnostics), diagnosticState->numErrors,
                      diagnosticState->typoCorrections, diagnosticState->diagsDisabled,
                      diagnosticState->sawFatalError});
}

} // namespace slang::serialization::detail
