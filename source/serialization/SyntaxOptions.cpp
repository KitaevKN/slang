// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxOptions.h"

#include "SlcuWireEnums.h"

#include "slang/util/String.h"

namespace slang::serialization::detail {
using namespace parsing;

nonstd::expected<SyntaxOptions, std::string> captureSyntaxOptions(const Bag& options) {
    SyntaxOptions result;
    if (auto lexer = options.get<LexerOptions>()) {
        auto& value = result.lexer.emplace();
        value.maxErrors = lexer->maxErrors;
        value.languageVersion = lexer->languageVersion;
        value.enableLegacyProtect = lexer->enableLegacyProtect;
        value.allowMacroTrailingSpace = lexer->allowMacroTrailingSpace;
        for (auto& [name, handlers] : lexer->commentHandlers) {
            SyntaxOptions::CommentGroup group{std::string(name), {}};
            for (auto& [directive, handler] : handlers) {
                auto kind = WireEnum<CommentHandler::Kind>::encode(handler.kind);
                if (!kind)
                    return nonstd::make_unexpected("invalid comment handler kind"s);
                group.comments.push_back(
                    {std::string(directive), *kind, std::string(handler.endRegion)});
            }
            std::ranges::sort(group.comments, {}, &SyntaxOptions::Comment::directive);
            value.commentHandlers.push_back(std::move(group));
        }
        std::ranges::sort(value.commentHandlers, {}, &SyntaxOptions::CommentGroup::name);
    }
    if (auto preprocessor = options.get<PreprocessorOptions>()) {
        auto& value = result.preprocessor.emplace();
        value.maxIncludeDepth = preprocessor->maxIncludeDepth;
        value.languageVersion = preprocessor->languageVersion;
        value.predefineSource = preprocessor->predefineSource;
        value.predefines = preprocessor->predefines;
        value.undefines = preprocessor->undefines;
        value.additionalIncludePaths = preprocessor->additionalIncludePaths;
        for (auto directive : preprocessor->ignoreDirectives)
            value.ignoreDirectives.emplace_back(directive);
        std::ranges::sort(value.ignoreDirectives);
        value.keywordMapping = preprocessor->keywordMapping;
        value.allowMissingProtectedScopeEnd = preprocessor->allowMissingProtectedScopeEnd;
    }
    if (auto parser = options.get<ParserOptions>())
        result.parser = *parser;
    auto valid = validateSyntaxOptions(result);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    return result;
}

nonstd::expected<void, std::string> validateSyntaxOptions(const SyntaxOptions& options,
                                                          uint64_t maxItems, uint64_t maxBytes) {
    auto fail = [](std::string message) { return nonstd::make_unexpected(std::move(message)); };
    auto consume = [](uint64_t& budget, uint64_t count) {
        if (count > budget)
            return false;
        budget -= count;
        return true;
    };
    auto text = [&](std::string_view value) { return consume(maxBytes, value.size()); };
    if (options.lexer) {
        auto& value = *options.lexer;
        if (!WireEnum<LanguageVersion>::encode(value.languageVersion))
            return fail("invalid lexer language version");
        if (!consume(maxItems, value.commentHandlers.size()))
            return fail("comment handler count limit exceeded");
        std::optional<std::string_view> previousGroup;
        for (auto& group : value.commentHandlers) {
            if (previousGroup && *previousGroup >= group.name)
                return fail("comment handler groups must be unique and sorted");
            previousGroup = group.name;
            if (!text(group.name) || !consume(maxItems, group.comments.size()))
                return fail("comment handler resource limit exceeded");
            std::optional<std::string_view> previousDirective;
            for (auto& comment : group.comments) {
                if (previousDirective && *previousDirective >= comment.directive)
                    return fail("comment directives must be unique and sorted");
                previousDirective = comment.directive;
                if (!WireEnum<CommentHandler::Kind>::decode(comment.kind))
                    return fail("invalid comment handler kind");
                if (!text(comment.directive) || !text(comment.endRegion))
                    return fail("comment handler text limit exceeded");
            }
        }
    }
    if (options.preprocessor) {
        auto& value = *options.preprocessor;
        if (!WireEnum<LanguageVersion>::encode(value.languageVersion))
            return fail("invalid preprocessor language version");
        if (!text(value.predefineSource))
            return fail("preprocessor option text limit exceeded");
        for (auto list : {&value.predefines, &value.undefines, &value.ignoreDirectives}) {
            if (!consume(maxItems, list->size()))
                return fail("preprocessor option count limit exceeded");
            for (auto& str : *list) {
                if (!text(str))
                    return fail("preprocessor option text limit exceeded");
            }
        }
        for (size_t i = 1; i < value.ignoreDirectives.size(); i++) {
            if (value.ignoreDirectives[i - 1] >= value.ignoreDirectives[i])
                return fail("ignored directives must be unique and sorted");
        }
        if (!consume(maxItems, value.additionalIncludePaths.size()) ||
            !consume(maxItems, value.keywordMapping.size()))
            return fail("preprocessor option count limit exceeded");
        for (auto& path : value.additionalIncludePaths) {
            if (path.native().size() > maxBytes / sizeof(std::filesystem::path::value_type) ||
                !consume(maxBytes,
                         path.native().size() * sizeof(std::filesystem::path::value_type)))
                return fail("preprocessor option path limit exceeded");
        }
        for (auto& [pattern, version] : value.keywordMapping) {
            if (!text(pattern) || !WireEnum<KeywordVersion>::encode(version))
                return fail("invalid keyword mapping or resource limit");
        }
    }
    if (options.parser && !WireEnum<LanguageVersion>::encode(options.parser->languageVersion))
        return fail("invalid parser language version");
    return {};
}

nonstd::expected<Bag, std::string> restoreSyntaxOptions(BumpAllocator& alloc,
                                                        const SyntaxOptions& options,
                                                        uint64_t maxItems, uint64_t maxBytes) {
    auto valid = validateSyntaxOptions(options, maxItems, maxBytes);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    auto copy = [&](std::string_view value) { return toStringView(alloc.copyFrom<char>(value)); };
    Bag result;
    if (options.lexer) {
        auto& value = *options.lexer;
        LexerOptions lexer;
        lexer.maxErrors = value.maxErrors;
        lexer.languageVersion = value.languageVersion;
        lexer.enableLegacyProtect = value.enableLegacyProtect;
        lexer.allowMacroTrailingSpace = value.allowMacroTrailingSpace;
        for (auto& group : value.commentHandlers) {
            auto& handlers = lexer.commentHandlers[copy(group.name)];
            for (auto& comment : group.comments)
                handlers.emplace(
                    copy(comment.directive),
                    CommentHandler{*WireEnum<CommentHandler::Kind>::decode(comment.kind),
                                   copy(comment.endRegion)});
        }
        result.set(std::move(lexer));
    }
    if (options.preprocessor) {
        auto& value = *options.preprocessor;
        PreprocessorOptions preprocessor;
        preprocessor.maxIncludeDepth = value.maxIncludeDepth;
        preprocessor.languageVersion = value.languageVersion;
        preprocessor.predefineSource = value.predefineSource;
        preprocessor.predefines = value.predefines;
        preprocessor.undefines = value.undefines;
        preprocessor.additionalIncludePaths = value.additionalIncludePaths;
        for (auto& directive : value.ignoreDirectives)
            preprocessor.ignoreDirectives.emplace(copy(directive));
        preprocessor.keywordMapping = value.keywordMapping;
        preprocessor.allowMissingProtectedScopeEnd = value.allowMissingProtectedScopeEnd;
        // Completed source notifications are provenance, not replayable callbacks.
        result.set(std::move(preprocessor));
    }
    if (options.parser)
        result.set(*options.parser);
    return result;
}

} // namespace slang::serialization::detail
