// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "slang/serialization/CompilerCompatibility.h"

#include "SlcuCompilerFingerprint.h"
#include "SlcuCompilerProvenance.h"

namespace slang::serialization {

const Digest& getCompilerFingerprint() {
    return detail::compilerFingerprint;
}

CompilerBuildProvenance getCompilerBuildProvenance() {
    return {detail::compilerRevision, detail::compilerDirty};
}

} // namespace slang::serialization
