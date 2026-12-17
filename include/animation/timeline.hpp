#pragma once
// Editable animation timeline model. Operates on the shared interchange Clip;
// no renderer, browser, JSON, or external dependency is required.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#include "animation/bridge.hpp"

namespace ue::anim::timeline {

struct KeyRef { std::size_t track = 0, key = 0; };
struct TrackState { bool locked = false; bool visible = true; std::string group; };

class Document {
public:
    explicit Document(bridge::Clip clip) : clip_(std::move(clip)), states_(clip_.tracks.size()) {}
    const bridge::Clip& Clip() const { return clip_; }
    const std::vector<TrackState>& TrackStates() const { return states_; }
    const std::vector<KeyRef>& Selection() const { return selection_; }
    bool CanUndo() const { return !undo_.empty(); }
    bool CanRedo() const { return !redo_.empty(); }
    core::Status Validate() const { return bridge::Validate(clip_); }

    core::Status SetTrackLocked(std::size_t track, bool locked) {
        if (!ValidTrack(track)) return BadTrack();
        states_[track].locked = locked;
        return core::Status::Ok();
    }
    core::Status SetTrackVisible(std::size_t track, bool visible) {
        if (!ValidTrack(track)) return BadTrack();
        states_[track].visible = visible;
        return core::Status::Ok();
    }
    core::Status SetTrackGroup(std::size_t track, const std::string& group) {
        if (!ValidTrack(track)) return BadTrack();
        states_[track].group = group;
        return core::Status::Ok();
    }
    core::Status Select(const std::vector<KeyRef>& refs) {
        std::vector<KeyRef> next;
        for (const auto& ref : refs) {
            if (!ValidKey(ref)) return BadKey();
            if (std::find_if(next.begin(), next.end(), [&](const KeyRef& x) {
                return x.track == ref.track && x.key == ref.key;
            }) == next.end()) next.push_back(ref);
        }
        selection_ = std::move(next); return core::Status::Ok();
    }
    void ClearSelection() { selection_.clear(); }

