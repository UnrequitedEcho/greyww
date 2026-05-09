# niri-minimap

`niri-minimap` is a Waybar CFFI widget that displays a live minimap of the current Niri workspace, including window positions and application icons. 

## Installation

Copy `niri_minimap.so` anywhere you want on your system, then add the module to your Waybar configuration.

```jsonc
"modules-{position}": [
    "cffi/minimap"
],
// and then
"cffi/minimap": {
    "module_path": "path/to/niri_minimap.so"
}
```

## Configuration

All options are optional.

```jsonc
"cffi/minimap": {
    "module_path": "path/to/niri_minimap.so",

    "output": "eDP-1",
    "icon-theme": "",
    "prefer-symbolic": false,
    "rewrite": [
        { "appid": "chrome-(.+?)\\.\\w{2,3}__", "replace": "{appid}" },
        { "appid": "Alacritty", "title":"(?:^|\\s)(\\w{2,})(?=\\s|$)", "replace": "{title}"}
    ]
}
```

### `output`

Name of the output to display. If omitted or set to `""`, the widget will display the workspace containing to the currently focused window, regardless of which output it is on.

### `icon-theme`

GTK icon theme.This must be the name of the icon theme directory, not the display name from `index.theme`. If omitted or set to `""`, the global GTK icon theme (probably configured through `gsettings`) will be used.

### `prefer-symbolic`

Prefer symbolic (monochrome) icons when available. Defaults to `false`.

### Icon Rewrite Rules

Application-specific rewrite rules used to customize the displayed icons. They are similar in concept to [`wlr/taskbar`](https://github.com/Alexays/Waybar/wiki/Module:-Taskbar#rewrite-rules)'s, but slightly more flexible.

```json
"rewrite" : [
    {
      "appid": "<regex> or <string>",
      "title": "<regex> or <string>",
      "replace": "<string> or {appid} or {title}"
    }
]
```
You can ommit either `appid` or `title`. If both are present, they both must match. If `replace` is a string, it'll be used as is as the icon name. If it is `{appid}` or `{title}`, the icon name will be set to the first capture group in `appid` or `title` respectively. If your rule fails, the icon lookup will still try its best to find an icon from the `appid`.

Remember to escape '\'s in Json.

A few exemples:
```json
{ "appid": "chrome-(.+?)\\.com", "replace": "{appid}" }
```
This is useful for Chrome and Chromium progressive web apps. Their `appid` look like `chrome-<domain name>.tld__-Default`. So we extract the domain name without the TLD in the first capture group and use it for the icon lookup.

```json
{ "appid": "Alacritty", "title":"(?:^|\\s)(\\w{2,})(?=\\s|$)", "replace": "{title}"}
```
For any Alacritty window, this will try to extract a word that does not contain special characters from the title, and use it for the icon. This is the magic that makes windows like this `appid=Alacritty title=python3 ~/R/U/greyww` display the Python icon, or `appid=Alacritty title=podman exec -it grey ~` the Podman icon. Note the use of a non capture group, since icon lookup will only use the first match.

## CSS Styling

The widget exposes the following CSS classes. Note that they might not quite like you expect since the `box` are not actual gtk buttons but rectangles manually drawn on a gtk `draw_surface`. For this reason, *the border-width and border-color are replaced with outline-width and outline-color respectively.* 

```css
/* Minimal CSS */

#minimap {
  margin: 0px;                    /* outer space around the widget */
  padding: 0px;                   /* inner space between the edges of the widget and the boxes */
  background-color: transparent;  /* background color of the widget, visible between box gap and in minimap padding */
}

#minimap .box {
  background-color: #555555;      /* background color of a box */
  border-radius: 0px;             /* box rounded corners */

  outline-width: 0px;             /* box edge width */
  outline-color: #6c7086;         /* box edge color */

  margin: 1px;                    /* inner gap between boxes */
}

#minimap .box .icon {
  padding: 0px;                   /* space between icon and box edges */
  min-width: 10px;                /* below this width, no icon is displayed */
  min-height: 10px;               /* below this height, no icon is displayed */
}

/* Box states:
 *   - default
 *   - .active    (focused window on a non-focused output)
 *   - .focused   (focused window on the active output)
 *   - .urgent    (window marked as urgent)
 *
 * Each state also has a corresponding :hover variant.
 */

#minimap .box.active {
  background-color: #999999;
  outline-color: #ffffff;
  outline-width: 0px;
}

/* .focused boxes are also .active.
 * Define .focused styles after .active so they take precedence.
 */
#minimap .box.focused {
  background-color: #999999;
  outline-color: #ffffff;
  outline-width: 0px;
}

#minimap .box:hover {
  background-color: #c6c6c6;
  outline-color: #ffffff;
  outline-width: 0px;
}
```

## TODO

- support gradients?
