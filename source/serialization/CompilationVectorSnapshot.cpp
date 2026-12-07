// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationRegistrationSnapshot.h"
#include "CompilationVectorState.h"

#include "slang/ast/types/AllTypes.h"

namespace slang::serialization::detail {
namespace {
bool valid(const ast::Compilation& compilation, const CompilationVectorSnapshot::Entry& entry) {
    using namespace ast;
    if (!validateVectorTypeKey(entry.key) || !entry.type)
        return false;
    auto array = entry.type->as_if<PackedArrayType>();
    if (!array || array->getParentScope() || !array->name.empty() || array->getSyntax())
        return false;
    auto width = entry.key & uint32_t(SVInt::MAX_BITS);
    auto flags = entry.key >> SVInt::BITWIDTH_BITS;
    // getScalarType only reads the builtin scalar catalogue. Never call getType
    // here: a cache miss there would allocate a replacement for the saved object.
    return array->bitWidth == width && array->range == ConstantRange(int32_t(width - 1), 0) &&
           array->isSigned == bool(flags & 1) && array->isFourState == bool(flags & 2) &&
           &array->elementType == &compilation.getScalarType(IntegralFlags(flags));
}
} // namespace

nonstd::expected<CompilationVectorSnapshot, std::string> CompilationRegistrationSnapshotAccess::
    captureVectors(const ast::Compilation& compilation, uint64_t maxEntries) {
    if (compilation.finalized || compilation.finalizing ||
        compilation.vectorTypeCache.size() > maxEntries)
        return nonstd::make_unexpected("invalid vector cache capture checkpoint or limit"s);
    CompilationVectorSnapshot result;
    for (auto& [key, type] : compilation.vectorTypeCache) {
        CompilationVectorSnapshot::Entry entry{key, type};
        if (!valid(compilation, entry))
            return nonstd::make_unexpected("vector cache key disagrees with native type"s);
        result.entries.push_back(entry);
    }
    std::ranges::sort(result.entries, {}, &CompilationVectorSnapshot::Entry::key);
    return result;
}

nonstd::expected<void, std::string> CompilationRegistrationSnapshotAccess::restoreVectors(
    ast::Compilation& compilation, const CompilationVectorSnapshot& snapshot) {
    if (compilation.isFrozen() || compilation.finalized || compilation.finalizing ||
        !compilation.vectorTypeCache.empty())
        return nonstd::make_unexpected("vector cache requires an empty mutable destination"s);
    decltype(compilation.vectorTypeCache) pending;
    uint32_t previous = 0;
    for (auto& entry : snapshot.entries) {
        if (entry.key <= previous || !valid(compilation, entry))
            return nonstd::make_unexpected("invalid restored vector cache order or type"s);
        previous = entry.key;
        pending.emplace(entry.key, entry.type);
    }
    compilation.vectorTypeCache = std::move(pending);
    return {};
}

} // namespace slang::serialization::detail
