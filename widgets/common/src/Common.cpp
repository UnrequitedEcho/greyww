#include "Common.hpp"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <vector>

IconLookup::IconLookup(const std::string& icon_theme_name, bool preferSymbolic)
    : preferSymbolic(preferSymbolic) {
    if (icon_theme_name.empty())
        icon_theme = gtk_icon_theme_get_default();
    else {
        icon_theme = gtk_icon_theme_new();
        gtk_icon_theme_set_screen(icon_theme, gdk_screen_get_default());
        gtk_icon_theme_set_custom_theme(icon_theme, icon_theme_name.c_str());
    }
}

GtkIconInfo* IconLookup::getIconInfo(const std::string& name, int icon_size, bool is_app) {
    std::string icon_name;

    // If the name is actually an app name, try to find the actual icon name through .desktop files
    if (is_app) icon_name = iconNameForApp(name);

    if (icon_name.empty()) icon_name = name;

    // Ask Gtk for the corresponding icon
    int flags = GTK_ICON_LOOKUP_GENERIC_FALLBACK;
    if (preferSymbolic) flags |= GTK_ICON_LOOKUP_FORCE_SYMBOLIC;

    GtkIconInfo* info = gtk_icon_theme_lookup_icon(icon_theme, icon_name.c_str(), icon_size,
                                                   static_cast<GtkIconLookupFlags>(flags));

    if (!info && flags & GTK_ICON_LOOKUP_FORCE_SYMBOLIC) {
        flags &= ~GTK_ICON_LOOKUP_FORCE_SYMBOLIC;
        info = gtk_icon_theme_lookup_icon(icon_theme, icon_name.c_str(), icon_size,
                                          static_cast<GtkIconLookupFlags>(flags));
    }

    if (info) return info;

    return nullptr;
}

std::string IconLookup::iconNameForApp(const std::string& app_name) {
    std::string desktop_file;
    std::string icon_name;
    static const std::vector<std::string> dirs = {
        std::string(getenv("HOME")) + "/.local/share/applications", "/usr/local/share/applications",
        "/usr/share/applications"};

    // Search for .desktop file corresponding to the app_name
    for (const auto& dir : dirs) {
        if (!std::filesystem::exists(dir)) continue;

        for (const auto& entry : std::filesystem::directory_iterator(dir)) {
            if (entry.path().extension() != ".desktop") continue;

            std::string dname = entry.path().stem().string();
            std::transform(dname.begin(), dname.end(), dname.begin(), ::tolower);

            if (dname == app_name || dname.find(app_name) != std::string::npos) {
                desktop_file = entry.path();
                break;
            }
        }

        if (!desktop_file.empty()) break;
    }

    // Parse it and extract icon name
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

    return icon_name;
}

Json::Value ExtractFromConfig(const char* key, const wbcffi_config_entry* config_entries,
                              size_t config_entries_len) {
    Json::Value v;
    const char* raw = nullptr;
    for (size_t i = 0; i < config_entries_len; i++) {
        if (std::strcmp(config_entries[i].key, key) == 0) raw = config_entries[i].value;
    }

    if (!raw) {
        std::cerr << std::format("[MINIMAP] Config warning: Could not find config key {}", key)
                  << std::endl;
        return v;
    }

    Json::CharReaderBuilder builder;
    std::unique_ptr<Json::CharReader> reader(builder.newCharReader());

    std::string err;
    if (!reader->parse(raw, raw + strlen(raw), &v, &err))
        std::cerr << std::format(
                         "[MINIMAP] Config warning: Error parsing value for config key {}: {}", key,
                         err)
                  << std::endl;
    return v;
}
