// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
// Test-only subprocess driver for the internal graph codecs, not the public SLCU CLI.
#include "../../../source/serialization/BuiltinDeclaredTypes.h"
#include "../../../source/serialization/ConstructionCounters.h"
#include "../../../source/serialization/SemanticGraphCapture.h"
#include "../../../source/serialization/SemanticGraphRestore.h"
#include <fstream>

#include "slang/ast/ASTSerializer.h"
#include "slang/ast/symbols/InstanceSymbols.h"
#include "slang/diagnostics/DiagnosticEngine.h"
#include "slang/diagnostics/TextDiagnosticClient.h"
#include "slang/text/Json.h"
#include "slang/util/OS.h"

using namespace slang;
using namespace slang::ast;
using namespace slang::serialization::detail;

namespace {
constexpr std::array eventNames = {"source read",
                                   "lexer",
                                   "preprocessor",
                                   "parser",
                                   "parser metadata",
                                   "addSyntaxTree",
                                   "addMembers",
                                   "compilation unit",
                                   "definition",
                                   "variable",
                                   "parameter",
                                   "enum declaration",
                                   "enum value",
                                   "literal from syntax",
                                   "value from symbol",
                                   "binary from syntax",
                                   "binary from components",
                                   "unary from syntax",
                                   "conversion from syntax",
                                   "implicit conversion",
                                   "conditional from syntax",
                                   "pattern bind",
                                   "pattern variables",
                                   "tagged union from syntax",
                                   "concatenation from syntax",
                                   "empty concatenation from syntax",
                                   "replication from syntax",
                                   "element select from syntax",
                                   "element select from constant",
                                   "range select from syntax",
                                   "range select from constant",
                                   "member access from syntax",
                                   "member access from selector",
                                   "restored symbol",
                                   "restored expression",
                                   "registered unit"};
static_assert(eventNames.size() == size_t(ConstructionEvent::Count));

bool checkConstruction(bool imported) {
    auto counts = takeConstructionCounts();
    for (size_t i = 0; i < counts.size(); i++) {
        // Ordinary parsing and the alternate metadata path have independent
        // positive controls in loadSource, before semantic construction.
        if (!imported && i <= size_t(ConstructionEvent::ParserMetadata))
            continue;
        bool restoreEvent = i >= size_t(ConstructionEvent::RestoredSymbol);
        bool expectPositive = imported == restoreEvent;
        // LiteralGraphTests and NamedValueGraphTests supply positive controls for
        // expression paths that this fixture need not materialize at its checkpoint.
        if (expectPositive && (i == size_t(ConstructionEvent::LiteralFromSyntax) ||
                               i == size_t(ConstructionEvent::ValueFromSymbol) ||
                               i == size_t(ConstructionEvent::BinaryFromSyntax) ||
                               i == size_t(ConstructionEvent::BinaryFromComponents) ||
                               i == size_t(ConstructionEvent::UnaryFromSyntax) ||
                               i == size_t(ConstructionEvent::ConversionFromSyntax) ||
                               i == size_t(ConstructionEvent::ImplicitConversion) ||
                               i == size_t(ConstructionEvent::ConditionalFromSyntax) ||
                               i == size_t(ConstructionEvent::PatternBind) ||
                               i == size_t(ConstructionEvent::PatternVars) ||
                               i == size_t(ConstructionEvent::TaggedUnionFromSyntax) ||
                               i == size_t(ConstructionEvent::ConcatenationFromSyntax) ||
                               i == size_t(ConstructionEvent::EmptyConcatenationFromSyntax) ||
                               i == size_t(ConstructionEvent::ReplicationFromSyntax) ||
                               i == size_t(ConstructionEvent::ElementSelectFromSyntax) ||
                               i == size_t(ConstructionEvent::ElementSelectFromConstant) ||
                               i == size_t(ConstructionEvent::RangeSelectFromSyntax) ||
                               i == size_t(ConstructionEvent::RangeSelectFromConstant) ||
                               i == size_t(ConstructionEvent::MemberAccessFromSyntax) ||
                               i == size_t(ConstructionEvent::MemberAccessFromSelector) ||
                               i == size_t(ConstructionEvent::RestoredExpression)))
            continue;
        if (expectPositive ? counts[i] == 0 : counts[i] != 0) {
            OS::printE("unexpected "s + eventNames[i] + " count during " +
                       (imported ? "import" : "ordinary construction") + ": " +
                       std::to_string(counts[i]) + "\n");
            return false;
        }
    }
    return true;
}

nonstd::expected<void, std::string> loadSource(Compilation& compilation, SourceManager& manager,
                                               std::string_view path) {
    auto tree = syntax::SyntaxTree::fromFile(path, manager);
    if (!tree)
        return nonstd::make_unexpected(tree.error().first.message());
    // Independently exercise the alternate metadata path, then verify its hook.
    // This result is discarded and does not change the tree or compilation.
    auto before = takeConstructionCounts();
    parsing::ParserMetadata::fromSyntax((*tree)->root());
    auto probe = takeConstructionCounts();
    if (probe[size_t(ConstructionEvent::ParserMetadata)] != 1)
        return nonstd::make_unexpected("metadata instrumentation is inactive"s);
    // Check file parsing before sampling the separate semantic construction phase.
    for (auto event : {ConstructionEvent::SourceRead, ConstructionEvent::Lexer,
                       ConstructionEvent::Preprocessor, ConstructionEvent::Parser}) {
        if (!before[size_t(event)])
            return nonstd::make_unexpected("source parsing instrumentation is inactive"s);
    }
    compilation.addSyntaxTree(*tree);
    return {};
}

nonstd::expected<void, std::string> emit(Compilation& compilation, SourceManager& manager,
                                         const std::filesystem::path& output) {
    auto symbols = BuiltinSymbols::create(compilation);
    if (!symbols)
        return nonstd::make_unexpected(symbols.error());
    auto types = BuiltinDeclaredTypes::create(*symbols);
    if (!types)
        return nonstd::make_unexpected(types.error());
    std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
    codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
    ObjectTable objects(1'000'000, codes);
    if (auto bound = symbols->bind(objects); !bound)
        return nonstd::make_unexpected(bound.error());
    if (auto bound = types->bind(objects); !bound)
        return nonstd::make_unexpected(bound.error());
    auto captured = captureRegisteredGraph(compilation, manager, objects, codes);
    if (!captured)
        return nonstd::make_unexpected(captured.error());
    if (compilation.isFinalized() || compilation.isElaborated() ||
        !compilation.getRootNoFinalize().topInstances.empty())
        return nonstd::make_unexpected("capture unexpectedly finalized the compilation"s);
    std::vector<RecordInput> records;
    for (auto& record : captured->records)
        records.push_back({record.kind, record.id, record.payload});
    auto bytes = writeRecordTables(records, {});
    if (!bytes)
        return nonstd::make_unexpected(bytes.error());
    // OS::writeFile is a text writer; this image must retain every byte on Windows too.
    std::ofstream file(output, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes->data()), std::streamsize(bytes->size()));
    file.close();
    if (!file)
        return nonstd::make_unexpected("cannot write test artifact"s);
    return {};
}

