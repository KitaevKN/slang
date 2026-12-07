// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT

#include "../../source/serialization/SourceSnapshot.h"
#include "Test.h"
#include <atomic>
#include <fstream>
#include <thread>

#include "slang/text/Glob.h"
#include "slang/text/SourceManager.h"
#include "slang/util/String.h"

std::string getTestInclude() {
    return findTestDir() + "/include.svh";
}

TEST_CASE("Read source") {
    SourceManager manager;
    std::string testPath = getTestInclude();

    CHECK(!manager.readSource("X:\\nonsense.txt"));

    auto file = manager.readSource(testPath);
    REQUIRE(file);
    CHECK(file->data.length() > 0);
}

TEST_CASE("Read header (absolute)") {
    SourceManager manager;
    std::string testPath = getTestInclude();

    // check load failure
    auto result = manager.readHeader("X:\\nonsense.txt", SourceLocation(), nullptr, false, {});
    CHECK(!result);
    CHECK(result.error() == std::errc::no_such_file_or_directory);

    // successful load
    auto buffer1 = manager.readHeader(testPath, SourceLocation(), nullptr, false, {});
    REQUIRE(buffer1);
    CHECK(!buffer1->data.empty());

    // next load should be cached
    auto buffer2 = manager.readHeader(testPath, SourceLocation(), nullptr, false, {});
    REQUIRE(buffer2);
    CHECK(!buffer2->data.empty());
    CHECK(buffer1->data.data() == buffer2->data.data());
}

TEST_CASE("Read header (relative)") {
    SourceManager manager;

    // relative to nothing should never return anything
    auto result = manager.readHeader("relative", SourceLocation(), nullptr, false, {});
    CHECK(!result);
    CHECK(result.error() == std::errc::no_such_file_or_directory);

    // get a file ID to load relative to
    auto buffer1 = manager.readHeader(getTestInclude(), SourceLocation(), nullptr, false, {});
    REQUIRE(buffer1);

    // reading the same header by name should return the same data pointer
    auto buffer2 = manager.readHeader("include.svh", SourceLocation(buffer1->id, 0), nullptr, false,
                                      {});
    CHECK(buffer2->data.data() == buffer1->data.data());

    // should be able to load relative
    buffer2 = manager.readHeader("nested/file.svh", SourceLocation(buffer1->id, 0), nullptr, false,
                                 {});
    REQUIRE(buffer2);
    CHECK(!buffer2->data.empty());

    // load another level of relative
    CHECK(
        manager.readHeader("nested_local.svh", SourceLocation(buffer2->id, 0), nullptr, false, {}));
}

TEST_CASE("Read header (include dirs)") {
    SourceManager manager;
    CHECK(!manager.addSystemDirectories(findTestDir()));

    auto buffer = manager.readHeader("include.svh", SourceLocation(), nullptr, true, {});
    REQUIRE(buffer);

    CHECK(!manager.addUserDirectories(findTestDir() + "/nested"));
    buffer = manager.readHeader("../infinite_chain.svh", SourceLocation(buffer->id, 0), nullptr,
                                false, {});
    CHECK(buffer);
}

TEST_CASE("Read header (dev/null)") {
    if (fs::exists("/dev/null")) {
        SourceManager manager;
        auto buffer = manager.readHeader("/dev/null", SourceLocation(), nullptr, true, {});
        CHECK(buffer);
    }
}

static void globAndCheck(const fs::path& basePath, std::string_view pattern, GlobMode mode,
                         GlobRank expectedRank, std::error_code expectedEc,
                         std::initializer_list<const char*> expected) {
    SmallVector<fs::path> results;
    std::error_code ec;
    auto rank = svGlob(basePath, pattern, mode, results, /* expandEnvVars */ true, ec);

    CHECK(rank == expectedRank);
    CHECK(results.size() == expected.size());

    if (ec != expectedEc && ec.default_error_condition() != expectedEc)
        FAIL_CHECK(ec.message() << " != " << expectedEc.message());

    for (auto str : expected) {
        auto it = std::ranges::find_if(results, [str, mode](auto& item) {
            return item.has_filename() ? item.filename() == str
                                       : item.parent_path().filename() == str;
        });
        if (it == results.end()) {
            FAIL_CHECK(str << " is not found in results for " << pattern);
        }
    }

    for (auto& path : results) {
        if (mode == GlobMode::Files)
            CHECK(fs::is_regular_file(path));
        else
            CHECK(fs::is_directory(path));
    }
}

