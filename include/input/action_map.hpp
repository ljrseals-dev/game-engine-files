#pragma once
// Named actions and axes bound to keys / mouse buttons, queried against an InputSystem.
//
// Text format (one statement per line, '#' comments):
//   action jump Space W MouseLeft       # any bound input triggers the action
//   axis   move_x Left Right            # axis = (positive key down) - (negative key down)
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "core/result.hpp"
#include "input/input.hpp"

namespace ue::input {

class ActionMap {
public:
    struct Binding { bool isMouse = false; Key key = Key::A; MouseButton button = MouseButton::Left; };

    core::Status BindKey(const std::string& action, Key k) {
        if (action.empty()) return core::Status(core::ErrorCode::InvalidArgument, "empty action name");
        if ((unsigned)k >= (unsigned)kKeyCount) return core::Status(core::ErrorCode::InvalidArgument, "invalid key");
        if (axes_.count(action)) return core::Status(core::ErrorCode::AlreadyExists, "'" + action + "' is an axis");
        Binding b; b.key = k;
        actions_[action].push_back(b);
        return core::Status::Ok();
    }
    core::Status BindMouse(const std::string& action, MouseButton m) {
        if (action.empty()) return core::Status(core::ErrorCode::InvalidArgument, "empty action name");
        if ((unsigned)m >= (unsigned)kMouseButtonCount) return core::Status(core::ErrorCode::InvalidArgument, "invalid mouse button");
        if (axes_.count(action)) return core::Status(core::ErrorCode::AlreadyExists, "'" + action + "' is an axis");
        Binding b; b.isMouse = true; b.button = m;
        actions_[action].push_back(b);
        return core::Status::Ok();
    }
    core::Status BindAxis(const std::string& axis, Key negative, Key positive) {
        if (axis.empty()) return core::Status(core::ErrorCode::InvalidArgument, "empty axis name");
        if (actions_.count(axis) || axes_.count(axis)) return core::Status(core::ErrorCode::AlreadyExists, "'" + axis + "' already bound");
        axes_[axis] = {negative, positive};
        return core::Status::Ok();
    }

    bool HasAction(const std::string& a) const { return actions_.count(a) != 0; }
    bool HasAxis(const std::string& a) const { return axes_.count(a) != 0; }
    // Unknown action names are simply "not active" (false / 0).
    bool Down(const InputSystem& in, const std::string& a) const { return Any(in, a, 0); }
    bool Pressed(const InputSystem& in, const std::string& a) const { return Any(in, a, 1); }
    bool Released(const InputSystem& in, const std::string& a) const { return Any(in, a, 2); }
    float Axis(const InputSystem& in, const std::string& a) const {
        auto it = axes_.find(a);
        if (it == axes_.end()) return 0;
        return (in.Keyboard().Down(it->second.second) ? 1.0f : 0.0f) - (in.Keyboard().Down(it->second.first) ? 1.0f : 0.0f);
    }

    static core::Result<ActionMap> Parse(const std::string& text) {
        ActionMap m;
        std::istringstream in(text);
        std::string line;
        int n = 0;
        while (std::getline(in, line)) {
            ++n;
            size_t h = line.find('#');
            if (h != std::string::npos) line.erase(h);
            std::istringstream ls(line);
            std::vector<std::string> tok; std::string t;
            while (ls >> t) tok.push_back(t);
            if (tok.empty()) continue;
            auto fail = [&](core::ErrorCode c, const std::string& msg) { return core::Result<ActionMap>(c, msg, n); };
            if (tok[0] == "action") {
                if (tok.size() < 3) return fail(core::ErrorCode::ParseError, "usage: action <name> <input>...");
                for (size_t i = 2; i < tok.size(); ++i) {
                    Key k; MouseButton b; core::Status s;
                    if (ParseKey(tok[i], k)) s = m.BindKey(tok[1], k);
                    else if (ParseMouseButton(tok[i], b)) s = m.BindMouse(tok[1], b);
                    else return fail(core::ErrorCode::ParseError, "unknown input '" + tok[i] + "'");
                    if (!s) return fail(s.error().code, s.error().message);
                }
            } else if (tok[0] == "axis") {
                Key neg, pos;
                if (tok.size() != 4 || !ParseKey(tok[2], neg) || !ParseKey(tok[3], pos)) return fail(core::ErrorCode::ParseError, "usage: axis <name> <NegKey> <PosKey>");
                core::Status s = m.BindAxis(tok[1], neg, pos);
                if (!s) return fail(s.error().code, s.error().message);
            } else return fail(core::ErrorCode::ParseError, "unknown statement '" + tok[0] + "'");
        }
        return m;
    }

private:
    bool Any(const InputSystem& in, const std::string& a, int mode) const {
        auto it = actions_.find(a);
        if (it == actions_.end()) return false;
        for (auto& b : it->second) {
            bool v;
            if (b.isMouse) v = mode == 0 ? in.Mouse().Down(b.button) : mode == 1 ? in.Mouse().Pressed(b.button) : in.Mouse().Released(b.button);
            else v = mode == 0 ? in.Keyboard().Down(b.key) : mode == 1 ? in.Keyboard().Pressed(b.key) : in.Keyboard().Released(b.key);
            if (v) return true;
        }
        return false;
    }
    std::map<std::string, std::vector<Binding>> actions_;
    std::map<std::string, std::pair<Key, Key>> axes_;
};

}  // namespace ue::input
