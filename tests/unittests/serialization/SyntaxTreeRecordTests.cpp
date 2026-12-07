// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/AttributeRecords.h"
#include "../../../source/serialization/SyntaxTreeCapture.h"
#include "../../../source/serialization/SyntaxTreeCodec.h"
#include "../../../source/serialization/SyntaxTreeGraph.h"
#include "../../../source/serialization/SyntaxTreeRecords.h"
#include "SlcuWireEnums.h"
#include "Test.h"
#include <catch2/generators/catch_generators.hpp>

using namespace slang::serialization::detail;

TEST_CASE("SLCU shared tree capture includes AST-only sources and libraries", "[slcu]") {
    SourceManager source;
    SourceLibrary library("design", 7);
    SourceLibrary registered("registered", 8);
    auto tree = SyntaxTree::fromText("module m; endmodule", source, "tree.sv", "", {}, &library);
    auto extra = SyntaxTree::fromText("int hidden = 3;", source, "hidden.sv");
    std::array input{SyntaxTreeCaptureInput{ObjectId{42}, tree.get()}};
    std::array<const SyntaxNode*, 1> nodes{&extra->root()};
    std::array locations{extra->root().getFirstToken().location(), SourceLocation::NoLocation};
    std::array<const SourceLibrary*, 1> libraries{&registered};
    auto captured = captureSyntaxTrees(source, input, nodes, locations, libraries);
    REQUIRE(captured);
    CHECK(captured->syntaxIds.contains(&extra->root()));
    CHECK(captured->locationIds.contains(locations[0]));
    CHECK(captured->locationIds.contains(SourceLocation::NoLocation));
    CHECK(captured->libraryIds.at(&library).value != 0);
    auto image = [&]() {
        std::vector<RecordInput> records;
        for (auto& record : captured->records)
            records.push_back({record.kind, record.id, record.payload});
        return writeRecordTables(records, {});
    }();
    REQUIRE(image);
    auto view = RecordTableView::read(*image);
    REQUIRE(view);
    auto groups = indexSyntaxTrees(*view);
    REQUIRE(groups);
    REQUIRE(groups->size() == 1);
    CHECK(groups->front().id == ObjectId{42});
    CHECK(groups->front().value.library == captured->libraryIds.at(&library));
    std::array roots{groups->front().value.root};
    auto graph = decodeSyntaxGraph(*view, roots);
    REQUIRE(graph);
    REQUIRE(graph->graph.sources.libraries.size() == 2);
    CHECK(graph->graph.sources.libraries[0].name == "design");
    CHECK(graph->graph.sources.libraries[0].priority == 7);
    CHECK(graph->graph.sources.libraries[1].name == "registered");
    CHECK(captured->libraryIds.at(&registered) == LibraryId{2});
    auto loc = graph->getLocalId(RecordDomain::Location,
                                 captured->locationIds.at(SourceLocation::NoLocation).value);
    REQUIRE(loc);
    CHECK(graph->graph.locations[size_t(*loc - 1)].source == UINT64_MAX);

    std::array duplicate{input[0], input[0]};
    CHECK_FALSE(captureSyntaxTrees(source, duplicate));
    duplicate[1].id = ObjectId{43};
    CHECK_FALSE(captureSyntaxTrees(source, duplicate));
    input[0].id = {};
    CHECK_FALSE(captureSyntaxTrees(source, input));
    input[0].id = ObjectId{42};
    SourceManager foreign;
    CHECK_FALSE(captureSyntaxTrees(foreign, input));
    SyntaxGraphLimits limits;
    limits.maxObjects = 1;
    CHECK_FALSE(captureSyntaxTrees(source, input, {}, {}, {}, limits));
    nodes[0] = nullptr;
    CHECK_FALSE(captureSyntaxTrees(source, input, nodes));
    SourceLibrary conflict("design", 99);
    libraries[0] = &conflict;
    CHECK_FALSE(captureSyntaxTrees(source, input, {}, {}, libraries));
    libraries[0] = nullptr;
    CHECK_FALSE(captureSyntaxTrees(source, input, {}, {}, libraries));
}

