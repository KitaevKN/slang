// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "LinkedListGraph.h"

#include <vector>

namespace slang::serialization::detail {

nonstd::expected<void, std::string> validateLinkedListGraph(std::span<const size_t> successors,
                                                            uint64_t maxDepth,
                                                            std::string_view name) {
    struct State {
        uint64_t depth = 0;
        uint8_t visited = 0;
    };
    for (auto next : successors)
        if (next != SIZE_MAX && next >= successors.size())
            return nonstd::make_unexpected(std::string(name) + " chain has an invalid successor");
    std::vector<State> states(successors.size());
    std::vector<size_t> path;
    for (size_t start = 0; start < states.size(); start++) {
        if (states[start].visited == 2)
            continue;
        size_t current = start;
        while (current != SIZE_MAX && states[current].visited == 0) {
            if (path.size() >= maxDepth)
                return nonstd::make_unexpected(std::string(name) + " chain depth limit exceeded");
            path.push_back(current);
            states[current].visited = 1;
            current = successors[current];
        }
        if (current != SIZE_MAX && states[current].visited == 1)
            return nonstd::make_unexpected("cycle in " + std::string(name) + " chain");
        uint64_t depth = current == SIZE_MAX ? 0 : states[current].depth;
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            if (depth >= maxDepth)
                return nonstd::make_unexpected(std::string(name) + " chain depth limit exceeded");
            states[*it].depth = ++depth;
            states[*it].visited = 2;
        }
        path.clear();
    }
    return {};
}

} // namespace slang::serialization::detail
