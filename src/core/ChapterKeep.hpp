// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>
#include <string_view>
#include <vector>
namespace pld {
// Caller case-folds UTF-8 and normalizes separators with Qt.
enum ChapterKeep : unsigned { KeepNone = 0, KeepOP = 1, KeepED = 2 };
struct ChapterKeepRule { std::string pathPart; unsigned mask; };
inline std::string_view trimKeep(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}
inline bool keepTitleMatches(std::string_view s, std::string_view prefix) {
    if (s == prefix) return true;
    if (s.size() <= prefix.size() || s.substr(0, prefix.size()) != prefix) return false;
    const auto suffix = trimKeep(s.substr(prefix.size()));
    return !suffix.empty() && suffix.find_first_not_of("0123456789") == std::string_view::npos;
}
inline unsigned chapterKeepType(std::string_view s) {
    s = trimKeep(s);
    if (keepTitleMatches(s, "op") || keepTitleMatches(s, "opening") || keepTitleMatches(s, "intro") || keepTitleMatches(s, "オープニング")) return KeepOP;
    if (keepTitleMatches(s, "ed") || keepTitleMatches(s, "ending") || keepTitleMatches(s, "outro") || keepTitleMatches(s, "エンディング")) return KeepED;
    return KeepNone;
}
inline std::vector<ChapterKeepRule> parseChapterKeepRules(std::string_view text) {
    std::vector<ChapterKeepRule> rules;
    while (!text.empty() && rules.size() < 128) {
        const auto sep = text.find(';');
        const auto line = trimKeep(text.substr(0, sep));
        if (sep == std::string_view::npos) text = {};
        else text.remove_prefix(sep + 1);
        const auto pipe = line.find('|');
        if (pipe == std::string_view::npos) continue;
        const auto path = trimKeep(line.substr(0, pipe));
        auto tokens = line.substr(pipe + 1);
        unsigned mask = KeepNone;
        bool valid = !tokens.empty();
        while (!tokens.empty()) {
            const auto comma = tokens.find(',');
            const auto token = trimKeep(tokens.substr(0, comma));
            if (token == "op") mask |= KeepOP;
            else if (token == "ed") mask |= KeepED;
            else { valid = false; break; }
            if (comma == std::string_view::npos) break;
            tokens.remove_prefix(comma + 1);
            if (tokens.empty()) valid = false;
        }
        if (valid && mask && !path.empty()) rules.push_back({std::string(path), mask});
    }
    return rules;
}
inline bool keepChapter(const std::vector<ChapterKeepRule>& rules,
    std::string_view path, std::string_view title) {
    const auto type = chapterKeepType(title);
    if (!type || path.empty()) return false;
    for (const auto& rule : rules)
        if ((rule.mask & type) && path.find(rule.pathPart) != std::string_view::npos) return true;
    return false;
}
} // namespace pld
