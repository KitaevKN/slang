// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include <optional>

#include "slang/ast/symbols/SubroutineSymbols.h"

namespace slang::serialization::detail {

inline constexpr ast::MethodFlags methodFlagBits[] = {ast::MethodFlags::Virtual,
                                                      ast::MethodFlags::Pure,
                                                      ast::MethodFlags::Static,
                                                      ast::MethodFlags::Constructor,
                                                      ast::MethodFlags::InterfaceExtern,
                                                      ast::MethodFlags::ModportImport,
                                                      ast::MethodFlags::ModportExport,
                                                      ast::MethodFlags::DPIImport,
                                                      ast::MethodFlags::DPIContext,
                                                      ast::MethodFlags::BuiltIn,
                                                      ast::MethodFlags::Randomize,
                                                      ast::MethodFlags::ForkJoin,
                                                      ast::MethodFlags::DefaultedSuperArg,
                                                      ast::MethodFlags::Initial,
                                                      ast::MethodFlags::Extends,
                                                      ast::MethodFlags::Final,
                                                      ast::MethodFlags::PrePostRandomize};

inline std::optional<uint32_t> encodeMethodFlags(bitmask<ast::MethodFlags> flags) {
    bitmask<ast::MethodFlags> known;
    uint32_t result = 0;
    for (size_t i = 0; i < std::size(methodFlagBits); i++) {
        known |= methodFlagBits[i];
        if (flags.has(methodFlagBits[i]))
            result |= uint32_t(1) << i;
    }
    if (flags.bits() & ~known.bits())
        return std::nullopt;
    return result;
}

inline std::optional<bitmask<ast::MethodFlags>> decodeMethodFlags(uint32_t value) {
    static_assert(std::size(methodFlagBits) == 17);
    if (value >= (1u << std::size(methodFlagBits)))
        return std::nullopt;
    bitmask<ast::MethodFlags> result;
    for (size_t i = 0; i < std::size(methodFlagBits); i++)
        if (value & (uint32_t(1) << i))
            result |= methodFlagBits[i];
    return result;
}

} // namespace slang::serialization::detail
