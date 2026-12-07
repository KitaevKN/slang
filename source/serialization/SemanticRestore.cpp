// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SemanticRestore.h"

#include "ArrayTypeCodec.h"
#include "AttributeCodec.h"
#include "BinaryExpressionCodec.h"
#include "ClassPropertyCodec.h"
#include "ClassTypeCodec.h"
#include "ClassTypeGraph.h"
#include "CompilationUnitCodec.h"
#include "ConcatenationCodec.h"
#include "ConditionalExpressionCodec.h"
#include "ConversionExpressionCodec.h"
#include "DeferredMemberCodec.h"
#include "DefinitionCodec.h"
#include "EnumCodec.h"
#include "EnumTypeCodec.h"
#include "ExpressionGraph.h"
#include "FieldCodec.h"
#include "FormalArgumentCodec.h"
#include "ForwardingTypedefCodec.h"
#include "ForwardingTypedefGraph.h"
#include "ImportCodec.h"
#include "InvalidExpressionCodec.h"
#include "LiteralCodec.h"
#include "MemberAccessExpressionCodec.h"
#include "MethodPrototypeCodec.h"
#include "NamedValueCodec.h"
#include "NetCodec.h"
#include "NetTypeCodec.h"
#include "NetTypeGraph.h"
#include "PackageCodec.h"
#include "ParameterSymbolCodec.h"
#include "PatternCodec.h"
#include "PatternVarCodec.h"
#include "PatternVarGraph.h"
#include "PortCodec.h"
#include "ScopeCodec.h"
#include "SelectExpressionCodec.h"
#include "SlcuRecordKind.h"
#include "SlcuWireEnums.h"
#include "StatementBlockCodec.h"
#include "StructUnionTypeCodec.h"
#include "SubroutineCodec.h"
#include "TaggedUnionExpressionCodec.h"
#include "TransparentMemberCodec.h"
#include "TypeAliasCodec.h"
#include "TypeExpressionCodec.h"
#include "TypeParameterCodec.h"
#include "UnaryExpressionCodec.h"
#include "VariableCodec.h"