TEST_CASE("File globbing") {
    auto testDir = findTestDir();
    globAndCheck(testDir, "*st?.sv", GlobMode::Files, GlobRank::WildcardName, {},
                 {"test2.sv", "test3.sv", "test4.sv", "test5.sv", "test6.sv", "test7.sv"});
    globAndCheck(testDir, "system", GlobMode::Files, GlobRank::ExactPath,
                 make_error_code(std::errc::is_a_directory), {});
    globAndCheck(testDir, "system/", GlobMode::Files, GlobRank::Directory, {},
                 {"system.svh", "system.map"});
    globAndCheck(testDir, ".../f*.svh", GlobMode::Files, GlobRank::WildcardName, {},
                 {"file.svh", "file_defn.svh", "file_uses_defn.svh"});
    globAndCheck(testDir, "*ste*/", GlobMode::Files, GlobRank::Directory, {},
                 {"file.svh", "macro.svh", "nested_local.svh", "system.svh", "system.map",
                  "incdir_shadow.svh"});
    globAndCheck(testDir, testDir + "/library/pkg.sv", GlobMode::Files, GlobRank::ExactPath, {},
                 {"pkg.sv"});
    globAndCheck(testDir, testDir + "/li?ra?y/pkg.sv", GlobMode::Files, GlobRank::SimpleName, {},
                 {"pkg.sv"});
    globAndCheck(testDir, testDir + ".../pkg.sv", GlobMode::Files, GlobRank::SimpleName, {},
                 {"pkg.sv"});
    globAndCheck(testDir, "*??blah", GlobMode::Files, GlobRank::WildcardName, {}, {});
    globAndCheck(testDir, "blah", GlobMode::Files, GlobRank::ExactPath,
                 make_error_code(std::errc::no_such_file_or_directory), {});

    putenv((char*)"BAR#=cmd");
    globAndCheck(testDir, "*${BAR#}.f", GlobMode::Files, GlobRank::WildcardName, {}, {"cmd.f"});
}

TEST_CASE("Directory globbing") {
    auto testDir = findTestDir();
    globAndCheck(testDir, "*st?.sv", GlobMode::Directories, GlobRank::WildcardName, {}, {});
    globAndCheck(testDir, "system", GlobMode::Directories, GlobRank::ExactPath, {}, {"system"});
    globAndCheck(testDir, "system/", GlobMode::Directories, GlobRank::ExactPath, {}, {"system"});
    globAndCheck(testDir, ".../", GlobMode::Directories, GlobRank::Directory, {},
                 {"library", "nested", "system", "data", "libtest", "dirprefix", "dir_a",
                  "waivers"});
    globAndCheck(testDir, testDir + "/library/pkg.sv", GlobMode::Directories, GlobRank::ExactPath,
                 make_error_code(std::errc::not_a_directory), {});
}

TEST_CASE("File glob infinite recursion") {
    std::error_code ec;
    auto p = fs::temp_directory_path(ec);
    fs::current_path(p, ec);
    fs::create_directories("sandbox/a/b/c", ec);
    fs::create_directories("sandbox/a/b/d/e", ec);
    std::ofstream("sandbox/a/b/file1.txt");
    fs::create_directory_symlink(fs::absolute("sandbox/a", ec), "sandbox/a/b/c/syma", ec);

    globAndCheck({}, "sandbox/...", GlobMode::Files, GlobRank::Directory, {}, {"file1.txt"});

    fs::remove_all("sandbox", ec);
}

TEST_CASE("In-memory glob matching") {
    CHECK(svGlobMatches("foo/bar/baz.txt", "foo/bar/*.txt"));
    CHECK(svGlobMatches("foo/bar/baz.txt", "foo/bar/"));
    CHECK(!svGlobMatches("foo/bar/baz.txt", "foo/bar/*.dat"));
    CHECK(!svGlobMatches("foo/bar/baz.txt", "foo/...bat.txt"));
    CHECK(svGlobMatches("foo/bar/baz.txt", "...baz.txt"));
    CHECK(svGlobMatches("../../foo/bar/baz.txt", "...bar/..."));
    CHECK(svGlobMatches("../../foo/bar/baz.txt", ".../bar/..."));

    // Consecutive stars can match an empty tail.
    CHECK(svGlobMatches("foo/bar/baz", "foo/bar/baz**"));
    CHECK(svGlobMatches("foo/bar/baz.txt", "foo/bar/*.txt**"));
    CHECK(svGlobMatches("foo/bar/baz", "foo/bar/b*z*"));
    CHECK(!svGlobMatches("foo/bar/baz", "foo/bar/baz*?"));
}

