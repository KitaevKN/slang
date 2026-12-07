// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "NetCodec.h"

#include "SlcuWireEnums.h"

#include "slang/ast/types/NetType.h"

namespace slang::serialization::detail {

nonstd::expected<NetPayload, std::string> captureNet(
    const ast::Compilation& compilation, const ast::NetSymbol& net,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::DeclaredType&)> declaredType,
    function_ref<nonstd::expected<Reference, std::string>(const ast::TimingControl&)> timing,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (net.name.size() > maxNameBytes || compilation.getAttributes(net).size() > maxEntries)
        return nonstd::make_unexpected("net capture limit exceeded"s);
    auto ports = captureValuePortBackrefs(net, context.symbol, builtins,
                                          maxEntries - compilation.getAttributes(net).size());
    if (!ports)
        return nonstd::make_unexpected(ports.error());
    auto snapshot = NetSnapshotAccess::capture(compilation, net);
    if (!snapshot)
        return nonstd::make_unexpected(snapshot.error());
    auto common = captureSymbolPayload(snapshot->common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto expansion = WireEnum<ast::NetSymbol::ExpansionHint>::encode(snapshot->expansionHint);
    if (!expansion)
        return nonstd::make_unexpected("invalid net expansion hint"s);
    auto declared = declaredType(*net.getDeclaredType());
    if (!declared)
        return nonstd::make_unexpected(declared.error());
    if (declared->tag != ReferenceTag::Local || declared->domain != RecordDomain::Object ||
        !declared->value)
        return nonstd::make_unexpected("net declared type must be a local identity"s);
    auto type = context.symbol(*snapshot->netType);
    if (!type)
        return nonstd::make_unexpected(type.error());
    NetPayload result;
    result.common = std::move(*common);
    result.declaredType = ObjectId{declared->value};
    result.netType = *type;
    result.expansionHint = *expansion;
    result.isImplicit = snapshot->isImplicit;
    result.delayInitialized = snapshot->delay.has_value();
    result.portBackrefs = std::move(*ports);
    if (snapshot->delay && *snapshot->delay) {
        auto delay = timing(**snapshot->delay);
        if (!delay)
            return nonstd::make_unexpected(delay.error());
        if (delay->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing cached net delay identity"s);
        result.delay = *delay;
    }
    if (!validateNetState(result, builtins))
        return nonstd::make_unexpected("invalid net references"s);
    return result;
}

nonstd::expected<NetSnapshot, std::string> decodeNetSnapshot(
    const NetPayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::TimingControl*(const Reference&)> timing,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    if (value.portBackrefs.size() > maxEntries ||
        value.common.attributes.size() > maxEntries - value.portBackrefs.size() ||
        !validateNetState(value, builtins))
        return nonstd::make_unexpected("invalid net state or entry limit"s);
    auto common = restoreSymbolPayload(value.common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto symbol = context.symbol(value.netType);
    if (!symbol || symbol->kind != ast::SymbolKind::NetType)
        return nonstd::make_unexpected("net type referent has incorrect kind"s);
    NetSnapshot result;
    result.common = std::move(*common);
    result.netType = &symbol->as<ast::NetType>();
    result.expansionHint = *WireEnum<ast::NetSymbol::ExpansionHint>::decode(value.expansionHint);
    result.isImplicit = value.isImplicit;
    if (value.delayInitialized) {
        result.delay = nullptr;
        if (value.delay.tag != ReferenceTag::Null) {
            auto delay = timing(value.delay);
            if (!delay)
                return nonstd::make_unexpected("missing cached net delay"s);
            result.delay = delay;
        }
    }
    return result;
}

} // namespace slang::serialization::detail
