# TODO

## For release

- Test multi screen
- Add Active
- icon theme different to main theme

    ```cpp
    // parsing config option, then
    GtkIconTheme* theme = gtk_icon_theme_new();
    gtk_icon_theme_set_screen(theme, gdk_screen_get_default());
    gtk_icon_theme_set_custom_theme(theme, user_theme_name.c_str());
    ```
    
- Rename icon_overrides to be more like wlr/taskbar
    ```json
    "rewrite": {
        "Firefox Web Browser": "Firefox",
        "Foot Server": "Terminal",
        ".*(steam_app_[0-9]+).*": "Game"

    }
    ```

- output fallback if no output given, follow the focused workspace.

## Later

- support gradients?