TEST_CASE("Display column with UTF-8") {
    SourceManager manager;

    // Test with UTF-8 characters: "H©llo" (© is 2 bytes, 1 column width)
    std::string utf8Text = "H\xC2\xA9llo";
    auto buffer = manager.assignText("test.sv", utf8Text);
    REQUIRE(buffer);

    // Test locations in the UTF-8 text
    SourceLocation loc1(buffer.id, 0); // 'H' at byte 0
    CHECK(manager.getDisplayColumnNumber(loc1) == 1);

    SourceLocation loc2(buffer.id, 1); // '©' at byte 1 (starts 2-byte sequence)
    CHECK(manager.getDisplayColumnNumber(loc2) == 2);

    SourceLocation loc3(buffer.id, 3); // First 'l' at byte 3 (after 2-byte ©)
    // Since © takes 2 bytes but 1 display column, this should be at display column 3, not 4
    CHECK(manager.getDisplayColumnNumber(loc3) == 3);
}

TEST_CASE("Display column with tabs") {
    SourceManager manager;

    // Test with tab character: "a\tb"
    std::string tabText = "a\tb";
    auto buffer = manager.assignText("test.sv", tabText);
    REQUIRE(buffer);

    // Test specific locations
    SourceLocation loc1(buffer.id, 0); // 'a' at byte 0
    CHECK(manager.getDisplayColumnNumber(loc1) == 1);

    SourceLocation loc2(buffer.id, 1); // '\t' at byte 1
    CHECK(manager.getDisplayColumnNumber(loc2) == 2);

    SourceLocation loc3(buffer.id, 2); // 'b' at byte 2 (after tab)
    // Tab at position 2 expands to next 8-boundary, which is column 9
    CHECK(manager.getDisplayColumnNumber(loc3) == 9);
}

#if defined(SLANG_USE_THREADS)
TEST_CASE("Line number queried from several threads") {
    // Each line is two bytes, so the last line starts at a known offset.
    const size_t lineCount = 1000;
    std::string text;
    for (size_t i = 0; i < lineCount; i++)
        text += "a\n";
    const size_t lastLineOffset = (lineCount - 1) * 2;

    // The first query for a buffer computes its line offsets. The threads spin
    // until all of them are released so that their first queries overlap, and
    // since that is still a matter of timing, many fresh managers are tried.
    const size_t threadCount = 8;
    for (int round = 0; round < 200; round++) {
        SourceManager manager;
        auto buffer = manager.assignText("test.sv", text);
        REQUIRE(buffer);

        std::atomic<bool> start = false;
        std::vector<size_t> lines(threadCount);
        {
            std::vector<std::jthread> threads;
            for (size_t i = 0; i < threadCount; i++) {
                threads.emplace_back([&, i] {
                    while (!start.load()) {
                    }
                    lines[i] = manager.getLineNumber(SourceLocation(buffer.id, lastLineOffset));
                });
            }
            start = true;
        }

        for (size_t line : lines)
            REQUIRE(line == lineCount);
    }
}
#endif

TEST_CASE("Source snapshots distinguish original bytes from runtime sentinels", "[slcu]") {
    for (const auto& text : {std::string(), std::string("abc"), std::string("a\r\nb\n"),
                             std::string("a\0", 2), std::string("\0\0", 2)}) {
        SourceManager manager;
        auto memory = manager.assignText("memory.sv", text);
        CHECK(manager.getSourceOriginalText(memory.id) == text);
        // Preserve assignText's established storage convention: it reuses a
        // supplied final NUL instead of appending another one.
        CHECK(manager.getSourceText(memory.id).size() ==
              text.size() + (text.empty() || text.back() != '\0' ? 1 : 0));
        TempFile file("", ".sv");
        {
            std::ofstream out(file.path, std::ios::binary | std::ios::trunc);
            out.write(text.data(), std::streamsize(text.size()));
            REQUIRE(out.good());
        }
        auto disk = manager.readSource(file.path);
        REQUIRE(disk);
        CHECK(manager.getSourceOriginalText(disk->id) == text);
        CHECK(manager.getSourceText(disk->id).size() == text.size() + 1);
        SmallVector<char> storage;
        storage.insert(storage.end(), text.begin(), text.end());
        storage.push_back('\0');
        auto assigned = manager.assignBuffer("buffer.sv", std::move(storage));
        CHECK(manager.getSourceOriginalText(assigned.id) == text);
        CHECK(manager.getSourceText(assigned.id).size() == text.size() + 1);
    }
    SourceManager manager;
    CHECK(manager.getSourceOriginalText(BufferID()).empty());
    auto buffer = manager.assignText("abc");
    SourceLocation location(buffer.id, 0);
    auto expansion = manager.createExpansionLoc(location, SourceRange(location, location + 1),
                                                false);
    CHECK(manager.getSourceOriginalText(expansion.buffer()).empty());
}