nonstd::expected<void, std::string> importGraph(Compilation& compilation, SourceManager& manager,
                                                const std::filesystem::path& input) {
    SmallVector<char> buffer;
    if (auto ec = OS::readFile(input, buffer); ec)
        return nonstd::make_unexpected(ec.message());
    auto view = RecordTableView::read(std::as_bytes(std::span(buffer.data(), buffer.size() - 1)));
    if (!view)
        return nonstd::make_unexpected(view.error());
    auto symbols = BuiltinSymbols::create(compilation);
    if (!symbols)
        return nonstd::make_unexpected(symbols.error());
    auto types = BuiltinDeclaredTypes::create(*symbols);
    if (!types)
        return nonstd::make_unexpected(types.error());
    std::vector<BuiltinReference> codes(symbols->getCodes().begin(), symbols->getCodes().end());
    codes.insert(codes.end(), types->getCodes().begin(), types->getCodes().end());
    auto symbol = [&](const Reference& ref) { return symbols->resolve(ref); };
    auto type = [&](const Reference& ref) { return types->resolve(ref); };
    return restoreRegisteredGraph(compilation, manager, *view, {symbol, type, codes});
}

void report(Compilation& compilation, SourceManager& manager, const std::filesystem::path& output,
            bool warningsAsErrors) {
    // Both ordinary and imported paths run the same post-checkpoint operations.
    auto& root = compilation.getRoot();
    auto& diagnostics = compilation.getAllDiagnostics();
    DiagnosticEngine engine(manager);
    auto client = std::make_shared<TextDiagnosticClient>();
    engine.addClient(client);
    engine.setWarningsAsErrors(warningsAsErrors);
    engine.issue(engine.setMappingsFromPragmas());
    engine.issue(diagnostics);
    JsonWriter writer;
    writer.startObject();
    writer.writeProperty("topNames");
    writer.startArray();
    for (auto instance : root.topInstances)
        writer.writeValue(instance->name);
    writer.endArray();
    writer.writeProperty("diagnosticCount");
    writer.writeValue(uint64_t(diagnostics.size()));
    writer.writeProperty("diagnostics");
    writer.writeValue(client->getString());
    writer.writeProperty("reportedErrors");
    writer.writeValue(int64_t(engine.getNumErrors()));
    writer.writeProperty("ast");
    ASTSerializer serializer(compilation, writer);
    serializer.setIncludeAddresses(false);
    serializer.setIncludeSourceInfo(true);
    serializer.setDetailedTypeInfo(true);
    serializer.setTryConstantFold(false);
    serializer.serialize(root);
    writer.endObject();
    OS::writeFile(output, writer.view());
}
} // namespace

