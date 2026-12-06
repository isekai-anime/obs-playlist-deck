// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <obs.h>
#include "chapter-cut.h"

namespace pld::chapter_source {
// The decoder/scheduler supplies a single per-source clock for both streams.
// PTS is in the original stream time base, not the OBS millisecond seek API.
struct Clock { int64_t tick; uint64_t ns; };
enum class VideoMode { Playback, Preload, SeekPreview };

pld_cut_result outputVideo(obs_source_t* source, const pld_cut_plan& plan,
                           Clock clock, int64_t raw, pld_time_base base,
                           const obs_source_frame& input, VideoMode mode);
bool outputAudio(obs_source_t* source, const pld_cut_plan& plan,
                 Clock clock, int64_t raw, pld_time_base base,
                 const obs_source_audio& input);
} // namespace pld::chapter_source
