// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

#include "slang/ast/types/AllTypes.h"

using namespace slang::serialization::detail;

TEST_CASE("Registered graph retains vector cache roots after producer and image release",
          "[slcu]") {
    auto corruption = GENERATE(0, 1, 2);
    std::vector<byte> image;
    {
        SourceManager source;
        Compilation producer;
        // No declarations refer to these types: only the native cache owns the
        // discovery edges. Width one is still a cached packed array identity.
        for (auto flags : {0, 1, 2, 3, 6, 7})
            for (auto width : {1, 13})
                producer.getType(width, IntegralFlags(flags));
        auto symbols = BuiltinSymbols::create(producer);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        ObjectTable objects(10000, codes);
        REQUIRE(symbols->bind(objects));
        REQUIRE(types->bind(objects));
        auto captured = captureRegisteredGraph(producer, source, objects, codes);
        if (!captured)
            FAIL(captured.error());
        CHECK(std::ranges::count(captured->records, RecordKind::PackedArrayType,
                                 &OwnedRecord::kind) == 12);
        std::vector<RecordInput> records;
        for (auto& record : captured->records)
            records.push_back({record.kind, record.id, record.payload});
        auto encoded = writeRecordTables(records, {});
        REQUIRE(encoded);
        image = std::move(*encoded);
    }
    SourceManager source;
    Compilation destination;
    {
        auto symbols = BuiltinSymbols::create(destination);
        REQUIRE(symbols);
        auto types = BuiltinDeclaredTypes::create(*symbols);
        REQUIRE(types);
        std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
        codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
        auto symbol = [&](const Reference& ref) { return symbols->resolve(ref); };
        auto type = [&](const Reference& ref) { return types->resolve(ref); };
        auto view = RecordTableView::read(image);
        REQUIRE(view);
        std::vector<byte> modified;
        if (corruption) {
            std::vector<byte> replacement;
            std::vector<RecordInput> records;
            for (size_t i = 0; i < view->getRecords().size(); i++) {
                auto& record = view->getRecords()[i];
                auto kind = RecordKind(record.kind);
                auto payload = view->getPayload(i);
                if (kind == RecordKind::CompilationVectorState) {
                    auto cache = decodeCompilationVectors(payload);
                    REQUIRE(cache);
                    REQUIRE_FALSE(cache->entries.empty());
                    if (corruption == 1)
                        cache->entries.front().type = ObjectId{UINT64_MAX};
                    else
                        cache->entries.front().key = 2;
                    auto encoded = encodeCompilationVectors(*cache);
                    REQUIRE(encoded);
                    replacement = std::move(*encoded);
                    payload = replacement;
                }
                records.push_back({kind, record.id, payload});
            }
            auto encoded = writeRecordTables(records, {});
            REQUIRE(encoded);
            modified = std::move(*encoded);
            view = RecordTableView::read(modified);
            REQUIRE(view);
        }
        auto restored = restoreRegisteredGraph(destination, source, *view, {symbol, type, codes});
        if (corruption) {
            REQUIRE_FALSE(restored);
            auto cache = CompilationRegistrationSnapshotAccess::captureVectors(destination);
            REQUIRE(cache);
            CHECK(cache->entries.empty());
            return;
        }
        if (!restored)
            FAIL(restored.error());
    }
    image.clear();
    image.shrink_to_fit();
    auto cache = CompilationRegistrationSnapshotAccess::captureVectors(destination);
    REQUIRE(cache);
    REQUIRE(cache->entries.size() == 12);
    destination.freeze();
    for (auto entry : cache->entries) {
        auto width = entry.key & uint32_t(SVInt::MAX_BITS);
        auto flags = IntegralFlags(entry.key >> SVInt::BITWIDTH_BITS);
        CHECK(&destination.getType(width, flags) == entry.type);
    }
}
