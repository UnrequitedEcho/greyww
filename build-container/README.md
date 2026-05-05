From the root of the repo:

- Build container

``` bash
podman build -t wbcffi-dev build-container/
```

- One-off build

```bash
podman run --rm -it -v $PWD:/src -w /src wbcffi-dev bash
meson setup build --buildtype=release # first time only
meson install -C build
```

- Persistent dev container

```bash
# first start
podman run -d --name greyww-dev -v "$PWD:$PWD" -w "$PWD" wbcffi-dev sleep infinity
podman exec -it greyww-dev meson setup build --buildtype=debug

# build
podman exec -it greyww-dev meson install -C build

# stop/start
podman stop greyww-dev
podman start greyww-dev

# Wire up the code editor to use this as an LSP
podman exec -i greyww-dev clangd --compile-commands-dir=build
```
