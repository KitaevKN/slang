// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SemanticCapture.h"

#include "ArrayTypeCodec.h"
#include "AttributeCodec.h"
#include "BinaryExpressionCodec.h"
#include "ClassPropertyCodec.h"
#include "ClassTypeCodec.h"
#include "CompilationUnitCodec.h"
#include "ConcatenationCodec.h"
#include "ConditionalExpressionCodec.h"
#include "ConversionExpressionCodec.h"
#include "DeclaredTypeCodec.h"
#include "DeferredMemberCodec.h"
#include "DefinitionCodec.h"
#include "EnumCodec.h"
#include "EnumTypeCodec.h"
#include "FieldCodec.h"
#include "FormalArgumentCodec.h"
#include "ForwardingTypedefCodec.h"
#include "ImportCodec.h"
#include "InvalidExpressionCodec.h"
#include "LiteralCodec.h"
#include "MemberAccessExpressionCodec.h"
#include "MethodPrototypeCodec.h"
#include "NamedValueCodec.h"
#include "NetCodec.h"
#include "NetTypeCodec.h"
#include "PackageCodec.h"
#include "ParameterSymbolCodec.h"
#include "PatternCodec.h"
#include "PatternVarCodec.h"
#include "PortCodec.h"
#include "ScopeCodec.h"
#include "SelectExpressionCodec.h"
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

