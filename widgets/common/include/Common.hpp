#pragma once

#include <gtk/gtk.h>
#include <json/json.h>

#include <string>

#include "waybar_cffi_module.h"

class IconLookup {
   public:
    IconLookup(const std::string& icon_theme_name = "", bool preferSymbolic = false);
    ~IconLookup();
    GtkIconInfo* getIconInfo(const std::string& icon_name, int icon_size, bool is_app = false);

   private:
    GtkIconTheme* icon_theme;
    bool preferSymbolic;
    std::string iconNameForApp(const std::string& app_name);
};

Json::Value ExtractFromConfig(const char* key, const wbcffi_config_entry* config_entries,
                              size_t config_entries_len);