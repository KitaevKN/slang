// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "CompilationRegistrationSnapshot.h"
#include "CompilationTypeState.h"

namespace slang::serialization::detail {

nonstd::expected<CompilationTypeState, std::string> CompilationRegistrationSnapshotAccess::
    captureTypeState(const ast::Compilation& compilation) {
    if (compilation.finalized || compilation.finalizing)
        return nonstd::make_unexpected("nominal type capture requires an early compilation"s);
    CompilationTypeState value{uint32_t(compilation.nextEnumSystemId),
                               uint32_t(compilation.nextStructSystemId),
                               uint32_t(compilation.nextUnionSystemId)};
    if (!validateCompilationTypeState(value))
        return nonstd::make_unexpected("invalid native nominal type counters"s);
    return value;
}

nonstd::expected<void, std::string> CompilationRegistrationSnapshotAccess::restoreTypeState(
    ast::Compilation& compilation, const CompilationTypeState& value) {
    if (compilation.isFrozen() || compilation.finalized || compilation.finalizing ||
        compilation.nextEnumSystemId != 1 || compilation.nextStructSystemId != 1 ||
        compilation.nextUnionSystemId != 1 || !validateCompilationTypeState(value))
        return nonstd::make_unexpected("nominal type counters require an unused mutable target"s);
    compilation.nextEnumSystemId = int(value.nextEnumId);
    compilation.nextStructSystemId = int(value.nextStructId);
    compilation.nextUnionSystemId = int(value.nextUnionId);
    return {};
}

} // namespace slang::serialization::detail
