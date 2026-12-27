// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <optional>
#include <cmath>

namespace pld {
// All boundaries use a common millisecond scale, including mixed time bases.
// Infer only an absent end. Explicit malformed ends must still fail closed.
inline std::optional<long double> resolveChapterEndMs(
    long double start, std::optional<long double> end,
    std::optional<long double> nextStart, long double duration,
    long double previousEnd) {
    const auto resolved = end.value_or(nextStart.value_or(duration));
    if (!std::isfinite(start) || !std::isfinite(resolved) ||
        start < previousEnd || start < 0 || start >= duration ||
        resolved <= start || resolved > duration + 1 ||
        (nextStart && resolved > *nextStart))
        return std::nullopt;
    return resolved;
}
} // namespace pld
