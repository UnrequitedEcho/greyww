#include <algorithm>
#include <format>
#include <iostream>

#include "State.hpp"

StateChangeResult
StateManager::handle_event(const std::string& event)
{
    Json::CharReaderBuilder builder;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());

    Json::Value ev;
    std::string errs;

    if (!reader->parse(event.c_str(), event.c_str() + event.size(), &ev, &errs)) {
        std::cerr << "Json parsing error: " << event << "\n" << errs << std::endl;
        return StateChangeResult::Desync;
    }

    const auto members = ev.getMemberNames();
    if (members.size() != 1) {
        std::cerr << "Event must have a single member\n" << ev.toStyledString() << std::endl;
        return StateChangeResult::Desync;
    }

    try {
        // Event WorkspacesChanged
        if (ev.isMember("WorkspacesChanged")) {
            const Json::Value& v = ev["WorkspacesChanged"]["workspaces"];

            workspaces.clear();
            for (auto& json_ws : v) {
                workspaces.push_back({ .id = json_ws["id"].asInt(),
                                       .output = json_ws.get("output", "").asString(),
                                       .is_active = json_ws.get("is_active", false).asBool() });
            }
            return StateChangeResult::VisualChange;
        }

        // Event WorkspaceActivated
        if (ev.isMember("WorkspaceActivated")) {
            int active_id = ev["WorkspaceActivated"]["id"].asInt();

            Workspace* target = find_workspace(active_id);
            if (!target)
                throw std::runtime_error(std::format("Workspace {} not in state", active_id));

            const std::string& output = target->output;
            for (auto& ws : workspaces) {
                if (ws.output == output)
                    ws.is_active = (ws.id == active_id);
            }
            return StateChangeResult::VisualChange;
        }

        // Event WindowOpenedOrChanged
        if (ev.isMember("WindowOpenedOrChanged")) {
            change_window(ev["WindowOpenedOrChanged"]["window"]);
            return StateChangeResult::VisualChange;
        }

        // Event WindowsChanged
        if (ev.isMember("WindowsChanged")) {
            const Json::Value& v = ev["WindowsChanged"]["windows"];

            for (auto& json_w : v)
                change_window(json_w);
            return StateChangeResult::VisualChange;
        }

        // Event WindowLayoutsChanged
        if (ev.isMember("WindowLayoutsChanged")) {
            const Json::Value& v = ev["WindowLayoutsChanged"]["changes"];

            for (auto& json_c : v)
                change_window_layout(json_c[0].asInt(), json_c[1]);

            return StateChangeResult::VisualChange;
        }

        // Event WindowFocusChanged
        if (ev.isMember("WindowFocusChanged")) {
            int id = ev["WindowFocusChanged"]["id"].asInt();
            if (id == 0) {
                for (auto& window : windows)
                    window.is_focused = false;

                return StateChangeResult::VisualChange;
            }
            if (!set_window_focused(id))
                throw std::runtime_error(std::format("Could not focus window", id));

            return StateChangeResult::VisualChange;
        }

        // Event WindowClosed
        if (ev.isMember("WindowClosed")) {
            int id = ev["WindowClosed"]["id"].asInt();
            if (!remove_window(id))
                throw std::runtime_error(std::format("Could not remove window", id));

            return StateChangeResult::VisualChange;
        }
    } catch (const std::exception& e) {
        std::cerr << "[MINIMAP] Event error : " << e.what() << "\n"
                  << "Event:\n"
                  << ev.toStyledString() << "\n"
                  << "State:\n"
                  << this << std::endl;
        return StateChangeResult::Desync;
    }

    return StateChangeResult::NoChange;
}

void
StateManager::clear()
{
    workspaces.clear();
    windows.clear();
}

