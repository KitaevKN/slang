// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinSubroutines.h"
#include "../../../source/serialization/BuiltinSymbols.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/ast/EvalContext.h"
#include "slang/ast/SystemSubroutine.h"
#include "slang/ast/expressions/LiteralExpressions.h"
#include "slang/ast/symbols/CompilationUnitSymbols.h"
#include "slang/ast/types/Type.h"

using namespace slang::serialization;
using namespace slang::serialization::detail;

namespace {
class CustomSubroutine final : public SystemSubroutine {
public:
    CustomSubroutine() : SystemSubroutine("$slcu_custom", SubroutineKind::Function) {}
    const Type& checkArguments(const ASTContext& context, const Args&, SourceRange,
                               const Expression*) const override {
        return context.getCompilation().getIntType();
    }
    ConstantValue eval(EvalContext&, const Args&, SourceRange,
                       const CallExpression::SystemCallInfo&) const override {
        return SVInt(32, 7, true);
    }
};
} // namespace

TEST_CASE("Builtin callable codes cover canonical system tasks functions and methods", "[slcu]") {
    Compilation first;
    Compilation second;
    auto source = BuiltinSubroutines::create(first);
    auto destination = BuiltinSubroutines::create(second);
    REQUIRE(source);
    REQUIRE(destination);
    REQUIRE(source->getCodes().size() == 353);
    for (auto code : source->getCodes()) {
        Reference ref{ReferenceTag::Builtin, RecordDomain::Object, code.code};
        auto producer = source->resolve(ref);
        auto receiver = destination->resolve(ref);
        REQUIRE(producer);
        REQUIRE(receiver);
        CHECK(producer == receiver); // Existing shared Builtins registry owns these objects.
        auto identity = source->find(*producer);
        REQUIRE(identity);
        CHECK(*identity == ref);
        CHECK(validateReference(ref, RecordDomain::Object, false, destination->getCodes()));
    }
    auto queue = first.getSystemMethod(SymbolKind::QueueType, "sum");
    auto array = first.getSystemMethod(SymbolKind::DynamicArrayType, "sum");
    REQUIRE(queue);
    REQUIRE(array);
    auto queueRef = source->find(*queue);
    auto arrayRef = source->find(*array);
    REQUIRE(queueRef);
    REQUIRE(arrayRef);
    CHECK(queueRef->value != arrayRef->value);
    CHECK(destination->resolve(*queueRef) == second.getSystemMethod(SymbolKind::QueueType, "sum"));
    CHECK_FALSE(destination->resolve({ReferenceTag::Builtin, RecordDomain::Object, UINT64_MAX}));
    CHECK_FALSE(destination->resolve({ReferenceTag::Local, RecordDomain::Object, queueRef->value}));
    CHECK_FALSE(
        destination->resolve({ReferenceTag::Builtin, RecordDomain::Library, queueRef->value}));
}

TEST_CASE("Builtin callable identities reuse receiving evaluation implementations", "[slcu]") {
    Reference saved;
    {
        Compilation producer;
        auto catalog = BuiltinSubroutines::create(producer);
        REQUIRE(catalog);
        auto subroutine = producer.getSystemSubroutine(parsing::KnownSystemName::Clog2);
        REQUIRE(subroutine);
        auto identity = catalog->find(*subroutine);
        REQUIRE(identity);
        saved = *identity;
    }
    Compilation compilation;
    auto catalog = BuiltinSubroutines::create(compilation);
    auto symbols = BuiltinSymbols::create(compilation);
    REQUIRE(catalog);
    REQUIRE(symbols);
    std::vector<BuiltinReference> codes(catalog->getCodes().begin(), catalog->getCodes().end());
    codes.insert(codes.end(), symbols->getCodes().begin(), symbols->getCodes().end());
    ObjectTable table(codes.size(), codes);
    REQUIRE(catalog->bind(table));
    REQUIRE(symbols->bind(table));
    CHECK(table.size() == 0);
    auto callable = catalog->resolve(saved);
    REQUIRE(callable);
    auto ref = table.reference(callable);
    REQUIRE(ref);
    CHECK(*ref == saved);
    BumpAllocator alloc;
    IntegerLiteral input(alloc, compilation.getIntType(), SVInt(32, 17, true), false, {});
    const Expression* args[] = {&input};
    EvalContext context(ASTContext(compilation.getStdPackage(), LookupLocation::max));
    CallExpression::SystemCallInfo info{callable, &compilation.getStdPackage(), {}};
    auto result = callable->eval(context, args, {}, info);
    REQUIRE(result.isInteger());
    CHECK(result.integer() == 5);
}

TEST_CASE("Custom C++ callbacks require explicit provider identity", "[slcu]") {
    Compilation compilation;
    auto custom = std::make_shared<CustomSubroutine>();
    compilation.addSystemSubroutine(custom);
    auto catalog = BuiltinSubroutines::create(compilation);
    REQUIRE(catalog);
    CHECK_FALSE(catalog->find(*custom));
    ObjectTable table(1000, catalog->getCodes());
    CHECK_FALSE(table.reference(custom.get()));
    CHECK(table.size() == 0);
    CHECK(table.getIdentityCount() == 0);
    Reference external{ReferenceTag::External, RecordDomain::Object, 1};
    REQUIRE(table.bind(custom.get(), external));
    auto ref = table.reference(custom.get());
    REQUIRE(ref);
    CHECK(*ref == external);
    CHECK(table.size() == 0);
    REQUIRE(catalog->bind(table));
}