TEST_CASE("SLCU tree capture shares artifact identities", "[slcu]") {
    SourceManager manager;
    auto first = SyntaxTree::fromText("`define N 2\nmodule a; localparam P = `N; endmodule",
                                      manager);
    auto second = SyntaxTree::fromText("module b; a inst(); endmodule", manager);
    flat_hash_map<const SyntaxNode*, SyntaxId> nodes;
    flat_hash_map<BufferID, SourceId> sources;
    std::vector<parsing::Token> tokens;
    auto syntax = [&](const SyntaxNode& node) -> nonstd::expected<SyntaxId, std::string> {
        return nodes.emplace(&node, SyntaxId{100 + nodes.size()}).first->second;
    };
    auto token = [&](parsing::Token value) -> nonstd::expected<TokenId, std::string> {
        tokens.push_back(value);
        return TokenId{200 + tokens.size()};
    };
    auto source = [&](BufferID id) -> nonstd::expected<SourceId, std::string> {
        return sources.emplace(id, SourceId{300 + sources.size()}).first->second;
    };
    auto library = [](const SourceLibrary&) -> nonstd::expected<LibraryId, std::string> {
        return nonstd::make_unexpected("unexpected library"s);
    };
    auto location = [](SourceLocation) -> nonstd::expected<LocationId, std::string> {
        return nonstd::make_unexpected("unexpected diagnostic location"s);
    };
    auto value = [](const ConstantValue&) -> nonstd::expected<ValueId, std::string> {
        return nonstd::make_unexpected("unexpected diagnostic value"s);
    };
    SyntaxTreeCaptureContext context{syntax, token, source, library, location, value};
    auto a = captureSyntaxTreeState(*first, context);
    auto b = captureSyntaxTreeState(*second, context);
    REQUIRE(a);
    REQUIRE(b);
    CHECK(a->tree.root == nodes.at(&first->root()));
    CHECK(b->tree.root == nodes.at(&second->root()));
    CHECK(a->tree.root != b->tree.root);
    CHECK(a->parser.eofToken == TokenId{201});
    CHECK(b->parser.eofToken == TokenId{202});
    REQUIRE(a->preprocessor.macroRefs.size() == 1);
    CHECK(a->preprocessor.definedMacros.size() ==
          first->getPreprocessorMetadata().definedMacros.size());
    CHECK(
        std::ranges::find(a->preprocessor.definedMacros, a->preprocessor.macroRefs[0].definition) !=
        a->preprocessor.definedMacros.end());
    REQUIRE(a->preprocessor.sourceBufferIds.size() == 1);
    REQUIRE(b->preprocessor.sourceBufferIds.size() == 1);
    CHECK(a->preprocessor.sourceBufferIds[0] != b->preprocessor.sourceBufferIds[0]);
    CHECK(sources.size() == 2);
    CHECK(tokens[0] == first->getMetadata().eofToken);
    CHECK(tokens[1] == second->getMetadata().eofToken);

    auto count = nodes.size();
    SyntaxGraphLimits limits;
    limits.maxEdges = 0;
    CHECK_FALSE(captureSyntaxTreeState(*first, context, limits));
    CHECK(nodes.size() == count);
    CHECK(tokens.size() == 2);
    auto missing = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        return SyntaxId{};
    };
    context.syntax = missing;
    CHECK_FALSE(captureSyntaxTreeState(*first, context));
    auto error = [](const SyntaxNode&) -> nonstd::expected<SyntaxId, std::string> {
        return nonstd::make_unexpected("discovery failed"s);
    };
    context.syntax = error;
    auto failed = captureSyntaxTreeState(*first, context);
    REQUIRE_FALSE(failed);
    CHECK(failed.error() == "discovery failed");
}