#include "slang/ast/expressions/ConversionExpression.h"
#include "slang/ast/expressions/MiscExpressions.h"
#include "slang/ast/expressions/OperatorExpressions.h"
#include "slang/ast/expressions/SelectExpressions.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::serialization::detail {
namespace {
std::optional<size_t> findRecord(const RecordTableView& view, const RestoredSymbolTable& objects,
                                 ObjectId id) {
    auto index = objects.getRecordIndex(id);
    if (!index || *index >= view.getRecords().size() || view.getRecords()[*index].id != id.value)
        return std::nullopt;
    return index;
}
const ast::Symbol* resolveSymbol(const RestoredSymbolTable& objects,
                                 const SemanticRestoreContext& context, const Reference& ref) {
    if (ref.tag == ReferenceTag::Null)
        return nullptr;
    return ref.tag == ReferenceTag::Local ? objects.getSymbol(ObjectId{ref.value})
                                          : context.nonlocalSymbol(ref);
}
nonstd::expected<std::vector<SymbolScopeRecordGroup>, std::string> validatePublication(
    ast::Compilation& compilation, const RecordTableView& view, const RestoredSymbolTable& objects,
    const SemanticRestoreContext& context, const SyntaxGraphLimits& limits) {
    if (&objects.getCompilation() != &compilation || compilation.isFrozen() ||
        !objects.allBound() || objects.size() > limits.maxObjects)
        return nonstd::make_unexpected("invalid semantic publication state"s);
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        auto kind = RecordKind(view.getRecords()[i].kind);
        if ((kind == RecordKind::ScopeState || kind == RecordKind::SymbolScope) &&
            view.getPayload(i).size() > limits.maxBytes)
            return nonstd::make_unexpected("semantic scope payload byte limit exceeded"s);
    }
    return indexSymbolScopes(view, context.builtins, limits.maxObjects, limits.maxEdges,
                             limits.maxDepth);
}
} // namespace
nonstd::expected<void, std::string> allocateSemanticSymbol(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    ObjectId id, const SemanticRestoreContext& context, const SyntaxGraphLimits& limits) {
    using namespace ast;
    auto index = findRecord(view, objects, id);
    if (&objects.getCompilation() != &compilation || compilation.isFrozen() || !index ||
        objects.getSymbol(id) || objects.size() > limits.maxObjects ||
        view.getPayload(*index).size() > limits.maxBytes)
        return nonstd::make_unexpected("invalid semantic allocation identity or state"s);
    Symbol* symbol = nullptr;
    DeclaredType* declaredType = nullptr;
    switch (RecordKind(view.getRecords()[*index].kind)) {
        case RecordKind::CompilationUnit: {
            auto payload = decodeCompilationUnitPayload(view.getPayload(*index), context.builtins,
                                                        limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto library = context.library(payload->library);
            if (!library)
                return nonstd::make_unexpected("missing receiving source library"s);
            auto allocated = CompilationUnitSnapshotAccess::allocate(compilation, *library);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            break;
        }
        case RecordKind::Attribute: {
            auto allocated = AttributeSnapshotAccess::allocate(compilation);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            break;
        }
        case RecordKind::ParameterSymbol: {
            auto payload = decodeParameterSymbolPayload(view.getPayload(*index), context.builtins,
                                                        limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto allocated = compilation.emplace<ParameterSymbol>("", SourceLocation{},
                                                                  (payload->flags & 1) != 0,
                                                                  (payload->flags & 2) != 0);
            symbol = allocated;
            declaredType = allocated->getDeclaredType().get();
            break;
        }
        case RecordKind::Net: {
            auto payload = decodeNetPayload(view.getPayload(*index), context.builtins,
                                            limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto type = resolveSymbol(objects, context, payload->netType);
            if (!type || type->kind != SymbolKind::NetType)
                return nonstd::make_unexpected("net type must be allocated before net"s);
            auto allocated = NetSnapshotAccess::allocate(compilation, type->as<NetType>());
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            declaredType = (*allocated)->getDeclaredType().get();
            break;
        }
        case RecordKind::TypeParameter: {
            auto payload = decodeTypeParameterPayload(view.getPayload(*index), limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto alias = objects.getSymbol(payload->typeAlias);
            if (!alias || alias->kind != SymbolKind::TypeAlias)
                return nonstd::make_unexpected(
                    "type alias must be allocated before type parameter"s);
            auto allocated = TypeParameterSnapshotAccess::allocate(
                compilation, alias->as<TypeAliasType>(), payload->isLocal, payload->isPort);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            declaredType = &(*allocated)->targetType;
            break;
        }
        case RecordKind::PackageImport: {
            auto payload = decodeImportPayload(view.getPayload(*index), context.builtins,
                                               limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            // Validated wire kind selects the concrete allocation; names and
            // cached import results are applied after all symbols exist.
            if (*WireEnum<SymbolKind>::decode(payload->common.kind) == SymbolKind::ExplicitImport)
                symbol = compilation.emplace<ExplicitImportSymbol>("", "", SourceLocation{});
            else
                symbol = compilation.emplace<WildcardImportSymbol>("", SourceLocation{});
            break;
        }
        case RecordKind::Package: {
            auto payload = decodePackagePayload(view.getPayload(*index), context.builtins,
                                                limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto type = resolveSymbol(objects, context, payload->defaultNetType);
            if (!type || type->kind != SymbolKind::NetType)
                return nonstd::make_unexpected(
                    "default net type must be allocated before package"s);
            symbol = compilation.emplace<PackageSymbol>(compilation, "", SourceLocation{},
                                                        type->as<NetType>(),
                                                        VariableLifetime::Static);
            break;
        }
        case RecordKind::DeferredMember: {
            auto payload = decodeDeferredMemberPayload(view.getPayload(*index), limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto node = context.syntax(payload->node);
            if (!node)
                return nonstd::make_unexpected("missing deferred member syntax"s);
            auto allocated = DeferredMemberSnapshotAccess::allocate(compilation, *node);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            break;
        }
        case RecordKind::Definition: {
            auto payload = decodeDefinitionPayload(view.getPayload(*index), context.builtins,
                                                   limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto type = resolveSymbol(objects, context, payload->defaultNetType);
            auto library = context.library(payload->library);
            if (!type || type->kind != SymbolKind::NetType || !library)
                return nonstd::make_unexpected("missing definition allocation prerequisites"s);
            auto allocated = DefinitionSnapshotAccess::allocate(compilation, type->as<NetType>(),
                                                                *library);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            return objects.ownDefinition(id, std::move(*allocated));
        }
        case RecordKind::Port:
            symbol = compilation.emplace<PortSymbol>("", SourceLocation{}, false);
            break;
        case RecordKind::Variable: {
            auto allocated = compilation.emplace<VariableSymbol>("", SourceLocation{},
                                                                 VariableLifetime::Static);
            symbol = allocated;
            declaredType = allocated->getDeclaredType().get();
            break;
        }
        case RecordKind::PackedStructType:
        case RecordKind::UnpackedStructType:
        case RecordKind::PackedUnionType:
        case RecordKind::UnpackedUnionType: {
            auto kind = *getStructUnionSymbolKind(RecordKind(view.getRecords()[*index].kind));
            auto payload = decodeStructUnionTypePayload(view.getPayload(*index), kind,
                                                        context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            if (payload->canonical != localReference(id))
                return nonstd::make_unexpected("struct or union canonical identity must be self"s);
            auto allocated = StructUnionTypeSnapshotAccess::allocate(compilation, kind);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            break;
        }
        case RecordKind::PatternVar: {
            auto allocated = PatternVarSnapshotAccess::allocate(compilation);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            declaredType = (*allocated)->getDeclaredType().get();
            break;
        }
        case RecordKind::Field: {
            auto allocated = compilation.emplace<FieldSymbol>("", SourceLocation{}, 0, 0);
            symbol = allocated;
            declaredType = allocated->getDeclaredType().get();
            break;
        }
        case RecordKind::ClassProperty: {
            auto allocated = compilation.emplace<ClassPropertySymbol>("", SourceLocation{},
                                                                      VariableLifetime::Static,
                                                                      Visibility::Public);
            symbol = allocated;
            declaredType = allocated->getDeclaredType().get();
            break;
        }
        case RecordKind::FormalArgument: {
            auto allocated = compilation.emplace<FormalArgumentSymbol>("", SourceLocation{},
                                                                       ArgumentDirection::In,
                                                                       VariableLifetime::Static);
            symbol = allocated;
            declaredType = allocated->getDeclaredType().get();
            break;
        }
        case RecordKind::ClassType: {
            auto allocated = compilation.emplace<ClassType>(compilation, "", SourceLocation{});
            symbol = allocated;
            break;
        }
        case RecordKind::PackedArrayType:
        case RecordKind::FixedSizeUnpackedArrayType:
        case RecordKind::DynamicArrayType:
        case RecordKind::DPIOpenArrayType:
        case RecordKind::AssociativeArrayType:
        case RecordKind::QueueType: {
            auto kind = *getArraySymbolKind(RecordKind(view.getRecords()[*index].kind));
            auto payload = decodeArrayTypePayload(view.getPayload(*index), kind, context.builtins,
                                                  limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto element = resolveSymbol(objects, context, payload->elementType);
            auto elementType = element ? element->as_if<Type>() : nullptr;
            if (!elementType || payload->canonical != localReference(id))
                return nonstd::make_unexpected("invalid array type allocation prerequisites"s);
            auto allocated = ArrayTypeSnapshotAccess::allocate(compilation, kind, *elementType);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            break;
        }
        case RecordKind::EnumType: {
            auto payload = decodeEnumTypePayload(view.getPayload(*index), context.builtins,
                                                 limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto base = resolveSymbol(objects, context, payload->baseType);
            auto baseType = base ? base->as_if<Type>() : nullptr;
            if (!baseType || payload->canonical != localReference(id))
                return nonstd::make_unexpected("invalid enum type allocation prerequisites"s);
            auto allocated = EnumTypeSnapshotAccess::allocate(compilation, *baseType);
            if (!allocated)
                return nonstd::make_unexpected(allocated.error());
            symbol = *allocated;
            break;
        }
        case RecordKind::Subroutine: {
            auto allocated = compilation.emplace<SubroutineSymbol>(compilation, "",
                                                                   SourceLocation{},
                                                                   VariableLifetime::Static,
                                                                   SubroutineKind::Function);
            symbol = allocated;
            declaredType = &allocated->declaredReturnType;
            break;
        }
        case RecordKind::MethodPrototype: {
            auto allocated = compilation.emplace<MethodPrototypeSymbol>(
                compilation, "", SourceLocation{}, SubroutineKind::Function, Visibility::Public,
                MethodFlags::None);
            symbol = allocated;
            declaredType = &allocated->declaredReturnType;
            break;
        }
        case RecordKind::StatementBlock: {
            auto allocated = compilation.emplace<StatementBlockSymbol>(
                compilation, "", SourceLocation{}, StatementBlockKind::Sequential,
                VariableLifetime::Static);
            symbol = allocated;
            break;
        }
        case RecordKind::TypeAlias: {
            auto allocated = compilation.emplace<TypeAliasType>("", SourceLocation{});
            symbol = allocated;
            declaredType = &allocated->targetType;
            break;
        }
        case RecordKind::ForwardingTypedef: {
            auto allocated = compilation.emplace<ForwardingTypedefSymbol>(
                "", SourceLocation{}, ForwardTypeRestriction::None);
            symbol = allocated;
            break;
        }
        case RecordKind::EnumValue: {
            auto allocated = compilation.emplace<EnumValueSymbol>("", SourceLocation{});
            symbol = allocated;
            declaredType = allocated->getDeclaredType().get();
            break;
        }
        case RecordKind::TransparentMember: {
            auto payload = decodeTransparentMemberPayload(view.getPayload(*index), context.builtins,
                                                          limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto wrapped = resolveSymbol(objects, context, payload->wrapped);
            if (!wrapped)
                return nonstd::make_unexpected(
                    "transparent member target must be allocated first"s);
            symbol = compilation.emplace<TransparentMemberSymbol>(*wrapped);
            break;
        }
        case RecordKind::NetType: {
            auto allocated = compilation.emplace<NetType>("", SourceLocation{});
            symbol = allocated;
            declaredType = &allocated->declaredType;
            break;
        }
        default:
            return nonstd::make_unexpected("unsupported semantic symbol allocation record"s);
    }
    auto bound = objects.bind(id, *symbol);
    if (!bound)
        return nonstd::make_unexpected(bound.error());
    if (declaredType) {
        auto typeId = objects.getDeclaredTypeId(id);
        if (!typeId.value)
            return nonstd::make_unexpected("missing embedded declaration identity"s);
        return objects.bind(typeId, *declaredType);
    }
    return {};
}
nonstd::expected<void, std::string> allocateSemanticSymbols(ast::Compilation& compilation,
                                                            const RecordTableView& view,
                                                            RestoredSymbolTable& objects,
                                                            const SemanticRestoreContext& context,
                                                            const SyntaxGraphLimits& limits) {
    if (&objects.getCompilation() != &compilation || compilation.isFrozen() ||
        objects.size() > limits.maxObjects)
        return nonstd::make_unexpected("invalid semantic allocation table or limit"s);
    for (auto validate :
         {validateForwardingTypedefLinks, validateClassTypeLinks, validateNetTypeAliases}) {
        auto links = validate(view, context.builtins, limits.maxObjects, limits.maxEdges,
                              limits.maxDepth);
        if (!links)
            return nonstd::make_unexpected(links.error());
    }
    auto temporaryLinks = validatePatternVarLinks(view, context.builtins, limits);
    if (!temporaryLinks)
        return nonstd::make_unexpected(temporaryLinks.error());
    auto expressionOrder = orderExpressionRecords(view, context.builtins, limits);
    if (!expressionOrder)
        return nonstd::make_unexpected(expressionOrder.error());
    // Nets and packages need their NetType; type parameters need their existing
    // hidden TypeAlias. Both prerequisite kinds have allocation-only constructors.
    for (bool dependent : {false, true}) {
        for (auto& record : view.getRecords()) {
            auto kind = RecordKind(record.kind);
            bool hasPrerequisite = kind == RecordKind::Net || kind == RecordKind::TypeParameter ||
                                   kind == RecordKind::Package || kind == RecordKind::Definition;
            if (!isSymbolRecordKind(kind) || kind == RecordKind::TransparentMember ||
                kind == RecordKind::EnumType || getArraySymbolKind(kind) ||
                hasPrerequisite != dependent)
                continue;
            auto result = allocateSemanticSymbol(compilation, view, objects, ObjectId{record.id},
                                                 context, limits);
            if (!result)
                return nonstd::make_unexpected(result.error());
        }
    }
    // Wrapped symbols, enum bases and array elements are immutable constructor
    // inputs. A linear topological pass is independent of wire record order.
    struct Pending {
        ObjectId id;
        Reference prerequisite;
        size_t firstChild = SIZE_MAX;
        size_t nextSibling = SIZE_MAX;
        uint64_t depth = 1;
    };
    std::vector<Pending> pending;
    flat_hash_map<uint64_t, size_t> indices;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        auto& record = view.getRecords()[i];
        auto kind = RecordKind(record.kind);
        auto arrayKind = getArraySymbolKind(kind);
        if (kind != RecordKind::TransparentMember && kind != RecordKind::EnumType && !arrayKind)
            continue;
        if (view.getPayload(i).size() > limits.maxBytes)
            return nonstd::make_unexpected("allocation prerequisite payload limit exceeded"s);
        Reference prerequisite;
        if (arrayKind) {
            auto payload = decodeArrayTypePayload(view.getPayload(i), *arrayKind, context.builtins,
                                                  limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            prerequisite = payload->elementType;
        }
        else if (kind == RecordKind::EnumType) {
            auto payload = decodeEnumTypePayload(view.getPayload(i), context.builtins,
                                                 limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            prerequisite = payload->baseType;
        }
        else {
            auto payload = decodeTransparentMemberPayload(view.getPayload(i), context.builtins,
                                                          limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            prerequisite = payload->wrapped;
        }
        indices.emplace(record.id, pending.size());
        pending.push_back({ObjectId{record.id}, prerequisite});
    }
    std::vector<size_t> ready;
    for (size_t i = 0; i < pending.size(); i++) {
        auto& node = pending[i];
        auto parent = indices.find(node.prerequisite.value);
        if (node.prerequisite.tag == ReferenceTag::Local && parent != indices.end()) {
            node.nextSibling = pending[parent->second].firstChild;
            pending[parent->second].firstChild = i;
        }
        else {
            ready.push_back(i);
        }
    }
    for (size_t cursor = 0; cursor < ready.size(); cursor++) {
        auto& node = pending[ready[cursor]];
        if (node.depth > limits.maxDepth)
            return nonstd::make_unexpected("allocation prerequisite depth limit exceeded"s);
        auto allocated = allocateSemanticSymbol(compilation, view, objects, node.id, context,
                                                limits);
        if (!allocated)
            return nonstd::make_unexpected(allocated.error());
        for (auto child = node.firstChild; child != SIZE_MAX; child = pending[child].nextSibling) {
            pending[child].depth = node.depth + 1;
            ready.push_back(child);
        }
    }
    if (ready.size() != pending.size())
        return nonstd::make_unexpected("cyclic semantic allocation prerequisites"s);
    for (auto& group : objects.getEnumDeclarations()) {
        if (view.getPayload(group.recordIndex).size() > limits.maxBytes)
            return nonstd::make_unexpected("enum declaration payload limit exceeded"s);
        auto& payload = group.payload;
        if (payload.sharedType.value) {
            auto parent = objects.getSymbol(payload.values.front());
            if (!parent || parent->kind != ast::SymbolKind::EnumValue)
                return nonstd::make_unexpected("shared enum type parent must be allocated first"s);
            auto type = compilation.emplace<ast::DeclaredType>(*parent,
                                                               ast::DeclaredTypeFlags::EnumValues);
            auto bound = objects.bind(payload.sharedType, *type);
            if (!bound)
                return nonstd::make_unexpected(bound.error());
        }
        auto syntax = context.syntax(payload.syntax);
        auto owner = resolveSymbol(objects, context, payload.scope);
        auto scope = owner ? owner->as_if<ast::Scope>() : nullptr;
        if (!syntax || syntax->kind != syntax::SyntaxKind::EnumType || !scope)
            return nonstd::make_unexpected("invalid enum declaration allocation prerequisites"s);
        auto declaration = EnumDeclarationSnapshotAccess::allocate(
            compilation, syntax->as<syntax::EnumTypeSyntax>(), *scope);
        if (!declaration)
            return nonstd::make_unexpected(declaration.error());
        auto bound = objects.bind(group.id, **declaration);
        if (!bound)
            return nonstd::make_unexpected(bound.error());
    }
    auto symbol = [&](const Reference& ref) { return resolveSymbol(objects, context, ref); };
    SymbolRestoreContext common{context.string, context.location, context.syntax, symbol};
    auto expressionReference = [&](const Reference& ref) -> const ast::Expression* {
        return ref.tag == ReferenceTag::Local ? objects.getExpression(ObjectId{ref.value})
                                              : context.expression(ref);
    };
    auto mutableExpression = [&](const Reference& ref) -> ast::Expression* {
        return ref.tag == ReferenceTag::Local && ref.domain == RecordDomain::Object
                   ? objects.getExpression(ObjectId{ref.value})
                   : nullptr;
    };
    auto patternReference = [&](const Reference& ref) -> const ast::Pattern* {
        return ref.tag == ReferenceTag::Local && ref.domain == RecordDomain::Object
                   ? objects.getPattern(ObjectId{ref.value})
                   : nullptr;
    };
    for (auto i : *expressionOrder) {
        auto& record = view.getRecords()[i];
        if (auto kind = getPatternKind(RecordKind(record.kind))) {
            auto payload = decodePatternPayload(view.getPayload(i), *kind, context.builtins,
                                                limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto snapshot = decodePatternSnapshot(*payload, common, expressionReference,
                                                  patternReference, context.builtins,
                                                  limits.maxEdges);
            if (!snapshot)
                return nonstd::make_unexpected(snapshot.error());
            auto restored = PatternSnapshotAccess::restore(compilation, *snapshot, limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            auto bound = objects.bind(ObjectId{record.id}, **restored);
            if (!bound)
                return nonstd::make_unexpected(bound.error());
            continue;
        }
        ast::Expression* expression;
        if (auto kind = getLiteralExpressionKind(RecordKind(record.kind))) {
            auto payload = decodeLiteralPayload(view.getPayload(i), *kind, context.builtins,
                                                limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto snapshot = decodeLiteralSnapshot(*payload, common, context.value, context.builtins,
                                                  limits.maxEdges, limits.maxBytes);
            if (!snapshot)
                return nonstd::make_unexpected(snapshot.error());
            auto restored = LiteralSnapshotAccess::restore(compilation, *snapshot, limits.maxBytes);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::ConditionalExpression) {
            auto payload = decodeConditionalExpressionPayload(view.getPayload(i), context.builtins,
                                                              limits.maxEdges, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto restored = restoreConditionalExpression(compilation, *payload, common,
                                                         mutableExpression, patternReference,
                                                         context.value, context.builtins,
                                                         limits.maxEdges, limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::TaggedUnionExpression) {
            auto payload = decodeTaggedUnionExpressionPayload(view.getPayload(i), context.builtins,
                                                              limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto snapshot = decodeTaggedUnionExpressionSnapshot(*payload, common,
                                                                expressionReference, context.value,
                                                                context.builtins, limits.maxEdges);
            if (!snapshot)
                return nonstd::make_unexpected(snapshot.error());
            auto restored = TaggedUnionExpressionSnapshotAccess::restore(compilation, *snapshot);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::MemberAccessExpression) {
            auto payload = decodeMemberAccessExpressionPayload(view.getPayload(i), context.builtins,
                                                               limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto restored = restoreMemberAccessExpression(compilation, *payload, common,
                                                          mutableExpression, context.value,
                                                          context.builtins, limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::ConcatenationExpression ||
                 RecordKind(record.kind) == RecordKind::ReplicationExpression) {
            auto kind = RecordKind(record.kind) == RecordKind::ConcatenationExpression
                            ? ast::ExpressionKind::Concatenation
                            : ast::ExpressionKind::Replication;
            auto payload = decodeConcatenationPayload(view.getPayload(i), kind, context.builtins,
                                                      limits.maxEdges, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto restored = restoreConcatenation(compilation, *payload, common, mutableExpression,
                                                 context.value, context.builtins, limits.maxEdges,
                                                 limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::ElementSelectExpression ||
                 RecordKind(record.kind) == RecordKind::RangeSelectExpression) {
            auto kind = RecordKind(record.kind) == RecordKind::ElementSelectExpression
                            ? ast::ExpressionKind::ElementSelect
                            : ast::ExpressionKind::RangeSelect;
            auto payload = decodeSelectExpressionPayload(view.getPayload(i), kind, context.builtins,
                                                         limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto restored = restoreSelectExpression(compilation, *payload, common,
                                                    mutableExpression, context.value,
                                                    context.builtins, limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::BinaryExpression) {
            auto payload = decodeBinaryExpressionPayload(view.getPayload(i), context.builtins,
                                                         limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto restored = restoreBinaryExpression(compilation, *payload, common,
                                                    mutableExpression, context.value,
                                                    context.builtins, limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::UnaryExpression) {
            auto payload = decodeUnaryExpressionPayload(view.getPayload(i), context.builtins,
                                                        limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto restored = restoreUnaryExpression(compilation, *payload, common, mutableExpression,
                                                   context.value, context.builtins,
                                                   limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::ConversionExpression) {
            auto payload = decodeConversionExpressionPayload(view.getPayload(i), context.builtins,
                                                             limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto restored = restoreConversionExpression(compilation, *payload, common,
                                                        mutableExpression, context.value,
                                                        context.builtins, limits.maxEdges);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::DataTypeExpression ||
                 RecordKind(record.kind) == RecordKind::TypeReferenceExpression) {
            auto kind = RecordKind(record.kind) == RecordKind::DataTypeExpression
                            ? ast::ExpressionKind::DataType
                            : ast::ExpressionKind::TypeReference;
            auto payload = decodeTypeExpressionPayload(view.getPayload(i), kind, context.builtins,
                                                       limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto snapshot = decodeTypeExpressionSnapshot(*payload, common, context.value,
                                                         context.builtins, limits.maxEdges);
            if (!snapshot)
                return nonstd::make_unexpected(snapshot.error());
            auto restored = TypeExpressionSnapshotAccess::restore(compilation, *snapshot);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::NamedValue) {
            auto payload = decodeNamedValuePayload(view.getPayload(i), context.builtins,
                                                   limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto snapshot = decodeNamedValueSnapshot(*payload, common, context.value,
                                                     context.builtins, limits.maxEdges);
            if (!snapshot)
                return nonstd::make_unexpected(snapshot.error());
            auto restored = NamedValueSnapshotAccess::restore(compilation, *snapshot);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
            expression = *restored;
        }
        else if (RecordKind(record.kind) == RecordKind::InvalidExpression) {
            auto payload = decodeInvalidExpressionPayload(view.getPayload(i), context.builtins,
                                                          limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto snapshot = decodeInvalidExpressionSnapshot(*payload, common, expressionReference,
                                                            context.value, context.builtins,
                                                            limits.maxEdges);
            if (!snapshot)
                return nonstd::make_unexpected(snapshot.error());
            expression = compilation.emplace<ast::InvalidExpression>(snapshot->child,
                                                                     *snapshot->common.type);
            auto restored = ExpressionSnapshotAccess::restore(compilation, *expression,
                                                              snapshot->common);
            if (!restored)
                return nonstd::make_unexpected(restored.error());
        }
        else {
            return nonstd::make_unexpected("unsupported expression allocation kind"s);
        }
        auto bound = objects.bind(ObjectId{record.id}, *expression);
        if (!bound)
            return nonstd::make_unexpected(bound.error());
    }
    if (!objects.allBound())
        return nonstd::make_unexpected("cyclic or incomplete semantic allocation graph"s);
    return {};
}
nonstd::expected<void, std::string> restoreSemanticSymbol(ast::Compilation& compilation,
                                                          const RecordTableView& view,
                                                          RestoredSymbolTable& objects, ObjectId id,
                                                          const SemanticRestoreContext& context,
                                                          const SyntaxGraphLimits& limits) {
    using namespace ast;
    auto index = findRecord(view, objects, id);
    auto target = objects.getSymbol(id);
    if (&objects.getCompilation() != &compilation || compilation.isFrozen() || !index || !target ||
        !objects.allBound() || objects.size() > limits.maxObjects ||
        view.getPayload(*index).size() > limits.maxBytes)
        return nonstd::make_unexpected("semantic symbol identities are not allocated"s);
    auto symbol = [&](const Reference& ref) { return resolveSymbol(objects, context, ref); };
    SymbolRestoreContext common{context.string, context.location, context.syntax, symbol};
    auto bytes = view.getPayload(*index);
    switch (RecordKind(view.getRecords()[*index].kind)) {
        case RecordKind::PackedArrayType:
        case RecordKind::FixedSizeUnpackedArrayType:
        case RecordKind::DynamicArrayType:
        case RecordKind::DPIOpenArrayType:
        case RecordKind::AssociativeArrayType:
        case RecordKind::QueueType: {
            auto kind = *getArraySymbolKind(RecordKind(view.getRecords()[*index].kind));
            auto payload = decodeArrayTypePayload(bytes, kind, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeArrayTypeSnapshot(*payload, common, context.builtins,
                                                 limits.maxEdges, limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return ArrayTypeSnapshotAccess::restore(compilation, target->as<Type>(), *state);
        }
        case RecordKind::EnumType: {
            auto payload = decodeEnumTypePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeEnumTypeSnapshot(*payload, common, context.builtins, limits.maxEdges,
                                                limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return EnumTypeSnapshotAccess::restore(compilation, target->as<EnumType>(), *state);
        }
        case RecordKind::EnumValue: {
            auto payload = decodeEnumValuePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto declaration = [&](const Reference& ref) -> const ast::EnumDeclaration* {
                if (ref.tag == ReferenceTag::Local)
                    return objects.getEnumDeclaration(ObjectId{ref.value});
                return context.nonlocalEnumDeclaration ? context.nonlocalEnumDeclaration(ref)
                                                       : nullptr;
            };
            auto state = decodeEnumValueSnapshot(*payload, common, declaration, context.value,
                                                 context.builtins, limits.maxEdges,
                                                 limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return EnumValueSnapshotAccess::restore(compilation, target->as<EnumValueSymbol>(),
                                                    *state);
        }
        case RecordKind::TransparentMember: {
            auto payload = decodeTransparentMemberPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restoreTransparentMember(compilation, target->as<TransparentMemberSymbol>(),
                                            *payload, common, context.builtins, limits.maxEdges,
                                            limits.maxBytes);
        }
        case RecordKind::CompilationUnit: {
            auto payload = decodeCompilationUnitPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restoreCompilationUnit(compilation, target->as<CompilationUnitSymbol>(),
                                          *payload, common, context.library, context.builtins,
                                          limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::Attribute: {
            auto payload = decodeAttributePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restoreAttribute(compilation, target->as<AttributeSymbol>(), *payload, common,
                                    context.value, context.builtins, limits.maxEdges,
                                    limits.maxBytes);
        }
        case RecordKind::ParameterSymbol: {
            auto payload = decodeParameterSymbolPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeParameterSymbolSnapshot(*payload, common, context.value,
                                                       context.builtins, limits.maxEdges,
                                                       limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return ParameterSymbolSnapshotAccess::restore(compilation,
                                                          target->as<ParameterSymbol>(), *state);
        }
        case RecordKind::Net: {
            auto payload = decodeNetPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeNetSnapshot(*payload, common, context.timing, context.builtins,
                                           limits.maxEdges, limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return NetSnapshotAccess::restore(compilation, target->as<NetSymbol>(), *state);
        }
        case RecordKind::TypeParameter: {
            auto payload = decodeTypeParameterPayload(bytes, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto local = [&](ObjectId alias) { return objects.getSymbol(alias); };
            auto state = decodeTypeParameterSnapshot(*payload, common, local, limits.maxEdges,
                                                     limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return TypeParameterSnapshotAccess::restore(compilation,
                                                        target->as<TypeParameterSymbol>(), *state);
        }
        case RecordKind::PackageImport: {
            auto payload = decodeImportPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeImportSnapshot(*payload, common, context.builtins, limits.maxEdges,
                                              limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return ImportSnapshotAccess::restore(compilation, *target, *state);
        }
        case RecordKind::Package: {
            auto payload = decodePackagePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodePackageSnapshot(*payload, common, context.builtins, limits.maxEdges,
                                               limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return PackageSnapshotAccess::restore(compilation, target->as<PackageSymbol>(), *state,
                                                  limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::DeferredMember: {
            auto payload = decodeDeferredMemberPayload(bytes, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeDeferredMemberSnapshot(*payload, common, limits.maxEdges,
                                                      limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return DeferredMemberSnapshotAccess::restore(compilation, *target, *state);
        }
        case RecordKind::Definition: {
            auto payload = decodeDefinitionPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restoreDefinition(compilation, target->as<DefinitionSymbol>(), *payload,
                                     {common, context.library, context.expression, context.tree,
                                      context.builtins},
                                     limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::Port: {
            auto payload = decodePortPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodePortSnapshot(*payload, common, context.expression, context.builtins,
                                            limits.maxEdges, limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return PortSnapshotAccess::restore(compilation, target->as<PortSymbol>(), *state);
        }
        case RecordKind::Variable: {
            auto payload = decodeVariablePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restoreVariable(compilation, target->as<VariableSymbol>(), *payload, common,
                                   context.builtins, limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::ClassProperty: {
            auto payload = decodeClassPropertyPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restoreClassProperty(compilation, target->as<ClassPropertySymbol>(), *payload,
                                        common, context.builtins, limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::Field: {
            auto payload = decodeFieldPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restoreField(compilation, target->as<FieldSymbol>(), *payload, common,
                                context.builtins, limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::PatternVar: {
            auto payload = decodePatternVarPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            return restorePatternVar(compilation, target->as<PatternVarSymbol>(), *payload, common,
                                     context.builtins, limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::PackedStructType:
        case RecordKind::UnpackedStructType:
        case RecordKind::PackedUnionType:
        case RecordKind::UnpackedUnionType: {
            auto payload = decodeStructUnionTypePayload(bytes, target->kind, context.builtins,
                                                        limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeStructUnionTypeSnapshot(*payload, common, context.builtins,
                                                       limits.maxEdges, limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return StructUnionTypeSnapshotAccess::restore(compilation, target->as<Type>(), *state);
        }
        case RecordKind::FormalArgument: {
            auto payload = decodeFormalArgumentPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeFormalArgumentSnapshot(*payload, common, context.expression,
                                                      context.builtins, limits.maxEdges,
                                                      limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return FormalArgumentSnapshotAccess::restore(compilation,
                                                         target->as<FormalArgumentSymbol>(),
                                                         *state);
        }
        case RecordKind::ClassType: {
            auto payload = decodeClassTypePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeClassTypeSnapshot(*payload, common, context.expression,
                                                 context.builtins, limits.maxEdges,
                                                 limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return ClassTypeSnapshotAccess::restore(compilation, target->as<ClassType>(), *state,
                                                    limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::Subroutine: {
            auto payload = decodeSubroutinePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeSubroutineSnapshot(*payload, common, context.statement,
                                                  context.builtins, limits.maxEdges,
                                                  limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return SubroutineSnapshotAccess::restore(compilation, target->as<SubroutineSymbol>(),
                                                     *state, limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::MethodPrototype: {
            auto payload = decodeMethodPrototypePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeMethodPrototypeSnapshot(*payload, common, context.builtins,
                                                       limits.maxEdges, limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return MethodPrototypeSnapshotAccess::restore(compilation,
                                                          target->as<MethodPrototypeSymbol>(),
                                                          *state, limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::StatementBlock: {
            auto payload = decodeStatementBlockPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeStatementBlockSnapshot(*payload, common, context.statement,
                                                      context.builtins, limits.maxEdges,
                                                      limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return StatementBlockSnapshotAccess::restore(compilation,
                                                         target->as<StatementBlockSymbol>(), *state,
                                                         limits.maxEdges, limits.maxBytes);
        }
        case RecordKind::TypeAlias: {
            auto payload = decodeTypeAliasPayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeTypeAliasSnapshot(*payload, common, context.builtins,
                                                 limits.maxEdges, limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return TypeAliasSnapshotAccess::restore(compilation, target->as<TypeAliasType>(),
                                                    *state);
        }
        case RecordKind::ForwardingTypedef: {
            auto payload = decodeForwardingTypedefPayload(bytes, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeForwardingTypedefSnapshot(*payload, common, limits.maxEdges,
                                                         limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return ForwardingTypedefSnapshotAccess::restore(compilation,
                                                            target->as<ForwardingTypedefSymbol>(),
                                                            *state);
        }
        case RecordKind::NetType: {
            auto payload = decodeNetTypePayload(bytes, context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto state = decodeNetTypeSnapshot(*payload, common, context.builtins, limits.maxEdges,
                                               limits.maxBytes);
            if (!state)
                return nonstd::make_unexpected(state.error());
            return NetTypeSnapshotAccess::restore(compilation, target->as<NetType>(), *state);
        }
        default:
            return nonstd::make_unexpected("unsupported semantic symbol fixup record"s);
    }
}
nonstd::expected<void, std::string> restoreSemanticDeclaredType(
    const RecordTableView& view, RestoredSymbolTable& objects, ObjectId id,
    const SemanticRestoreContext& context) {
    auto index = findRecord(view, objects, id);
    auto target = objects.getDeclaredType(id);
    if (objects.getCompilation().isFrozen() || !index || !target || !objects.allBound() ||
        view.getRecords()[*index].kind != uint32_t(RecordKind::DeclaredType))
        return nonstd::make_unexpected("semantic declared type identity is not allocated"s);
    auto payload = decodeDeclaredTypePayload(view.getPayload(*index), context.builtins);
    if (!payload)
        return nonstd::make_unexpected(payload.error());
    auto symbol = [&](const Reference& ref) { return resolveSymbol(objects, context, ref); };
    auto type = [&](const Reference& ref) -> const ast::DeclaredType* {
        if (ref.tag == ReferenceTag::Null)
            return nullptr;
        return ref.tag == ReferenceTag::Local ? objects.getDeclaredType(ObjectId{ref.value})
                                              : context.nonlocalDeclaredType(ref);
    };
    auto state = decodeDeclaredTypeSnapshot(*payload,
                                            {symbol, type, context.expression, context.dimensions,
                                             context.syntax, context.location, context.builtins});
    if (!state)
        return nonstd::make_unexpected(state.error());
    return DeclaredTypeSnapshotAccess::restore(*target, *state);
}
nonstd::expected<void, std::string> restoreSemanticEnums(ast::Compilation& compilation,
                                                         const RecordTableView& view,
                                                         RestoredSymbolTable& objects,
                                                         const SemanticRestoreContext& context,
                                                         const SyntaxGraphLimits& limits) {
    if (&objects.getCompilation() != &compilation || compilation.isFrozen() ||
        !objects.allBound() || objects.size() > limits.maxObjects)
        return nonstd::make_unexpected("invalid enum field publication state"s);
    auto symbol = [&](const Reference& ref) { return resolveSymbol(objects, context, ref); };
    auto type = [&](ObjectId id) { return objects.getDeclaredType(id); };
    SymbolRestoreContext common{context.string, context.location, context.syntax, symbol};
    for (auto& group : objects.getEnumDeclarations()) {
        if (view.getPayload(group.recordIndex).size() > limits.maxBytes)
            return nonstd::make_unexpected("enum declaration payload limit exceeded"s);
        auto snapshot = decodeEnumDeclarationSnapshot(group.payload, common, type, context.builtins,
                                                      limits.maxEdges);
        if (!snapshot)
            return nonstd::make_unexpected(snapshot.error());
        auto target = objects.getEnumDeclaration(group.id);
        if (!target)
            return nonstd::make_unexpected("missing receiving enum declaration"s);
        auto restored = EnumDeclarationSnapshotAccess::restore(compilation, *target, *snapshot);
        if (!restored)
            return nonstd::make_unexpected(restored.error());
    }
    return {};
}

nonstd::expected<void, std::string> restoreSemanticScopes(ast::Compilation& compilation,
                                                          const RecordTableView& view,
                                                          RestoredSymbolTable& objects,
                                                          const SemanticRestoreContext& context,
                                                          const SyntaxGraphLimits& limits) {
    auto indexed = validatePublication(compilation, view, objects, context, limits);
    if (!indexed)
        return nonstd::make_unexpected(indexed.error());
    std::vector<std::pair<ast::Scope*, ScopePayload>> scopes;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        if (view.getRecords()[i].kind != uint32_t(RecordKind::ScopeState))
            continue;
        auto payload = decodeScopePayload(view.getPayload(i), context.builtins, limits.maxEdges);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        if (payload->owner.tag != ReferenceTag::Local)
            return nonstd::make_unexpected("nonlocal scope requires registration publication"s);
        auto owner = objects.getSymbol(ObjectId{payload->owner.value});
        auto scope = owner ? ScopeSnapshotAccess::getScope(*owner) : nullptr;
        if (!scope || &scope->getCompilation() != &compilation)
            return nonstd::make_unexpected("missing receiving local scope"s);
        if (scope->getFirstMember() || scope->getLastMember() ||
            !scope->getUnelaboratedNameMap().empty() || scope->getWildcardImportData())
            return nonstd::make_unexpected("local scope is already published"s);
        scopes.emplace_back(scope, std::move(*payload));
    }
    auto symbol = [&](const Reference& ref) { return resolveSymbol(objects, context, ref); };
    for (auto& [scope, payload] : scopes) {
        auto result = restoreScope(*scope, payload, {symbol, context.string, context.builtins},
                                   limits.maxEdges, limits.maxBytes);
        if (!result)
            return nonstd::make_unexpected(result.error());
    }
    return {};
}

nonstd::expected<void, std::string> restoreSemanticParents(ast::Compilation& compilation,
                                                           const RecordTableView& view,
                                                           RestoredSymbolTable& objects,
                                                           const SemanticRestoreContext& context,
                                                           const SyntaxGraphLimits& limits) {
    auto indexed = validatePublication(compilation, view, objects, context, limits);
    if (!indexed)
        return nonstd::make_unexpected(indexed.error());
    // Publishing attachments first would make member-list restoration reject the
    // already-parented members. Check every saved list before any parent mutation.
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        if (view.getRecords()[i].kind != uint32_t(RecordKind::ScopeState))
            continue;
        auto payload = decodeScopePayload(view.getPayload(i), context.builtins, limits.maxEdges);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        auto owner = resolveSymbol(objects, context, payload->owner);
        auto scope = owner ? owner->as_if<ast::Scope>() : nullptr;
        if (!scope || &scope->getCompilation() != &compilation)
            return nonstd::make_unexpected("missing published receiving scope"s);
        auto member = scope->getFirstMember();
        for (auto& saved : payload->members) {
            if (!member || member != resolveSymbol(objects, context, saved.symbol) ||
                uint32_t(member->getIndex()) != saved.index)
                return nonstd::make_unexpected("scope members must be published before parents"s);
            member = member->getNextSibling();
        }
        if (member)
            return nonstd::make_unexpected("published scope has unexpected members"s);
    }
    auto owner = [&](ObjectId id) { return objects.getSymbol(id); };
    auto symbol = [&](const Reference& ref) { return resolveSymbol(objects, context, ref); };
    std::vector<SymbolScopeRestore> fixups;
    fixups.reserve(indexed->size());
    for (auto& group : *indexed) {
        auto state = decodeSymbolScopeSnapshot(group.state, owner, symbol, context.builtins);
        if (!state)
            return nonstd::make_unexpected(state.error());
        if (state->symbol->kind == ast::SymbolKind::CompilationUnit && state->state.parent &&
            state->state.parent->asSymbol().kind == ast::SymbolKind::Root &&
            state->symbol->getParentScope() != state->state.parent)
            return nonstd::make_unexpected("root units must be registered before parent fixup"s);
        fixups.push_back(*state);
    }
    return restoreSymbolScopes(compilation, fixups, limits.maxEdges, limits.maxDepth);
}

nonstd::expected<void, std::string> restoreSemanticPortBackrefs(
    ast::Compilation& compilation, const RecordTableView& view, RestoredSymbolTable& objects,
    const SemanticRestoreContext& context, const SyntaxGraphLimits& limits) {
    auto indexed = validatePublication(compilation, view, objects, context, limits);
    if (!indexed)
        return nonstd::make_unexpected(indexed.error());
    auto owner = [&](ObjectId id) { return objects.getSymbol(id); };
    auto symbol = [&](const Reference& ref) { return resolveSymbol(objects, context, ref); };
    for (auto& group : *indexed) {
        auto state = decodeSymbolScopeSnapshot(group.state, owner, symbol, context.builtins);
        if (!state)
            return nonstd::make_unexpected(state.error());
        auto current = captureSymbolScope(*state->symbol);
        if (current.parent != state->state.parent || current.index != state->state.index ||
            (current.parent && &current.parent->getCompilation() != &compilation))
            return nonstd::make_unexpected("parents must be published before port backreferences"s);
    }
    std::vector<std::pair<ast::ValueSymbol*, std::vector<Reference>>> pending;
    uint64_t remaining = limits.maxEdges;
    for (size_t i = 0; i < view.getRecords().size(); i++) {
        auto& record = view.getRecords()[i];
        auto bytes = view.getPayload(i);
        auto collect = [&](auto decode) -> nonstd::expected<void, std::string> {
            if (bytes.size() > limits.maxBytes)
                return nonstd::make_unexpected("value backreference record byte limit exceeded"s);
            auto decoded = decode(bytes, context.builtins, limits.maxEdges);
            if (!decoded)
                return nonstd::make_unexpected(decoded.error());
            auto target = objects.getSymbol(ObjectId{record.id});
            auto value = target ? target->as_if<ast::ValueSymbol>() : nullptr;
            if (!value || value->getFirstPortBackref() ||
                decoded->portBackrefs.size() > remaining || bytes.size() > limits.maxBytes)
                return nonstd::make_unexpected("invalid value backreference target or limit"s);
            remaining -= decoded->portBackrefs.size();
            pending.emplace_back(value, std::move(decoded->portBackrefs));
            return {};
        };
        nonstd::expected<void, std::string> result;
        switch (RecordKind(record.kind)) {
            case RecordKind::Variable:
                result = collect(decodeVariablePayload);
                break;
            case RecordKind::ClassProperty:
                result = collect(decodeClassPropertyPayload);
                break;
            case RecordKind::Field:
                result = collect(decodeFieldPayload);
                break;
            case RecordKind::PatternVar:
                result = collect(decodePatternVarPayload);
                break;
            case RecordKind::FormalArgument:
                result = collect(decodeFormalArgumentPayload);
                break;
            case RecordKind::EnumValue:
                result = collect(decodeEnumValuePayload);
                break;
            case RecordKind::ParameterSymbol:
                result = collect(decodeParameterSymbolPayload);
                break;
            case RecordKind::Net:
                result = collect(decodeNetPayload);
                break;
            default:
                continue;
        }
        if (!result)
            return nonstd::make_unexpected(result.error());
    }
    for (auto& [value, refs] : pending) {
        auto result = restoreValuePortBackrefs(compilation, *value, refs, symbol, context.builtins,
                                               limits.maxEdges);
        if (!result)
            return nonstd::make_unexpected(result.error());
    }
    return {};
}

} // namespace slang::serialization::detail
