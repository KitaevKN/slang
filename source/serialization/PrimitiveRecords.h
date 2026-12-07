// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#pragma once

#include "RecordReader.h"
#include "SlcuRecordKind.h"

namespace slang::serialization::detail {

SLANG_EXPORT std::span<const RecordSchema> getRecordSchemas();
SLANG_EXPORT std::vector<byte> encodeString(std::string_view value);
SLANG_EXPORT nonstd::expected<std::string, std::string> decodeString(std::span<const byte> payload);

SLANG_EXPORT std::vector<byte> encodeSourceBlob(std::string_view originalBytes);
SLANG_EXPORT nonstd::expected<std::string, std::string> decodeSourceBlob(
    std::span<const byte> payload);

} // namespace slang::serialization::detail
