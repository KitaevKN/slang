// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "ConstructionCounters.h"

#include <atomic>

namespace slang::serialization::detail {
namespace {
std::array<std::atomic<uint64_t>, std::size_t(ConstructionEvent::Count)> counts{};
}

void noteConstruction(ConstructionEvent event) {
    counts[std::size_t(event)].fetch_add(1, std::memory_order_relaxed);
}

ConstructionCounts takeConstructionCounts() {
    ConstructionCounts result{};
    for (std::size_t i = 0; i < result.size(); i++)
        result[i] = counts[i].exchange(0, std::memory_order_relaxed);
    return result;
}
} // namespace slang::serialization::detail
