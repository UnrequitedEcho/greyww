#pragma once

#include <json/json.h>
#include <string>
#include <vector>

struct Window
{
    int id;
    int workspace_id;
    std::string app_id;
    std::string title;
    bool is_urgent = false;
    bool is_active = false;
    bool is_focused = false;
    bool is_floating = false;
    int col;
    int row;
    float height;
    float width;
};

struct Workspace
{
    int id;
    std::string output;
    bool is_active = false;
};

enum class StateChangeResult
{
    NoChange,
    VisualChange,
    Desync
};

class StateManager
{
  public:
    StateManager(const std::string& output)
      : output(output)
    {
    }

    StateChangeResult handle_event(const std::string& event);
    void clear();
    void print();
    const std::vector<const Window*> get_windows();

  private:
    std::string output;
    std::vector<Window> windows;
    std::vector<Workspace> workspaces;

    void change_window(const Json::Value& v);
    bool change_window_layout(int id, const Json::Value& layout);
    bool set_window_focused(int id);
    bool set_window_active(int id);
    bool remove_window(int id);
    Workspace* find_workspace(int id);
    Window* find_window(int id);

    friend std::ostream& operator<<(std::ostream& os, const StateManager& stateManager);
};
