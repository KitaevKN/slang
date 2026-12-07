// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "TaggedUnionExpressionCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/ast/symbols/VariableSymbols.h"

namespace slang::serialization::detail {
namespace {
bool valid(const TaggedUnionExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    return WireEnum<ast::ExpressionKind>::decode(value.common.kind) ==
               ast::ExpressionKind::TaggedUnion &&
           validateExpressionState(value.common, builtins) &&
           validateReference(value.member, RecordDomain::Object, false, builtins) &&
           validateReference(value.value, RecordDomain::Object, true, builtins);
}

bool readPayload(std::span<const byte> bytes, std::span<const byte>& common, Reference& member,
                 Reference& value) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    return prefix.read(kind, 4) &&
           WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) ==
               ast::ExpressionKind::TaggedUnion &&
           readReferenceShape(reader, member, RecordDomain::Object, false) &&
           readReferenceShape(reader, value, RecordDomain::Object, true) && !reader.remaining();
}
} // namespace

bool validateTaggedUnionExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    Reference member, value;
    return readPayload(bytes, common, member, value);
}

nonstd::expected<std::vector<byte>, std::string> encodeTaggedUnionExpressionPayload(
    const TaggedUnionExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid tagged union expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto member = encodeReference(value.member, RecordDomain::Object, false, builtins);
    if (!member)
        return nonstd::make_unexpected(member.error());
    auto expression = encodeReference(value.value, RecordDomain::Object, true, builtins);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    bytes.insert(bytes.end(), member->begin(), member->end());
    bytes.insert(bytes.end(), expression->begin(), expression->end());
    return bytes;
}

nonstd::expected<TaggedUnionExpressionPayload, std::string> decodeTaggedUnionExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    TaggedUnionExpressionPayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, common, result.member, result.value))
        return nonstd::make_unexpected("invalid tagged union expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid tagged union expression references"s);
    return result;
}

nonstd::expected<TaggedUnionExpressionPayload, std::string> captureTaggedUnionExpression(
    const ast::Compilation& compilation, const ast::TaggedUnionExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = TaggedUnionExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto member = context.symbol(*snapshot->member);
    if (!member)
        return nonstd::make_unexpected(member.error());
    TaggedUnionExpressionPayload result{std::move(*common), *member, {}};
    if (snapshot->value) {
        auto value = expressionReference(*snapshot->value);
        if (!value)
            return nonstd::make_unexpected(value.error());
        if (value->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing tagged union value reference"s);
        result.value = *value;
    }
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid tagged union expression capture references"s);
    return result;
}

nonstd::expected<TaggedUnionExpressionSnapshot, std::string> decodeTaggedUnionExpressionSnapshot(
    const TaggedUnionExpressionPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid tagged union expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto symbol = context.symbol(value.member);
    auto member = symbol ? symbol->as_if<ast::FieldSymbol>() : nullptr;
    if (!member)
        return nonstd::make_unexpected("tagged union expression member is not a field"s);
    const ast::Expression* expression = nullptr;
    if (value.value.tag != ReferenceTag::Null) {
        expression = resolveExpression(value.value);
        if (!expression)
            return nonstd::make_unexpected("missing tagged union value expression"s);
    }
    return TaggedUnionExpressionSnapshot{std::move(*common), member, expression};
}

} // namespace slang::serialization::detail
