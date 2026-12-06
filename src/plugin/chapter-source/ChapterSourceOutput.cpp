// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChapterSourceOutput.hpp"
#include <media-io/audio-io.h>

namespace pld::chapter_source {
namespace {
bool timestamp(const pld_cut_plan& plan, Clock clock, int64_t pts, uint64_t& ns)
{
    if (!plan.valid || plan.scale <= 0 || pts < -PLD_CUT_LIMIT || pts > PLD_CUT_LIMIT ||
        clock.tick < -PLD_CUT_LIMIT || clock.tick > PLD_CUT_LIMIT || pts < clock.tick)
        return false;
    const uint64_t delta = static_cast<uint64_t>(pts - clock.tick);
    const uint64_t scale = static_cast<uint64_t>(plan.scale);
    const uint64_t whole = delta / scale;
    if (whole > (UINT64_MAX - clock.ns) / 1000000000ULL) return false;
    const uint64_t base = clock.ns + whole * 1000000000ULL;
    const uint64_t fraction = util_mul_div64(delta % scale, 1000000000ULL, scale);
    if (fraction > UINT64_MAX - base) return false;
    ns = base + fraction;
    return true;
}
}

pld_cut_result outputVideo(obs_source_t* source, const pld_cut_plan& plan,
                           Clock clock, int64_t raw, pld_time_base base,
                           const obs_source_frame& input, VideoMode mode)
{
    int64_t pts;
    if (!source) return PLD_CUT_INVALID;
    const auto result = pld_cut_video(&plan, raw, base, &pts);
    if (result != PLD_CUT_KEEP) return result;
    obs_source_frame frame = input;
    if (!frame.data[0] || !timestamp(plan, clock, pts, frame.timestamp))
        return PLD_CUT_INVALID;
    // Preserve upstream OBS source output (including its preload/seek paths).
    switch (mode) {
    case VideoMode::Playback: obs_source_output_video(source, &frame); break;
    case VideoMode::Preload: obs_source_preload_video(source, &frame); break;
    case VideoMode::SeekPreview: obs_source_set_video_frame(source, &frame); break;
    default: return PLD_CUT_INVALID;
    }
    return PLD_CUT_KEEP;
}

bool outputAudio(obs_source_t* source, const pld_cut_plan& plan,
                 Clock clock, int64_t raw, pld_time_base base,
                 const obs_source_audio& input)
{
    pld_audio_slices slices;
    if (!source || !pld_cut_audio(&plan, raw, base, input.samples_per_sec, input.frames, &slices))
        return false;
    if (!slices.count) return true;
    const size_t channels = get_audio_channels(input.speakers);
    const size_t bytes = get_audio_bytes_per_channel(input.format);
    const size_t planes = get_audio_planes(input.format, input.speakers);
    if (!channels || !bytes || !planes || planes > MAX_AV_PLANES) return false;
    const size_t stride = bytes * (is_audio_planar(input.format) ? 1 : channels);
    if (input.frames > SIZE_MAX / stride) return false;
    for (size_t i = 0; i < planes; ++i)
        if (!input.data[i]) return false;

    // Validate every slice before emitting any audio. No copy, no new decoder,
    // no Windows shared audio device: keep OBS's per-source output callback.
    uint64_t stamps[PLD_CUT_MAX + 1];
    for (size_t i = 0; i < slices.count; ++i) {
        const auto& s = slices.slices[i];
        if (s.offset > input.frames || s.count > input.frames - s.offset ||
            !timestamp(plan, clock, s.pts, stamps[i])) return false;
    }
    for (size_t i = 0; i < slices.count; ++i) {
        const auto& s = slices.slices[i];
        obs_source_audio audio = input;
        for (size_t j = 0; j < planes; ++j)
            audio.data[j] = input.data[j] + static_cast<size_t>(s.offset) * stride;
        audio.frames = s.count;
        audio.timestamp = stamps[i];
        obs_source_output_audio(source, &audio);
    }
    return true;
}
} // namespace pld::chapter_source