#if __cpp_exceptions
TEST_CASE("Assigned runtime source buffers require a sentinel", "[slcu]") {
    SourceManager manager;
    SmallVector<char> empty;
    CHECK_THROWS_AS(manager.assignBuffer("empty.sv", std::move(empty)), std::invalid_argument);
    SmallVector<char> unterminated;
    unterminated.push_back('a');
    CHECK_THROWS_AS(manager.assignBuffer("unterminated.sv", std::move(unterminated)),
                    std::invalid_argument);
}
#endif

TEST_CASE("Restored file occurrences own their bytes and directives", "[slcu]") {
    using namespace slang::serialization::detail;
    FileSnapshot first;
    FileSnapshot second;
    std::string reportedName;
    {
        SourceManager original;
        original.setDisableProximatePaths(true);
        auto source = original.assignText("absent/shared.sv", "first\r\nsecond\nthird");
        original.addLineDirective(SourceLocation(source.id, 0), 42, "virtual.sv", 1);
        original.addDiagnosticDirective(SourceLocation(source.id, 7), "width-expand",
                                        DiagnosticSeverity::Warning);
        original.addDiagnosticWaiver(SourceLocation(source.id, 8), SourceLocation(source.id, 12),
                                     "unused-variable");
        reportedName = original.getFileName(SourceLocation(source.id, 7));
        first = *SourceSnapshotAccess::captureFile(original, source.id);
        CHECK_FALSE(SourceSnapshotAccess::captureFile(original, {}));
        auto macro = original.createExpansionLoc(
            SourceLocation(source.id, 0),
            {SourceLocation(source.id, 7), SourceLocation(source.id, 13)}, false);
        CHECK_FALSE(SourceSnapshotAccess::captureFile(original, macro.buffer()));
    }
    {
        SourceManager original;
        original.setDisableProximatePaths(true);
        auto source = original.assignText("absent/shared.sv", "different contents");
        second = *SourceSnapshotAccess::captureFile(original, source.id);
    }

    SourceManager restored;
    restored.setDisableProximatePaths(true);
    auto cached = restored.assignText("absent/shared.sv", "raw source");
    auto a = SourceSnapshotAccess::restoreFile(restored, first);
    REQUIRE(a);
    auto b = SourceSnapshotAccess::restoreFile(restored, second, SourceLocation(a->id, 7));
    REQUIRE(b);
    CHECK(a->id != b->id);
    CHECK(a->id != cached.id);
    CHECK(restored.getSourceOriginalText(a->id) == "first\r\nsecond\nthird");
    CHECK(restored.getSourceOriginalText(b->id) == "different contents");
    CHECK(restored.getSourceOriginalText(cached.id) == "raw source");
    CHECK(restored.getIncludedFrom(b->id) == SourceLocation(a->id, 7));
    CHECK(restored.getRawFileName(a->id) == "absent/shared.sv");
    CHECK(restored.getFullPath(a->id) == first.fullPath);
    CHECK(restored.getLineNumber(SourceLocation(a->id, 7)) == 42);
    CHECK(restored.getFileName(SourceLocation(a->id, 7)) == reportedName);
    auto captured = SourceSnapshotAccess::captureFile(restored, a->id);
    REQUIRE(captured);
    CHECK(captured->sortKey == first.sortKey);
    CHECK(captured->directory == first.directory);
    CHECK(captured->lineDirectives[0].writtenName == "virtual.sv");
    first = {};
    second = {};
    // These views must remain valid after the source manager and snapshot die.
    auto directives = restored.getDiagnosticDirectives(a->id);
    REQUIRE(directives.size() == 3);
    CHECK(directives[0].name == "width-expand");
    CHECK(directives[0].offset == 7);
    CHECK(directives[0].severity == DiagnosticSeverity::Warning);
    CHECK(directives[1].name == "unused-variable");
    CHECK(directives[1].kind == SourceManager::DiagnosticDirectiveInfo::WaiverBegin);
    CHECK(directives[2].kind == SourceManager::DiagnosticDirectiveInfo::WaiverEnd);
    CHECK(restored.getMemoryUsage() >= a->data.size() + b->data.size() + cached.data.size());
}