int main(int argc, char** argv) {
    if ((argc != 4 && argc != 5) || (argc == 5 && std::string_view(argv[4]) != "error")) {
        OS::printE("expected mode, output path and input path\n");
        return 2;
    }
    SourceManager manager;
    manager.setDisableProximatePaths(true);
    Compilation compilation;
    // Builtin initialization is outside the saved-unit import phase.
    takeConstructionCounts();
    std::string_view mode(argv[1]);
    nonstd::expected<void, std::string> result;
    if (mode == "import") {
        // Temporary image, decoded tables and builtin selectors die on return.
        result = importGraph(compilation, manager, argv[3]);
    }
    else if (mode == "emit" || mode == "baseline") {
        result = loadSource(compilation, manager, argv[3]);
    }
    else {
        OS::printE("unknown test mode\n");
        return 2;
    }
    if (result && !checkConstruction(mode == "import"))
        return 1;
    if (result && mode == "emit")
        result = emit(compilation, manager, argv[2]);
    if (!result) {
        OS::printE(result.error());
        OS::printE("\n");
        return 1;
    }
    if (mode != "emit")
        report(compilation, manager, argv[2], argc == 5);
    // Later elaboration may construct deferred bodies from retained syntax;
    // keep those observations separate from checkpoint restoration.
    auto later = takeConstructionCounts();
    OS::print("post-checkpoint construction:");
    for (size_t i = 0; i < later.size(); i++)
        OS::print(" "s + eventNames[i] + "=" + std::to_string(later[i]));
    OS::print("\n");
    for (size_t i = 0; i < later.size(); i++) {
        // Export must not construct any objects. This fixture has no new raw
        // inputs or CLI expressions, so later elaboration must not reparse either.
        if ((mode == "emit" || i <= size_t(ConstructionEvent::AddSyntaxTree) ||
             i == size_t(ConstructionEvent::EnumDeclaration) ||
             i == size_t(ConstructionEvent::EnumValue)) &&
            later[i]) {
            OS::printE("unexpected post-checkpoint "s + eventNames[i] + " call\n");
            return 1;
        }
    }
    return 0;
}
