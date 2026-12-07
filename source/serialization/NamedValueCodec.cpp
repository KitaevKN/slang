// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NamedValueCodec.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/ast/symbols/ValueSymbol.h"

namespace slang::serialization::detail {
namespace {
bool valid(const NamedValuePayload& value, std::span<const BuiltinReference> builtins) {
    return WireEnum<ast::ExpressionKind>::decode(value.common.kind) ==
               ast::ExpressionKind::NamedValue &&
           validateExpressionState(value.common, builtins) &&
           validateReference(value.symbol, RecordDomain::Object, false, builtins);
}

bool readPayload(std::span<const byte> bytes, std::span<const byte>& common, Reference& symbol) {
    BinaryReader reader(bytes);
    uint64_t size, kind;
    if (!reader.read(size, 8) || !reader.readBytes(size, common) ||
        !validateExpressionPayload(common))
        return false;
    BinaryReader prefix(common);
    return prefix.read(kind, 4) &&
           WireEnum<ast::ExpressionKind>::decode(uint32_t(kind)) ==
               ast::ExpressionKind::NamedValue &&
           readReferenceShape(reader, symbol, RecordDomain::Object, false) && !reader.remaining();
}
} // namespace

bool validateNamedValuePayload(std::span<const byte> bytes) {
    std::span<const byte> common;
    Reference symbol;
    return readPayload(bytes, common, symbol);
}

nonstd::expected<std::vector<byte>, std::string> encodeNamedValuePayload(
    const NamedValuePayload& value, std::span<const BuiltinReference> builtins) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid named value state"s);
    auto common = encodeExpressionPayload(value.common, builtins);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto symbol = encodeReference(value.symbol, RecordDomain::Object, false, builtins);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    std::vector<byte> bytes;
    appendInteger(bytes, common->size(), 8);
    bytes.insert(bytes.end(), common->begin(), common->end());
    bytes.insert(bytes.end(), symbol->begin(), symbol->end());
    return bytes;
}

nonstd::expected<NamedValuePayload, std::string> decodeNamedValuePayload(
    std::span<const byte> bytes, std::span<const BuiltinReference> builtins,
    uint64_t maxAttributes) {
    NamedValuePayload result;
    std::span<const byte> common;
    if (!readPayload(bytes, common, result.symbol))
        return nonstd::make_unexpected("invalid named value framing"s);
    auto expression = decodeExpressionPayload(common, builtins, maxAttributes);
    if (!expression)
        return nonstd::make_unexpected(expression.error());
    result.common = std::move(*expression);
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid named value references"s);
    return result;
}

nonstd::expected<NamedValuePayload, std::string> captureNamedValue(
    const ast::Compilation& compilation, const ast::NamedValueExpression& expression,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<ValueId, std::string>(const ConstantValue&)> internValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    auto snapshot = NamedValueSnapshotAccess::capture(compilation, expression);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureExpressionPayload(snapshot->common, context, internValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto symbol = context.symbol(*snapshot->symbol);
    if (!symbol)
        return nonstd::make_unexpected(symbol.error());
    NamedValuePayload result{std::move(*common), *symbol};
    if (!valid(result, builtins))
        return nonstd::make_unexpected("invalid named value capture references"s);
    return result;
}

nonstd::expected<NamedValueSnapshot, std::string> decodeNamedValueSnapshot(
    const NamedValuePayload& value, const SymbolRestoreContext& context,
    function_ref<const ConstantValue*(ValueId)> resolveValue,
    std::span<const BuiltinReference> builtins, uint64_t maxAttributes) {
    if (!valid(value, builtins))
        return nonstd::make_unexpected("invalid named value restore state"s);
    auto common = restoreExpressionPayload(value.common, context, resolveValue, builtins,
                                           maxAttributes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto symbol = context.symbol(value.symbol);
    auto target = symbol ? symbol->as_if<ast::ValueSymbol>() : nullptr;
    if (!target)
        return nonstd::make_unexpected("named value target is not a value symbol"s);
    return NamedValueSnapshot{std::move(*common), target};
}

} // namespace slang::serialization::detail
