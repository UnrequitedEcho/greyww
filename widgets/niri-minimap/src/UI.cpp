#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

#include "UI.hpp"

std::string
IconRewriteRule::apply(const std::string& appid_str, const std::string& title_str) const
{
    // Check if match on both fields
    std::smatch appid_match;
    if (appid && !std::regex_search(appid_str, appid_match, *appid))
        return "";

    std::smatch title_match;
    if (title && !std::regex_search(title_str, title_match, *title))
        return "";

    // If it's a dynamic replace, return the correct catpure
    if (replace.find("{appid}") != std::string::npos && appid_match.size() > 1)
        return appid_match[1].str();

    else if (replace.find("{title}") != std::string::npos && title_match.size() > 1)
        return title_match[1].str();

    // it's a static match, just return the replace string as is.
    else
        return replace;
}

UI::UI(GtkContainer* root,
       NiriIPC& ipc,
       std::string icon_theme_name,
       std::vector<IconRewriteRule>& icon_override_rules)
  : ipc(ipc)
  , icon_rewrite_rules(icon_override_rules)
{
    // hierarchy is root -> box -> canvas
    // box container is needed to correctly react to outer widget CSS
    GtkWidget* box_container = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_name(box_container, "minimap");
    gtk_widget_set_vexpand(box_container, TRUE);
    gtk_container_add(root, box_container);

    canvas = gtk_drawing_area_new();
    gtk_widget_add_events(canvas,
                          GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_BUTTON_PRESS_MASK);
    gtk_container_add(GTK_CONTAINER(box_container), canvas);
    gtk_widget_set_vexpand(canvas, TRUE);

    // gtk icon theme
    // if no icon theme is provided, choose the global icon theme.
    // otherwise, use the provided one
    if (icon_theme_name.empty())
        icon_theme = gtk_icon_theme_get_default();
    else {
        icon_theme = gtk_icon_theme_new();
        gtk_icon_theme_set_screen(icon_theme, gdk_screen_get_default());
        gtk_icon_theme_set_custom_theme(icon_theme, icon_theme_name.c_str());
    }

    // retrieve all possible style combinations from gtk css
    initializeStyles();

    // wire up callbacks
    g_signal_connect(canvas, "draw", G_CALLBACK(UI::draw_cb), this);
    g_signal_connect(canvas, "button-press-event", G_CALLBACK(UI::button_press_cb), this);
    g_signal_connect(canvas, "motion-notify-event", G_CALLBACK(UI::mouse_hover_cb), this);
    g_signal_connect(canvas, "leave-notify-event", G_CALLBACK(UI::mouse_leave_cb), this);
}

UI::~UI()
{
    for (auto& [k, surface] : icon_cache) {
        if (surface)
            cairo_surface_destroy(surface);
    }
}

void
UI::redraw(const std::vector<const Window*>& windows)
{
    int height = gtk_widget_get_allocated_height(canvas);

    if (windows.empty()) {
        rects.clear();
        gtk_widget_set_size_request(canvas, 0, -1);
        return;
    }

    if (scale <= 0) {
        float s = computeScale(windows, height);
        if (s <= 0)
            return;
        else
            scale = s;
    }

    // get the box margin from style
    int box_gap = styles[{ false, false, false }].box_gap;
    makeRects(windows, height, box_gap, scale);

    Rect last_rect = rects[windows.size() - 1];
    int total_width = last_rect.x + last_rect.w;

    gtk_widget_set_size_request(canvas, total_width, -1);
    gtk_widget_queue_draw(canvas);
}

// ------------------------------------------------------------------------------------------------
// Callbacks
// ------------------------------------------------------------------------------------------------
gboolean
UI::on_draw(GtkWidget* widget, cairo_t* cr)
{
    for (size_t i = 0; i < rects.size(); i++) {
        auto& r = rects[i];

        StyleKey styleKey{ ((int)i == hovered_index), r.is_focused, r.is_urgent };
        const Style& style = styles[styleKey];

        // draw box
        rounded_rect(cr,
                     r.x,
                     r.y,
                     r.w,
                     r.h,
                     std::max(0.0, style.box_corner_radius - (style.box_border_width / 2.0)));

        cairo_set_source_rgba(cr,
                              style.box_background_color.red,
                              style.box_background_color.green,
                              style.box_background_color.blue,
                              style.box_background_color.alpha);
        cairo_fill_preserve(cr);

        cairo_set_source_rgba(cr,
                              style.box_border_color.red,
                              style.box_border_color.green,
                              style.box_border_color.blue,
                              style.box_border_color.alpha);
        cairo_set_line_width(cr, style.box_border_width);
        cairo_stroke(cr);

        // draw icon
        if (!r.icon)
            continue;

        if (r.w < style.icon_min_display_w || r.h < style.icon_min_display_h)
            continue;

        float max_pad_w = (r.w - style.icon_min_display_w) / 2.0;
        float max_pad_h = (r.h - style.icon_min_display_h) / 2.0;
        float padding = std::min((float)style.icon_padding, std::min(max_pad_w, max_pad_h));

        int avail_w = r.w - 2 * padding;
        int avail_h = r.h - 2 * padding;

        int icon_w = cairo_image_surface_get_width(r.icon);
        int icon_h = cairo_image_surface_get_height(r.icon);

        float scale = std::min((float)avail_w / icon_w, (float)avail_h / icon_h);

        float scaled_w = icon_w * scale;
        float scaled_h = icon_h * scale;

        int x = r.x + padding + (avail_w - scaled_w) / 2;
        int y = r.y + padding + (avail_h - scaled_h) / 2;

        cairo_save(cr);
        cairo_translate(cr, x, y);
        cairo_scale(cr, scale, scale);
        cairo_set_source_surface(cr, r.icon, 0, 0);
        cairo_paint(cr);
        cairo_restore(cr);
    }

    return FALSE;
}

