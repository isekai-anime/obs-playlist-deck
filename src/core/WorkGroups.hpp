// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "MediaPath.hpp"
#include "Playlist.hpp"
#include <algorithm>
#include <map>
#include <numeric>
#include <random>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace pld {

// A conservative, local-only classifier. A directory by itself is NOT a work:
// mixed-download folders and generic announcements must not become one group.
enum class WorkRowKind { Unknown, Episode, Extra };

struct WorkRow {
    std::string key;
    WorkRowKind kind = WorkRowKind::Unknown;
};

namespace workdetail {

inline std::string normalize(const std::string& input) {
    if (input.size() > 1024) return {};
    std::string out;
    out.reserve(input.size());
    bool space = true;
    for (size_t i = 0; i < input.size();) {
        unsigned char c = static_cast<unsigned char>(input[i++]);
        // Fold full-width ASCII (including Japanese episode numbers and #).
        if (i + 1 < input.size() && c == 0xef) {
            const unsigned char b = static_cast<unsigned char>(input[i]);
            const unsigned char d = static_cast<unsigned char>(input[i + 1]);
            if ((b == 0xbc && d >= 0x81 && d <= 0xbf) ||
                (b == 0xbd && d >= 0x80 && d <= 0x9e)) {
                c = static_cast<unsigned char>(b == 0xbc ? d - 0x60 : d - 0x20);
                i += 2;
            }
        } else if (i + 1 < input.size() && c == 0xe3 &&
                   static_cast<unsigned char>(input[i]) == 0x80 &&
                   static_cast<unsigned char>(input[i + 1]) == 0x80) {
            c = ' ';
            i += 2;
        }
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + ('a' - 'A'));
        if (c == '.' || c == '_' || c == '\t' || c == '\r' || c == '\n') c = ' ';
        if (c == ' ') {
            if (!space) out.push_back(' ');
            space = true;
        } else {
            out.push_back(static_cast<char>(c));
            space = false;
        }
    }
    if (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

inline std::string trimTitle(std::string s) {
    // Remove release-group tags at the very front, never interior title text.
    while (!s.empty() && s.front() == '[') {
        const auto close = s.find(']');
        if (close == std::string::npos || close + 1 >= s.size()) break;
        s.erase(0, close + 1);
        while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '-' || s.back() == ':'))
        s.pop_back();
    return s;
}

inline std::string workKey(std::string title) {
    title = trimTitle(std::move(title));
    // Distinct seasons of the same exact base title are one work. Do not
    // fuzzy-match different titles or strip arbitrary terminal numbers.
    static const std::regex season(
        R"((?: +s[0-9]{1,2}| +season +[0-9]{1,2}| *第 *[0-9]{1,2} *期| +[0-9]{1,2}期| *次シーズン(?:の)?| *次期(?:の)?)$)");
    title = trimTitle(std::regex_replace(title, season, ""));
    if (title.empty() || title.size() > 512 ||
        title.find_first_not_of("0123456789 -#:") == std::string::npos)
        return {};
    return title;
}

inline WorkRow parseName(const std::string& name) {
    const auto s = trimTitle(normalize(name));
    if (s.empty()) return {};
    std::smatch m;
    // Extra first: e.g. S2 PV, 第3期 予告PV. It must subsequently match
    // an episode-derived work key; generic CM/PV remain unknown anchors.
    static const std::regex extra(
        R"(^(.*?) *(?:(?: +|^)(?:pvc?|cm|trailer|teaser)(?:[0-9]{1,3})?(?=$|[ (\[])| *(?:次回予告|予告pvc|予告pv|予告|特報|番宣)(?=$|[ (\[]|[0-9])))");
    if (std::regex_search(s, m, extra)) {
        auto prefix = std::string(m[1]);
        // "第12話 予告" stays an extra linked to the work, not a 13th episode.
        static const std::regex episodeSuffix(
            R"((?: *第 *[0-9]{1,4} *話| +s[0-9]{1,2}e[0-9]{1,4}| +(?:ep|episode|#) *[0-9]{1,4}| +- *[0-9]{1,4})$)");
        prefix = std::regex_replace(prefix, episodeSuffix, "");
        return {workKey(prefix), WorkRowKind::Extra};
    }
    static const std::regex explicitEpisode(
        R"(^(.*?) *(?:第 *[0-9]{1,4} *話|#[ ]*[0-9]{1,4}(?=$|[^0-9])| +s[0-9]{1,2} *e[0-9]{1,4}(?=$|[^0-9])| +(?:ep|episode) *[0-9]{1,4}(?=$|[^0-9])| +- *[0-9]{1,4}(?:v[0-9]{1,2})?(?=$|[ (\[「])))");
    if (std::regex_search(s, m, explicitEpisode)) {
        auto key = workKey(std::string(m[1]));
        return {std::move(key), WorkRowKind::Episode};
    }
    // A bare episode number is usable ONLY with corroborating evidence from
    // named episodes in the same exact directory.
    static const std::regex bare(R"(^(?:[0-9]{1,4}|(?:ep|episode|#) *[0-9]{1,4})(?:v[0-9]{1,2})?(?=$|[ (\[]))");
    if (std::regex_search(s, bare)) return {{}, WorkRowKind::Episode};
    return {};
}

inline std::string folderKey(const std::string& path) {
    if (mediapath::isUrl(path)) return {};
    const auto slash = path.find_last_of("/\\");
    if (slash == std::string::npos) return {};
    return mediapath::duplicatePathKey(path.substr(0, slash + 1));
}

} // namespace workdetail

