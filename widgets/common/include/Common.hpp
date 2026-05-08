#pragma once

#include <optional>
#include <string>
#include <unordered_map>

#include <gtk/gtk.h>

class IconLookup
{
  public:
    IconLookup(const std::string& icon_theme_name = "", bool preferSymbolic = false);
    ~IconLookup();
    GtkIconInfo* getIconInfo(const std::string& icon_name, int icon_size, bool is_app = false);

  private:
    GtkIconTheme* icon_theme;
    bool preferSymbolic;
    std::string iconNameForApp(const std::string& app_name);
};