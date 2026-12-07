// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "ExpressionSnapshot.h"

namespace slang::serialization::detail {

struct LiteralSnapshot {
    struct Integer {
        SVInt value;
        bool isDeclaredUnsized = false;
    };
    struct Time {
        double value;
        TimeScale scale;
    };
    struct String {
        std::string value;
        std::string rawValue;
        const ConstantValue* integer = nullptr;
    };
    ExpressionSnapshot common;
    std::variant<std::monostate, Integer, double, Time, logic_t, String> value;
};

struct SLANG_EXPORT LiteralSnapshotAccess {
    static nonstd::expected<LiteralSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::Expression& expression,
        uint64_t maxTextBytes = uint64_t(1) << 30);
    // Constructors only copy literal data into the receiving allocator. All type,
    // cached constant and attribute references already designate restored objects.
    static nonstd::expected<ast::Expression*, std::string> restore(
        ast::Compilation& compilation, const LiteralSnapshot& snapshot,
        uint64_t maxTextBytes = uint64_t(1) << 30);
};

} // namespace slang::serialization::detail