namespace {
std::vector<OwnedRecord> ownedTrees() {
    auto tree = SyntaxTree::fromText("`define N 2\nmodule m; localparam int P = `N; endmodule");
    auto graph = captureSyntaxTreeGraph(*tree);
    REQUIRE(graph);
    auto encoded = encodeSyntaxTreeGraph(*graph);
    REQUIRE(encoded);
    std::vector<OwnedRecord> result;
    std::vector<std::pair<RecordKind, std::vector<byte>>> states;
    SyntaxTreePayload value;
    for (auto& record : *encoded) {
        switch (record.kind) {
            case RecordKind::SyntaxTreeMetadata: {
                auto metadata = decodeTreeMetadata(record.payload);
                REQUIRE(metadata);
                value = {metadata->root, metadata->library, metadata->isLibraryUnit};
                auto parser = encodeParserMetadata(metadata->parser);
                REQUIRE(parser);
                states.emplace_back(RecordKind::TreeParserState, std::move(*parser));
                break;
            }
            case RecordKind::PreprocessorMetadata:
                states.emplace_back(RecordKind::TreePreprocessorState, std::move(record.payload));
                break;
            case RecordKind::SyntaxOptions:
                states.emplace_back(RecordKind::TreeOptionsState, std::move(record.payload));
                break;
            case RecordKind::Diagnostics:
                states.emplace_back(RecordKind::TreeDiagnosticState, std::move(record.payload));
                break;
            default:
                result.push_back(std::move(record));
                break;
        }
    }
    for (uint64_t id : {uint64_t(100), UINT64_MAX}) {
        value.isLibraryUnit = id == UINT64_MAX;
        auto bytes = encodeSyntaxTreePayload(value);
        REQUIRE(bytes);
        result.push_back({RecordKind::SyntaxTree, id, std::move(*bytes)});
        for (auto& [kind, body] : states) {
            bytes = encodeTreeState(kind, ObjectId{id}, body);
            REQUIRE(bytes);
            result.push_back({kind, 0, std::move(*bytes)});
        }
    }
    return result;
}
std::vector<byte> image(const std::vector<OwnedRecord>& records) {
    std::vector<RecordInput> input;
    for (auto& record : records)
        input.push_back({record.kind, record.id, record.payload});
    auto bytes = writeRecordTables(input, {});
    REQUIRE(bytes);
    return std::move(*bytes);
}
bool validGroups(const std::vector<OwnedRecord>& records) {
    auto bytes = image(records);
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    return bool(indexSyntaxTrees(*view));
}
} // namespace

TEST_CASE("Syntax trees have independent object identities and section-owned state", "[slcu]") {
    auto records = ownedTrees();
    auto bytes = image(records);
    auto view = RecordTableView::read(bytes);
    REQUIRE(view);
    auto groups = indexSyntaxTrees(*view, 2);
    REQUIRE(groups);
    REQUIRE(groups->size() == 2);
    CHECK_FALSE(indexSyntaxTrees(*view, 1));
    CHECK((*groups)[0].id != (*groups)[1].id);
    CHECK((*groups)[0].value.root == (*groups)[1].value.root);
    CHECK((*groups)[0].value.isLibraryUnit != (*groups)[1].value.isLibraryUnit);
    for (auto& group : *groups) {
        auto object = view->find(RecordDomain::Object, group.id.value);
        REQUIRE(object);
        CHECK(view->getRecords()[*object].section == 7);
        for (auto [index, section] : {std::pair(group.parser, 1),
                                      {group.preprocessor, 5},
                                      {group.options, 1},
                                      {group.diagnostics, 12}}) {
            auto record = view->getRecords()[index];
            CHECK(record.section == uint32_t(section));
            CHECK(record.domain == RecordDomain::None);
            CHECK(record.id == 0);
            auto state = decodeTreeState(RecordKind(record.kind), view->getPayload(index));
            REQUIRE(state);
            CHECK(state->owner == group.id);
            CHECK(state->body.data() == view->getPayload(index).data() + 16);
        }
    }
}

