// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "BuiltinDeclaredTypes.h"

#include "DeclaredTypeSnapshot.h"
#include "SlcuWireEnums.h"

#include "slang/ast/Symbol.h"
#include "slang/ast/types/DeclaredType.h"

namespace slang::serialization::detail {

nonstd::expected<BuiltinDeclaredTypes, std::string> BuiltinDeclaredTypes::create(
    const BuiltinSymbols& symbols) {
    const std::pair<BuiltinDeclaredType, BuiltinSymbol> entries[] = {
        {BuiltinDeclaredType::NetWire, BuiltinSymbol::NetWire},
        {BuiltinDeclaredType::NetWAnd, BuiltinSymbol::NetWAnd},
        {BuiltinDeclaredType::NetWOr, BuiltinSymbol::NetWOr},
        {BuiltinDeclaredType::NetTri, BuiltinSymbol::NetTri},
        {BuiltinDeclaredType::NetTriAnd, BuiltinSymbol::NetTriAnd},
        {BuiltinDeclaredType::NetTriOr, BuiltinSymbol::NetTriOr},
        {BuiltinDeclaredType::NetTri0, BuiltinSymbol::NetTri0},
        {BuiltinDeclaredType::NetTri1, BuiltinSymbol::NetTri1},
        {BuiltinDeclaredType::NetTriReg, BuiltinSymbol::NetTriReg},
        {BuiltinDeclaredType::NetSupply0, BuiltinSymbol::NetSupply0},
        {BuiltinDeclaredType::NetSupply1, BuiltinSymbol::NetSupply1},
        {BuiltinDeclaredType::NetUWire, BuiltinSymbol::NetUWire},
        {BuiltinDeclaredType::NetInterconnect, BuiltinSymbol::NetInterconnect},
        {BuiltinDeclaredType::NetError, BuiltinSymbol::NetError},
        {BuiltinDeclaredType::StdRandomize, BuiltinSymbol::StdRandomize},
        {BuiltinDeclaredType::GateCmosPort0, BuiltinSymbol::GateCmosPort0},
        {BuiltinDeclaredType::GateCmosPort1, BuiltinSymbol::GateCmosPort1},
        {BuiltinDeclaredType::GateCmosPort2, BuiltinSymbol::GateCmosPort2},
        {BuiltinDeclaredType::GateCmosPort3, BuiltinSymbol::GateCmosPort3},
        {BuiltinDeclaredType::GateRcmosPort0, BuiltinSymbol::GateRcmosPort0},
        {BuiltinDeclaredType::GateRcmosPort1, BuiltinSymbol::GateRcmosPort1},
        {BuiltinDeclaredType::GateRcmosPort2, BuiltinSymbol::GateRcmosPort2},
        {BuiltinDeclaredType::GateRcmosPort3, BuiltinSymbol::GateRcmosPort3},
        {BuiltinDeclaredType::GateBufif0Port0, BuiltinSymbol::GateBufif0Port0},
        {BuiltinDeclaredType::GateBufif0Port1, BuiltinSymbol::GateBufif0Port1},
        {BuiltinDeclaredType::GateBufif0Port2, BuiltinSymbol::GateBufif0Port2},
        {BuiltinDeclaredType::GateBufif1Port0, BuiltinSymbol::GateBufif1Port0},
        {BuiltinDeclaredType::GateBufif1Port1, BuiltinSymbol::GateBufif1Port1},
        {BuiltinDeclaredType::GateBufif1Port2, BuiltinSymbol::GateBufif1Port2},
        {BuiltinDeclaredType::GateNotif0Port0, BuiltinSymbol::GateNotif0Port0},
        {BuiltinDeclaredType::GateNotif0Port1, BuiltinSymbol::GateNotif0Port1},
        {BuiltinDeclaredType::GateNotif0Port2, BuiltinSymbol::GateNotif0Port2},
        {BuiltinDeclaredType::GateNotif1Port0, BuiltinSymbol::GateNotif1Port0},
        {BuiltinDeclaredType::GateNotif1Port1, BuiltinSymbol::GateNotif1Port1},
        {BuiltinDeclaredType::GateNotif1Port2, BuiltinSymbol::GateNotif1Port2},
        {BuiltinDeclaredType::GateNmosPort0, BuiltinSymbol::GateNmosPort0},
        {BuiltinDeclaredType::GateNmosPort1, BuiltinSymbol::GateNmosPort1},
        {BuiltinDeclaredType::GateNmosPort2, BuiltinSymbol::GateNmosPort2},
        {BuiltinDeclaredType::GatePmosPort0, BuiltinSymbol::GatePmosPort0},
        {BuiltinDeclaredType::GatePmosPort1, BuiltinSymbol::GatePmosPort1},
        {BuiltinDeclaredType::GatePmosPort2, BuiltinSymbol::GatePmosPort2},
        {BuiltinDeclaredType::GateRnmosPort0, BuiltinSymbol::GateRnmosPort0},
        {BuiltinDeclaredType::GateRnmosPort1, BuiltinSymbol::GateRnmosPort1},
        {BuiltinDeclaredType::GateRnmosPort2, BuiltinSymbol::GateRnmosPort2},
        {BuiltinDeclaredType::GateRpmosPort0, BuiltinSymbol::GateRpmosPort0},
        {BuiltinDeclaredType::GateRpmosPort1, BuiltinSymbol::GateRpmosPort1},
        {BuiltinDeclaredType::GateRpmosPort2, BuiltinSymbol::GateRpmosPort2},
        {BuiltinDeclaredType::GateTranif0Port0, BuiltinSymbol::GateTranif0Port0},
        {BuiltinDeclaredType::GateTranif0Port1, BuiltinSymbol::GateTranif0Port1},
        {BuiltinDeclaredType::GateTranif0Port2, BuiltinSymbol::GateTranif0Port2},
        {BuiltinDeclaredType::GateTranif1Port0, BuiltinSymbol::GateTranif1Port0},
        {BuiltinDeclaredType::GateTranif1Port1, BuiltinSymbol::GateTranif1Port1},
        {BuiltinDeclaredType::GateTranif1Port2, BuiltinSymbol::GateTranif1Port2},
        {BuiltinDeclaredType::GateRtranif0Port0, BuiltinSymbol::GateRtranif0Port0},
        {BuiltinDeclaredType::GateRtranif0Port1, BuiltinSymbol::GateRtranif0Port1},
        {BuiltinDeclaredType::GateRtranif0Port2, BuiltinSymbol::GateRtranif0Port2},
        {BuiltinDeclaredType::GateRtranif1Port0, BuiltinSymbol::GateRtranif1Port0},
        {BuiltinDeclaredType::GateRtranif1Port1, BuiltinSymbol::GateRtranif1Port1},
        {BuiltinDeclaredType::GateRtranif1Port2, BuiltinSymbol::GateRtranif1Port2},
        {BuiltinDeclaredType::GateTranPort0, BuiltinSymbol::GateTranPort0},
        {BuiltinDeclaredType::GateTranPort1, BuiltinSymbol::GateTranPort1},
        {BuiltinDeclaredType::GateRtranPort0, BuiltinSymbol::GateRtranPort0},
        {BuiltinDeclaredType::GateRtranPort1, BuiltinSymbol::GateRtranPort1},
        {BuiltinDeclaredType::GatePullupPort0, BuiltinSymbol::GatePullupPort0},
        {BuiltinDeclaredType::GatePulldownPort0, BuiltinSymbol::GatePulldownPort0},
        {BuiltinDeclaredType::GateAndPort0, BuiltinSymbol::GateAndPort0},
        {BuiltinDeclaredType::GateAndPort1, BuiltinSymbol::GateAndPort1},
        {BuiltinDeclaredType::GateOrPort0, BuiltinSymbol::GateOrPort0},
        {BuiltinDeclaredType::GateOrPort1, BuiltinSymbol::GateOrPort1},
        {BuiltinDeclaredType::GateNandPort0, BuiltinSymbol::GateNandPort0},
        {BuiltinDeclaredType::GateNandPort1, BuiltinSymbol::GateNandPort1},
        {BuiltinDeclaredType::GateNorPort0, BuiltinSymbol::GateNorPort0},
        {BuiltinDeclaredType::GateNorPort1, BuiltinSymbol::GateNorPort1},
        {BuiltinDeclaredType::GateXorPort0, BuiltinSymbol::GateXorPort0},
        {BuiltinDeclaredType::GateXorPort1, BuiltinSymbol::GateXorPort1},
        {BuiltinDeclaredType::GateXnorPort0, BuiltinSymbol::GateXnorPort0},
        {BuiltinDeclaredType::GateXnorPort1, BuiltinSymbol::GateXnorPort1},
        {BuiltinDeclaredType::GateBufPort0, BuiltinSymbol::GateBufPort0},
        {BuiltinDeclaredType::GateBufPort1, BuiltinSymbol::GateBufPort1},
        {BuiltinDeclaredType::GateNotPort0, BuiltinSymbol::GateNotPort0},
        {BuiltinDeclaredType::GateNotPort1, BuiltinSymbol::GateNotPort1},
    };
    BuiltinDeclaredTypes result;
    for (auto [kind, owner] : entries) {
        auto code = WireEnum<BuiltinDeclaredType>::encode(kind);
        auto ownerCode = WireEnum<BuiltinSymbol>::encode(owner);
        if (!code || !ownerCode)
            return nonstd::make_unexpected("invalid builtin declared type catalogue code"s);
        auto symbol = symbols.resolve({ReferenceTag::Builtin, RecordDomain::Object, *ownerCode});
        auto type = symbol ? symbol->getDeclaredType() : nullptr;
        if (!type)
            return nonstd::make_unexpected("missing builtin declared type"s);
        auto state = DeclaredTypeSnapshotAccess::capture(*type);
        if (!state)
            return nonstd::make_unexpected(state.error());
        if (state->parent != symbol || !result.types.emplace(*code, type).second ||
            !result.identities.emplace(type, *code).second)
            return nonstd::make_unexpected("missing or conflicting builtin declared type"s);
        result.codes.push_back({RecordDomain::Object, *code});
    }
    // Detect drift in the checked symbol catalogue instead of silently assigning a
    // local identity to an embedded builtin object added by a later compiler change.
    for (auto code : symbols.getCodes()) {
        auto symbol = symbols.resolve({ReferenceTag::Builtin, code.domain, code.code});
        SLANG_ASSERT(symbol);
        if (auto type = symbol->getDeclaredType(); type && !result.identities.contains(type))
            return nonstd::make_unexpected("unregistered builtin declared type"s);
    }
    return result;
}

const ast::DeclaredType* BuiltinDeclaredTypes::resolve(const Reference& reference) const {
    if (reference.tag != ReferenceTag::Builtin || reference.domain != RecordDomain::Object)
        return nullptr;
    auto it = types.find(reference.value);
    return it == types.end() ? nullptr : it->second;
}

std::optional<Reference> BuiltinDeclaredTypes::find(const ast::DeclaredType& type) const {
    auto it = identities.find(&type);
    if (it == identities.end())
        return {};
    return Reference{ReferenceTag::Builtin, RecordDomain::Object, it->second};
}

nonstd::expected<void, std::string> BuiltinDeclaredTypes::bind(ObjectTable& table) const {
    for (auto code : codes) {
        auto status = table.bind(types.at(code.code),
                                 {ReferenceTag::Builtin, RecordDomain::Object, code.code});
        if (!status)
            return status;
    }
    return {};
}

} // namespace slang::serialization::detail
