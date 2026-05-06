#pragma once

#include <optional>
#include <regex>
#include <string>
#include <unordered_map>
#include <vector>

#include <gtk/gtk.h>

#include "NiriIPC.hpp"
#include "State.hpp"

struct IconRewriteRule
{
    std::optional<std::regex> appid;
    std::optional<std::regex> title;
    std::string replace;

    std::string apply(const std::string& appid_str, const std::string& title_str) const;
};

struct Rect
{
    int x, y, w, h;
    int window_id;
    bool is_focused;
    bool is_urgent;
    cairo_surface_t* icon;
};

struct Style
{
    GdkRGBA box_background_color;
    GdkRGBA box_border_color;
    int box_border_width;
    int box_corner_radius;
    int box_gap;
    int icon_padding;
    int icon_min_display_w;
    int icon_min_display_h;
};

struct StyleKey
{
    bool is_hovered;
    bool is_focused;
    bool is_urgent;
    bool is_active;

    bool operator==(const StyleKey& other) const
    {
        return is_hovered == other.is_hovered && is_focused == other.is_focused &&
               is_urgent == other.is_urgent && is_active == other.is_active;
    }
};

struct StyleKeyHash
{
    std::size_t operator()(const StyleKey& k) const
    {
        return (k.is_hovered << 0) | (k.is_focused << 1) | (k.is_urgent << 2) | (k.is_active << 3);
    }
};

class UI
{
  public:
    UI(GtkContainer* root,
       NiriIPC& ipc,
       std::string icon_theme_name,
       std::vector<IconRewriteRule>& icon_rewrite_rules);
    ~UI();
    void redraw(const std::vector<const Window*>& windows);

  private:
    GtkWidget* canvas;
    NiriIPC& ipc;
    float scale = 0.f;
    std::vector<IconRewriteRule> icon_rewrite_rules;

    std::vector<Rect> rects;
    std::unordered_map<StyleKey, Style, StyleKeyHash> styles;
    int hovered_index = -1;

    std::unordered_map<std::string, cairo_surface_t*> icon_cache;
    GtkIconTheme* icon_theme;

    // Callbacks
    static gboolean draw_cb(GtkWidget* w, cairo_t* cr, gpointer data)
    {
        return static_cast<UI*>(data)->on_draw(w, cr);
    }
    gboolean on_draw(GtkWidget*, cairo_t* cr);

    static gboolean button_press_cb(GtkWidget* w, GdkEventButton* event, gpointer data)
    {
        return static_cast<UI*>(data)->on_button_press(w, event);
    }
    gboolean on_button_press(GtkWidget*, GdkEventButton* event);

    static gboolean mouse_hover_cb(GtkWidget* w, GdkEventButton* event, gpointer data)
    {
        return static_cast<UI*>(data)->on_mouse_hover(w, event);
    }
    gboolean on_mouse_hover(GtkWidget*, GdkEventButton* event);

    static gboolean mouse_leave_cb(GtkWidget* w, GdkEventButton* event, gpointer data)
    {
        return static_cast<UI*>(data)->on_mouse_leave(w, event);
    }
    gboolean on_mouse_leave(GtkWidget*, GdkEventButton* event);

    // CSS Styles
    void initializeStyles();
    static Style getStyle(StyleKey key, GtkStyleContext* box_ctx, GtkStyleContext* icon_ctx);
    static int get_int_prop(GtkStyleContext* ctx, const char* name, GtkStateFlags state, int def);
    static GdkRGBA get_color_prop(GtkStyleContext* ctx,
                                  const char* name,
                                  GtkStateFlags state,
                                  const GdkRGBA& def);

    // Drawing
    void makeRects(const std::vector<const Window*>& windows, int height, int box_gap, float scale);
    static float computeScale(const std::vector<const Window*>& windows, int target_height);
    static void rounded_rect(cairo_t* cr, double x, double y, double w, double h, double r);

    // Icons
    cairo_surface_t* getIcon(const std::string& app_id, const std::string& title, int icon_size);
    std::vector<std::string> tokenize(const std::string& app_id, const std::string& title);
    static std::string tokenToIconName(const std::string& token);
};