TEST_CASE("File restoration preserves runtime sentinel policy", "[slcu]") {
    using namespace slang::serialization::detail;
    for (auto text :
         {std::string(), std::string("abc"), std::string("a\0", 2), std::string("\0\0", 2)}) {
        for (bool separateSentinel : {false, true}) {
            SourceManager original;
            SourceBuffer buffer;
            if (separateSentinel) {
                SmallVector<char> storage;
                storage.insert(storage.end(), text.begin(), text.end());
                storage.push_back('\0');
                buffer = original.assignBuffer("snapshot.sv", std::move(storage));
            }
            else {
                buffer = original.assignText("snapshot.sv", text);
            }
            auto snapshot = SourceSnapshotAccess::captureFile(original, buffer.id);
            REQUIRE(snapshot);
            SourceManager restored;
            auto result = SourceSnapshotAccess::restoreFile(restored, *snapshot);
            REQUIRE(result);
            CHECK(result->data == buffer.data);
            CHECK(restored.getSourceOriginalText(result->id) == text);
        }
    }
}

TEST_CASE("Invalid file snapshots do not publish buffers", "[slcu]") {
    using namespace slang::serialization::detail;
    SourceManager original;
    auto source = original.assignText("input.sv", "abc\nxyz");
    auto valid = *SourceSnapshotAccess::captureFile(original, source.id);
    SourceManager target;
    auto reject = [&](FileSnapshot snapshot) {
        CHECK_FALSE(SourceSnapshotAccess::restoreFile(target, snapshot));
        CHECK(target.getAllBuffers().empty());
    };
    auto bad = valid;
    bad.appendSentinel = false;
    reject(bad);
    bad = valid;
    bad.kind = SourceManager::BufferKind::Macro;
    reject(bad);
    bad = valid;
    bad.lineDirectives.push_back({"x", "x", 3, 42, 0});
    reject(bad);
    bad.lineDirectives[0].lineInFile = 0;
    reject(bad);
    bad.lineDirectives[0].lineInFile = 1;
    bad.lineDirectives[0].level = 3;
    reject(bad);
    bad = valid;
    bad.diagnosticDirectives.push_back(
        {"x", 100, DiagnosticSeverity::Warning, SourceManager::DiagnosticDirectiveInfo::Mapping});
    reject(bad);
    bad.diagnosticDirectives[0].offset = 0;
    bad.diagnosticDirectives[0].severity = DiagnosticSeverity(255);
    reject(bad);
    CHECK_FALSE(
        SourceSnapshotAccess::restoreFile(target, valid, SourceLocation(BufferID(999, ""), 0)));
    CHECK(target.getAllBuffers().empty());
}