gboolean
UI::on_button_press(GtkWidget* widget, GdkEventButton* event)
{
    for (auto& r : rects) {
        if (event->x >= r.x && event->x <= r.x + r.w && event->y >= r.y && event->y <= r.y + r.h) {
            Json::Value msg;
            msg["Action"]["FocusWindow"]["id"] = r.window_id;
            ipc.send_message(msg);
            break;
        }
    }
    return TRUE;
}

gboolean
UI::on_mouse_hover(GtkWidget* widget, GdkEventButton* event)
{
    int new_hover = -1;
    // collision detection
    for (size_t i = 0; i < rects.size(); i++) {
        const auto& r = rects[i];

        if (event->x >= r.x && event->x <= r.x + r.w && event->y >= r.y && event->y <= r.y + r.h) {
            new_hover = (int)i;
            break;
        }
    }

    // only redraw if hover changed
    if (new_hover != hovered_index) {
        hovered_index = new_hover;
        gtk_widget_queue_draw(widget);
    }

    return TRUE;
}

gboolean
UI::on_mouse_leave(GtkWidget* widget, GdkEventButton* event)
{
    if (hovered_index != -1) {
        hovered_index = -1;
        gtk_widget_queue_draw(widget);
    }

    return TRUE;
}

// ------------------------------------------------------------------------------------------------
// CSS Styles
// ------------------------------------------------------------------------------------------------

void
UI::initializeStyles()
{
    // box context
    GtkWidgetPath* box_path = gtk_widget_path_new();
    gtk_widget_path_append_type(box_path, GTK_TYPE_BOX);
    gtk_widget_path_iter_set_name(box_path, -1, "minimap");
    gtk_widget_path_append_type(box_path, GTK_TYPE_BOX);
    gtk_widget_path_iter_add_class(box_path, -1, "box");
    GtkStyleContext* box_style_ctx = gtk_style_context_new();
    gtk_style_context_set_path(box_style_ctx, box_path);
    gtk_widget_path_free(box_path);

    // icon context
    GtkWidgetPath* icon_path = gtk_widget_path_new();
    gtk_widget_path_append_type(icon_path, GTK_TYPE_BOX);
    gtk_widget_path_iter_set_name(icon_path, -1, "minimap");
    gtk_widget_path_append_type(icon_path, GTK_TYPE_BOX);
    gtk_widget_path_iter_add_class(icon_path, -1, "box");
    gtk_widget_path_append_type(icon_path, GTK_TYPE_IMAGE);
    gtk_widget_path_iter_add_class(icon_path, -1, "icon");
    GtkStyleContext* icon_style_ctx = gtk_style_context_new();
    gtk_style_context_set_path(icon_style_ctx, icon_path);
    gtk_widget_path_free(icon_path);

    for (int mask = 0; mask < (1 << 4); ++mask) {
        StyleKey styleKey{ static_cast<bool>(mask & (1 << 0)),
                           static_cast<bool>(mask & (1 << 1)),
                           static_cast<bool>(mask & (1 << 2)),
                           static_cast<bool>(mask & (2 << 3)) };
        styles[styleKey] = getStyle(styleKey, box_style_ctx, icon_style_ctx);
    }

    return;
}

