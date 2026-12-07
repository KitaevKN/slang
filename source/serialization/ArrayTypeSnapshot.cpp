// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ArrayTypeSnapshot.h"

namespace slang::ast {

PackedArrayType::PackedArrayType(const Type& elementType, RestoreTag) :
    IntegralType(SymbolKind::PackedArrayType, "", {}, 0, false, false), elementType(elementType),
    range(0, 0) {
}

} // namespace slang::ast

namespace slang::serialization::detail {
namespace {
bool owned(const ast::Compilation& compilation, const ast::Type& type) {
    if (auto scope = type.as_if<ast::Scope>(); scope && &scope->getCompilation() != &compilation)
        return false;
    auto parent = type.getParentScope();
    return !parent || &parent->getCompilation() == &compilation;
}

const ast::Type* element(const ast::Type& type) {
    using namespace ast;
    switch (type.kind) {
        case SymbolKind::PackedArrayType:
            return &type.as<PackedArrayType>().elementType;
        case SymbolKind::FixedSizeUnpackedArrayType:
            return &type.as<FixedSizeUnpackedArrayType>().elementType;
        case SymbolKind::DynamicArrayType:
            return &type.as<DynamicArrayType>().elementType;
        case SymbolKind::DPIOpenArrayType:
            return &type.as<DPIOpenArrayType>().elementType;
        case SymbolKind::AssociativeArrayType:
            return &type.as<AssociativeArrayType>().elementType;
        case SymbolKind::QueueType:
            return &type.as<QueueType>().elementType;
        default:
            return nullptr;
    }
}

bool matches(ast::SymbolKind kind, const ArrayTypeSnapshot& snapshot) {
    using namespace ast;
    using S = ArrayTypeSnapshot;
    switch (kind) {
        case SymbolKind::PackedArrayType: {
            auto state = std::get_if<S::Packed>(&snapshot.state);
            return state && state->bitWidth <= SVInt::MAX_BITS;
        }
        case SymbolKind::FixedSizeUnpackedArrayType:
            return std::holds_alternative<S::Fixed>(snapshot.state);
        case SymbolKind::DynamicArrayType:
            return std::holds_alternative<S::Dynamic>(snapshot.state);
        case SymbolKind::DPIOpenArrayType:
            return std::holds_alternative<S::Open>(snapshot.state);
        case SymbolKind::AssociativeArrayType:
            return std::holds_alternative<S::Associative>(snapshot.state);
        case SymbolKind::QueueType:
            return std::holds_alternative<S::Queue>(snapshot.state);
        default:
            return false;
    }
}

bool empty(const ast::Type& type) {
    using namespace ast;
    if (!type.name.empty() || type.getSyntax())
        return false;
    switch (type.kind) {
        case SymbolKind::PackedArrayType: {
            auto& array = type.as<PackedArrayType>();
            return array.range == ConstantRange(0, 0) && !array.bitWidth && !array.isSigned &&
                   !array.isFourState;
        }
        case SymbolKind::FixedSizeUnpackedArrayType: {
            auto& array = type.as<FixedSizeUnpackedArrayType>();
            return array.range == ConstantRange(0, 0) && !array.selectableWidth &&
                   !array.bitstreamWidth;
        }
        case SymbolKind::DynamicArrayType:
            return true;
        case SymbolKind::DPIOpenArrayType:
            return !type.as<DPIOpenArrayType>().isPacked;
        case SymbolKind::AssociativeArrayType:
            return !type.as<AssociativeArrayType>().indexType;
        case SymbolKind::QueueType:
            return !type.as<QueueType>().maxBound;
        default:
            return false;
    }
}
} // namespace

bool ArrayTypeSnapshotAccess::isKind(ast::SymbolKind kind) {
    using namespace ast;
    return kind == SymbolKind::PackedArrayType || kind == SymbolKind::FixedSizeUnpackedArrayType ||
           kind == SymbolKind::DynamicArrayType || kind == SymbolKind::DPIOpenArrayType ||
           kind == SymbolKind::AssociativeArrayType || kind == SymbolKind::QueueType;
}

nonstd::expected<ArrayTypeSnapshot, std::string> ArrayTypeSnapshotAccess::capture(
    const ast::Compilation& compilation, const ast::Type& type) {
    using namespace ast;
    auto underlying = element(type);
    if (!underlying || !owned(compilation, type) || !owned(compilation, *underlying))
        return nonstd::make_unexpected("invalid array type capture identity"s);
    auto common = TypeSnapshotAccess::capture(compilation, type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ArrayTypeSnapshot result;
    result.type = std::move(*common);
    result.elementType = underlying;
    switch (type.kind) {
        case SymbolKind::PackedArrayType: {
            auto& array = type.as<PackedArrayType>();
            result.state = ArrayTypeSnapshot::Packed{array.range, array.bitWidth, array.isSigned,
                                                     array.isFourState};
            break;
        }
        case SymbolKind::FixedSizeUnpackedArrayType: {
            auto& array = type.as<FixedSizeUnpackedArrayType>();
            result.state = ArrayTypeSnapshot::Fixed{array.range, array.selectableWidth,
                                                    array.bitstreamWidth};
            break;
        }
        case SymbolKind::DynamicArrayType:
            result.state = ArrayTypeSnapshot::Dynamic{};
            break;
        case SymbolKind::DPIOpenArrayType:
            result.state = ArrayTypeSnapshot::Open{type.as<DPIOpenArrayType>().isPacked};
            break;
        case SymbolKind::AssociativeArrayType: {
            auto index = type.as<AssociativeArrayType>().indexType;
            if (index && (index == &type || !owned(compilation, *index)))
                return nonstd::make_unexpected("invalid associative array index type"s);
            result.state = ArrayTypeSnapshot::Associative{index};
            break;
        }
        case SymbolKind::QueueType:
            result.state = ArrayTypeSnapshot::Queue{type.as<QueueType>().maxBound};
            break;
        default:
            SLANG_UNREACHABLE;
    }
    if (!matches(type.kind, result))
        return nonstd::make_unexpected("invalid array type capture state"s);
    return result;
}

nonstd::expected<ast::Type*, std::string> ArrayTypeSnapshotAccess::allocate(
    ast::Compilation& compilation, ast::SymbolKind kind, const ast::Type& elementType) {
    using namespace ast;
    if (compilation.isFrozen() || !owned(compilation, elementType))
        return nonstd::make_unexpected("invalid array type allocation element"s);
    switch (kind) {
        case SymbolKind::PackedArrayType: {
            using Array = PackedArrayType;
            static_assert(std::is_trivially_destructible_v<Array>);
            return new (compilation.allocate(sizeof(Array), alignof(Array)))
                Array(elementType, Array::RestoreTag{});
        }
        case SymbolKind::FixedSizeUnpackedArrayType:
            return compilation.emplace<FixedSizeUnpackedArrayType>(elementType, ConstantRange(0, 0),
                                                                   0, 0);
        case SymbolKind::DynamicArrayType:
            return compilation.emplace<DynamicArrayType>(elementType);
        case SymbolKind::DPIOpenArrayType:
            return compilation.emplace<DPIOpenArrayType>(elementType, false);
        case SymbolKind::AssociativeArrayType:
            return compilation.emplace<AssociativeArrayType>(elementType, nullptr);
        case SymbolKind::QueueType:
            return compilation.emplace<QueueType>(elementType, 0);
        default:
            return nonstd::make_unexpected("unsupported array type allocation kind"s);
    }
}

nonstd::expected<void, std::string> ArrayTypeSnapshotAccess::restore(
    ast::Compilation& compilation, ast::Type& type, const ArrayTypeSnapshot& snapshot) {
    using namespace ast;
    using S = ArrayTypeSnapshot;
    if (compilation.isFrozen() || !owned(compilation, type) || type.getParentScope() ||
        !empty(type) || snapshot.type.common.kind != type.kind || !matches(type.kind, snapshot) ||
        !snapshot.elementType || snapshot.elementType != element(type) ||
        !owned(compilation, *snapshot.elementType))
        return nonstd::make_unexpected("invalid array type restore state or target"s);
    if (auto state = std::get_if<S::Associative>(&snapshot.state);
        state && state->indexType &&
        (state->indexType == &type || !owned(compilation, *state->indexType)))
        return nonstd::make_unexpected("invalid restored associative array index type"s);
    auto common = TypeSnapshotAccess::restore(compilation, type, snapshot.type);
    if (!common)
        return nonstd::make_unexpected(common.error());
    switch (type.kind) {
        case SymbolKind::PackedArrayType: {
            auto& array = type.as<PackedArrayType>();
            auto& state = std::get<S::Packed>(snapshot.state);
            array.range = state.range;
            array.bitWidth = state.bitWidth;
            array.isSigned = state.isSigned;
            array.isFourState = state.isFourState;
            break;
        }
        case SymbolKind::FixedSizeUnpackedArrayType: {
            auto& array = type.as<FixedSizeUnpackedArrayType>();
            auto& state = std::get<S::Fixed>(snapshot.state);
            array.range = state.range;
            array.selectableWidth = state.selectableWidth;
            array.bitstreamWidth = state.bitstreamWidth;
            break;
        }
        case SymbolKind::DynamicArrayType:
            break;
        case SymbolKind::DPIOpenArrayType:
            type.as<DPIOpenArrayType>().isPacked = std::get<S::Open>(snapshot.state).isPacked;
            break;
        case SymbolKind::AssociativeArrayType:
            type.as<AssociativeArrayType>().indexType =
                std::get<S::Associative>(snapshot.state).indexType;
            break;
        case SymbolKind::QueueType:
            type.as<QueueType>().maxBound = std::get<S::Queue>(snapshot.state).maxBound;
            break;
        default:
            SLANG_UNREACHABLE;
    }
    return {};
}

} // namespace slang::serialization::detail
