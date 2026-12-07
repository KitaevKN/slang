// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "SyntaxOptionsRecords.h"

#include "RecordIO.h"
#include "SlcuWireEnums.h"

#include "slang/util/String.h"

namespace slang::serialization::detail {
namespace {
bool readOptions(
    std::span<const byte> payload, SyntaxOptions* result,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    uint64_t items, uint64_t bytes) {
    BinaryReader reader(payload);
    uint64_t presence, count;
    if (!reader.read(presence, 4) || presence > 7 || !reader.readZeros(4))
        return false;
    auto text = [&](std::string& value) {
        StringId id;
        if (!readId(reader, id))
            return false;
        if (result) {
            auto resolved = resolveString(id);
            if (!resolved || resolved->size() > bytes)
                return false;
            bytes -= resolved->size();
            value.assign(*resolved);
        }
        return true;
    };
    auto language = [&](LanguageVersion& value) {
        uint64_t code;
        if (!reader.read(code, 4))
            return false;
        auto decoded = WireEnum<LanguageVersion>::decode(uint32_t(code));
        if (!decoded)
            return false;
        value = *decoded;
        return true;
    };
    SyntaxOptions value;
    if (presence & 1) {
        auto& lexer = value.lexer.emplace();
        uint64_t errors, flags;
        if (!reader.read(errors, 4) || !language(lexer.languageVersion) || !reader.read(flags, 4) ||
            flags > 3 || !reader.readZeros(4) || !readCount(reader, count, 16, items))
            return false;
        lexer.maxErrors = uint32_t(errors);
        lexer.enableLegacyProtect = (flags & 1) != 0;
        lexer.allowMacroTrailingSpace = (flags & 2) != 0;
        if (result)
            lexer.commentHandlers.reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            SyntaxOptions::CommentGroup group;
            uint64_t handlers;
            if (!text(group.name) || !readCount(reader, handlers, 24, items))
                return false;
            if (result)
                group.comments.reserve(size_t(handlers));
            for (uint64_t j = 0; j < handlers; j++) {
                SyntaxOptions::Comment comment;
                uint64_t kind;
                if (!text(comment.directive) || !reader.read(kind, 4) ||
                    !WireEnum<parsing::CommentHandler::Kind>::decode(uint32_t(kind)) ||
                    !reader.readZeros(4) || !text(comment.endRegion))
                    return false;
                comment.kind = uint32_t(kind);
                if (result)
                    group.comments.push_back(std::move(comment));
            }
            if (result)
                lexer.commentHandlers.push_back(std::move(group));
        }
    }
    if (presence & 2) {
        auto& pp = value.preprocessor.emplace();
        uint64_t depth, flags;
        if (!reader.read(depth, 4) || !language(pp.languageVersion) || !reader.read(flags, 4) ||
            flags > 1 || !reader.readZeros(4) || !text(pp.predefineSource))
            return false;
        pp.maxIncludeDepth = uint32_t(depth);
        pp.allowMissingProtectedScopeEnd = flags != 0;
        for (auto list : {&pp.predefines, &pp.undefines}) {
            if (!readCount(reader, count, 8, items))
                return false;
            if (result)
                list->reserve(size_t(count));
            for (uint64_t i = 0; i < count; i++) {
                std::string str;
                if (!text(str))
                    return false;
                if (result)
                    list->push_back(std::move(str));
            }
        }
        if (!readCount(reader, count, 8, items))
            return false;
        if (result)
            pp.additionalIncludePaths.reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            std::string str;
            if (!text(str))
                return false;
            if (result) {
                if (str.size() > bytes / sizeof(std::filesystem::path::value_type))
                    return false;
                bytes -= str.size() * sizeof(std::filesystem::path::value_type);
#if __cpp_exceptions
                try {
#endif
                    pp.additionalIncludePaths.emplace_back(std::u8string_view(
                        reinterpret_cast<const char8_t*>(str.data()), str.size()));
#if __cpp_exceptions
                }
                catch (const std::filesystem::filesystem_error&) {
                    return false;
                }
#endif
            }
        }
        if (!readCount(reader, count, 8, items))
            return false;
        if (result)
            pp.ignoreDirectives.reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            std::string str;
            if (!text(str))
                return false;
            if (result)
                pp.ignoreDirectives.push_back(std::move(str));
        }
        if (!readCount(reader, count, 16, items))
            return false;
        if (result)
            pp.keywordMapping.reserve(size_t(count));
        for (uint64_t i = 0; i < count; i++) {
            std::string pattern;
            uint64_t version;
            if (!text(pattern) || !reader.read(version, 4) || !reader.readZeros(4))
                return false;
            auto decoded = WireEnum<parsing::KeywordVersion>::decode(uint32_t(version));
            if (!decoded)
                return false;
            if (result)
                pp.keywordMapping.emplace_back(std::move(pattern), *decoded);
        }
    }
    if (presence & 4) {
        auto& parser = value.parser.emplace();
        uint64_t depth;
        if (!reader.read(depth, 4) || !language(parser.languageVersion))
            return false;
        parser.maxRecursionDepth = uint32_t(depth);
    }
    if (reader.remaining())
        return false;
    if (result)
        *result = std::move(value);
    return true;
}
} // namespace

