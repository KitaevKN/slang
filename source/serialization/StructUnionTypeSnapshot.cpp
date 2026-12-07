// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "StructUnionTypeSnapshot.h"

#include "slang/ast/symbols/VariableSymbols.h"
#include "slang/syntax/AllSyntax.h"

namespace slang::ast {

PackedStructType::PackedStructType(Compilation& compilation, RestoreTag) :
    IntegralType(SymbolKind::PackedStructType, "", {}, 0, false, false), Scope(compilation, this),
    systemId(0) {
}

UnpackedStructType::UnpackedStructType(Compilation& compilation, RestoreTag) :
    Type(SymbolKind::UnpackedStructType, "", {}), Scope(compilation, this), systemId(0) {
}

PackedUnionType::PackedUnionType(Compilation& compilation, RestoreTag) :
    IntegralType(SymbolKind::PackedUnionType, "", {}, 0, false, false), Scope(compilation, this),
    systemId(0), isTagged(false), isSoft(false), tagBits(0) {
}

UnpackedUnionType::UnpackedUnionType(Compilation& compilation, RestoreTag) :
    Type(SymbolKind::UnpackedUnionType, "", {}), Scope(compilation, this), systemId(0),
    isTagged(false) {
}

} // namespace slang::ast

namespace slang::serialization::detail {
namespace {
using S = StructUnionTypeSnapshot;
using namespace ast;

bool valid(const Compilation& compilation, const S& value) {
    if (!value.systemId || value.systemId > uint32_t(INT_MAX))
        return false;
    if (auto packed = std::get_if<S::Packed>(&value.state)) {
        if (packed->bitWidth > SVInt::MAX_BITS || packed->tagBits > packed->bitWidth)
            return false;
        if (value.type.common.kind == SymbolKind::PackedStructType)
            return !packed->isTagged && !packed->isSoft && !packed->tagBits;
        return value.type.common.kind == SymbolKind::PackedUnionType &&
               !(packed->isTagged && packed->isSoft) && (packed->isTagged || !packed->tagBits);
    }
    auto& unpacked = std::get<S::Unpacked>(value.state);
    if ((value.type.common.kind != SymbolKind::UnpackedStructType &&
         value.type.common.kind != SymbolKind::UnpackedUnionType) ||
        (value.type.common.kind == SymbolKind::UnpackedStructType && unpacked.isTagged))
        return false;
    flat_hash_set<const FieldSymbol*> seen;
    for (auto field : unpacked.fields) {
        if (!field || !seen.emplace(field).second)
            return false;
        if (auto parent = field->getParentScope();
            parent && &parent->getCompilation() != &compilation)
            return false;
    }
    return true;
}
} // namespace

nonstd::expected<StructUnionTypeSnapshot, std::string> StructUnionTypeSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Type& type) {
    auto scope = type.as_if<Scope>();
    if (!scope || &scope->getCompilation() != &compilation)
        return nonstd::make_unexpected("invalid struct or union scope"s);
    auto common = TypeSnapshotAccess::capture(compilation, type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    S result;
    result.type = std::move(*common);
    auto packed = [&](const IntegralType& integral, int id) {
        result.systemId = uint32_t(id);
        result.state = S::Packed{integral.bitWidth, integral.isSigned, integral.isFourState};
    };
    auto unpacked = [&](const auto& aggregate) {
        result.systemId = uint32_t(aggregate.systemId);
        result.state = S::Unpacked{aggregate.selectableWidth,
                                   aggregate.bitstreamWidth,
                                   false,
                                   {aggregate.fields.begin(), aggregate.fields.end()}};
    };
    switch (type.kind) {
        case SymbolKind::PackedStructType: {
            auto& aggregate = type.as<PackedStructType>();
            packed(aggregate, aggregate.systemId);
            break;
        }
        case SymbolKind::PackedUnionType: {
            auto& aggregate = type.as<PackedUnionType>();
            packed(aggregate, aggregate.systemId);
            auto& state = std::get<S::Packed>(result.state);
            state.isTagged = aggregate.isTagged;
            state.isSoft = aggregate.isSoft;
            state.tagBits = aggregate.tagBits;
            break;
        }
        case SymbolKind::UnpackedStructType:
            unpacked(type.as<UnpackedStructType>());
            break;
        case SymbolKind::UnpackedUnionType:
            unpacked(type.as<UnpackedUnionType>());
            std::get<S::Unpacked>(result.state).isTagged = type.as<UnpackedUnionType>().isTagged;
            break;
        default:
            return nonstd::make_unexpected("unsupported struct or union type"s);
    }
    if (!valid(compilation, result))
        return nonstd::make_unexpected("invalid native struct or union state"s);
    return result;
}

nonstd::expected<ast::Type*, std::string> StructUnionTypeSnapshotAccess::allocate(
    ast::Compilation& compilation, ast::SymbolKind kind) {
    if (compilation.isFrozen())
        return nonstd::make_unexpected("frozen struct or union allocation target"s);
    switch (kind) {
        case SymbolKind::PackedStructType:
            return new (compilation.allocate(sizeof(PackedStructType), alignof(PackedStructType)))
                PackedStructType(compilation, PackedStructType::RestoreTag{});
        case SymbolKind::UnpackedStructType:
            return new (
                compilation.allocate(sizeof(UnpackedStructType), alignof(UnpackedStructType)))
                UnpackedStructType(compilation, UnpackedStructType::RestoreTag{});
        case SymbolKind::PackedUnionType:
            return new (compilation.allocate(sizeof(PackedUnionType), alignof(PackedUnionType)))
                PackedUnionType(compilation, PackedUnionType::RestoreTag{});
        case SymbolKind::UnpackedUnionType:
            return new (compilation.allocate(sizeof(UnpackedUnionType), alignof(UnpackedUnionType)))
                UnpackedUnionType(compilation, UnpackedUnionType::RestoreTag{});
        default:
            return nonstd::make_unexpected("unsupported struct or union allocation kind"s);
    }
}

nonstd::expected<void, std::string> StructUnionTypeSnapshotAccess::restore(
    ast::Compilation& compilation, ast::Type& type, const S& snapshot) {
    auto scope = type.as_if<Scope>();
    if (compilation.isFrozen() || !scope || &scope->getCompilation() != &compilation ||
        type.kind != snapshot.type.common.kind || !valid(compilation, snapshot) ||
        type.getParentScope() || scope->getFirstMember())
        return nonstd::make_unexpected("invalid struct or union restore state or target"s);
    if (auto syntax = snapshot.type.common.syntax;
        syntax && !syntax->as_if<syntax::StructUnionTypeSyntax>())
        return nonstd::make_unexpected("invalid struct or union syntax"s);
    auto emptyPacked = [](const auto& aggregate) {
        return !aggregate.systemId && !aggregate.bitWidth && !aggregate.isSigned &&
               !aggregate.isFourState;
    };
    auto emptyUnpacked = [](const auto& aggregate) {
        return !aggregate.systemId && !aggregate.selectableWidth && !aggregate.bitstreamWidth &&
               aggregate.fields.empty();
    };
    bool empty = false;
    switch (type.kind) {
        case SymbolKind::PackedStructType:
            empty = emptyPacked(type.as<PackedStructType>());
            break;
        case SymbolKind::PackedUnionType: {
            auto& aggregate = type.as<PackedUnionType>();
            empty = emptyPacked(aggregate) && !aggregate.isTagged && !aggregate.isSoft &&
                    !aggregate.tagBits;
            break;
        }
        case SymbolKind::UnpackedStructType:
            empty = emptyUnpacked(type.as<UnpackedStructType>());
            break;
        case SymbolKind::UnpackedUnionType: {
            auto& aggregate = type.as<UnpackedUnionType>();
            empty = emptyUnpacked(aggregate) && !aggregate.isTagged;
            break;
        }
        default:
            break;
    }
    if (!empty)
        return nonstd::make_unexpected("occupied struct or union restore target"s);
    auto common = TypeSnapshotAccess::restore(compilation, type, snapshot.type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    auto packed = [&](auto& aggregate) {
        auto& state = std::get<S::Packed>(snapshot.state);
        aggregate.systemId = int(snapshot.systemId);
        aggregate.bitWidth = state.bitWidth;
        aggregate.isSigned = state.isSigned;
        aggregate.isFourState = state.isFourState;
    };
    auto unpacked = [&](auto& aggregate) {
        auto& state = std::get<S::Unpacked>(snapshot.state);
        aggregate.systemId = int(snapshot.systemId);
        aggregate.selectableWidth = state.selectableWidth;
        aggregate.bitstreamWidth = state.bitstreamWidth;
        aggregate.fields = compilation.copyFrom(std::span<const FieldSymbol* const>(state.fields));
    };
    switch (type.kind) {
        case SymbolKind::PackedStructType:
            packed(type.as<PackedStructType>());
            break;
        case SymbolKind::PackedUnionType: {
            auto& aggregate = type.as<PackedUnionType>();
            packed(aggregate);
            auto& state = std::get<S::Packed>(snapshot.state);
            aggregate.isTagged = state.isTagged;
            aggregate.isSoft = state.isSoft;
            aggregate.tagBits = state.tagBits;
            break;
        }
        case SymbolKind::UnpackedStructType:
            unpacked(type.as<UnpackedStructType>());
            break;
        case SymbolKind::UnpackedUnionType:
            unpacked(type.as<UnpackedUnionType>());
            type.as<UnpackedUnionType>().isTagged = std::get<S::Unpacked>(snapshot.state).isTagged;
            break;
        default:
            SLANG_UNREACHABLE;
    }
    return {};
}

} // namespace slang::serialization::detail
