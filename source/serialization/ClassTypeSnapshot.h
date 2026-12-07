// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once
#include "TypeSnapshot.h"

#include "slang/ast/symbols/ClassSymbols.h"
namespace slang::serialization::detail {
struct ClassTypeSnapshot {
    TypeSnapshot type;
    const ast::GenericClassDefSymbol* genericClass = nullptr;
    std::vector<const ast::Symbol*> genericParameters;
    const ast::VariableSymbol* thisVar = nullptr;
    bool isAbstract = false;
    bool isInterface = false;
    bool isFinal = false;
    bool isUninstantiated = false;
    const ast::Type* baseClass = nullptr;
    const ast::Symbol* baseConstructor = nullptr;
    const ast::ForwardingTypedefSymbol* firstForward = nullptr;
    std::vector<const ast::Type*> implementsIfaces;
    std::vector<const ast::Type*> declaredIfaces;
    std::optional<const ast::Expression*> baseConstructorCall;
    std::optional<uint64_t> cachedBitstreamWidth;
    std::optional<bool> cachedHasCycles;
    uint32_t specializationDepth = 0;
    uint32_t headerIndex = 0;
};
struct SLANG_EXPORT ClassTypeSnapshotAccess {
    static nonstd::expected<ClassTypeSnapshot, std::string> capture(
        const ast::Compilation& compilation, const ast::ClassType& type,
        uint64_t maxEntries = 1'000'000, uint64_t maxNameBytes = uint64_t(1) << 30);
    // Allocate all identities first and remap canonical self before applying fields.
    // Scope members, parent/index and generic specialization registration are separate.
    static nonstd::expected<void, std::string> restore(ast::Compilation& compilation,
                                                       ast::ClassType& type,
                                                       const ClassTypeSnapshot& snapshot,
                                                       uint64_t maxEntries = 1'000'000,
                                                       uint64_t maxNameBytes = uint64_t(1) << 30);
};
} // namespace slang::serialization::detail
