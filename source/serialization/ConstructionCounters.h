// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#ifdef SLANG_SLCU_TEST_HOOKS
#    include <array>
#    include <cstdint>

#    include "slang/slang_export.h"

namespace slang::serialization::detail {

// Test-build observations of native entry points. Reset only between phases when
// no compiler workers are running; individual observations are thread safe.
enum class ConstructionEvent {
    SourceRead,
    Lexer,
    Preprocessor,
    Parser,
    ParserMetadata,
    AddSyntaxTree,
    AddMembers,
    CompilationUnit,
    Definition,
    Variable,
    Parameter,
    EnumDeclaration,
    EnumValue,
    LiteralFromSyntax,
    ValueFromSymbol,
    BinaryFromSyntax,
    BinaryFromComponents,
    UnaryFromSyntax,
    ConversionFromSyntax,
    ImplicitConversion,
    ConditionalFromSyntax,
    PatternBind,
    PatternVars,
    TaggedUnionFromSyntax,
    ConcatenationFromSyntax,
    EmptyConcatenationFromSyntax,
    ReplicationFromSyntax,
    ElementSelectFromSyntax,
    ElementSelectFromConstant,
    RangeSelectFromSyntax,
    RangeSelectFromConstant,
    MemberAccessFromSyntax,
    MemberAccessFromSelector,
    RestoredSymbol,
    RestoredExpression,
    RegisteredUnit,
    Count
};

using ConstructionCounts = std::array<uint64_t, std::size_t(ConstructionEvent::Count)>;
SLANG_EXPORT void noteConstruction(ConstructionEvent event);
SLANG_EXPORT ConstructionCounts takeConstructionCounts();

} // namespace slang::serialization::detail

#    define SLANG_NOTE_CONSTRUCTION(event)                \
        ::slang::serialization::detail::noteConstruction( \
            ::slang::serialization::detail::ConstructionEvent::event)
#else
#    define SLANG_NOTE_CONSTRUCTION(event) ((void)0)
#endif
