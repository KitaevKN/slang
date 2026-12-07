// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "BuiltinSymbols.h"

#include "../ast/builtins/Builtins.h"
#include "CompilationRegistrationSnapshot.h"
#include "SlcuWireEnums.h"

#include "slang/ast/symbols/MemberSymbols.h"
#include "slang/ast/types/NetType.h"

namespace slang::serialization::detail {
namespace {
const ast::Symbol* stdMember(const ast::Compilation& compilation, std::string_view name,
                             ast::SymbolKind kind) {
    const auto& package = compilation.getStdPackage();
    const auto& names = package.getUnelaboratedNameMap();
    auto it = names.find(name);
    if (it == names.end() || it->second->kind != kind || it->second->getParentScope() != &package)
        return nullptr;
    return it->second;
}

const ast::Symbol* gatePort(const ast::Compilation& compilation, std::string_view gateName,
                            size_t index, ast::PrimitivePortDirection direction, size_t count,
                            ast::PrimitiveSymbol::PrimitiveKind kind) {
    auto gate = compilation.getGateType(gateName);
    if (!gate || gate->primitiveKind != kind || gate->ports.size() != count || index >= count)
        return nullptr;
    auto port = gate->ports[index];
    if (!port || port->direction != direction || port->getParentScope() != gate)
        return nullptr;
    return port;
}
} // namespace

nonstd::expected<BuiltinSymbols, std::string> BuiltinSymbols::create(
    const ast::Compilation& compilation) {
    const std::pair<BuiltinSymbol, const ast::Symbol*> entries[] = {
        {BuiltinSymbol::Root, &CompilationRegistrationSnapshotAccess::getRoot(compilation)},
        {BuiltinSymbol::Std, &compilation.getStdPackage()},
        {BuiltinSymbol::Bit, &compilation.getType(syntax::SyntaxKind::BitType)},
        {BuiltinSymbol::Logic, &compilation.getType(syntax::SyntaxKind::LogicType)},
        {BuiltinSymbol::Reg, &compilation.getType(syntax::SyntaxKind::RegType)},
        {BuiltinSymbol::Int, &compilation.getType(syntax::SyntaxKind::IntType)},
        {BuiltinSymbol::Byte, &compilation.getType(syntax::SyntaxKind::ByteType)},
        {BuiltinSymbol::Integer, &compilation.getType(syntax::SyntaxKind::IntegerType)},
        {BuiltinSymbol::ShortInt, &compilation.getType(syntax::SyntaxKind::ShortIntType)},
        {BuiltinSymbol::LongInt, &compilation.getType(syntax::SyntaxKind::LongIntType)},
        {BuiltinSymbol::Time, &compilation.getType(syntax::SyntaxKind::TimeType)},
        {BuiltinSymbol::Real, &compilation.getType(syntax::SyntaxKind::RealType)},
        {BuiltinSymbol::ShortReal, &compilation.getType(syntax::SyntaxKind::ShortRealType)},
        {BuiltinSymbol::RealTime, &compilation.getType(syntax::SyntaxKind::RealTimeType)},
        {BuiltinSymbol::String, &compilation.getType(syntax::SyntaxKind::StringType)},
        {BuiltinSymbol::Void, &compilation.getType(syntax::SyntaxKind::VoidType)},
        {BuiltinSymbol::CHandle, &compilation.getType(syntax::SyntaxKind::CHandleType)},
        {BuiltinSymbol::Null, &compilation.getType(syntax::SyntaxKind::NullLiteralExpression)},
        {BuiltinSymbol::Event, &compilation.getType(syntax::SyntaxKind::EventType)},
        {BuiltinSymbol::Unbounded,
         &compilation.getType(syntax::SyntaxKind::WildcardLiteralExpression)},
        {BuiltinSymbol::TypeRef, &compilation.getType(syntax::SyntaxKind::TypeReference)},
        {BuiltinSymbol::Untyped, &compilation.getType(syntax::SyntaxKind::Untyped)},
        {BuiltinSymbol::Sequence, &compilation.getType(syntax::SyntaxKind::SequenceType)},
        {BuiltinSymbol::Property, &compilation.getType(syntax::SyntaxKind::PropertyType)},
        {BuiltinSymbol::Error, &compilation.getType(syntax::SyntaxKind::Unknown)},
        {BuiltinSymbol::SignedBit,
         &compilation.getScalarType(ast::IntegralFlags::Signed | ast::IntegralFlags::TwoState)},
        {BuiltinSymbol::SignedLogic,
         &compilation.getScalarType(ast::IntegralFlags::Signed | ast::IntegralFlags::FourState)},
        {BuiltinSymbol::SignedReg,
         &compilation.getScalarType(ast::IntegralFlags::Signed | ast::IntegralFlags::FourState |
                                    ast::IntegralFlags::Reg)},
        {BuiltinSymbol::UInt, &ast::builtins::Builtins::Instance.uintType},
        {BuiltinSymbol::ULongInt, &ast::builtins::Builtins::Instance.ulongIntType},
        {BuiltinSymbol::NetWire, &compilation.getNetType(parsing::TokenKind::WireKeyword)},
        {BuiltinSymbol::NetWAnd, &compilation.getNetType(parsing::TokenKind::WAndKeyword)},
        {BuiltinSymbol::NetWOr, &compilation.getNetType(parsing::TokenKind::WOrKeyword)},
        {BuiltinSymbol::NetTri, &compilation.getNetType(parsing::TokenKind::TriKeyword)},
        {BuiltinSymbol::NetTriAnd, &compilation.getNetType(parsing::TokenKind::TriAndKeyword)},
        {BuiltinSymbol::NetTriOr, &compilation.getNetType(parsing::TokenKind::TriOrKeyword)},
        {BuiltinSymbol::NetTri0, &compilation.getNetType(parsing::TokenKind::Tri0Keyword)},
        {BuiltinSymbol::NetTri1, &compilation.getNetType(parsing::TokenKind::Tri1Keyword)},
        {BuiltinSymbol::NetTriReg, &compilation.getNetType(parsing::TokenKind::TriRegKeyword)},
        {BuiltinSymbol::NetSupply0, &compilation.getNetType(parsing::TokenKind::Supply0Keyword)},
        {BuiltinSymbol::NetSupply1, &compilation.getNetType(parsing::TokenKind::Supply1Keyword)},
        {BuiltinSymbol::NetUWire, &compilation.getNetType(parsing::TokenKind::UWireKeyword)},
        {BuiltinSymbol::NetInterconnect,
         &compilation.getNetType(parsing::TokenKind::InterconnectKeyword)},
        {BuiltinSymbol::NetError, &compilation.getNetType(parsing::TokenKind::Unknown)},
        {BuiltinSymbol::GateCmos, compilation.getGateType("cmos")},
        {BuiltinSymbol::GateRcmos, compilation.getGateType("rcmos")},
        {BuiltinSymbol::GateBufif0, compilation.getGateType("bufif0")},
        {BuiltinSymbol::GateBufif1, compilation.getGateType("bufif1")},
        {BuiltinSymbol::GateNotif0, compilation.getGateType("notif0")},
        {BuiltinSymbol::GateNotif1, compilation.getGateType("notif1")},
        {BuiltinSymbol::GateNmos, compilation.getGateType("nmos")},
        {BuiltinSymbol::GatePmos, compilation.getGateType("pmos")},
        {BuiltinSymbol::GateRnmos, compilation.getGateType("rnmos")},
        {BuiltinSymbol::GateRpmos, compilation.getGateType("rpmos")},
        {BuiltinSymbol::GateTranif0, compilation.getGateType("tranif0")},
        {BuiltinSymbol::GateTranif1, compilation.getGateType("tranif1")},
        {BuiltinSymbol::GateRtranif0, compilation.getGateType("rtranif0")},
        {BuiltinSymbol::GateRtranif1, compilation.getGateType("rtranif1")},
        {BuiltinSymbol::GateTran, compilation.getGateType("tran")},
        {BuiltinSymbol::GateRtran, compilation.getGateType("rtran")},
        {BuiltinSymbol::GatePullup, compilation.getGateType("pullup")},
        {BuiltinSymbol::GatePulldown, compilation.getGateType("pulldown")},
        {BuiltinSymbol::GateAnd, compilation.getGateType("and")},
        {BuiltinSymbol::GateOr, compilation.getGateType("or")},
        {BuiltinSymbol::GateNand, compilation.getGateType("nand")},
        {BuiltinSymbol::GateNor, compilation.getGateType("nor")},
        {BuiltinSymbol::GateXor, compilation.getGateType("xor")},
        {BuiltinSymbol::GateXnor, compilation.getGateType("xnor")},
        {BuiltinSymbol::GateBuf, compilation.getGateType("buf")},
        {BuiltinSymbol::GateNot, compilation.getGateType("not")},
        {BuiltinSymbol::GateCmosPort0,
         gatePort(compilation, "cmos", 0, ast::PrimitivePortDirection::Out, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateCmosPort1,
         gatePort(compilation, "cmos", 1, ast::PrimitivePortDirection::In, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateCmosPort2,
         gatePort(compilation, "cmos", 2, ast::PrimitivePortDirection::In, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateCmosPort3,
         gatePort(compilation, "cmos", 3, ast::PrimitivePortDirection::In, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRcmosPort0,
         gatePort(compilation, "rcmos", 0, ast::PrimitivePortDirection::Out, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRcmosPort1,
         gatePort(compilation, "rcmos", 1, ast::PrimitivePortDirection::In, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRcmosPort2,
         gatePort(compilation, "rcmos", 2, ast::PrimitivePortDirection::In, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRcmosPort3,
         gatePort(compilation, "rcmos", 3, ast::PrimitivePortDirection::In, 4,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateBufif0Port0,
         gatePort(compilation, "bufif0", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateBufif0Port1,
         gatePort(compilation, "bufif0", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateBufif0Port2,
         gatePort(compilation, "bufif0", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateBufif1Port0,
         gatePort(compilation, "bufif1", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateBufif1Port1,
         gatePort(compilation, "bufif1", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateBufif1Port2,
         gatePort(compilation, "bufif1", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNotif0Port0,
         gatePort(compilation, "notif0", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNotif0Port1,
         gatePort(compilation, "notif0", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNotif0Port2,
         gatePort(compilation, "notif0", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNotif1Port0,
         gatePort(compilation, "notif1", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNotif1Port1,
         gatePort(compilation, "notif1", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNotif1Port2,
         gatePort(compilation, "notif1", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNmosPort0,
         gatePort(compilation, "nmos", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNmosPort1,
         gatePort(compilation, "nmos", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateNmosPort2,
         gatePort(compilation, "nmos", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GatePmosPort0,
         gatePort(compilation, "pmos", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GatePmosPort1,
         gatePort(compilation, "pmos", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GatePmosPort2,
         gatePort(compilation, "pmos", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRnmosPort0,
         gatePort(compilation, "rnmos", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRnmosPort1,
         gatePort(compilation, "rnmos", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRnmosPort2,
         gatePort(compilation, "rnmos", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRpmosPort0,
         gatePort(compilation, "rpmos", 0, ast::PrimitivePortDirection::Out, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRpmosPort1,
         gatePort(compilation, "rpmos", 1, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRpmosPort2,
         gatePort(compilation, "rpmos", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateTranif0Port0,
         gatePort(compilation, "tranif0", 0, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateTranif0Port1,
         gatePort(compilation, "tranif0", 1, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateTranif0Port2,
         gatePort(compilation, "tranif0", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateTranif1Port0,
         gatePort(compilation, "tranif1", 0, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateTranif1Port1,
         gatePort(compilation, "tranif1", 1, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateTranif1Port2,
         gatePort(compilation, "tranif1", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateRtranif0Port0,
         gatePort(compilation, "rtranif0", 0, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRtranif0Port1,
         gatePort(compilation, "rtranif0", 1, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRtranif0Port2,
         gatePort(compilation, "rtranif0", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRtranif1Port0,
         gatePort(compilation, "rtranif1", 0, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRtranif1Port1,
         gatePort(compilation, "rtranif1", 1, ast::PrimitivePortDirection::InOut, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRtranif1Port2,
         gatePort(compilation, "rtranif1", 2, ast::PrimitivePortDirection::In, 3,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateTranPort0,
         gatePort(compilation, "tran", 0, ast::PrimitivePortDirection::InOut, 2,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateTranPort1,
         gatePort(compilation, "tran", 1, ast::PrimitivePortDirection::InOut, 2,
                  ast::PrimitiveSymbol::BiDiSwitch)},
        {BuiltinSymbol::GateRtranPort0,
         gatePort(compilation, "rtran", 0, ast::PrimitivePortDirection::InOut, 2,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateRtranPort1,
         gatePort(compilation, "rtran", 1, ast::PrimitivePortDirection::InOut, 2,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GatePullupPort0,
         gatePort(compilation, "pullup", 0, ast::PrimitivePortDirection::Out, 1,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GatePulldownPort0,
         gatePort(compilation, "pulldown", 0, ast::PrimitivePortDirection::Out, 1,
                  ast::PrimitiveSymbol::Fixed)},
        {BuiltinSymbol::GateAndPort0,
         gatePort(compilation, "and", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateAndPort1,
         gatePort(compilation, "and", 1, ast::PrimitivePortDirection::In, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateOrPort0,
         gatePort(compilation, "or", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateOrPort1, gatePort(compilation, "or", 1, ast::PrimitivePortDirection::In,
                                              2, ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateNandPort0,
         gatePort(compilation, "nand", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateNandPort1,
         gatePort(compilation, "nand", 1, ast::PrimitivePortDirection::In, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateNorPort0,
         gatePort(compilation, "nor", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateNorPort1,
         gatePort(compilation, "nor", 1, ast::PrimitivePortDirection::In, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateXorPort0,
         gatePort(compilation, "xor", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateXorPort1,
         gatePort(compilation, "xor", 1, ast::PrimitivePortDirection::In, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateXnorPort0,
         gatePort(compilation, "xnor", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateXnorPort1,
         gatePort(compilation, "xnor", 1, ast::PrimitivePortDirection::In, 2,
                  ast::PrimitiveSymbol::NInput)},
        {BuiltinSymbol::GateBufPort0,
         gatePort(compilation, "buf", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NOutput)},
        {BuiltinSymbol::GateBufPort1,
         gatePort(compilation, "buf", 1, ast::PrimitivePortDirection::In, 2,
                  ast::PrimitiveSymbol::NOutput)},
        {BuiltinSymbol::GateNotPort0,
         gatePort(compilation, "not", 0, ast::PrimitivePortDirection::Out, 2,
                  ast::PrimitiveSymbol::NOutput)},
        {BuiltinSymbol::GateNotPort1,
         gatePort(compilation, "not", 1, ast::PrimitivePortDirection::In, 2,
                  ast::PrimitiveSymbol::NOutput)},
        {BuiltinSymbol::StdProcess, stdMember(compilation, "process", ast::SymbolKind::ClassType)},
        {BuiltinSymbol::StdSemaphore,
         stdMember(compilation, "semaphore", ast::SymbolKind::ClassType)},
        {BuiltinSymbol::StdMailbox,
         stdMember(compilation, "mailbox", ast::SymbolKind::GenericClassDef)},
        {BuiltinSymbol::StdRandomize,
         stdMember(compilation, "randomize", ast::SymbolKind::Subroutine)},
        {BuiltinSymbol::StdWeakReference,
         stdMember(compilation, "weak_reference", ast::SymbolKind::GenericClassDef)},
    };
    BuiltinSymbols result;
    for (auto [kind, symbol] : entries) {
        auto code = WireEnum<BuiltinSymbol>::encode(kind);
        if (!code || !symbol || !result.symbols.emplace(*code, symbol).second ||
            !result.identities.emplace(symbol, *code).second)
            return nonstd::make_unexpected("missing or conflicting builtin symbol registry entry"s);
        result.codes.push_back({RecordDomain::Object, *code});
    }
    return result;
}

const ast::Symbol* BuiltinSymbols::resolve(const Reference& reference) const {
    if (reference.tag != ReferenceTag::Builtin || reference.domain != RecordDomain::Object)
        return nullptr;
    auto it = symbols.find(reference.value);
    return it == symbols.end() ? nullptr : it->second;
}

std::optional<Reference> BuiltinSymbols::find(const ast::Symbol& symbol) const {
    auto it = identities.find(&symbol);
    if (it == identities.end())
        return {};
    return Reference{ReferenceTag::Builtin, RecordDomain::Object, it->second};
}

nonstd::expected<void, std::string> BuiltinSymbols::bind(ObjectTable& table) const {
    for (auto code : codes) {
        auto result = table.bind(symbols.at(code.code),
                                 {ReferenceTag::Builtin, RecordDomain::Object, code.code});
        if (!result)
            return result;
    }
    return {};
}

} // namespace slang::serialization::detail