Style
UI::getStyle(StyleKey key, GtkStyleContext* box_ctx, GtkStyleContext* icon_ctx)
{
    Style style;

    if (key.is_hovered)
        gtk_style_context_set_state(box_ctx, GTK_STATE_FLAG_PRELIGHT);
    else
        gtk_style_context_set_state(box_ctx, GTK_STATE_FLAG_NORMAL);

    if (key.is_focused)
        gtk_style_context_add_class(box_ctx, "focused");
    else
        gtk_style_context_remove_class(box_ctx, "focused");

    if (key.is_urgent)
        gtk_style_context_add_class(box_ctx, "urgent");
    else
        gtk_style_context_remove_class(box_ctx, "urgent");

    if (key.is_active)
        gtk_style_context_add_class(box_ctx, "active");
    else
        gtk_style_context_remove_class(box_ctx, "active");

    // defaults
    gdk_rgba_parse(&style.box_background_color, "#646464");
    gdk_rgba_parse(&style.box_border_color, "transparent");
    style.box_border_width = 0;
    style.box_corner_radius = 0;
    style.box_gap = 1;
    style.icon_padding = 2;
    style.icon_min_display_w = 16;
    style.icon_min_display_h = 16;

    // box properties
    GtkStateFlags state = gtk_style_context_get_state(box_ctx);
    style.box_background_color =
      get_color_prop(box_ctx, "background-color", state, style.box_background_color);

    style.box_border_color =
      get_color_prop(box_ctx, "outline-color", state, style.box_border_color);

    style.box_border_width = get_int_prop(box_ctx, "outline-width", state, style.box_border_width);

    style.box_corner_radius =
      get_int_prop(box_ctx, "border-radius", state, style.box_corner_radius);

    GtkBorder b;
    gtk_style_context_get_margin(box_ctx, state, &b);
    style.box_gap = b.left; // default return is 0 anyways

    // icon properties
    style.icon_padding =
      get_int_prop(icon_ctx, "padding", GTK_STATE_FLAG_NORMAL, style.icon_padding);

    style.icon_min_display_w =
      get_int_prop(icon_ctx, "min-width", GTK_STATE_FLAG_NORMAL, style.icon_min_display_w);

    style.icon_min_display_h =
      get_int_prop(icon_ctx, "min-height", GTK_STATE_FLAG_NORMAL, style.icon_min_display_h);

    return style;
}

int
UI::get_int_prop(GtkStyleContext* ctx, const char* name, GtkStateFlags state, int def)
{
    GValue v = G_VALUE_INIT;

    gtk_style_context_get_property(ctx, name, state, &v);

    int result = def;
    if (G_VALUE_HOLDS_INT(&v))
        result = g_value_get_int(&v);
    else if (G_VALUE_HOLDS_DOUBLE(&v)) {
        result = g_value_get_double(&v);
    }

    g_value_unset(&v);
    return static_cast<int>(result);
}

GdkRGBA
UI::get_color_prop(GtkStyleContext* ctx, const char* name, GtkStateFlags state, const GdkRGBA& def)
{
    GValue v = G_VALUE_INIT;

    gtk_style_context_get_property(ctx, name, state, &v);

    GdkRGBA result = def;

    if (G_VALUE_HOLDS(&v, GDK_TYPE_RGBA)) {
        const GdkRGBA* c = static_cast<const GdkRGBA*>(g_value_get_boxed(&v));
        if (c) {
            result = *c;
        }
    }

    g_value_unset(&v);
    return result;
}

// ------------------------------------------------------------------------------------------------
// Drawing
// ------------------------------------------------------------------------------------------------

void
UI::makeRects(const std::vector<const Window*>& windows, int height, int box_gap, float scale)
{
    rects.clear();
    rects.reserve(windows.size());

    int n_cols = windows.back()->col + 1;

    int x = 0;
    size_t window_index = 0;
    for (int col = 0; col < n_cols; col++) {
        // Collect all windows in this column
        std::vector<const Window*> col_windows;
        while (window_index < windows.size() && windows[window_index]->col == col) {
            col_windows.push_back(windows[window_index]);
            window_index++;
        }

        // In some really weird transient cases, there can be an empty column
        if (col_windows.empty())
            continue;
        
        int box_width = col_windows[0]->width * scale;

        int n = col_windows.size();
        int total_gap = (n - 1) * box_gap;
        int available_height = height - total_gap;

        int base_height = available_height / n;
        int remainder = available_height % n;

        int y = 0;

        for (int i = 0; i < n; i++) {
            auto w = col_windows[i];

            int box_height = base_height + (i < remainder ? 1 : 0);

            rects.push_back({ .x = x,
                              .y = y,
                              .w = box_width,
                              .h = box_height,
                              .window_id = w->id,
                              .is_focused = w->is_focused,
                              .is_urgent = w->is_urgent,
                              .icon = getIcon(w->app_id, w->title, box_height) });

            y += box_height + box_gap;
        }

        x += box_width + box_gap;
    }
}

