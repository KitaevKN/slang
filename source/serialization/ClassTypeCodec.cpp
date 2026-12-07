// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ClassTypeCodec.h"

#include "slang/ast/symbols/SubroutineSymbols.h"
#include "slang/ast/types/AllTypes.h"
namespace slang::serialization::detail {
nonstd::expected<ClassTypePayload, std::string> captureClassType(
    const ast::Compilation& compilation, const ast::ClassType& type,
    const SymbolCaptureContext& context,
    function_ref<nonstd::expected<Reference, std::string>(const ast::Expression&)> expression,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    auto state = ClassTypeSnapshotAccess::capture(compilation, type, maxEntries, maxNameBytes);
    if (!state)
        return nonstd::make_unexpected(state.error());
    auto common = captureSymbolPayload(state->type.common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ClassTypePayload result;
    result.common = std::move(*common);
    result.flags = uint32_t(state->isAbstract) | (uint32_t(state->isInterface) << 1) |
                   (uint32_t(state->isFinal) << 2) | (uint32_t(state->isUninstantiated) << 3) |
                   (uint32_t(state->baseConstructorCall.has_value()) << 4) |
                   (uint32_t(state->cachedBitstreamWidth.has_value()) << 5) |
                   (uint32_t(state->cachedHasCycles.has_value()) << 6) |
                   (uint32_t(state->cachedHasCycles.value_or(false)) << 7);
    result.cachedBitstreamWidth = state->cachedBitstreamWidth.value_or(0);
    result.specializationDepth = state->specializationDepth;
    result.headerIndex = state->headerIndex;
    auto symbol = [&](const ast::Symbol* native,
                      Reference& ref) -> nonstd::expected<void, std::string> {
        if (native) {
            auto captured = context.symbol(*native);
            if (!captured)
                return nonstd::make_unexpected(captured.error());
            if (captured->tag == ReferenceTag::Null)
                return nonstd::make_unexpected("missing class symbol identity"s);
            ref = *captured;
        }
        return {};
    };
    if (auto status = symbol(state->type.canonical, result.canonical); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(state->genericClass, result.genericClass); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(state->thisVar, result.thisVar); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(state->baseClass, result.baseClass); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(state->baseConstructor, result.baseConstructor); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(state->firstForward, result.firstForward); !status)
        return nonstd::make_unexpected(status.error());
    if (auto native = state->baseConstructorCall.value_or(nullptr)) {
        auto ref = expression(*native);
        if (!ref)
            return nonstd::make_unexpected(ref.error());
        if (ref->tag == ReferenceTag::Null)
            return nonstd::make_unexpected("missing class constructor expression identity"s);
        result.baseConstructorCall = *ref;
    }
    for (auto native : state->genericParameters) {
        Reference ref;
        auto status = symbol(native, ref);
        if (!status)
            return nonstd::make_unexpected(status.error());
        result.genericParameters.push_back(ref);
    }
    for (auto native : state->implementsIfaces) {
        Reference ref;
        auto status = symbol(native, ref);
        if (!status)
            return nonstd::make_unexpected(status.error());
        result.implementsIfaces.push_back(ref);
    }
    for (auto native : state->declaredIfaces) {
        Reference ref;
        auto status = symbol(native, ref);
        if (!status)
            return nonstd::make_unexpected(status.error());
        result.declaredIfaces.push_back(ref);
    }
    if (!validateClassTypeState(result, builtins))
        return nonstd::make_unexpected("invalid class references"s);
    return result;
}
nonstd::expected<ClassTypeSnapshot, std::string> decodeClassTypeSnapshot(
    const ClassTypePayload& value, const SymbolRestoreContext& context,
    function_ref<const ast::Expression*(const Reference&)> expression,
    std::span<const BuiltinReference> builtins, uint64_t maxEntries, uint64_t maxNameBytes) {
    for (auto list : {&value.genericParameters, &value.implementsIfaces, &value.declaredIfaces}) {
        if (list->size() > maxEntries)
            return nonstd::make_unexpected("class list limit exceeded"s);
        maxEntries -= list->size();
    }
    if (!validateClassTypeState(value, builtins))
        return nonstd::make_unexpected("invalid class state"s);
    auto common = restoreSymbolPayload(value.common, context, maxEntries, maxNameBytes);
    if (!common)
        return nonstd::make_unexpected(common.error());
    ClassTypeSnapshot result;
    result.type.common = std::move(*common);
    auto symbol = [&]<typename T>(const Reference& ref,
                                  const T*& target) -> nonstd::expected<void, std::string> {
        if (ref.tag != ReferenceTag::Null) {
            auto native = context.symbol(ref);
            target = native ? native->as_if<T>() : nullptr;
            if (!target)
                return nonstd::make_unexpected("missing or incorrect class target"s);
        }
        return {};
    };
    const ast::ClassType* canonical = nullptr;
    if (auto status = symbol(value.canonical, canonical); !status)
        return nonstd::make_unexpected(status.error());
    result.type.canonical = canonical;
    if (auto status = symbol(value.genericClass, result.genericClass); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(value.thisVar, result.thisVar); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(value.baseClass, result.baseClass); !status)
        return nonstd::make_unexpected(status.error());
    if (auto status = symbol(value.firstForward, result.firstForward); !status)
        return nonstd::make_unexpected(status.error());
    if (result.baseClass && result.baseClass->kind != ast::SymbolKind::ClassType &&
        result.baseClass->kind != ast::SymbolKind::ErrorType)
        return nonstd::make_unexpected("incorrect class base target"s);
    const ast::SubroutineSymbol* constructor = nullptr;
    if (auto status = symbol(value.baseConstructor, constructor); !status)
        return nonstd::make_unexpected(status.error());
    result.baseConstructor = constructor;
    for (auto ref : value.genericParameters) {
        auto native = context.symbol(ref);
        if (!native)
            return nonstd::make_unexpected("missing class parameter target"s);
        result.genericParameters.push_back(native);
    }
    for (auto ref : value.implementsIfaces) {
        const ast::ClassType* native = nullptr;
        if (auto status = symbol(ref, native); !status)
            return nonstd::make_unexpected(status.error());
        result.implementsIfaces.push_back(native);
    }
    for (auto ref : value.declaredIfaces) {
        const ast::ClassType* native = nullptr;
        if (auto status = symbol(ref, native); !status)
            return nonstd::make_unexpected(status.error());
        result.declaredIfaces.push_back(native);
    }
    result.isAbstract = value.flags & 1;
    result.isInterface = value.flags & 2;
    result.isFinal = value.flags & 4;
    result.isUninstantiated = value.flags & 8;
    if (value.flags & 16) {
        const ast::Expression* native = nullptr;
        if (value.baseConstructorCall.tag != ReferenceTag::Null) {
            native = expression(value.baseConstructorCall);
            if (!native)
                return nonstd::make_unexpected("missing class constructor expression"s);
        }
        result.baseConstructorCall = native;
    }
    if (value.flags & 32)
        result.cachedBitstreamWidth = value.cachedBitstreamWidth;
    if (value.flags & 64)
        result.cachedHasCycles = bool(value.flags & 128);
    result.specializationDepth = value.specializationDepth;
    result.headerIndex = value.headerIndex;
    return result;
}
} // namespace slang::serialization::detail
