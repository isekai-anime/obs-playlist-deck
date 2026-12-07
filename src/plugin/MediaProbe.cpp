// SPDX-License-Identifier: GPL-2.0-or-later
#include "MediaProbe.hpp"
#include <chrono>

#if defined(HAVE_FFMPEG)
extern "C" {
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
}

namespace pld {

namespace {
struct ProbeDeadline {
    std::chrono::steady_clock::time_point deadline;
    const std::function<bool()>& cancelled;
};
int interruptProbe(void* opaque) {
    const auto& state = *static_cast<ProbeDeadline*>(opaque);
    return std::chrono::steady_clock::now() >= state.deadline ||
           (state.cancelled && state.cancelled());
}
}

long long probeDurationMs(const std::string& path, const std::function<bool()>& cancelled) {
    ProbeDeadline state{std::chrono::steady_clock::now() + std::chrono::seconds(3), cancelled};
    if (interruptProbe(&state)) return -1;
    AVFormatContext* fmt = avformat_alloc_context();
    if (!fmt) return -1;
    fmt->interrupt_callback = {interruptProbe, &state};
    if (avformat_open_input(&fmt, path.c_str(), nullptr, nullptr) != 0) return -1;
    long long ms = -1;
    if (avformat_find_stream_info(fmt, nullptr) >= 0 && fmt->duration != AV_NOPTS_VALUE)
        ms = static_cast<long long>(fmt->duration) / (AV_TIME_BASE / 1000); // AV_TIME_BASE units -> ms
    avformat_close_input(&fmt);
    return ms;
}

} // namespace pld

#else

namespace pld {
long long probeDurationMs(const std::string&, const std::function<bool()>&) { return -1; }
} // namespace pld

#endif