inline std::vector<WorkRow> classifyWorkRows(const std::vector<PlaylistItem>& items) {
    std::vector<WorkRow> rows;
    rows.reserve(items.size());
    std::set<std::string> namedEpisodes;
    std::map<std::string, std::set<std::string>> folderWorks;
    for (const auto& item : items) {
        WorkRow row;
        if (!mediapath::isUrl(item.path)) {
            row = workdetail::parseName(item.title);
            if (row.kind == WorkRowKind::Unknown || row.key.empty()) {
                const auto stem = mediapath::fileStem(item.path);
                if (stem != item.title) {
                    auto fallback = workdetail::parseName(stem);
                    if (!fallback.key.empty()) row = std::move(fallback);
                }
            }
        }
        if (row.kind == WorkRowKind::Episode && !row.key.empty()) {
            namedEpisodes.insert(row.key);
            const auto folder = workdetail::folderKey(item.path);
            if (!folder.empty()) folderWorks[folder].insert(row.key);
        }
        rows.push_back(std::move(row));
    }
    for (size_t i = 0; i < rows.size(); ++i) {
        auto& row = rows[i];
        if (row.kind == WorkRowKind::Episode && row.key.empty()) {
            const auto folder = folderWorks.find(workdetail::folderKey(items[i].path));
            if (folder != folderWorks.end() && folder->second.size() == 1)
                row.key = *folder->second.begin();
        }
        if (row.key.empty() ||
            (row.kind == WorkRowKind::Extra && !namedEpisodes.count(row.key)))
            row = {};
    }
    return rows;
}

// A permutation of original row identities. Unselected rows, unknown items
// (including ambiguous CM/announcements), and incomplete contiguous work blocks
// never move. Inside each movable span, collect each exact work in original
// row order and shuffle whole groups; thus PV/CM and duplicate paths stay in
// their original relative order. Fixed rows remain at their original indices.
inline std::vector<int> shuffledSelectedWorks(const std::vector<WorkRow>& rows,
                                               const std::vector<int>& selected,
                                               std::mt19937& rng) {
    const int n = static_cast<int>(rows.size());
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::vector<bool> movable(n, false);
    for (const int i : selected)
        if (i >= 0 && i < n && !rows[i].key.empty()) movable[i] = true;

    // A partial selection must not silently pull out the selected half of an
    // otherwise intact work. When selection boundaries split a contiguous
    // recognized work, leave the entire contiguous block alone.
    for (int first = 0; first < n;) {
        int last = first + 1;
        while (last < n && !rows[first].key.empty() &&
               rows[last].key == rows[first].key) ++last;
        bool complete = true;
        for (int i = first; i < last; ++i) if (!movable[i]) complete = false;
        if (!complete) for (int i = first; i < last; ++i) movable[i] = false;
        first = last;
    }
    for (int start = 0; start < n;) {
        if (!movable[start]) { ++start; continue; }
        int end = start;
        std::map<std::string, size_t> byKey;
        std::vector<std::vector<int>> groups;
        while (end < n && movable[end]) {
            const auto it = byKey.emplace(rows[end].key, groups.size());
            if (it.second) groups.emplace_back();
            groups[it.first->second].push_back(end++);
        }
        if (groups.size() >= 2) {
            const int firstId = groups.front().front();
            std::shuffle(groups.begin(), groups.end(), rng);
            // Avoid a no-op when two whole groups are selected.
            bool stillOriginal = groups.front().front() == firstId;
            int position = start;
            for (const auto& group : groups)
                for (const int row : group) if (row != position++) stillOriginal = false;
            if (stillOriginal) std::swap(groups.front(), groups.back());
            int pos = start;
            for (const auto& group : groups)
                for (const int row : group) order[pos++] = row;
        }
        start = end;
    }
    return order;
}