    core::Status InsertKey(std::size_t track, bridge::Keyframe key, bool snap = true) {
        if (!ValidTrack(track)) return BadTrack();
        if (states_[track].locked) return Locked();
        if (!std::isfinite(key.time) || key.time < 0 || !bridge::Finite(key.value))
            return {core::ErrorCode::InvalidArgument, "keyframe time and values must be finite; time must be >= 0"};
        if (snap) key.time = Snap(key.time);
        if (key.time > clip_.duration) return {core::ErrorCode::OutOfRange, "keyframe exceeds clip duration"};
        auto& keys = clip_.tracks[track].keyframes;
        auto at = std::lower_bound(keys.begin(), keys.end(), key.time,
            [](const bridge::Keyframe& k, double t) { return k.time < t; });
        if (at != keys.end() && std::fabs(at->time - key.time) < 1e-9)
            return {core::ErrorCode::AlreadyExists, "a keyframe already exists at this time"};
        SaveUndo(); const std::size_t index = static_cast<std::size_t>(at - keys.begin());
        keys.insert(at, key); selection_ = {{track, index}}; return core::Status::Ok();
    }
    core::Status DeleteSelection() {
        if (selection_.empty()) return {core::ErrorCode::InvalidArgument, "no keyframes selected"};
        for (const auto& ref : selection_) { if (!ValidKey(ref)) return BadKey(); if (states_[ref.track].locked) return Locked(); }
        SaveUndo(); auto refs = selection_;
        std::sort(refs.begin(), refs.end(), [](const KeyRef& a, const KeyRef& b) {
            return a.track != b.track ? a.track < b.track : a.key > b.key;
        });
        for (const auto& ref : refs) {
            auto& keys = clip_.tracks[ref.track].keyframes;
            keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(ref.key));
        }
        selection_.clear(); return core::Status::Ok();
    }
    core::Status MoveSelection(double deltaSeconds, bool snap = true) {
        if (selection_.empty()) return {core::ErrorCode::InvalidArgument, "no keyframes selected"};
        if (!std::isfinite(deltaSeconds)) return {core::ErrorCode::InvalidArgument, "move delta must be finite"};
        for (const auto& ref : selection_) { if (!ValidKey(ref)) return BadKey(); if (states_[ref.track].locked) return Locked(); }
        std::vector<std::pair<KeyRef, bridge::Keyframe>> moving;
        for (const auto& ref : selection_) {
            auto key = clip_.tracks[ref.track].keyframes[ref.key];
            key.time = snap ? Snap(key.time + deltaSeconds) : key.time + deltaSeconds;
            if (key.time < 0 || key.time > clip_.duration)
                return {core::ErrorCode::OutOfRange, "move would place a keyframe outside the clip"};
            moving.push_back({ref, key});
        }
        for (std::size_t i = 0; i < moving.size(); ++i)
            for (std::size_t j = i + 1; j < moving.size(); ++j)
                if (moving[i].first.track == moving[j].first.track &&
                    std::fabs(moving[i].second.time - moving[j].second.time) < 1e-9)
                    return {core::ErrorCode::AlreadyExists, "selected keys would overlap"};
        for (const auto& item : moving) {
            const auto& keys = clip_.tracks[item.first.track].keyframes;
            for (std::size_t k = 0; k < keys.size(); ++k) {
                bool selected = false;
                for (const auto& ref : selection_) if (ref.track == item.first.track && ref.key == k) { selected = true; break; }
                if (!selected && std::fabs(keys[k].time - item.second.time) < 1e-9)
                    return {core::ErrorCode::AlreadyExists, "move would overlap an existing keyframe"};
            }
        }
        SaveUndo();
        std::sort(moving.begin(), moving.end(), [](const auto& a, const auto& b) {
            return a.first.track != b.first.track ? a.first.track < b.first.track : a.first.key > b.first.key;
        });
        for (const auto& item : moving) {
            auto& keys = clip_.tracks[item.first.track].keyframes;
            keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(item.first.key));
        }
        for (const auto& item : moving) {
            auto& keys = clip_.tracks[item.first.track].keyframes;
            auto at = std::lower_bound(keys.begin(), keys.end(), item.second.time,
                [](const bridge::Keyframe& k, double t) { return k.time < t; });
            keys.insert(at, item.second);
        }
        selection_.clear();
        for (const auto& item : moving) {
            const auto& keys = clip_.tracks[item.first.track].keyframes;
            auto at = std::lower_bound(keys.begin(), keys.end(), item.second.time,
                [](const bridge::Keyframe& k, double t) { return k.time < t; });
            selection_.push_back({item.first.track, static_cast<std::size_t>(at - keys.begin())});
        }
        return core::Status::Ok();
    }
    core::Status CopySelection() {
        if (selection_.empty()) return {core::ErrorCode::InvalidArgument, "no keyframes selected"};
        clipboard_.clear();
        for (const auto& ref : selection_) {
            if (!ValidKey(ref)) return BadKey();
            clipboard_.push_back({clip_.tracks[ref.track].keyframes[ref.key], ref.track});
        }
        return core::Status::Ok();
    }
    core::Status Paste(double atSeconds, bool snap = true) {
        if (clipboard_.empty()) return {core::ErrorCode::NotFound, "keyframe clipboard is empty"};
        if (!std::isfinite(atSeconds)) return {core::ErrorCode::InvalidArgument, "paste time must be finite"};
        const double origin = clipboard_.front().first.time;
        std::vector<std::pair<std::size_t, bridge::Keyframe>> pending;
        for (const auto& item : clipboard_) {
            if (!ValidTrack(item.second)) return BadTrack();
            if (states_[item.second].locked) return Locked();
            auto key = item.first; key.time = atSeconds + (item.first.time - origin);
            if (snap) key.time = Snap(key.time);
            if (key.time < 0 || key.time > clip_.duration) return {core::ErrorCode::OutOfRange, "paste exceeds clip duration"};
            for (const auto& existing : clip_.tracks[item.second].keyframes)
                if (std::fabs(existing.time - key.time) < 1e-9)
                    return {core::ErrorCode::AlreadyExists, "paste would overlap an existing keyframe"};
            for (const auto& other : pending)
                if (other.first == item.second && std::fabs(other.second.time - key.time) < 1e-9)
                    return {core::ErrorCode::AlreadyExists, "pasted keys would overlap"};
            pending.push_back({item.second, key});
        }
        SaveUndo(); selection_.clear();
        for (const auto& item : pending) {
            auto& keys = clip_.tracks[item.first].keyframes;
            auto at = std::lower_bound(keys.begin(), keys.end(), item.second.time,
                [](const bridge::Keyframe& k, double t) { return k.time < t; });
            keys.insert(at, item.second);
        }
        for (const auto& item : pending) {
            const auto& keys = clip_.tracks[item.first].keyframes;
            auto at = std::lower_bound(keys.begin(), keys.end(), item.second.time,
                [](const bridge::Keyframe& k, double t) { return k.time < t; });
            selection_.push_back({item.first, static_cast<std::size_t>(at - keys.begin())});
        }
        return core::Status::Ok();
    }
    core::Status SetInterpolation(bridge::Interpolation interpolation) {
        if (selection_.empty()) return {core::ErrorCode::InvalidArgument, "no keyframes selected"};
        for (const auto& ref : selection_) { if (!ValidKey(ref)) return BadKey(); if (states_[ref.track].locked) return Locked(); }
        SaveUndo();
        for (const auto& ref : selection_) clip_.tracks[ref.track].keyframes[ref.key].interpolation = interpolation;
        return core::Status::Ok();
    }
    core::Status Undo() {
        if (undo_.empty()) return {core::ErrorCode::NotFound, "nothing to undo"};
        redo_.push_back(clip_); clip_ = std::move(undo_.back()); undo_.pop_back(); selection_.clear(); return core::Status::Ok();
    }
    core::Status Redo() {
        if (redo_.empty()) return {core::ErrorCode::NotFound, "nothing to redo"};
        undo_.push_back(clip_); clip_ = std::move(redo_.back()); redo_.pop_back(); selection_.clear(); return core::Status::Ok();
    }
    double Snap(double seconds) const { return std::round(seconds * clip_.frameRate) / clip_.frameRate; }

private:
    bool ValidTrack(std::size_t track) const { return track < clip_.tracks.size() && track < states_.size(); }
    bool ValidKey(const KeyRef& ref) const { return ValidTrack(ref.track) && ref.key < clip_.tracks[ref.track].keyframes.size(); }
    core::Status BadTrack() const { return {core::ErrorCode::OutOfRange, "track index is invalid"}; }
    core::Status BadKey() const { return {core::ErrorCode::OutOfRange, "keyframe selection is invalid"}; }
    core::Status Locked() const { return {core::ErrorCode::InvalidArgument, "track is locked"}; }
    void SaveUndo() { undo_.push_back(clip_); if (undo_.size() > 128) undo_.erase(undo_.begin()); redo_.clear(); }
    bridge::Clip clip_;
    std::vector<TrackState> states_;
    std::vector<KeyRef> selection_;
    std::vector<std::pair<bridge::Keyframe, std::size_t>> clipboard_;
    std::vector<bridge::Clip> undo_, redo_;
};

} // namespace ue::anim::timeline