const std::vector<const Window*>
StateManager::get_windows()
{
    std::vector<const Window*> result;
    if (workspaces.empty())
        return result;

    // Find the correct workspace
    int active_id = workspaces[0].id;
    // If no output give, the one with the focused window
    if (output.empty()) {
        for (const auto& w : windows) {
            if (w.is_focused)
                active_id = w.workspace_id;
        }
    }
    // If we have an output, the active workspace on that output
    else {
        for (const auto& ws : workspaces) {
            if (ws.is_active && ws.output == output) {
                active_id = ws.id;
                break;
            }
        }
    }

    for (auto& w : windows) {
        if (w.workspace_id == active_id && !w.is_floating)
            result.push_back(&w);
    }

    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        if (a->col != b->col)
            return a->col < b->col;
        return a->row < b->row;
    });

    return result;
}

void
StateManager::change_window(const Json::Value& v)
{
    const auto& id = v["id"].asInt();

    remove_window(id);

    windows.push_back({ .id = id,
                        .workspace_id = v.get("workspace_id", -1).asInt(),
                        .app_id = v.get("app_id", "").asString(),
                        .title = v.get("title", "").asString(),
                        .is_urgent = v.get("is_urgent", false).asBool(),
                        .is_focused = v.get("is_focused", false).asBool(),
                        .is_floating = v.get("is_floating", false).asBool() });

    if (!change_window_layout(id, v["layout"]))
        throw std::runtime_error(std::format("Could not change the layout for window {}", id));

    if (v.get("is_focused", false)) {
        if (!set_window_focused(id))
            throw std::runtime_error(std::format("Could not set focus state for window {}", id));
    }

    if (v.get("is_active", false)) {
        if (!set_window_active(id))
            throw std::runtime_error(std::format("Could not set active state for window {}", id));
    }
}

bool
StateManager::change_window_layout(int id, const Json::Value& layout)
{
    Window* w = find_window(id);
    if (!w)
        return false;

    const auto& pos = layout["pos_in_scrolling_layout"];
    const auto& size = layout["tile_size"];
    w->col = pos[0].asInt() - 1;
    w->row = pos[1].asInt() - 1;
    w->width = size[0].asFloat();
    w->height = size[1].asFloat();

    return true;
}

bool
StateManager::set_window_focused(int id)
{
    Window* w = find_window(id);
    if (!w)
        return false;

    w->is_active = true;
    for (auto& window : windows)
        window.is_focused = (window.id == id);

    return true;
}

bool
StateManager::set_window_active(int id)
{
    Window* w = find_window(id);
    if (!find_window(id))
        return false;

    for (auto& window : windows) {
        if (window.workspace_id == w->workspace_id) {
            if (window.id == id) {
                window.is_active = true;
            } else {
                window.is_active = false;
                window.is_focused = false;
            }
        }
    }
    return true;
}

bool
StateManager::remove_window(int id)
{
    for (auto it = windows.begin(); it != windows.end(); ++it) {
        if (it->id == id) {
            windows.erase(it);
            return true;
        }
    }
    return false;
}

Workspace*
StateManager::find_workspace(int id)
{
    for (auto& ws : workspaces) {
        if (ws.id == id)
            return &ws;
    }
    return nullptr;
}

Window*
StateManager::find_window(int id)
{
    for (auto& w : windows) {
        if (w.id == id)
            return &w;
    }
    return nullptr;
}

std::ostream&
operator<<(std::ostream& os, const StateManager& s)
{
    os << "StateManager:\n";

    for (const auto& ws : s.workspaces) {
        os << "  Workspace " << ws.id << " (" << ws.output << ")";

        if (ws.is_active)
            os << " [active]";

        os << "\n";

        // list windows belonging to this workspace
        for (const auto& w : s.windows) {
            if (w.workspace_id != ws.id)
                continue;

            os << "    Window " << w.id << " \"" << w.title << "\""
               << " (" << w.app_id << ")";

            if (w.is_focused)
                os << " [focused]";
            if (w.is_active)
                os << " [active]";
            if (w.is_urgent)
                os << " [urgent]";
            if (w.is_floating)
                os << " [floating]";

            os << "\n";

            os << "      grid: (" << w.col << ", " << w.row << ")"
               << " size: (" << w.width << " x " << w.height << ")\n";
        }

        os << "\n";
    }

    return os;
}