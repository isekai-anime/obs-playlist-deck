// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Dedicated media-source timeline. All comparisons are exact integer ticks.
 * The grid includes chapter, decoder and audio-sample time bases; no ms rounding.
 * Invalid input is distinct from an excluded frame. Never fall back to a seek. */
#define PLD_CUT_MAX 256u
#define PLD_CUT_LIMIT (INT64_MAX / 4)

typedef struct { int32_t num, den; } pld_time_base;
typedef struct { int64_t first, last; pld_time_base base; } pld_chapter_range;
typedef struct { int64_t first, last; } pld_tick_range;
typedef struct {
    int64_t scale;
    size_t count;
    bool valid;
    pld_tick_range cuts[PLD_CUT_MAX];
} pld_cut_plan;
typedef enum { PLD_CUT_INVALID = -1, PLD_CUT_DROP = 0, PLD_CUT_KEEP = 1 } pld_cut_result;
typedef struct { uint32_t offset, count; int64_t pts; } pld_audio_slice;
typedef struct {
    size_t count;
    pld_audio_slice slices[PLD_CUT_MAX + 1];
} pld_audio_slices;

static inline int64_t pld_cut_gcd(int64_t a, int64_t b)
{
    while (b) { const int64_t r = a % b; a = b; b = r; }
    return a;
}

static inline bool pld_cut_add_base(int64_t *scale, pld_time_base base)
{
    if (base.num <= 0 || base.den <= 0 || *scale <= 0) return false;
    const int64_t den = base.den / pld_cut_gcd(base.num, base.den);
    const int64_t factor = den / pld_cut_gcd(*scale, den);
    if (*scale > PLD_CUT_LIMIT / factor) return false;
    *scale *= factor;
    return true;
}

static inline bool pld_cut_ticks(int64_t scale, int64_t raw, pld_time_base base, int64_t *out)
{
    if (!out || scale <= 0 || base.num <= 0 || base.den <= 0) return false;
    const int64_t g = pld_cut_gcd(base.num, base.den);
    const int64_t den = base.den / g, num = base.num / g;
    if (scale % den || scale / den > PLD_CUT_LIMIT / num) return false;
    const int64_t factor = scale / den * num;
    if (raw > PLD_CUT_LIMIT / factor || raw < -PLD_CUT_LIMIT / factor) return false;
    *out = raw * factor;
    return true;
}

/* Inputs use the original container timestamps. Adjacent or overlapping
 * selected intervals are merged. Unsorted or unrepresentable input is rejected. */
static inline bool pld_cut_build(pld_cut_plan *out, const pld_chapter_range *ranges, size_t count,
                                 const pld_time_base *stream_bases, size_t streams, uint32_t rate)
{
    if (!out) return false;
    out->valid = false;
    out->count = 0;
    out->scale = 0;
    if (count > PLD_CUT_MAX || streams > 4 || (count && !ranges) ||
        (streams && !stream_bases) || rate > INT32_MAX) return false;
    int64_t scale = 1;
    for (size_t i = 0; i < count; ++i)
        if (!pld_cut_add_base(&scale, ranges[i].base)) return false;
    for (size_t i = 0; i < streams; ++i)
        if (!pld_cut_add_base(&scale, stream_bases[i])) return false;
    if (rate) {
        const pld_time_base samples = {1, (int32_t)rate};
        if (!pld_cut_add_base(&scale, samples)) return false;
    }
    size_t used = 0;
    int64_t previous = -1;
    for (size_t i = 0; i < count; ++i) {
        int64_t a, b;
        if (!pld_cut_ticks(scale, ranges[i].first, ranges[i].base, &a) ||
            !pld_cut_ticks(scale, ranges[i].last, ranges[i].base, &b) ||
            a < 0 || b <= a || a < previous) return false;
        previous = a;
        if (used && a <= out->cuts[used - 1].last) {
            if (b > out->cuts[used - 1].last) out->cuts[used - 1].last = b;
        } else {
            out->cuts[used].first = a;
            out->cuts[used].last = b;
            ++used;
        }
    }
    out->count = used;
    out->scale = scale;
    out->valid = true;
    return true;
}

/* Half-open intervals [first,last). Both streams use the same removed duration. */
static inline pld_cut_result pld_cut_map_tick(const pld_cut_plan *p, int64_t t, int64_t *pts)
{
    if (!p || !p->valid || !pts || t < -PLD_CUT_LIMIT || t > PLD_CUT_LIMIT)
        return PLD_CUT_INVALID;
    int64_t removed = 0;
    for (size_t i = 0; i < p->count; ++i) {
        const pld_tick_range c = p->cuts[i];
        if (t < c.first) break;
        if (t < c.last) return PLD_CUT_DROP;
        removed += c.last - c.first;
    }
    *pts = t - removed;
    return PLD_CUT_KEEP;
}

static inline pld_cut_result pld_cut_video(const pld_cut_plan *p, int64_t raw, pld_time_base base, int64_t *pts)
{
    int64_t t;
    if (!p || !p->valid || !pld_cut_ticks(p->scale, raw, base, &t)) return PLD_CUT_INVALID;
    return pld_cut_map_tick(p, t, pts);
}

static inline bool pld_cut_append_audio(const pld_cut_plan *p, pld_audio_slices *out,
                                       int64_t begin, int64_t step, uint32_t from, uint32_t to)
{
    if (from == to) return true;
    if (from > to || out->count >= PLD_CUT_MAX + 1) return false;
    int64_t pts;
    if (pld_cut_map_tick(p, begin + (int64_t)from * step, &pts) != PLD_CUT_KEEP) return false;
    pld_audio_slice *s = &out->slices[out->count++];
    s->offset = from;
    s->count = to - from;
    s->pts = pts;
    return true;
}

/* Return retained PCM sample spans in this decoded block. A boundary inside a
 * sample is explicitly unsupported rather than silently rounded. Output count
 * is zero on failure; caller must stop this experimental path, not emit raw audio. */
static inline bool pld_cut_audio(const pld_cut_plan *p, int64_t raw, pld_time_base base,
                                uint32_t rate, uint32_t frames, pld_audio_slices *out)
{
    if (!out) return false;
    out->count = 0;
    int64_t begin;
    if (!p || !p->valid || !rate || p->scale % rate ||
        !pld_cut_ticks(p->scale, raw, base, &begin)) return false;
    const int64_t step = p->scale / rate;
    if (frames > PLD_CUT_LIMIT / step) return false;
    const int64_t length = (int64_t)frames * step;
    if (begin > PLD_CUT_LIMIT - length) return false;
    const int64_t end = begin + length;
    uint32_t cursor = 0;
    for (size_t i = 0; i < p->count; ++i) {
        const pld_tick_range c = p->cuts[i];
        if (c.last <= begin) continue;
        if (c.first >= end) break;
        const int64_t a = c.first > begin ? c.first - begin : 0;
        const int64_t b = c.last < end ? c.last - begin : length;
        if (a % step || b % step) { out->count = 0; return false; }
        const uint32_t first = (uint32_t)(a / step), last = (uint32_t)(b / step);
        if (!pld_cut_append_audio(p, out, begin, step, cursor, first)) {
            out->count = 0;
            return false;
        }
        cursor = last;
    }
    if (!pld_cut_append_audio(p, out, begin, step, cursor, frames)) {
        out->count = 0;
        return false;
    }
    return true;
}