// Ordered work groups used for playback, independent of the editable list.
class WorkPlaybackPlan {
public:
    void rebuild(const std::vector<PlaylistItem>& items) {
        rows = classifyWorkRows(items);
        groups.clear();
        keys.clear();
        std::map<std::string, int> occurrences;
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            const auto key = rows[i].key.empty()
                ? "file:" + items[i].path + ":" + std::to_string(occurrences[items[i].path]++)
                : "work:" + rows[i].key;
            keys.push_back(key);
            groups[key].push_back(i);
        }
        auto old = order;
        order.clear();
        std::set<std::string> used;
        for (const auto& key : old)
            if (groups.count(key) && used.insert(key).second) order.push_back(key);
        for (const auto& key : keys)
            if (used.insert(key).second) order.push_back(key);
        refreshPositions();
    }
    std::string keyAt(int row) const {
        return row >= 0 && row < static_cast<int>(keys.size()) ? keys[row] : std::string{};
    }
    bool same(int a, int b) const { return !keyAt(a).empty() && keyAt(a) == keyAt(b); }
    const std::vector<int>& orderedRows() const { return flat_; }
    void refreshPositions() {
        flat_.clear();
        positions_.assign(keys.size(), -1);
        for (const auto& key : order) {
            const auto it = groups.find(key);
            if (it == groups.end()) continue;
            for (int row : it->second) {
                positions_[row] = static_cast<int>(flat_.size());
                flat_.push_back(row);
            }
        }
    }
    void shuffleFrom(int current, std::mt19937& rng, bool newCycle = false) {
        auto it = std::find(order.begin(), order.end(), keyAt(current));
        if (newCycle) {
            std::shuffle(order.begin(), order.end(), rng);
            if (order.size() > 1 && order.front() == keyAt(current)) std::swap(order.front(), order.back());
        } else {
            if (it != order.end()) std::shuffle(it + 1, order.end(), rng);
            else std::shuffle(order.begin(), order.end(), rng);
        }
        refreshPositions();
    }
    void beginAt(int current, std::mt19937& rng) {
        auto it = std::find(order.begin(), order.end(), keyAt(current));
        if (it != order.end()) std::rotate(order.begin(), it, it + 1);
        shuffleFrom(current, rng);
    }
    bool reserve(int current, int target) {
        if (same(current, target) || keyAt(target).empty()) return false;
        const auto targetKey = keyAt(target);
        order.erase(std::remove(order.begin(), order.end(), targetKey), order.end());
        auto i = std::find(order.begin(), order.end(), keyAt(current));
        order.insert(i == order.end() ? order.begin() : i + 1, targetKey);
        refreshPositions();
        return true;
    }
    int next(int current, bool skipWork = false) const {
        const auto& all = orderedRows();
        if (all.empty()) return -1;
        if (current < 0 || current >= static_cast<int>(positions_.size()) || positions_[current] < 0) return all.front();
        auto pos = static_cast<size_t>(positions_[current]);
        for (size_t n = 0; n < all.size(); ++n) {
            pos = (pos + 1) % all.size();
            if (!skipWork || !same(current, all[pos])) return all[pos];
        }
        return -1;
    }
    int previous(int current) const {
        const auto& all = orderedRows();
        if (all.empty()) return -1;
        if (current < 0 || current >= static_cast<int>(positions_.size()) || positions_[current] <= 0) return all.back();
        return all[positions_[current] - 1];
    }
    std::vector<WorkRow> rows;
    std::vector<std::string> keys, order;
    std::map<std::string, std::vector<int>> groups;
private:
    std::vector<int> flat_, positions_;
};

inline unsigned ordinalKeepMask(int episode, int total, bool second, bool middle,
                                bool last, bool end, int finalOpEpisode) {
    if (episode < 1 || total < 1 || episode > total) return 0;
    unsigned mask = 0;
    if ((second && episode == 2) || (middle && episode == (total + 1) / 2) ||
        (last && episode == finalOpEpisode)) mask |= 1u;
    if (end && episode == total) mask |= 2u;
    return mask;
}
} // namespace pld
