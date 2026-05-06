# Icon Rewrite Rules

You can customize which icon is used for a window by writing a `Rewrite` rule. They are similar in concept to [`wlr/taskbar`](https://github.com/Alexays/Waybar/wiki/Module:-Taskbar#rewrite-rules)'s, but slightly more flexible.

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


# TODO

## For release

- Test multi screen

## Later

- support gradients?