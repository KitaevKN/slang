// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxSnapshot.h"

#include "slang/syntax/AllSyntax.h"
#include "slang/util/BumpAllocator.h"

namespace slang::serialization::detail {
using namespace syntax;

namespace {
bool checkTokens(std::span<const TokenOrSyntax> values, bool scalar) {
    if (scalar && values.size() != 1)
        return false;
    for (auto value : values) {
        if (!value.isToken())
            return false;
    }
    return true;
}

template<typename T>
bool checkNodes(std::span<const TokenOrSyntax> values, bool separated) {
    for (size_t i = 0; i < values.size(); i++) {
        auto value = values[i];
        if (separated && (i % 2)) {
            if (!value.isToken())
                return false;
        }
        else if (!value.isNode() || !value.node() || !T::isKind(value.node()->kind))
            return false;
    }
    return true;
}
} // namespace

#include "SlcuSyntaxSnapshot.inc"
} // namespace slang::serialization::detail
