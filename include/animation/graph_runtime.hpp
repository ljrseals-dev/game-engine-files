#pragma once
// Executable, deterministic animation graph primitives and state-machine runtime.
// C++17 / standard-library only. Browser/editor graph data can be validated against this model.
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "animation/animation.hpp"

namespace ue::anim::runtime {

enum class PinType { Float, Boolean, Pose, Event, Time };
enum class NodeKind { Clip, StateMachine, State, Transition, Blend, BlendTree, Parameter,
                      BooleanCondition, FloatCondition, Event, OutputPose, TimeSync };

struct Pin { std::string name; PinType type = PinType::Float; bool output = false; };
struct Node { std::string id; NodeKind kind = NodeKind::Parameter; std::vector<Pin> pins; };
struct Connection { std::string fromNode, fromPin, toNode, toPin; };

class GraphTopology {
public:
    core::Status AddNode(Node node) {
        if (node.id.empty()) return {core::ErrorCode::InvalidArgument, "graph node id is required"};
        if (nodes_.count(node.id)) return {core::ErrorCode::AlreadyExists, "duplicate graph node '" + node.id + "'"};
        std::set<std::string> names;
        for (const auto& pin : node.pins) {
            if (pin.name.empty() || !names.insert(pin.name).second)
                return {core::ErrorCode::InvalidArgument, "node '" + node.id + "' has an empty or duplicate pin"};
        }
        nodes_.emplace(node.id, std::move(node));
        return core::Status::Ok();
    }
    core::Status Connect(Connection connection) {
        if (connection.fromNode == connection.toNode)
            return {core::ErrorCode::InvalidArgument, "self-connections are not permitted"};
        connections_.push_back(std::move(connection));
        const auto status = Validate();
        if (!status) connections_.pop_back();
        return status;
    }
    core::Status Validate() const {
        std::map<std::string, std::vector<std::string>> edges;
        for (const auto& item : nodes_) edges[item.first];
        for (const auto& c : connections_) {
            auto from = nodes_.find(c.fromNode), to = nodes_.find(c.toNode);
            if (from == nodes_.end() || to == nodes_.end())
                return {core::ErrorCode::NotFound, "connection references a missing node"};
            const Pin* output = nullptr; const Pin* input = nullptr;
            for (const auto& p : from->second.pins) if (p.name == c.fromPin && p.output) output = &p;
            for (const auto& p : to->second.pins) if (p.name == c.toPin && !p.output) input = &p;
            if (!output || !input)
                return {core::ErrorCode::InvalidArgument, "connection pins must exist with output-to-input direction"};
            if (output->type != input->type)
                return {core::ErrorCode::InvalidArgument, "connection pin types do not match"};
            edges[c.fromNode].push_back(c.toNode);
        }
        std::map<std::string, int> marks;
        auto visit = [&](auto&& self, const std::string& id) -> bool {
            int& mark = marks[id];
            if (mark == 1) return false;
            if (mark == 2) return true;
            mark = 1;
            for (const auto& next : edges[id]) if (!self(self, next)) return false;
            mark = 2;
            return true;
        };
        for (const auto& item : nodes_)
            if (!visit(visit, item.first))
                return {core::ErrorCode::InvalidArgument, "animation graph contains a directed cycle"};
        return core::Status::Ok();
    }
    const std::map<std::string, Node>& Nodes() const { return nodes_; }
    const std::vector<Connection>& Connections() const { return connections_; }
private:
    std::map<std::string, Node> nodes_;
    std::vector<Connection> connections_;
};

enum class Compare { Equal, NotEqual, Greater, GreaterEqual, Less, LessEqual };
struct Condition {
    enum class Type { Boolean, Float } type = Type::Boolean;
    std::string parameter;
    Compare compare = Compare::Equal;
    bool booleanValue = true;
    float floatValue = 0.0f;
};
struct State {
    std::string id;
    std::shared_ptr<const AnimationClip> clip;
    std::string enterEvent, exitEvent;
};
struct Transition {
    std::string from, to;
    Condition condition;
    float duration = 0.0f;
};

class StateMachine {
public:
    core::Status AddState(State state) {
        if (state.id.empty() || !state.clip) return {core::ErrorCode::InvalidArgument, "state requires an id and animation clip"};
        if (states_.count(state.id)) return {core::ErrorCode::AlreadyExists, "duplicate state '" + state.id + "'"};
        const auto valid = state.clip->Validate();
        if (!valid) return valid;
        states_.emplace(state.id, std::move(state));
        return core::Status::Ok();
    }
    core::Status AddTransition(Transition transition) {
        if (!states_.count(transition.from) || !states_.count(transition.to))
            return {core::ErrorCode::NotFound, "transition source and destination states must exist"};
        if (!std::isfinite(transition.duration) || transition.duration < 0.0f)
            return {core::ErrorCode::InvalidArgument, "transition duration must be finite and non-negative"};
        if (transition.condition.parameter.empty())
            return {core::ErrorCode::InvalidArgument, "transition condition parameter is required"};
        transitions_.push_back(std::move(transition));
        return core::Status::Ok();
    }
    core::Status SetStartState(const std::string& id) {
        if (!states_.count(id)) return {core::ErrorCode::NotFound, "start state does not exist"};
        start_ = id;
        return core::Status::Ok();
    }
    core::Status SetBool(const std::string& name, bool value) {
        if (name.empty()) return {core::ErrorCode::InvalidArgument, "parameter name is required"};
        bools_[name] = value; return core::Status::Ok();
    }
    core::Status SetFloat(const std::string& name, float value) {
        if (name.empty() || !std::isfinite(value)) return {core::ErrorCode::InvalidArgument, "float parameter requires a name and finite value"};
        floats_[name] = value; return core::Status::Ok();
    }
    core::Status Validate() const {
        if (start_.empty() || !states_.count(start_)) return {core::ErrorCode::InvalidState, "a valid start state is required"};
        for (const auto& t : transitions_) {
            if (!states_.count(t.from) || !states_.count(t.to))
                return {core::ErrorCode::NotFound, "transition references a missing state"};
            if (t.condition.type == Condition::Type::Boolean && !bools_.count(t.condition.parameter))
                return {core::ErrorCode::NotFound, "boolean condition parameter '" + t.condition.parameter + "' is undefined"};
            if (t.condition.type == Condition::Type::Float && (!floats_.count(t.condition.parameter) || !std::isfinite(t.condition.floatValue)))
                return {core::ErrorCode::NotFound, "float condition parameter '" + t.condition.parameter + "' is undefined or invalid"};
        }
        return core::Status::Ok();
    }
    core::Status Play() {
        const auto valid = Validate(); if (!valid) return valid;
        current_ = start_; player_.Play(states_.at(current_).clip);
        pendingEvents_.clear();
        if (!states_.at(current_).enterEvent.empty()) pendingEvents_.push_back({0, states_.at(current_).enterEvent});
        running_ = true; transitioning_ = false; return core::Status::Ok();
    }
    void Stop() { running_ = false; transitioning_ = false; current_.clear(); player_.Stop(); nextPlayer_.Stop(); pendingEvents_.clear(); }
    void Update(float dt, std::vector<AnimEvent>* events = nullptr) {
        if (!running_ || !std::isfinite(dt) || dt < 0.0f) return;
        if (events) { events->insert(events->end(), pendingEvents_.begin(), pendingEvents_.end()); }
        pendingEvents_.clear();
        player_.Update(dt, events);
        if (transitioning_) {
            nextPlayer_.Update(dt, events);
            transitionElapsed_ = std::min(transitionDuration_, transitionElapsed_ + dt);
            if (transitionElapsed_ >= transitionDuration_) {
                player_ = nextPlayer_; current_ = nextState_; transitioning_ = false;
                const auto& entered = states_.at(current_);
                if (!entered.enterEvent.empty() && events) events->push_back({player_.Time(), entered.enterEvent});
            }
            return;
        }
        for (const auto& t : transitions_) {
            if (t.from != current_ || !Matches(t.condition)) continue;
            const auto& leaving = states_.at(current_);
            if (!leaving.exitEvent.empty() && events) events->push_back({player_.Time(), leaving.exitEvent});
            nextState_ = t.to; nextPlayer_.Play(states_.at(nextState_).clip);
            transitionDuration_ = t.duration; transitionElapsed_ = 0.0f;
            transitioning_ = t.duration > 0.0f;
            if (!transitioning_) {
                player_ = nextPlayer_; current_ = nextState_;
                const auto& entered = states_.at(current_);
                if (!entered.enterEvent.empty() && events) events->push_back({player_.Time(), entered.enterEvent});
            }
            break;
        }
    }
    ClipSample Evaluate() const {
        if (!running_) return {};
        if (!transitioning_) return player_.Sample();
        const float weight = transitionDuration_ > 0.0f ? std::min(1.0f, transitionElapsed_ / transitionDuration_) : 1.0f;
        return BlendSamples(player_.Sample(), nextPlayer_.Sample(), weight);
    }
    const std::string& CurrentState() const { return current_; }
    bool IsTransitioning() const { return transitioning_; }
private:
    bool Matches(const Condition& c) const {
        if (c.type == Condition::Type::Boolean) {
            auto it = bools_.find(c.parameter);
            return it != bools_.end() && it->second == c.booleanValue;
        }
        auto it = floats_.find(c.parameter); if (it == floats_.end()) return false;
        const float v = it->second;
        switch (c.compare) {
            case Compare::Equal: return v == c.floatValue;
            case Compare::NotEqual: return v != c.floatValue;
            case Compare::Greater: return v > c.floatValue;
            case Compare::GreaterEqual: return v >= c.floatValue;
            case Compare::Less: return v < c.floatValue;
            case Compare::LessEqual: return v <= c.floatValue;
        }
        return false;
    }
    std::map<std::string, State> states_;
    std::vector<Transition> transitions_;
    std::map<std::string, bool> bools_;
    std::map<std::string, float> floats_;
    std::string start_, current_, nextState_;
    AnimationPlayer player_, nextPlayer_;
    float transitionDuration_ = 0.0f, transitionElapsed_ = 0.0f;
    bool running_ = false, transitioning_ = false;
    std::vector<AnimEvent> pendingEvents_;
};

} // namespace ue::anim::runtime
