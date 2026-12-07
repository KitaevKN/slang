// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/References.h"
#include "Test.h"

using namespace slang::serialization::detail;

TEST_CASE("SLCU references retain tags domains and full width identities", "[slcu]") {
    const std::array builtins{BuiltinReference{RecordDomain::Object, 17}};
    for (uint32_t domain = 1; domain <= 12; domain++) {
        for (auto tag : {ReferenceTag::Local, ReferenceTag::External}) {
            Reference ref{tag, RecordDomain(domain), UINT64_MAX};
            auto bytes = encodeReference(ref, ref.domain, false, builtins);
            REQUIRE(bytes);
            CHECK((*bytes)[0] == byte(tag));
            CHECK((*bytes)[1] == byte(domain));
            for (size_t i = 2; i < 8; i++)
                CHECK((*bytes)[i] == byte(0));
            for (size_t i = 8; i < 16; i++)
                CHECK((*bytes)[i] == byte(255));
            auto restored = decodeReference(*bytes, ref.domain, false, builtins);
            REQUIRE(restored);
            CHECK(*restored == ref);
            for (size_t length = 0; length < 16; length++)
                CHECK_FALSE(
                    decodeReference(std::span(*bytes).first(length), ref.domain, false, builtins));
            for (size_t i = 2; i < 8; i++) {
                auto corrupt = *bytes;
                corrupt[i] = byte(1);
                CHECK_FALSE(decodeReference(corrupt, ref.domain, false, builtins));
            }
        }
    }
    Reference builtin{ReferenceTag::Builtin, RecordDomain::Object, 17};
    CHECK(validateReference(builtin, RecordDomain::Object, false, builtins));
    CHECK_FALSE(validateReference(builtin, RecordDomain::Object, false, {}));
    CHECK_FALSE(validateReference(builtin, RecordDomain::Syntax, false, builtins));
    builtin.value++;
    CHECK_FALSE(validateReference(builtin, RecordDomain::Object, false, builtins));
    CHECK(validateReference({}, RecordDomain::Object, true, {}));
    CHECK_FALSE(validateReference({}, RecordDomain::Object, false, {}));
    CHECK_FALSE(validateReference({}, RecordDomain(259), true, {}));
    CHECK_FALSE(validateReference({ReferenceTag::Null, RecordDomain::Object, 0},
                                  RecordDomain::Object, true, {}));
    CHECK_FALSE(validateReference({ReferenceTag(255), RecordDomain::Object, 1},
                                  RecordDomain::Object, true, {}));
    CHECK_FALSE(validateReference({ReferenceTag::Local, RecordDomain::Object, 0},
                                  RecordDomain::Object, true, {}));
}