TEST_CASE("Syntax tree grouping rejects missing duplicate and wrong-owner states", "[slcu]") {
    auto records = ownedTrees();
    auto first = std::ranges::find(records, RecordKind::TreeParserState, &OwnedRecord::kind);
    REQUIRE(first != records.end());
    size_t index = size_t(first - records.begin());
    auto invalid = records;
    invalid.erase(invalid.begin() + ptrdiff_t(index));
    CHECK_FALSE(validGroups(invalid));
    invalid = records;
    invalid.push_back(records[index]);
    CHECK_FALSE(validGroups(invalid));
    auto state = decodeTreeState(records[index].kind, records[index].payload);
    REQUIRE(state);
    auto wrongOwner = encodeTreeState(records[index].kind, ObjectId{99}, state->body);
    REQUIRE(wrongOwner);
    invalid = records;
    invalid[index].payload = *wrongOwner;
    CHECK_FALSE(validGroups(invalid));
    AttributePayload attribute;
    attribute.common.kind = *WireEnum<SymbolKind>::encode(SymbolKind::Attribute);
    attribute.common.name = StringId{1};
    attribute.value = ValueId{1};
    auto payload = encodeAttributePayload(attribute);
    REQUIRE(payload);
    invalid.push_back({RecordKind::Attribute, 99, *payload});
    CHECK_FALSE(validGroups(invalid));
    invalid = records;
    auto tree = std::ranges::find(invalid, RecordKind::SyntaxTree, &OwnedRecord::kind);
    REQUIRE(tree != invalid.end());
    auto value = decodeSyntaxTreePayload(tree->payload);
    REQUIRE(value);
    value->root = SyntaxId{UINT64_MAX};
    tree->payload = *encodeSyntaxTreePayload(*value);
    CHECK_FALSE(validGroups(invalid));
    value = decodeSyntaxTreePayload(
        std::ranges::find(records, RecordKind::SyntaxTree, &OwnedRecord::kind)->payload);
    REQUIRE(value);
    value->library = LibraryId{UINT64_MAX};
    tree->payload = *encodeSyntaxTreePayload(*value);
    CHECK_FALSE(validGroups(invalid));
}

TEST_CASE("Tree object and state framing rejects truncation and bounded bodies", "[slcu]") {
    auto records = ownedTrees();
    CHECK_FALSE(encodeSyntaxTreePayload({}));
    for (auto& record : records) {
        if (record.kind == RecordKind::SyntaxTree) {
            CHECK(record.payload.size() == 24);
            for (size_t size = 0; size < record.payload.size(); size++)
                CHECK_FALSE(validateSyntaxTreePayload(std::span(record.payload).first(size)));
            for (size_t offset : {size_t(16), size_t(17)}) {
                auto invalid = record.payload;
                invalid[offset] = byte{0xff};
                CHECK_FALSE(validateSyntaxTreePayload(invalid));
            }
        }
        if (record.kind != RecordKind::TreeParserState &&
            record.kind != RecordKind::TreePreprocessorState &&
            record.kind != RecordKind::TreeOptionsState &&
            record.kind != RecordKind::TreeDiagnosticState)
            continue;
        auto state = decodeTreeState(record.kind, record.payload);
        REQUIRE(state);
        CHECK_FALSE(decodeTreeState(record.kind, record.payload, 0));
        REQUIRE(decodeTreeState(record.kind, record.payload, state->body.size()));
        CHECK_FALSE(encodeTreeState(record.kind, ObjectId{}, state->body));
        CHECK_FALSE(encodeTreeState(RecordKind::SyntaxTree, state->owner, state->body));
        for (size_t size = 0; size < record.payload.size(); size++)
            CHECK_FALSE(decodeTreeState(record.kind, std::span(record.payload).first(size)));
        auto trailing = record.payload;
        trailing.push_back(byte{0});
        CHECK_FALSE(decodeTreeState(record.kind, trailing));
    }
}