float
UI::computeScale(const std::vector<const Window*>& windows, int target_height)
{
    int n_cols = windows[windows.size() - 1]->col + 1;

    float max_height = windows[0]->height;
    int window_index = 0;
    for (int col = 0; col < n_cols; col++) {
        float height = 0;
        while (window_index < (int)windows.size() && windows[window_index]->col == col) {
            height += windows[window_index]->height;
            window_index++;
        }
        max_height = std::max(max_height, height);
    }
    if (max_height <= 0)
        return 0.f;

    return target_height / max_height;
}

void
UI::rounded_rect(cairo_t* cr, double x, double y, double w, double h, double r)
{
    double x2 = x + w;
    double y2 = y + h;

    cairo_new_sub_path(cr);

    cairo_arc(cr, x2 - r, y + r, r, -G_PI / 2, 0);      // top-right
    cairo_arc(cr, x2 - r, y2 - r, r, 0, G_PI / 2);      // bottom-right
    cairo_arc(cr, x + r, y2 - r, r, G_PI / 2, G_PI);    // bottom-left
    cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2); // top-left

    cairo_close_path(cr);
}

// ------------------------------------------------------------------------------------------------
// Icons
// ------------------------------------------------------------------------------------------------

cairo_surface_t*
UI::getIcon(const std::string& app_id, const std::string& title, int icon_size)
{
    auto tokens = tokenize(app_id, title);

    // Try to find the icon in the cache
    for (const auto& token : tokens) {
        // Cache hit
        auto it = icon_cache.find(token);
        if (it != icon_cache.end()) {
            if (it->second != nullptr)
                return it->second;
            else // negative cache hit
                continue;
        }

        // Cache miss
        // Find an icon name for the token
        std::string icon_name = tokenToIconName(token);
        if (icon_name.empty()) {
            icon_cache[token] = nullptr;
            continue;
        }

        // Ask Gtk for the corresponding icon
        GtkIconInfo* info = gtk_icon_theme_lookup_icon(
          icon_theme, icon_name.c_str(), icon_size, GTK_ICON_LOOKUP_GENERIC_FALLBACK);
        if (!info) {
            icon_cache[token] = nullptr;
            continue;
        }

        // Make Gtk load the icon
        GError* err = nullptr;
        GdkPixbuf* pixbuf = gtk_icon_info_load_icon(info, &err);
        if (!pixbuf) {
            if (err)
                g_error_free(err);

            icon_cache[token] = nullptr;
            continue;
        }

        // Convert to Cairo Surface and cache it
        cairo_surface_t* surface = gdk_cairo_surface_create_from_pixbuf(pixbuf, 1, nullptr);
        icon_cache[token] = surface;

        g_object_unref(info);
        g_object_unref(pixbuf);

        return surface;
    }

    return nullptr;
}

std::vector<std::string>
UI::tokenize(const std::string& app_id, const std::string& title)
{
    std::vector<std::string> tokens;

    // If we have a custom rule for this appid/title, apply the regex replace for the app_id / title
    for (const auto& rule : icon_rewrite_rules) {
        std::string result = rule.apply(app_id, title);
        if (!result.empty()) {
            tokens.push_back(result);
        }
    }

    std::string cleaned;
    for (char c : app_id)
        cleaned += std::isalnum(static_cast<unsigned char>(c)) ? c : ' ';

    std::stringstream ss(cleaned);
    std::string word;
    while (ss >> word) {
        if (word.size() < 2)
            continue;

        std::transform(
          word.begin(), word.end(), word.begin(), [](unsigned char c) { return std::tolower(c); });
        tokens.push_back(word);
    }

    return tokens;
}

std::string
UI::tokenToIconName(const std::string& token)
{
    // Find .desktop file
    std::string desktop_file;

    static const std::vector<std::string> dirs = { std::string(getenv("HOME")) +
                                                     "/.local/share/applications",
                                                   "/usr/local/share/applications",
                                                   "/usr/share/applications" };

    for (const auto& dir : dirs) {
        if (!std::filesystem::exists(dir))
            continue;

        for (const auto& entry : std::filesystem::directory_iterator(dir)) {
            if (entry.path().extension() != ".desktop")
                continue;

            std::string dname = entry.path().stem().string();
            std::transform(dname.begin(), dname.end(), dname.begin(), ::tolower);

            if (dname == token || dname.find(token) != std::string::npos) {
                desktop_file = entry.path();
                break;
            }
        }

        if (!desktop_file.empty())
            break;
    }

    // Parse it and extract icon name
    std::string icon_name;
    if (!desktop_file.empty()) {
        std::ifstream file(desktop_file);
        std::string line;
        while (std::getline(file, line)) {
            if (line.rfind("Icon=", 0) == 0) {
                icon_name = line.substr(5);
                break;
            }
        }
    }
    if (icon_name.empty())
        icon_name = token;

    return icon_name;
}
