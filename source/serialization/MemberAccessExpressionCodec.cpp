// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "MemberAccessExpressionCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/ast/expressions/SelectExpressions.h"

namespace slang::serialization::detail {
namespace {
bool valid(const MemberAccessExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    return WireEnum<ast::ExpressionKind>::decode(value.common.kind) ==
               ast::ExpressionKind::MemberAccess &&
           validateExpressionState(value.common, builtins) &&
           validateReference(value.value, RecordDomain::Object, false, builtins) &&
           validateReference(value.member, RecordDomain::Object, false, builtins);
}

bool readPayload(std::span<const byte> bytes, std::span<const byte>& common, Reference& value,
                 Reference& member) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    return prefix.read(kind, 4) &&
           WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) ==
               ast::ExpressionKind::MemberAccess &&
           readReferenceShape(reader, value, RecordDomain::Object, false) &&
           readReferenceShape(reader, member, RecordDomain::Object, false) && !reader.remaining();
}
} // namespace

bool validateMemberAccessExpressionPayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    Reference value, member;
    return readPayload(bytes, common, value, member);
}

nonstd::expected<std::vector<byte>, std::string> encodeMemberAccessExpressionPayload(
    const MemberAccessExpressionPayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid member access expression state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto expression = encodeReference(value.value, RecordDomain::Object, false, builtins);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    auto member = encodeReference(value.member, RecordDomain::Object, false, builtins);
    if (!member)
        return nonstd::make_unexpected(member.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    bytes.insert(bytes.end(), expression->begin(), expression->end());
    bytes.insert(bytes.end(), member->begin(), member->end());
    return bytes;
}

nonstd::expected<MemberAccessExpressionPayload, std::string> decodeMemberAccessExpressionPayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    MemberAccessExpressionPayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, common, result.value, result.member))
        return nonstd::make_unexpected("invalid member access expression framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid member access expression references"s);
    return result;
}

nonstd::expected<MemberAccessExpressionPayload, std::string> captureMemberAccessExpression(
    const ast::Compilation& compilation, const ast::MemberAccessExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)>
        expressionReference,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = MemberAccessExpressionSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto member = context.symbol(*snapshot->member);
    if (!member)
        return nonstd::make_unexpected(member.error());
    auto value = expressionReference(*snapshot->value);
    if (!value)
        return nonstd::make_unexpected(value.error());
    MemberAccessExpressionPayload result{std::move(*common), *value, *member};
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid member access expression capture references"s);
    return result;
}

nonstd::expected<ast::MemberAccessExpression*, std::string> restoreMemberAccessExpression(
    ast::Compilation& compilation, const MemberAccessExpressionPayload& value,
    const SymbolRestoreContext& context,
    function_ref<ast::Expression*(const Reference&)> resolveExpression,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid member access expression restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto expression = resolveExpression(value.value);
    auto member = context.symbol(value.member);
    if (!expression || !member)
        return nonstd::make_unexpected("missing member access value or member"s);
    MemberAccessExpressionSnapshot snapshot{std::move(*common), expression, member};
    return MemberAccessExpressionSnapshotAccess::restore(compilation, snapshot, *expression);
}

} // namespace slang::serialization::detail