TEST_CASE("Restored trees retain shared syntax and metadata after record release", "[slcu]") {
    bool separateTrees = GENERATE(false, true);
    SourceManager manager;
    std::vector<std::shared_ptr<SyntaxTree>> trees;
    std::weak_ptr<BumpAllocator> arena;
    std::string text;
    {
        auto records = [&]() {
            if (!separateTrees)
                return ownedTrees();
            SourceManager source;
            auto first = SyntaxTree::fromText("`define N 2\nmodule a; localparam P = `N; endmodule",
                                              source, "same.sv");
            auto second = SyntaxTree::fromText("module b; a inst(); endmodule", source, "same.sv");
            std::array input{SyntaxTreeCaptureInput{ObjectId{100}, first.get()},
                             SyntaxTreeCaptureInput{ObjectId{UINT64_MAX}, second.get()}};
            auto captured = captureSyntaxTrees(source, input);
            REQUIRE(captured);
            CHECK(captured->syntaxIds.at(&first->root()) !=
                  captured->syntaxIds.at(&second->root()));
            return std::move(captured->records);
        }();
        auto bytes = image(records);
        records.clear();
        auto view = RecordTableView::read(bytes);
        REQUIRE(view);
        auto groups = indexSyntaxTrees(*view);
        REQUIRE(groups);
        std::vector<SyntaxId> roots;
        for (auto& group : *groups)
            roots.push_back(group.value.root);
        auto decoded = decodeSyntaxGraph(*view, roots);
        REQUIRE(decoded);
        auto native = restoreSyntaxGraph(manager, decoded->graph);
        REQUIRE(native);
        auto string = [&](StringId id) -> nonstd::expected<std::string_view, std::string> {
            auto local = decoded->getLocalId(RecordDomain::String, id.value);
            if (!local || !*local)
                return nonstd::make_unexpected("missing string"s);
            return decoded->graph.strings[size_t(*local - 1)];
        };
        auto syntax = [&](SyntaxId id) -> syntax::SyntaxNode* {
            auto local = decoded->getLocalId(RecordDomain::Syntax, id.value);
            return local ? native->syntax[size_t(*local)] : nullptr;
        };
        auto token = [&](TokenId id) -> std::optional<parsing::Token> {
            auto local = decoded->getLocalId(RecordDomain::Token, id.value);
            if (!local || !*local)
                return std::nullopt;
            return native->tokens[size_t(*local)];
        };
        auto source = [&](SourceId id) -> std::optional<SourceBuffer> {
            auto local = decoded->getLocalId(RecordDomain::Source, id.value);
            if (!local || !*local ||
                !std::holds_alternative<FileSourceRecord>(
                    decoded->graph.sources.sources[size_t(*local - 1)]))
                return std::nullopt;
            auto buffer = native->sources.buffers[size_t(*local)];
            return SourceBuffer{manager.getSourceText(buffer), manager.getLibraryFor(buffer),
                                buffer};
        };
        auto library = [](LibraryId) -> const SourceLibrary* { return nullptr; };
        auto location = [&](LocationId id) -> nonstd::expected<SourceLocation, std::string> {
            if (!id.value)
                return SourceLocation{};
            auto local = decoded->getLocalId(RecordDomain::Location, id.value);
            if (!local)
                return nonstd::make_unexpected(local.error());
            return native->sources.getLocation(decoded->graph.locations[size_t(*local - 1)]);
        };
        auto symbol = [](const Reference&) -> nonstd::expected<const ast::Symbol*, std::string> {
            return nonstd::make_unexpected("unexpected symbol"s);
        };
        auto type = [](const Reference&) -> nonstd::expected<const ast::Type*, std::string> {
            return nonstd::make_unexpected("unexpected type"s);
        };
        auto constant = [](ValueId) -> nonstd::expected<ConstantValue, std::string> {
            return nonstd::make_unexpected("unexpected value"s);
        };
        SyntaxTreeRestoreContext context{manager,
                                         std::shared_ptr<BumpAllocator>(std::move(native->alloc)),
                                         syntax,
                                         token,
                                         source,
                                         library,
                                         {location, symbol, type, constant, {}}};
        arena = context.alloc;
        for (auto& group : *groups) {
            auto state = decodeSyntaxTreeState(*view, group, string);
            REQUIRE(state);
            auto intern = [&](std::string_view text) -> nonstd::expected<StringId, std::string> {
                for (auto& record : view->getRecords()) {
                    if (record.domain != RecordDomain::String)
                        continue;
                    auto candidate = string(StringId{record.id});
                    if (candidate && *candidate == text)
                        return StringId{record.id};
                }
                return nonstd::make_unexpected("missing shared string"s);
            };
            auto encoded = encodeSyntaxTreeState(group.id, state->view(), intern);
            REQUIRE(encoded);
            size_t i = 0;
            for (auto recordIndex :
                 {*view->find(RecordDomain::Object, group.id.value), group.parser,
                  group.preprocessor, group.options, group.diagnostics}) {
                auto& record = (*encoded)[i++];
                CHECK(uint32_t(record.kind) == view->getRecords()[recordIndex].kind);
                CHECK(record.id == view->getRecords()[recordIndex].id);
                CHECK(std::ranges::equal(record.payload, view->getPayload(recordIndex)));
            }
            CHECK_FALSE(encodeSyntaxTreeState({}, state->view(), intern));
            auto tree = restoreSyntaxTreeState(state->view(), context);
            REQUIRE(tree);
            trees.push_back(*tree);
            auto invalid = state->view();
            invalid.tree.library = LibraryId{UINT64_MAX};
            CHECK_FALSE(restoreSyntaxTreeState(invalid, context));
            SyntaxGraphLimits limits;
            limits.maxEdges = 0;
            CHECK_FALSE(restoreSyntaxTreeState(state->view(), context, limits));
            limits = {};
            limits.maxBytes = 0;
            CHECK_FALSE(decodeSyntaxTreeState(*view, group, string, limits));
            CHECK_FALSE(encodeSyntaxTreeState(group.id, state->view(), intern, limits));
        }
        auto invalid = groups->front();
        invalid.parser = groups->back().parser;
        CHECK_FALSE(decodeSyntaxTreeState(*view, invalid, string));
        invalid.parser = SIZE_MAX;
        CHECK_FALSE(decodeSyntaxTreeState(*view, invalid, string));
        REQUIRE(trees.size() == 2);
        CHECK((&trees[0]->root() == &trees[1]->root()) == !separateTrees);
        auto& first = trees[0]->getPreprocessorMetadata();
        auto& second = trees[1]->getPreprocessorMetadata();
        REQUIRE_FALSE(first.definedMacros.empty());
        CHECK((first.definedMacros == second.definedMacros) == !separateTrees);
        CHECK((first.sourceBufferIds == second.sourceBufferIds) == !separateTrees);
        if (separateTrees) {
            CHECK(trees[0]->root().toString().find("module a") != std::string::npos);
            CHECK(trees[1]->root().toString().find("module b") != std::string::npos);
            CHECK(trees[0]->getMacroRefs().size() == 1);
            CHECK(trees[1]->getMacroRefs().empty());
        }
        text = trees[1]->root().toString();
    }
    CHECK_FALSE(arena.expired());
    trees.erase(trees.begin());
    CHECK_FALSE(arena.expired());
    CHECK(trees.front()->root().toString() == text);
    CHECK_FALSE(trees.front()->getPreprocessorMetadata().definedMacros.empty());
    trees.clear();
    CHECK(arena.expired());
}