bool validateSyntaxOptionsPayload(std::span<const byte> payload) {
    return readOptions(
        payload, nullptr,
        [](StringId) -> nonstd::expected<std::string_view, std::string> { SLANG_UNREACHABLE; },
        UINT64_MAX, UINT64_MAX);
}

nonstd::expected<std::vector<byte>, std::string> encodeSyntaxOptions(
    const SyntaxOptions& value,
    function_ref<nonstd::expected<StringId, std::string>(std::string_view)> internString) {
    auto valid = validateSyntaxOptions(value);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    std::vector<byte> bytes;
    std::optional<std::string> error;
    auto text = [&](std::string_view str) {
        if (error)
            return;
        auto id = internString(str);
        if (!id || !id->value) {
            error = id ? "invalid option string identity" : id.error();
            return;
        }
        writeId(bytes, *id);
    };
    appendInteger(bytes,
                  uint32_t(value.lexer.has_value()) |
                      (uint32_t(value.preprocessor.has_value()) << 1) |
                      (uint32_t(value.parser.has_value()) << 2),
                  4);
    appendInteger(bytes, 0, 4);
    if (value.lexer) {
        auto& lexer = *value.lexer;
        appendInteger(bytes, lexer.maxErrors, 4);
        appendInteger(bytes, *WireEnum<LanguageVersion>::encode(lexer.languageVersion), 4);
        appendInteger(bytes,
                      uint32_t(lexer.enableLegacyProtect) |
                          (uint32_t(lexer.allowMacroTrailingSpace) << 1),
                      4);
        appendInteger(bytes, 0, 4);
        appendInteger(bytes, lexer.commentHandlers.size(), 8);
        for (auto& group : lexer.commentHandlers) {
            text(group.name);
            appendInteger(bytes, group.comments.size(), 8);
            for (auto& comment : group.comments) {
                text(comment.directive);
                appendInteger(bytes, comment.kind, 4);
                appendInteger(bytes, 0, 4);
                text(comment.endRegion);
            }
        }
    }
    if (value.preprocessor) {
        auto& pp = *value.preprocessor;
        appendInteger(bytes, pp.maxIncludeDepth, 4);
        appendInteger(bytes, *WireEnum<LanguageVersion>::encode(pp.languageVersion), 4);
        appendInteger(bytes, pp.allowMissingProtectedScopeEnd, 4);
        appendInteger(bytes, 0, 4);
        text(pp.predefineSource);
        for (auto list : {&pp.predefines, &pp.undefines}) {
            appendInteger(bytes, list->size(), 8);
            for (auto& str : *list)
                text(str);
        }
        appendInteger(bytes, pp.additionalIncludePaths.size(), 8);
        for (auto& path : pp.additionalIncludePaths)
            text(getU8Str(path));
        appendInteger(bytes, pp.ignoreDirectives.size(), 8);
        for (auto& str : pp.ignoreDirectives)
            text(str);
        appendInteger(bytes, pp.keywordMapping.size(), 8);
        for (auto& [pattern, version] : pp.keywordMapping) {
            text(pattern);
            appendInteger(bytes, *WireEnum<parsing::KeywordVersion>::encode(version), 4);
            appendInteger(bytes, 0, 4);
        }
    }
    if (value.parser) {
        appendInteger(bytes, value.parser->maxRecursionDepth, 4);
        appendInteger(bytes, *WireEnum<LanguageVersion>::encode(value.parser->languageVersion), 4);
    }
    if (error)
        return nonstd::make_unexpected(std::move(*error));
    return bytes;
}

nonstd::expected<SyntaxOptions, std::string> decodeSyntaxOptions(
    std::span<const byte> payload,
    function_ref<nonstd::expected<std::string_view, std::string>(StringId)> resolveString,
    uint64_t maxItems, uint64_t maxBytes) {
    SyntaxOptions value;
    if (!readOptions(payload, nullptr, resolveString, maxItems, maxBytes) ||
        !readOptions(payload, &value, resolveString, maxItems, maxBytes))
        return nonstd::make_unexpected("invalid syntax options payload, string or resource limit"s);
    auto valid = validateSyntaxOptions(value, maxItems, maxBytes);
    if (!valid)
        return nonstd::make_unexpected(valid.error());
    return value;
}

} // namespace slang::serialization::detail
