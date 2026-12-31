// SPDX-License-Identifier: GPL-2.0-or-later
#include "PlaybackEngine.hpp"
#include <chrono>
#include <cstdlib>

namespace pld {

TransportPlayAction transportPlayAction(int selected, int current, bool loadedMatches,
                                       TransportMediaState state) {
    if (selected >= 0 && selected != current) return TransportPlayAction::Start;
    if (current >= 0 && loadedMatches) {
        if (state == TransportMediaState::Paused) return TransportPlayAction::Resume;
        if (state == TransportMediaState::Playing || state == TransportMediaState::Opening)
            return TransportPlayAction::Keep;
    }
    return selected >= 0 ? TransportPlayAction::Start : TransportPlayAction::Nothing;
}

PlaybackEngine::PlaybackEngine(Playlist& playlist, IMediaTransport& transport, std::mt19937& rng)
    : playlist_(playlist), transport_(transport), rng_(rng) {}

void PlaybackEngine::setMode(EndMode mode) {
    if (mode == mode_) return;
    mode_ = mode;
    cancelQueuedNext();
    // The bag belongs to the mode that drew it.
    shuffle_.invalidate();
    queuedWork_.clear();
    if (workShuffleActive()) { workPlan(); workPlan_.beginAt(playlist_.currentIndex(), rng_); }
}

const WorkPlaybackPlan& PlaybackEngine::workPlan() {
    if (workDirty_) {
        workPlan_.rebuild(playlist_.items());
        workDirty_ = false;
    }
    return workPlan_;
}
void PlaybackEngine::setWorkShuffle(bool enabled) {
    if (workShuffle_ == enabled) return;
    workShuffle_ = enabled;
    shuffle_.invalidate();
    if (workShuffleActive()) { workPlan(); workPlan_.beginAt(playlist_.currentIndex(), rng_); }
}
void PlaybackEngine::restoreWorkOrder(std::vector<std::string> order) {
    workPlan_.order = std::move(order);
    queuedWork_.clear();
    workDirty_ = true;
}
void PlaybackEngine::reshuffleWorks() {
    workPlan();
    workPlan_.shuffleFrom(playlist_.currentIndex(), rng_);
}
bool PlaybackEngine::queueNextWork(int index) {
    workPlan();
    if (workPlan_.same(playlist_.currentIndex(), index) || workPlan_.keyAt(index).empty()) return false;
    if (workShuffleActive() && !workPlan_.reserve(playlist_.currentIndex(), index)) return false;
    queuedWork_ = workPlan_.keyAt(index);
    return true;
}
int PlaybackEngine::nextWorkIndex(bool skipCurrent) const {
    const int current = playlist_.currentIndex();
    if (workShuffleActive()) return workPlan_.next(current, skipCurrent);
    if (!queuedWork_.empty()) {
        const auto it = workPlan_.groups.find(queuedWork_);
        if (it != workPlan_.groups.end() && !it->second.empty()) return it->second.front();
    }
    for (int row = current + 1; row < playlist_.size(); ++row)
        if (!workPlan_.same(current, row)) return row;
    if (mode_ == EndMode::Loop && current >= 0)
        for (int row = 0; row < current; ++row)
            if (!workPlan_.same(current, row)) return row;
    return -1;
}
PlaybackResult PlaybackEngine::nextWork() {
    workPlan();
    const int target = nextWorkIndex(true);
    if (target < 0) return {};
    queuedWork_.clear();
    return play(target);
}
int PlaybackEngine::workCandidate() {
    workPlan();
    return workPlan_.next(playlist_.currentIndex());
}
int PlaybackEngine::drawShuffle() {
    if (workShuffleActive()) return workCandidate();
    return shuffle_.next(playlist_.size(), playlist_.currentIndex(), rng_);
}

int PlaybackEngine::anchorForward() const {
    const int current = playlist_.currentIndex();
    if (current >= 0) return current;
    const int resume = playlist_.resumeIndex();
    return resume >= 0 ? resume - 1 : -1;
}

int PlaybackEngine::anchorBackward() const {
    const int current = playlist_.currentIndex();
    if (current >= 0) return current;
    return playlist_.resumeIndex(); // may be one past the end; decideOnPrev copes
}

long long PlaybackEngine::now() const {
    if (nowMs_) return nowMs_();
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

bool PlaybackEngine::endIsStale() const {
    if (handoverMs_ < 0) return false;
    // A clip shorter than the window would otherwise have its own, real end
    // swallowed and wedge the deck: half its length is the most that can be
    // outgoing noise when the length is known.
    long long window = kStaleEndWindowMs;
    if (const PlaylistItem* item = playlist_.current()) {
        if (item->durationMs > 0 && item->durationMs / 2 < window) window = item->durationMs / 2;
    }
    return now() - handoverMs_ < window;
}

PlaybackResult PlaybackEngine::startAt(int index) {
    if (index < 0 || index >= playlist_.size()) return {};
    if (!transport_.bound()) return {PlaybackOutcome::NoSource, index};
    const bool previousAwaiting = awaitingStart_;
    const long long previousHandover = handoverMs_;
    awaitingStart_ = true;
    handoverMs_ = now();
    if (!transport_.playFile(playlist_.items()[index].path)) {
        awaitingStart_ = previousAwaiting;
        handoverMs_ = previousHandover;
        return {PlaybackOutcome::Failed, index};
    }
    const int old = playlist_.currentIndex();
    if (workShuffleActive()) {
        workPlan();
        const auto& all = workPlan_.orderedRows();
        if (all.size() > 1 && old == all.back() && index == all.front())
            workPlan_.shuffleFrom(index, rng_);
    }
    playlist_.setCurrent(index);
    if (isQueuedWork(index)) queuedWork_.clear();
    manuallyStopped_ = false;
    return {PlaybackOutcome::Started, index};
}

PlaybackResult PlaybackEngine::stageAt(int index) {
    if (index < 0 || index >= playlist_.size()) return {};
    if (!transport_.bound()) return {PlaybackOutcome::NoSource, index};
    const bool previousAwaiting = awaitingStart_;
    const long long previousHandover = handoverMs_;
    awaitingStart_ = true;
    handoverMs_ = now();
    if (!transport_.stageFile(playlist_.items()[index].path)) {
        awaitingStart_ = previousAwaiting;
        handoverMs_ = previousHandover;
        return {PlaybackOutcome::Failed, index};
    }
    playlist_.setCurrent(index);
    manuallyStopped_ = false;
    return {PlaybackOutcome::Staged, index};
}

bool PlaybackEngine::queueNext(int index) {
    if (index < 0 || index >= playlist_.size() || index == playlist_.currentIndex()) return false;
    queuedNextPath_ = playlist_.items()[index].path;
    return !queuedNextPath_.empty();
}

int PlaybackEngine::queuedNextIndex() const {
    if (queuedNextPath_.empty()) return -1;
    for (int i = 0; i < playlist_.size(); ++i)
        if (i != playlist_.currentIndex() && playlist_.items()[i].path == queuedNextPath_) return i;
    return -1;
}

PlaybackResult PlaybackEngine::play(int index) {
    cancelQueuedNext();
    // An explicit play cancels a staged clip: the operator has just said what
    // they want on air, and it is not the one that was queued.
    cancelStage();
    const bool initialWork = workShuffleActive() && playlist_.currentIndex() < 0;
    const auto result = startAt(index);
    if (initialWork && result.outcome == PlaybackOutcome::Started) {
        workPlan();
        workPlan_.beginAt(index, rng_);
    }
    return result;
}

PlaybackResult PlaybackEngine::next() {
    const int queued = queuedNextIndex();
    if (queued >= 0) return play(queued);
    const int candidate = (mode_ == EndMode::Shuffle) ? drawShuffle() : -1;
    const auto decision = decideOnNext(mode_, playlist_.size(), anchorForward(), candidate);
    if (decision.action != EndAction::Play) return {};
    return play(decision.index);
}

PlaybackResult PlaybackEngine::prev() {
    if (workShuffleActive()) {
        workPlan();
        const int previous = workPlan_.previous(playlist_.currentIndex());
        return previous >= 0 ? play(previous) : PlaybackResult{};
    }
    const auto decision = decideOnPrev(mode_, playlist_.size(), anchorBackward());
    if (decision.action != EndAction::Play) return {};
    return play(decision.index);
}

void PlaybackEngine::stop() {
    // Arm before calling the transport: it can emit a stop/end notification.
    manuallyStopped_ = true;
    stopAfterWork_ = false;
    queuedWork_.clear();
    awaitingStart_ = false;
    cancelQueuedNext();
    cancelStage();
    transport_.stop();
}

PlaybackResult PlaybackEngine::mediaEnded() {
    if (manuallyStopped_) return {};
    // Regression, 1.3.1: with "Load next (paused)", one clip ending advanced the
    // playlist by two. Handing the source a new file - obs_source_update plus a
    // restart, and for a staged clip a pause on top - makes it report that the
    // *outgoing* media ended, on top of the end that got us here. That second
    // end arrived while the deck was already off air, so it was acted on
    // immediately: item 1 was staged and then item 2 replaced it before anyone
    // saw item 1.
    //
    // An end can only belong to a clip that has started. Until the source says
    // so, one is not ours; the flag is cleared either way, so a source that
    // never reports a start costs at most one missed advance rather than
    // wedging the deck.
    if (awaitingStart_) {
        awaitingStart_ = false;
        return {};
    }
    // The handshake above only covers the order "outgoing end, then start", and
    // only one end. Measured in OBS 33, the outgoing clip's end can also come
    // after the new clip's starts, and it then rewrites the source's state to
    // "ended" - so it cannot be told from a real end by state. A clip that has
    // just been handed over cannot have finished within the window, so an end in
    // it is the old one's. (The state check below catches the other orders.)
    if (endIsStale()) return {};
    if (transport_.showingUnfinishedClip()) return {};
    // Nothing is current - the playing item was removed, or the deck was
    // stopped - so there is no clip for this end to belong to. Acting on it used
    // to start the list from the top: removing the clip that was on air made
    // the source report an end, and item 1 began playing.
    if (playlist_.currentIndex() < 0 && !playlist_.empty()) return {};
    const int candidate = (mode_ == EndMode::Shuffle) ? drawShuffle() : -1;
    const int queued = queuedNextIndex();
    cancelQueuedNext();
    auto decision = queued >= 0 && mode_ != EndMode::StopAtEnd
        ? EndDecision{mode_ == EndMode::LoadNext ? EndAction::StageNext : EndAction::Play, queued}
        : decideOnEnd(mode_, playlist_.size(), playlist_.currentIndex(), candidate);
    const int current = playlist_.currentIndex();
    if (markPlayed_ && current >= 0) completed_.insert(playlist_.items()[current].path);
    if (stopAfterWork_ || !queuedWork_.empty()) {
        workPlan();
        const auto group = workPlan_.groups.find(workPlan_.keyAt(current));
        const bool finishedGroup = group != workPlan_.groups.end() && !group->second.empty() &&
            group->second.back() == current && (mode_ == EndMode::Shuffle || mode_ == EndMode::Loop);
        if (decision.index < 0 || !workPlan_.same(current, decision.index) || (stopAfterWork_ && finishedGroup)) {
            if (stopAfterWork_) {
                stopAfterWork_ = false;
                queuedWork_.clear();
                manuallyStopped_ = true;
                return {PlaybackOutcome::Stopped, -1};
            }
            if (mode_ != EndMode::StopAtEnd) {
                const int next = nextWorkIndex(true);
                if (next >= 0) decision = {mode_ == EndMode::LoadNext ? EndAction::StageNext : EndAction::Play, next};
            }
            queuedWork_.clear();
        }
    }

    switch (decision.action) {
    case EndAction::Play:
        return startAt(decision.index);
    case EndAction::StageNext: {
        pendingStage_ = true;
        pendingStageRow_ = decision.index;
        pendingStagePath_ = playlist_.items()[decision.index].path;
        // If the source is already off air there is nothing to wait for; the
        // clip is loaded now rather than held for an event that has passed.
        ProgramPresence presence;
        presence.bound = transport_.bound();
        presence.inProgram = presence.bound && transport_.inProgram();
        if (shouldStageNow(pendingStage_, presence)) return stageNow();
        return {PlaybackOutcome::StagePending, decision.index};
    }
    case EndAction::Stop:
        // No stop() here: the clip has already ended, and stopping the source
        // closes it, which clears the picture to black. Left alone it holds
        // its last frame.
        return {PlaybackOutcome::Stopped, -1};
    case EndAction::Nothing:
        break;
    }
    return {};
}

PlaybackResult PlaybackEngine::programLayoutChanged() {
    if (!pendingStage_) return {};
    ProgramPresence presence;
    presence.bound = transport_.bound();
    presence.inProgram = presence.bound && transport_.inProgram();
    if (!shouldStageNow(pendingStage_, presence)) return {};
    return stageNow();
}

PlaybackResult PlaybackEngine::stageNow() {
    if (!pendingStage_) return {};
    const int row = pendingStageRow_;
    pendingStage_ = false;
    pendingStageRow_ = -1;
    pendingStagePath_.clear();
    if (row < 0 || row >= playlist_.size()) return {};
    return stageAt(row);
}

bool PlaybackEngine::stageIsWaiting() const {
    ProgramPresence presence;
    presence.bound = transport_.bound();
    presence.inProgram = presence.bound && transport_.inProgram();
    return shouldWarnPendingStage(pendingStage_, presence);
}

int PlaybackEngine::upNextIndex() const {
    const int queued = queuedNextIndex();
    if (queued >= 0 && mode_ != EndMode::StopAtEnd) return queued;
    if (pendingStage_ && pendingStageRow_ >= 0 && pendingStageRow_ < playlist_.size())
        return pendingStageRow_;
    if (mode_ == EndMode::Shuffle) {
        if (workShuffleActive() && !workDirty_) {
            const int next = workPlan_.next(playlist_.currentIndex());
            return stopAfterWork_ && !workPlan_.same(playlist_.currentIndex(), next) ? -1 : next;
        }
        const int peeked = shuffle_.peek();
        return (peeked >= 0 && peeked < playlist_.size()) ? peeked : -1;
    }
    const auto decision = decideOnEnd(mode_, playlist_.size(), anchorForward(), -1);
    if (stopAfterWork_ && !workDirty_ && (decision.index < 0 || !workPlan_.same(playlist_.currentIndex(), decision.index))) return -1;
    if (!queuedWork_.empty() && !workDirty_ && mode_ != EndMode::StopAtEnd &&
        (decision.index < 0 || !workPlan_.same(playlist_.currentIndex(), decision.index))) return nextWorkIndex(true);
    if (decision.action == EndAction::Play || decision.action == EndAction::StageNext)
        return (decision.index >= 0 && decision.index < playlist_.size()) ? decision.index : -1;
    return -1;
}

void PlaybackEngine::playlistChanged() {
    workDirty_ = true;
    if (workShuffleActive() || stopAfterWork_ || !queuedWork_.empty()) {
        const bool hadOrder = !workPlan_.order.empty();
        workPlan();
        if (workShuffleActive() && !hadOrder) workPlan_.beginAt(playlist_.currentIndex(), rng_);
        if (!queuedWork_.empty() && !workPlan_.groups.count(queuedWork_)) queuedWork_.clear();
    }
    // Completion marks follow files still present; no unbounded accumulation.
    if (!completed_.empty()) {
        std::set<std::string> existing;
        for (const auto& item : playlist_.items()) if (completed_.count(item.path)) existing.insert(item.path);
        completed_.swap(existing);
    }
    if (queuedNextIndex() < 0) cancelQueuedNext();
    shuffle_.invalidate();
    if (!pendingStage_) return;
    // The staged clip is found again by what it is, not by where it used to be.
    // A reorder, an insert above it or a removal all shift the row, and loading
    // the old row number then staged whatever clip had slid into that place -
    // "next" was no longer the item that followed. When the same file appears
    // twice, the occurrence nearest the old row wins.
    int found = -1;
    const auto& items = playlist_.items();
    for (int i = 0; i < playlist_.size(); ++i) {
        if (items[i].path != pendingStagePath_) continue;
        if (found < 0 || std::abs(i - pendingStageRow_) < std::abs(found - pendingStageRow_))
            found = i;
    }
    if (found < 0) {
        cancelStage(); // the clip is gone; loading some other one would be a guess
        return;
    }
    pendingStageRow_ = found;
}

void PlaybackEngine::cancelStage() {
    pendingStage_ = false;
    pendingStageRow_ = -1;
    pendingStagePath_.clear();
}

} // namespace pld
