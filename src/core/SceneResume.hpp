// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <string>
namespace pld {
enum class SceneResumeAction { None, Pause, Resume };
class SceneResume {
public:
    void reset() { *this = SceneResume{}; }
    void cancelHold() { held_ = false; }
    SceneResumeAction observe(bool eligible, std::uint64_t generation,
        const std::string& file, bool inProgram, bool playing, bool paused) {
        if (!eligible || file.empty()) { reset(); return SceneResumeAction::None; }
        if (!known_ || generation != generation_ || file != file_) {
            reset(); known_ = true; generation_ = generation; file_ = file;
            inProgram_ = inProgram;
            return SceneResumeAction::None;
        }
        if (inProgram == inProgram_) return SceneResumeAction::None;
        inProgram_ = inProgram;
        if (!inProgram) {
            held_ = playing && !paused;
            return held_ ? SceneResumeAction::Pause : SceneResumeAction::None;
        }
        const bool resume = held_ && paused;
        held_ = false;
        return resume ? SceneResumeAction::Resume : SceneResumeAction::None;
    }
private:
    bool known_ = false, inProgram_ = false, held_ = false;
    std::uint64_t generation_ = 0;
    std::string file_;
};
} // namespace pld