TEST_CASE("Macro provenance restores into a different source manager", "[slcu]") {
    using namespace slang::serialization::detail;
    auto original = std::make_unique<SourceManager>();
    auto tree = syntax::SyntaxTree::fromText(R"(
`define INNER(x) ((x) + 1)
`define OUTER(x) `INNER(x)
module m;
    int a = `OUTER(2);
    string filename = `__FILE__;
    int line = `__LINE__;
endmodule
)",
                                             *original, "source_with_a_long_name.sv");
    REQUIRE(tree->diagnostics().empty());

    SourceManager restored;
    restored.assignText("unrelated.sv", "unrelated");
    flat_hash_map<BufferID, BufferID> mapping;
    auto remap = [&](SourceLocation location) {
        if (!location.valid())
            return location;
        return SourceLocation(mapping.at(location.buffer()), location.offset());
    };
    size_t expansionCount = 0;
    size_t argumentCount = 0;
    std::vector<std::pair<SourceLocation, std::string>> names;
    for (auto buffer : original->getAllBuffers()) {
        if (auto file = SourceSnapshotAccess::captureFile(*original, buffer)) {
            auto result = SourceSnapshotAccess::restoreFile(
                restored, *file, remap(original->getIncludedFrom(buffer)));
            REQUIRE(result);
            mapping.emplace(buffer, result->id);
            CHECK_FALSE(SourceSnapshotAccess::captureExpansion(*original, buffer));
        }
        else {
            auto expansion = SourceSnapshotAccess::captureExpansion(*original, buffer);
            REQUIRE(expansion);
            expansion->originalLoc = remap(expansion->originalLoc);
            expansion->expansionRange = {remap(expansion->expansionRange.start()),
                                         remap(expansion->expansionRange.end())};
            auto result = SourceSnapshotAccess::restoreExpansion(restored, *expansion);
            REQUIRE(result);
            mapping.emplace(buffer, result->buffer());
            expansionCount++;
            argumentCount += expansion->isMacroArg;
            auto captured = SourceSnapshotAccess::captureExpansion(restored, result->buffer());
            REQUIRE(captured);
            CHECK(captured->originalLoc == expansion->originalLoc);
            CHECK(captured->expansionRange == expansion->expansionRange);
            CHECK(captured->isMacroArg == expansion->isMacroArg);
            CHECK(captured->macroName == expansion->macroName);
            SourceLocation oldLocation(buffer, 0);
            CHECK(restored.getFullyOriginalLoc(*result) ==
                  remap(original->getFullyOriginalLoc(oldLocation)));
            CHECK(restored.getFullyExpandedLoc(*result) ==
                  remap(original->getFullyExpandedLoc(oldLocation)));
            CHECK(restored.getFileLoc(*result) == remap(original->getFileLoc(oldLocation)));
            CHECK(restored.getMacroName(*result) == original->getMacroName(oldLocation));
            names.emplace_back(*result, std::string(original->getMacroName(oldLocation)));
        }
    }
    CHECK(expansionCount >= 4);
    CHECK(argumentCount >= 2);
    tree.reset();
    original.reset();
    for (auto& [location, name] : names)
        CHECK(restored.getMacroName(location) == name);
}

TEST_CASE("Macro restoration rejects missing references before publication", "[slcu]") {
    using namespace slang::serialization::detail;
    SourceManager manager;
    auto file = manager.assignText("macro.sv", "abcdefgh");
    auto location = SourceLocation(file.id, 0);
    ExpansionSnapshot good{location, {location + 3, location + 5}, false, "MACRO"};
    auto count = manager.getAllBuffers().size();
    for (int field = 0; field < 3; field++) {
        auto invalid = good;
        SourceLocation missing(BufferID(100, "missing"), 0);
        if (field == 0)
            invalid.originalLoc = missing;
        else if (field == 1)
            invalid.expansionRange = {missing, good.expansionRange.end()};
        else
            invalid.expansionRange = {good.expansionRange.start(), missing};
        CHECK_FALSE(SourceSnapshotAccess::restoreExpansion(manager, invalid));
        CHECK(manager.getAllBuffers().size() == count);
    }
    auto invalid = good;
    invalid.originalLoc = location + 100;
    CHECK_FALSE(SourceSnapshotAccess::restoreExpansion(manager, invalid));
    invalid.originalLoc = {};
    CHECK_FALSE(SourceSnapshotAccess::restoreExpansion(manager, invalid));
    invalid = good;
    invalid.expansionRange = {location + 5, location + 3};
    CHECK_FALSE(SourceSnapshotAccess::restoreExpansion(manager, invalid));
    CHECK(manager.getAllBuffers().size() == count);
    CHECK_FALSE(SourceSnapshotAccess::captureExpansion(manager, {}));
    CHECK_FALSE(SourceSnapshotAccess::captureExpansion(manager, BufferID(100, "missing")));
    auto expansion = SourceSnapshotAccess::restoreExpansion(manager, good);
    REQUIRE(expansion);
    // Expanded token spelling is not constrained by the invocation's byte length.
    ExpansionSnapshot argument{location, {*expansion, *expansion + 100}, true, ""};
    auto arg = SourceSnapshotAccess::restoreExpansion(manager, argument);
    REQUIRE(arg);
    CHECK(manager.isMacroArgLoc(*arg));
    CHECK(manager.getMacroName(*arg) == "MACRO");
    auto included = *SourceSnapshotAccess::captureFile(manager, file.id);
    included.kind = SourceManager::BufferKind::IncludeFile;
    auto restoredInclude = SourceSnapshotAccess::restoreFile(manager, included, *arg);
    REQUIRE(restoredInclude);
    CHECK(manager.getIncludedFrom(restoredInclude->id) == *arg);
}