namespace slang::serialization::detail {

nonstd::expected<std::vector<OwnedRecord>, std::string> captureSemanticObject(
    const ast::Compilation& compilation, ObjectTable& objects, ObjectId id,
    const SemanticCaptureContext& context, const SyntaxGraphLimits& limits) {
    auto object = objects.getObject(id);
    if (!object)
        return nonstd::make_unexpected("missing queued semantic object"s);
    auto symbol = [&](const ast::Symbol& value) { return objects.reference(&value); };
    auto expression = [&](const ast::Expression& value) { return objects.reference(&value); };
    auto pattern = [&](const ast::Pattern& value) { return objects.reference(&value); };
    auto statement = [&](const ast::Statement& value) { return objects.reference(&value); };
    auto timing = [&](const ast::TimingControl& value) { return objects.reference(&value); };
    auto tree = [&](const syntax::SyntaxTree& value) { return objects.reference(&value); };
    auto declaredType = [&](const ast::DeclaredType& value) { return objects.reference(&value); };
    auto declaration = [&](const ast::EnumDeclaration& value) { return objects.reference(&value); };
    auto dimensions = [&](const VariableDimensions& value) { return objects.reference(&value); };
    SymbolCaptureContext common{context.string, context.location, context.syntax, symbol};
    std::vector<OwnedRecord> result;
    uint64_t remaining = limits.maxBytes;
    auto append = [&](RecordKind kind, uint64_t recordId,
                      nonstd::expected<std::vector<byte>, std::string> bytes)
        -> nonstd::expected<void, std::string> {
        if (!bytes)
            return nonstd::make_unexpected(bytes.error());
        if (bytes->size() > remaining)
            return nonstd::make_unexpected("semantic object byte limit exceeded"s);
        remaining -= bytes->size();
        result.push_back({kind, recordId, std::move(*bytes)});
        return {};
    };
    nonstd::expected<void, std::string> added;
    if (auto ptr = std::get_if<const ast::Symbol*>(&*object)) {
        const auto& value = **ptr;
        switch (value.kind) {
            case ast::SymbolKind::CompilationUnit: {
                auto payload = captureCompilationUnit(compilation,
                                                      value.as<ast::CompilationUnitSymbol>(),
                                                      common, context.library, context.builtins,
                                                      limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::CompilationUnit, id.value,
                               encodeCompilationUnitPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Definition: {
                auto payload = captureDefinition(compilation, value.as<ast::DefinitionSymbol>(),
                                                 {common, context.library, expression, tree,
                                                  context.builtins},
                                                 limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Definition, id.value,
                               encodeDefinitionPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::ExplicitImport:
            case ast::SymbolKind::WildcardImport: {
                auto payload = captureImport(compilation, value, common, context.builtins,
                                             limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::PackageImport, id.value,
                               encodeImportPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::DeferredMember: {
                auto payload = captureDeferredMember(compilation, value, common, limits.maxEdges,
                                                     limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::DeferredMember, id.value,
                               encodeDeferredMemberPayload(*payload));
                break;
            }
            case ast::SymbolKind::Package: {
                auto payload = capturePackage(compilation, value.as<ast::PackageSymbol>(), common,
                                              context.builtins, limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Package, id.value,
                               encodePackagePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::TypeParameter: {
                auto payload = captureTypeParameter(compilation,
                                                    value.as<ast::TypeParameterSymbol>(), common,
                                                    declaredType, limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::TypeParameter, id.value,
                               encodeTypeParameterPayload(*payload));
                break;
            }
            case ast::SymbolKind::ForwardingTypedef: {
                auto payload = captureForwardingTypedef(compilation,
                                                        value.as<ast::ForwardingTypedefSymbol>(),
                                                        common, limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::ForwardingTypedef, id.value,
                               encodeForwardingTypedefPayload(*payload));
                break;
            }
            case ast::SymbolKind::TypeAlias: {
                auto payload = captureTypeAlias(compilation, value.as<ast::TypeAliasType>(), common,
                                                declaredType, context.builtins, limits.maxEdges,
                                                limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::TypeAlias, id.value,
                               encodeTypeAliasPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Parameter: {
                auto payload = captureParameterSymbol(compilation, value.as<ast::ParameterSymbol>(),
                                                      common, declaredType, context.value,
                                                      context.builtins, limits.maxEdges,
                                                      limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::ParameterSymbol, id.value,
                               encodeParameterSymbolPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::NetType: {
                auto payload = captureNetType(compilation, value.as<ast::NetType>(), common,
                                              declaredType, context.builtins, limits.maxEdges,
                                              limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::NetType, id.value,
                               encodeNetTypePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Port: {
                auto payload = capturePort(compilation, value.as<ast::PortSymbol>(), common,
                                           expression, context.builtins, limits.maxEdges,
                                           limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Port, id.value,
                               encodePortPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Net: {
                auto payload = captureNet(compilation, value.as<ast::NetSymbol>(), common,
                                          declaredType, timing, context.builtins, limits.maxEdges,
                                          limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Net, id.value,
                               encodeNetPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::StatementBlock: {
                auto payload = captureStatementBlock(compilation,
                                                     value.as<ast::StatementBlockSymbol>(), common,
                                                     statement, context.builtins, limits.maxEdges,
                                                     limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::StatementBlock, id.value,
                               encodeStatementBlockPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::MethodPrototype: {
                auto payload = captureMethodPrototype(compilation,
                                                      value.as<ast::MethodPrototypeSymbol>(),
                                                      common, declaredType, context.builtins,
                                                      limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::MethodPrototype, id.value,
                               encodeMethodPrototypePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Subroutine: {
                auto payload = captureSubroutine(compilation, value.as<ast::SubroutineSymbol>(),
                                                 common, declaredType, statement, context.builtins,
                                                 limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Subroutine, id.value,
                               encodeSubroutinePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::ClassType: {
                auto payload = captureClassType(compilation, value.as<ast::ClassType>(), common,
                                                expression, context.builtins, limits.maxEdges,
                                                limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::ClassType, id.value,
                               encodeClassTypePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::PackedArrayType:
            case ast::SymbolKind::FixedSizeUnpackedArrayType:
            case ast::SymbolKind::DynamicArrayType:
            case ast::SymbolKind::DPIOpenArrayType:
            case ast::SymbolKind::AssociativeArrayType:
            case ast::SymbolKind::QueueType: {
                auto payload = captureArrayType(compilation, value.as<ast::Type>(), common,
                                                context.builtins, limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(*getArrayRecordKind(value.kind), id.value,
                               encodeArrayTypePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::EnumType: {
                auto payload = captureEnumType(compilation, value.as<ast::EnumType>(), common,
                                               context.builtins, limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::EnumType, id.value,
                               encodeEnumTypePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::PackedStructType:
            case ast::SymbolKind::UnpackedStructType:
            case ast::SymbolKind::PackedUnionType:
            case ast::SymbolKind::UnpackedUnionType: {
                auto payload = captureStructUnionType(compilation, value.as<ast::Type>(), common,
                                                      context.builtins, limits.maxEdges,
                                                      limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(*getStructUnionRecordKind(value.kind), id.value,
                               encodeStructUnionTypePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Field: {
                auto payload = captureField(compilation, value.as<ast::FieldSymbol>(), common,
                                            declaredType, context.builtins, limits.maxEdges,
                                            limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Field, id.value,
                               encodeFieldPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::PatternVar: {
                auto payload = capturePatternVar(compilation, value.as<ast::PatternVarSymbol>(),
                                                 common, declaredType, context.builtins,
                                                 limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::PatternVar, id.value,
                               encodePatternVarPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::ClassProperty: {
                auto payload = captureClassProperty(compilation,
                                                    value.as<ast::ClassPropertySymbol>(), common,
                                                    declaredType, context.builtins, limits.maxEdges,
                                                    limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::ClassProperty, id.value,
                               encodeClassPropertyPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::FormalArgument: {
                auto payload = captureFormalArgument(compilation,
                                                     value.as<ast::FormalArgumentSymbol>(), common,
                                                     declaredType, expression, context.builtins,
                                                     limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::FormalArgument, id.value,
                               encodeFormalArgumentPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::EnumValue: {
                auto payload = captureEnumValue(compilation, value.as<ast::EnumValueSymbol>(),
                                                common, declaredType, declaration, context.value,
                                                context.builtins, limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::EnumValue, id.value,
                               encodeEnumValuePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::TransparentMember: {
                auto payload = captureTransparentMember(compilation,
                                                        value.as<ast::TransparentMemberSymbol>(),
                                                        common, context.builtins, limits.maxEdges,
                                                        limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::TransparentMember, id.value,
                               encodeTransparentMemberPayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Variable: {
                auto payload = captureVariable(compilation, value.as<ast::VariableSymbol>(), common,
                                               declaredType, context.builtins, limits.maxEdges,
                                               limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Variable, id.value,
                               encodeVariablePayload(*payload, context.builtins));
                break;
            }
            case ast::SymbolKind::Attribute: {
                auto payload = captureAttribute(compilation, value.as<ast::AttributeSymbol>(),
                                                common, context.value, context.builtins,
                                                limits.maxEdges, limits.maxBytes);
                if (!payload)
                    return nonstd::make_unexpected(payload.error());
                added = append(RecordKind::Attribute, id.value,
                               encodeAttributePayload(*payload, context.builtins));
                break;
            }
            default:
                return nonstd::make_unexpected("unsupported semantic symbol kind: "s +
                                               std::string(toString(value.kind)));
        }
        if (!added)
            return nonstd::make_unexpected(added.error());
        if (auto scope = value.as_if<ast::Scope>()) {
            auto payload = captureScope(*scope, {symbol, context.string, context.builtins},
                                        limits.maxEdges, limits.maxBytes);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::ScopeState, 0,
                           encodeScopePayload(*payload, context.builtins));
        }
        if (!added)
            return nonstd::make_unexpected(added.error());
        auto attachment = captureSymbolScopePayload(value, symbol, context.builtins);
        if (!attachment)
            return nonstd::make_unexpected(attachment.error());
        added = append(RecordKind::SymbolScope, 0,
                       encodeSymbolScopePayload(*attachment, context.builtins));
    }
    else if (auto ptr = std::get_if<const ast::Expression*>(&*object)) {
        if ((*ptr)->kind == ast::ExpressionKind::ConditionalOp) {
            auto payload = captureConditionalExpression(
                compilation, (*ptr)->as<ast::ConditionalExpression>(), common, expression, pattern,
                context.value, context.builtins, limits.maxEdges, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::ConditionalExpression, id.value,
                           encodeConditionalExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::TaggedUnion) {
            auto payload = captureTaggedUnionExpression(compilation,
                                                        (*ptr)->as<ast::TaggedUnionExpression>(),
                                                        common, expression, context.value,
                                                        context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::TaggedUnionExpression, id.value,
                           encodeTaggedUnionExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::MemberAccess) {
            auto payload = captureMemberAccessExpression(compilation,
                                                         (*ptr)->as<ast::MemberAccessExpression>(),
                                                         common, expression, context.value,
                                                         context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::MemberAccessExpression, id.value,
                           encodeMemberAccessExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::Concatenation ||
                 (*ptr)->kind == ast::ExpressionKind::Replication) {
            auto payload = captureConcatenation(compilation, **ptr, common, expression,
                                                context.value, context.builtins, limits.maxEdges,
                                                limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto kind = (*ptr)->kind == ast::ExpressionKind::Concatenation
                            ? RecordKind::ConcatenationExpression
                            : RecordKind::ReplicationExpression;
            added = append(kind, id.value, encodeConcatenationPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::ElementSelect ||
                 (*ptr)->kind == ast::ExpressionKind::RangeSelect) {
            auto payload = captureSelectExpression(compilation, **ptr, common, expression,
                                                   context.value, context.builtins,
                                                   limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto kind = (*ptr)->kind == ast::ExpressionKind::ElementSelect
                            ? RecordKind::ElementSelectExpression
                            : RecordKind::RangeSelectExpression;
            added = append(kind, id.value,
                           encodeSelectExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::BinaryOp) {
            auto payload = captureBinaryExpression(compilation, (*ptr)->as<ast::BinaryExpression>(),
                                                   common, expression, context.value,
                                                   context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::BinaryExpression, id.value,
                           encodeBinaryExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::UnaryOp) {
            auto payload = captureUnaryExpression(compilation, (*ptr)->as<ast::UnaryExpression>(),
                                                  common, expression, context.value,
                                                  context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::UnaryExpression, id.value,
                           encodeUnaryExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::Conversion) {
            auto payload = captureConversionExpression(compilation,
                                                       (*ptr)->as<ast::ConversionExpression>(),
                                                       common, expression, context.value,
                                                       context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::ConversionExpression, id.value,
                           encodeConversionExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::DataType ||
                 (*ptr)->kind == ast::ExpressionKind::TypeReference) {
            auto payload = captureTypeExpression(compilation, **ptr, common, context.value,
                                                 context.builtins, limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            auto kind = (*ptr)->kind == ast::ExpressionKind::DataType
                            ? RecordKind::DataTypeExpression
                            : RecordKind::TypeReferenceExpression;
            added = append(kind, id.value, encodeTypeExpressionPayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::NamedValue) {
            auto payload = captureNamedValue(compilation, (*ptr)->as<ast::NamedValueExpression>(),
                                             common, context.value, context.builtins,
                                             limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::NamedValue, id.value,
                           encodeNamedValuePayload(*payload, context.builtins));
        }
        else if ((*ptr)->kind == ast::ExpressionKind::Invalid) {
            auto payload = captureInvalidExpression(compilation,
                                                    (*ptr)->as<ast::InvalidExpression>(), common,
                                                    expression, context.value, context.builtins,
                                                    limits.maxEdges);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(RecordKind::InvalidExpression, id.value,
                           encodeInvalidExpressionPayload(*payload, context.builtins));
        }
        else {
            auto kind = getLiteralRecordKind((*ptr)->kind);
            if (!kind)
                return nonstd::make_unexpected("unsupported materialized expression kind"s);
            auto payload = captureLiteral(compilation, **ptr, common, context.value,
                                          context.builtins, limits.maxEdges, limits.maxBytes);
            if (!payload)
                return nonstd::make_unexpected(payload.error());
            added = append(*kind, id.value, encodeLiteralPayload(*payload, context.builtins));
        }
    }
    else if (auto ptr = std::get_if<const ast::Pattern*>(&*object)) {
        auto payload = capturePattern(**ptr, common, expression, pattern, context.builtins,
                                      limits.maxEdges);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        auto kind = getPatternRecordKind((*ptr)->kind);
        if (!kind)
            return nonstd::make_unexpected("unsupported native pattern kind"s);
        added = append(*kind, id.value, encodePatternPayload(*payload, context.builtins));
    }
    else if (auto ptr = std::get_if<const ast::EnumDeclaration*>(&*object)) {
        auto payload = captureEnumDeclaration(compilation, **ptr, common, declaredType,
                                              context.builtins, limits.maxEdges);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        added = append(RecordKind::EnumDeclaration, id.value,
                       encodeEnumDeclarationPayload(*payload, context.builtins));
    }
    else if (auto ptr = std::get_if<const ast::DeclaredType*>(&*object)) {
        auto payload = captureDeclaredType(**ptr,
                                           {symbol, declaredType, expression, dimensions,
                                            context.syntax, context.location, context.builtins});
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        added = append(RecordKind::DeclaredType, id.value,
                       encodeDeclaredTypePayload(*payload, context.builtins));
    }
    else if (auto ptr = std::get_if<const DimensionList*>(&*object)) {
        if ((*ptr)->size() > limits.maxEdges)
            return nonstd::make_unexpected("dimension capture edge limit exceeded"s);
        auto anchor = context.dimensionAnchor(**ptr);
        if (!anchor)
            return nonstd::make_unexpected(anchor.error());
        auto payload = captureDimensions(**ptr, *anchor, context.syntax);
        if (!payload)
            return nonstd::make_unexpected(payload.error());
        added = append(RecordKind::VariableDimensions, id.value, encodeDimensionPayload(*payload));
    }
    else if (auto ptr = std::get_if<const syntax::SyntaxTree*>(&*object)) {
        auto state = context.tree(**ptr);
        if (!state)
            return nonstd::make_unexpected(state.error());
        auto records = encodeSyntaxTreeState(id, state->view(), context.string, limits);
        if (!records)
            return nonstd::make_unexpected(records.error());
        for (auto& record : *records) {
            added = append(record.kind, record.id, std::move(record.payload));
            if (!added)
                return nonstd::make_unexpected(added.error());
        }
    }
    else {
        return nonstd::make_unexpected("unsupported semantic object category"s);
    }
    if (!added)
        return nonstd::make_unexpected(added.error());
    return result;
}

} // namespace slang::serialization::detail
